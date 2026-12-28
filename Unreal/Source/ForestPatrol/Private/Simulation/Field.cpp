#include "Field.h"

namespace Patrol
{
double Bend(double x)
{
    return 9. * (1. - std::cos(x * .041)) - 2.8 * (1. - std::cos(x * .075));
}

double Crossing(double y)
{
    return 56. + 7. * std::sin((y - 10.) * .066);
}

double RoadDistance(double x, double y)
{
    // Two long straights connected by sweeping hairpins, with a logging road
    // across the middle. The road geometry and traction sample this same curve.
    const double v = y - Bend(x);
    const double loop = std::abs(std::sqrt(Square(x - Clamp(x, -35., 123.)) + Square(v - 46.)) - 46.);
    const double cut = std::max({std::abs(x - Crossing(y)) + .65, -v, v - 92.});
    return std::min(loop, cut);
}

static double Ridges(double x, double y)
{
    return 1.8 * std::sin(.043 * x + .028 * y) + 1.14 * std::sin(.079 * y - .038 * x)
        + .53 * std::sin(.11 * x + .069 * y);
}

double Height(double x, double y)
{
    const double d = RoadDistance(x, y);
    const double rough = Smooth(2.1, 7.8, d-GroundTravel.shoulder);
    double ridges = Ridges(x,y);
    // The road was graded across the hillside. Keep its climbs, crests and
    // ruts, but ease the sideways tilt between the tracks. Fade the cut into
    // the surrounding bank so either shoulder can be crossed at any angle.
    if (d < 6.4+GroundTravel.shoulder)
    {
        const double cx = Clamp(x,-35.,123.);
        const double dx = x-cx, dy = y-Bend(x)-46.;
        const double r = std::sqrt(dx*dx+dy*dy);
        const double k = 46./std::max(1.,r);
        const double u = cx+dx*k;
        const double blend = .73*(1.-Smooth(2.,6.4,std::abs(r-46.)-GroundTravel.shoulder));
        const double cut = .62*(1.-Smooth(1.35,5.7,std::abs(x-Crossing(y))-GroundTravel.shoulder))*(1.-Smooth(40.,46.,std::abs(dy)));
        ridges += (Ridges(u,46.+dy*k+Bend(u))-ridges)*blend;
        ridges += (Ridges(Crossing(y),y)-ridges)*cut;
    }
    const double bank = rough * (1.05 + .69 * std::sin(.15 * y + .09 * x) + .22 * std::sin(.33 * x - .11 * y));
    const double rut = 1. - Smooth(.05, .51, std::abs(d - 1.17));
    const double bumps = .64 * std::sin(x * .82 + y * 1.24) + .23 * std::sin(x * 2.12 - y * .74)
        + .19 * std::sin(x * 3.13 + y * 1.95);
    return ridges + bank + bumps * (.042 + rough * .12) - rut * .051;
}

int Field::Add(Kind kind, double x, double y, double yaw, double scale)
{
    double radius = .16, height = 1.6;
    switch (kind)
    {
        case Kind::Spruce: radius = .32; height = 15.; break;
        case Kind::Beech: radius = .37; height = 12.; break;
        case Kind::Sapling: radius = .115; height = 5.5; break;
        case Kind::Bush: radius = .96; height = 1.48; break;
        case Kind::Rock: radius = 1.05; height = 1.41; break;
        case Kind::Fence: radius = 1.39; height = 1.2; break;
        case Kind::Logs: radius = 1.92; height = 1.65; break;
        case Kind::Post: radius = .15; height = 6.9; break;
        case Kind::Sign: radius = .17; height = 2.58; break;
        case Kind::Target: radius = .96; height = 2.86; break;
        case Kind::Cottage: radius = 5.5; height = 6.7; break;
    }
    const int index = static_cast<int>(objects.size());
    cells[Row(y) * Cols + Col(x)].push_back(index);
    if (kind == Kind::Target) targets.push_back(index);
    objects.push_back({kind, Surface(x, y), yaw, scale, radius * scale, height * scale});
    return index;
}

void Field::Generate()
{
    crater={};
    objects.clear();
    targets.clear();
    for (auto& cell : cells) cell.clear();

    Add(Kind::Target, 44., -.95, 0.);
    Add(Kind::Target, 120., 18., .31);
    Add(Kind::Target, 154., 87., 2.13);
    Add(Kind::Target, 53., 91., 1.45);
    Add(Kind::Target, -20., 99., 3.12);
    Add(Kind::Target, -76., 59., -1.87);
    Add(Kind::Cottage, 39., 17., .46);
    Add(Kind::Cottage, 97., 89., -.39, .82);
    Add(Kind::Sign, 12., -3.91, .26);
    Add(Kind::Sign, 52., 13.1, .64);
    Add(Kind::Logs, 7., -6.5, .09);
    Add(Kind::Logs, 30., 7.4, .15, .84);
    Add(Kind::Logs, 78., 104., -.19, .85);
    for (int i = 0; i < 8; ++i)
    {
        const double x = -16. + i * 18.;
        Add(Kind::Post, x, Bend(x) + 4.68, std::atan2(Bend(x + 1.) - Bend(x - 1.), 2.));
    }
    for (int i = -4; i <= 14; ++i)
    {
        const double x = i * 2.71;
        const double angle = std::atan2(Bend(x + 1.) - Bend(x - 1.), 2.);
        if (i != 5 && i != 6 && i < 10) Add(Kind::Fence, x, Bend(x) + 3.88, angle);
        if (i >= 6) Add(Kind::Fence, x, Bend(x) - 4.15, angle);
    }
    Add(Kind::Sapling, 16., 4.58, 1.7, .83);
    Add(Kind::Bush, 6., 3.23, .2, .92);
    Add(Kind::Bush, 10., -3.6, .8, .79);
    Add(Kind::Bush, -3., -3.9, 2.1, .95);

    Random random{19441219};
    for (double spacing : {4.25, 3.66})
    {
        const bool canopy = spacing > 4.;
        for (double x = MinX - 4.; x < MaxX + 4.; x += spacing)
        {
            for (double y = MinY - 4.; y < MaxY + 4.; y += spacing)
            {
                const double px = x + random.Range(-.49, .49) * spacing;
                const double py = y + random.Range(-.49, .49) * spacing;
                const double d = RoadDistance(px, py);
                if (d < (canopy ? 5.65 : 3.58)) continue;
                // Keep the shooting lanes open even beyond the road shoulder.
                if (px > -7 && px < 48 && std::abs(py) < 3.7) continue;
                if (px > 42 && px < 66 && py > 84 && py < 104) continue;
                if (px > 109 && px < 126 && py > 12 && py < 23) continue;
                const double clearing = std::sin(.11 * px - .093 * py) * std::cos(.104 * py);
                if (random.Unit() < .15 + std::max(0., clearing - .4) * 1.34) continue;
                const Vec p{px, py};
                bool occupied = false;
                Nearby(p, 8., [&](int, const Prop& q) {
                    const double padding = q.Tree() ? (canopy ? 2.15 : .54) : (canopy ? 1.84 : .45);
                    occupied |= (q.base - p).FlatSq() < Square(q.radius + padding);
                });
                if (occupied) continue;
                const double roll = random.Unit();
                const Kind kind = canopy ? (roll < .74 ? Kind::Spruce : Kind::Beech)
                              : (roll < .26 ? Kind::Sapling : roll < .87 ? Kind::Bush : Kind::Rock);
                const double scale = random.Range(canopy ? .67 : .52, canopy ? 1.34 : 1.17);
                Add(kind, px, py, random.Range(0., 2. * Pi), scale);
            }
        }
    }

    // Shift the already generated verge, preserving the forest seed, prop
    // order and the shooting range. Re-index collision after moving bases.
    if (GroundTravel.shoulder<=0.) return;
    for (auto& cell:cells) cell.clear();
    for (int i=0; i<int(objects.size()); ++i)
    {
        auto& object=objects[i];
        auto& p=object.base;
        const double d=RoadDistance(p.x,p.y);
        if (d<10. && object.kind!=Kind::Cottage && object.kind!=Kind::Target)
        {
            constexpr double h=.01;
            const Vec normal{(RoadDistance(p.x+h,p.y)-RoadDistance(p.x-h,p.y))/(2.*h),
                             (RoadDistance(p.x,p.y+h)-RoadDistance(p.x,p.y-h))/(2.*h)};
            const double shift=GroundTravel.shoulder*(1.-Smooth(6.5,10.,d));
            const Vec edge=p+normal*(shift/std::max(.5,normal.FlatSq()));
            p=Surface(edge.x,edge.y);
        }
        cells[Row(p.y)*Cols+Col(p.x)].push_back(i);
    }
}

// Scenery is generated locally. Compare every indexed prop at centimetre
// precision before accepting remote breakage or collision outcomes.
uint32_t Field::LayoutId() const
{
    uint32_t id=2166136261u;
    for (const auto& object:objects)
    {
        if (object.barricade) continue;
        for (double part:{double(object.kind),object.base.x,object.base.y,object.base.z,
                          object.yaw,object.scale,object.radius,object.height})
            id=(id^uint32_t(int(std::round(part*100.))))*16777619u;
    }
    return id;
}

// Local slab intersection also handles nearly parallel and very short sweeps.
static bool Slab(double a, double v, double lo, double hi, double& first, double& last)
{
    if (std::abs(v) < 1.e-9) return lo <= a && a <= hi;
    double t0 = (lo - a) / v, t1 = (hi - a) / v;
    if (t0 > t1) std::swap(t0, t1);
    first = std::max(first, t0);
    last = std::min(last, t1);
    return first <= last;
}

Contact Field::Trace(Vec from, Vec to, std::span<const int> ignored) const
{
    const Vec ray = to - from;
    double nearest = 1.;
    Contact result{to};
    const double span = std::sqrt(ray.FlatSq());
    const int count = 1 + static_cast<int>(span / .36);
    for (int n = 1; n <= count; ++n)
    {
        double hi = static_cast<double>(n) / count;
        const Vec p = from + ray * hi;
        if (p.z > Elevation(p)) continue;
        double lo = static_cast<double>(n - 1) / count;
        for (int it = 0; it < 8; ++it)
        {
            const double t = .5 * (lo + hi);
            const Vec mid = from + ray * t;
            if (mid.z > Elevation(mid)) lo = t;
            else hi = t;
        }
        nearest = hi;
        result = {from + ray * hi, -1, true};
        break;
    }
    Nearby(from + ray * .5, span * .5 + 7., [&](int index, const Prop& o) {
        if (std::find(ignored.begin(),ignored.end(),index) != ignored.end()) return;
        const Vec rel = from - o.base;
        const Vec dir = Direction(o.yaw);
        auto box = [&](double halfX, double halfY, double bottom, double top) {
            double first = 0., last = nearest;
            if (Slab(rel.z, ray.z, bottom, top, first, last)
                && Slab(rel.Dot(dir), ray.Dot(dir), -halfX, halfX, first, last)
                && Slab(rel.Dot(dir.Right()), ray.Dot(dir.Right()), -halfY, halfY, first, last))
            {
                nearest = first;
                result = {from + ray * first, index, true};
            }
        };
        const double s = o.scale;
        switch (o.kind)
        {
            case Kind::Target: box(.1, .96, .93, 2.86); break;
            case Kind::Fence: box(1.36, .11, -.22, 1.2); break;
            case Kind::Sign: box(.16, .16, -.18, 2.6); box(.14, 1.1, 1.65, 2.58); break;
            case Kind::Cottage: box(4.25 * s, 3.45 * s, -2., 5.72 * s); break;
            case Kind::Logs: box(2.18 * s, 1.05 * s, -.24, o.height); break;
            default:
                box(o.radius, o.radius, -.5, o.height);
                if (o.Tree())
                {
                    const double crown = o.kind == Kind::Beech ? 2.8 * s : .131 * o.height;
                    box(crown, crown, o.height * (o.kind == Kind::Beech ? .45 : .23), o.height * .77);
                }
        }
    });
    return result;
}
}
