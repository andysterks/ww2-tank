#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

// Everything in the simulation uses metres, seconds and radians. X is forward,
// Y is right. Presenters convert to engine units at the rendering boundary.
namespace Patrol
{
constexpr double Pi = 3.141592653589793;
constexpr double Deg = Pi / 180.;
constexpr double Step = 1. / 100.;
constexpr double Square(double x) { return x * x; }
inline double Clamp(double x, double a = 0., double b = 1.) { return std::clamp(x, a, b); }
inline double Smooth(double a, double b, double x)
{
    const double t = Clamp((x - a) / (b - a));
    return t * t * (3. - 2. * t);
}
inline double Wrap(double a) { return std::remainder(a, 2. * Pi); }
inline double Approach(double a, double b, double change) { return a + Clamp(b - a, -change, change); }

struct Vec
{
    double x = 0, y = 0, z = 0;
    Vec operator+(Vec p) const { return {x + p.x, y + p.y, z + p.z}; }
    Vec operator-(Vec p) const { return {x - p.x, y - p.y, z - p.z}; }
    Vec operator*(double s) const { return {x * s, y * s, z * s}; }
    double Dot(Vec p) const { return x * p.x + y * p.y + z * p.z; }
    double FlatSq() const { return Square(x) + Square(y); }
    double Length() const { return std::sqrt(Dot(*this)); }
    Vec Right() const { return {-y, x, 0}; }
};
inline Vec Direction(double yaw, double pitch = 0)
{
    return {std::cos(yaw) * std::cos(pitch), std::sin(yaw) * std::cos(pitch), std::sin(pitch)};
}

struct Random
{
    uint32_t seed;
    double Unit()
    {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed * (1. / 4294967296.);
    }
    double Range(double low, double high) { return low + (high - low) * Unit(); }
};

constexpr double MinX = -112, MaxX = 200, MinY = -40, MaxY = 152;
// Metres per shoulder, metres/second on foot, then velocity response rates.
// The server can still host 0.7.1 rooms while that build is in the Store.
// Its WebAssembly instance is private to one room. Native clients always
// use the current rules and cannot negotiate a different set mid-match.
struct TravelRules
{
    double shoulder=.3048;
    double walk=2.35, sprint=4.25, crouch=1.46, crawl=.64;
    double accelerate=5.4, brake=9., air=1.55;
    // Older Store / launcher rooms retain their original handling and wire format.
    bool legacyAmbush=false, timberGates=false, turretImpacts=true;
};
#if defined(__wasm__)
inline TravelRules GroundTravel{};
#else
inline constexpr TravelRules GroundTravel{};
#endif
double Bend(double x);
double Crossing(double y);
double RoadDistance(double x, double y);
// Keep wheel ruts and road navigation on their original centre lines.
inline double ShoulderDistance(double x, double y) { return RoadDistance(x,y)-GroundTravel.shoulder; }
double Height(double x, double y);
inline Vec Surface(double x, double y) { return {x, y, Height(x, y)}; }

enum class Kind : uint8_t { Spruce, Beech, Sapling, Bush, Rock, Fence, Logs, Post, Sign, Target, Cottage };
struct Prop
{
    Kind kind;
    Vec base;
    double yaw;
    double scale;
    double radius;
    double height;
    bool broken = false, barricade = false, footpath = false;
    bool Tree() const { return kind == Kind::Spruce || kind == Kind::Beech || kind == Kind::Sapling; }
    bool Solid() const { return kind == Kind::Spruce || kind == Kind::Beech || kind == Kind::Rock || kind == Kind::Cottage || kind == Kind::Logs; }
};

enum class HitZone : uint8_t { Chest, Arm, Leg, Head };

struct Contact
{
    Vec point;
    int index = -1; // Terrain
    bool hit = false;
    // Actors are a separate layer from the indexed scenery.
    int actor = -1;
    int part = 0;
    HitZone zone = HitZone::Chest;
};

// The bomb changes the local height field, including collision and the
// suspension samples. Keep it per arena, so another room is unaffected.
struct Crater
{
    static constexpr double Radius=5.8;
    Vec center{};
    bool active=false;
    double Offset(Vec p) const
    {
        if (!active || (p-center).FlatSq()>=Square(Radius)) return 0.;
        const double r=std::sqrt((p-center).FlatSq());
        return -1.52*(1.-Smooth(.28,4.38,r))+.32*Smooth(3.35,4.44,r)*(1.-Smooth(4.44,Radius,r));
    }
    double Drag(Vec p) const
    {
        return active ? 1.-Smooth(1.42,5.17,std::sqrt((p-center).FlatSq())) : 0.;
    }
};

class Field
{
    // Each object is indexed once, at its base. Include its maximum overhang
    // in the query, so the simulation can query the same data as the camera.
    static constexpr int Cols = 36, Rows = 24;
    static int Col(double x) { return std::clamp(static_cast<int>((x - MinX) / 9.), 0, Cols - 1); }
    static int Row(double y) { return std::clamp(static_cast<int>((y - MinY) / 9.), 0, Rows - 1); }
    std::array<std::vector<int>, Cols * Rows> cells;
public:
    std::vector<Prop> objects;
    std::vector<int> targets;
    Crater crater;
    double Elevation(Vec p) const { return Height(p.x,p.y)+crater.Offset(p); }
    Vec Ground(Vec p) const { return {p.x,p.y,Elevation(p)}; }

    template<class F> void Nearby(Vec p, double range, F visit) const
    {
        const int lastX = Col(p.x + range), lastY = Row(p.y + range);
        for (int y = Row(p.y - range); y <= lastY; ++y)
            for (int x = Col(p.x - range); x <= lastX; ++x)
                for (int i : cells[y * Cols + x])
                    if (!objects[i].broken && (objects[i].base - p).FlatSq() <= Square(range))
                        visit(i, objects[i]);
    }
    int Add(Kind kind, double x, double y, double yaw = 0., double scale = 1.);
    void Generate();
    uint32_t LayoutId() const;
    // Segment sweep, including foliage. Used by the live round and the sight.
    Contact Trace(Vec from, Vec to, std::span<const int> ignored = {}) const;
};
}
