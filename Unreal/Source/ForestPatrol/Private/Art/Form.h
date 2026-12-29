#pragma once

#include "Simulation/Field.h"
#include <initializer_list>

namespace Patrol::Art
{
using Color = uint32_t;

inline Vec Cross(Vec a, Vec b)
{
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}
inline Vec Unit(Vec a)
{
    const double length = a.Length();
    return length > .0000001 ? a * (1. / length) : Vec{0, 0, 1};
}
inline Vec RotateZ(Vec a, double yaw)
{
    return Direction(yaw) * a.x + Direction(yaw).Right() * a.y + Vec{0, 0, a.z};
}

Color Mix(Color a, Color b, double t);
Color Tint(Color a, double scale);
struct Vertex
{
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    Color color;
    Vec Point() const { return {x, y, z}; }
    Vec Normal() const { return {nx, ny, nz}; }
};
struct Section { double back, front, half, z, bevel; };
struct Band { double x, rx, ry, z; };

// Authored at vehicle scale. Store outward normals with right-hand winding,
// then change the index order once when uploading to Unreal.
struct Mesh
{
    std::vector<Vertex> vertices;
    std::vector<int> indices;
    int Add(Vec p, Vec normal, Color color, double u, double v);
    int Add(Vec p, Vec normal, Color color);
    void Face(int a, int b, int c) { indices.push_back(a); indices.push_back(b); indices.push_back(c); }
    void Tri(Vec a, Vec b, Vec c, Color color);
    void Quad(Vec a, Vec b, Vec c, Vec d, Color color);
    void Card(Vec a, Vec b, Vec c, Vec d, Color bottom, Color top, Vec normal);
    void Box(Vec center, Vec size, Color color, double yaw = 0.);
    void Beam(Vec a, Vec b, double width, double height, Color color);
    void Tube(Vec a, Vec b, double radius, Color color, int sides = 12, double endRadius = -1., bool caps = true);
    void Ellipsoid(Vec center, Vec radius, Color color, int slices = 10, int stacks = 6, double yaw = 0.);
    void Armor(std::initializer_list<Section> sections, Color color, double opening = 0., double centreX = 0.);
    void Cast(std::initializer_list<Band> bands, Color color, int sides = 24);
    void Append(const Mesh& source, Vec location, double yaw = 0., double scale = 1.);
};
}
