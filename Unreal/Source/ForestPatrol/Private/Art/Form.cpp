#include "Art/Form.h"

namespace Patrol::Art
{
static Color RGB(double r, double g, double b)
{
    const auto byte = [](double a) { return static_cast<uint32_t>(Clamp(a + .5, 0., 255.)); };
    return (byte(r) << 16) | (byte(g) << 8) | byte(b);
}

Color Mix(Color a, Color b, double t)
{
    t = Clamp(t);
    return RGB((a >> 16)*(1.-t) + (b >> 16)*t, ((a >> 8) & 255)*(1.-t) + ((b >> 8) & 255)*t,
        (a & 255)*(1.-t) + (b & 255)*t);
}
Color Tint(Color a, double scale)
{
    return RGB((a >> 16)*scale, ((a >> 8) & 255)*scale, (a & 255)*scale);
}

int Mesh::Add(Vec p, Vec n, Color color, double u, double v)
{
    vertices.push_back({float(p.x), float(p.y), float(p.z), float(n.x), float(n.y), float(n.z), float(u), float(v), color});
    return static_cast<int>(vertices.size()) - 1;
}

int Mesh::Add(Vec p, Vec n, Color color)
{
    if (std::abs(n.z) > .57) return Add(p, n, color, p.x, p.y);
    return Add(p, n, color, std::abs(n.y) > .7 ? p.x : p.y, -p.z);
}

void Mesh::Tri(Vec a, Vec b, Vec c, Color color)
{
    const Vec n = Unit(Cross(b - a, c - a));
    const int i = Add(a, n, color);
    Add(b, n, color);
    Add(c, n, color);
    Face(i, i + 1, i + 2);
}
void Mesh::Quad(Vec a, Vec b, Vec c, Vec d, Color color)
{
    const Vec n = Unit(Cross(c - a, d - b));
    const int i = Add(a, n, color);
    Add(b, n, color);
    Add(c, n, color);
    Add(d, n, color);
    Face(i, i + 1, i + 2);
    Face(i, i + 2, i + 3);
}

void Mesh::Card(Vec a, Vec b, Vec c, Vec d, Color bottom, Color top, Vec normal)
{
    const Vec n = Unit(normal);
    const int i = Add(a, n, bottom, 0, 1);
    Add(b, n, bottom, 1, 1);
    Add(c, n, top, 1, 0);
    Add(d, n, top, 0, 0);
    Face(i, i + 1, i + 2);
    Face(i, i + 2, i + 3);
}

static void Prism(Mesh& mesh, Vec c, Vec x, Vec y, Vec z, Color color)
{
    mesh.Quad(c-x-y+z, c+x-y+z, c+x+y+z, c-x+y+z, Tint(color, 1.035));
    mesh.Quad(c-x+y-z, c+x+y-z, c+x-y-z, c-x-y-z, Tint(color, .84));
    mesh.Quad(c+x-y-z, c+x+y-z, c+x+y+z, c+x-y+z, color);
    mesh.Quad(c-x+y-z, c-x-y-z, c-x-y+z, c-x+y+z, color);
    mesh.Quad(c-x-y-z, c+x-y-z, c+x-y+z, c-x-y+z, color);
    mesh.Quad(c+x+y-z, c-x+y-z, c-x+y+z, c+x+y+z, color);
}
void Mesh::Box(Vec center, Vec size, Color color, double yaw)
{
    const Vec d = Direction(yaw);
    Prism(*this, center, d * (.5 * size.x), d.Right() * (.5 * size.y), {0., 0., size.z * .5}, color);
}
void Mesh::Beam(Vec a, Vec b, double width, double height, Color color)
{
    const Vec f = Unit(b - a);
    const Vec side = std::abs(f.z) < .999 ? Unit(f.Right()) : Vec{0, 1, 0};
    Prism(*this, (a + b) * .5, (b - a) * .5, side * (.5 * width), Cross(f, side) * (.5 * height), color);
}

void Mesh::Tube(Vec a, Vec b, double radius, Color color, int sides, double endRadius, bool caps)
{
    const Vec axis = Unit(b - a);
    const Vec u = std::abs(axis.z) < .999 ? Unit(axis.Right()) : Vec{1, 0, 0};
    const Vec v = Cross(axis, u);
    if (endRadius < 0.) endRadius = radius;
    const Vec slope = axis * ((radius - endRadius) / std::max(.00001, (b-a).Length()));
    const int first = static_cast<int>(vertices.size());
    for (int i = 0; i < sides; ++i)
    {
        const double t = i * 2. * Pi / sides;
        const Vec edge = u * std::cos(t) + v * std::sin(t);
        const Vec n = Unit(edge + slope);
        Add(a + edge * radius, n, color);
        Add(b + edge * endRadius, n, color);
        const int index = first + 2*i, next = first + 2*((i+1)%sides);
        Face(index, next, next+1);
        Face(index, next+1, index+1);
    }
    if (!caps) return;
    for (int j = 0; j < 2; ++j)
    {
        const Vec n = axis * (j ? 1. : -1.);
        const int center = Add(j ? b : a, n, color);
        for (int i = 0; i < sides; ++i)
        {
            const int index = Add(vertices[first + i * 2 + j].Point(), n, color);
            const int next = i == sides-1 ? center+1 : index+1;
            Face(center, j ? index : next, j ? next : index);
        }
    }
}

void Mesh::Ellipsoid(Vec center, Vec radius, Color color, int slices, int stacks, double yaw)
{
    const int first = static_cast<int>(vertices.size());
    for (int j = 0; j <= stacks; ++j)
    {
        const double t = (double(j) / stacks - .5) * Pi;
        const int count = (j == 0 || j == stacks) ? 1 : slices;
        const Color c = Tint(color, .93 + std::sin(t) * .11);
        for (int i = 0; i < count; ++i)
        {
            const Vec p = Direction(2.*Pi*i/slices, t);
            const Vec q = RotateZ({p.x * radius.x, p.y * radius.y, p.z * radius.z}, yaw);
            const Vec n = Unit(RotateZ({p.x / radius.x, p.y / radius.y, p.z / radius.z}, yaw));
            Add(center + q, n, c);
        }
    }
    for (int i = 0; i < slices; ++i)
    {
        const int next = (i+1)%slices;
        Face(first, first+1+next, first+1+i);
        for (int j = 0; j < stacks-2; ++j)
        {
            const int row = first+1+j*slices;
            Face(row+i, row+next, row+next+slices);
            Face(row+i, row+next+slices, row+i+slices);
        }
        const int row = first+1+(stacks-2)*slices;
        Face(row+i, row+next, row+slices);
    }
}

void Mesh::Armor(std::initializer_list<Section> sections, Color color, double opening, double centreX)
{
    std::array<Vec,8> previous{};
    int k = 0;
    for (auto [lo,hi,w,z,b] : sections)
    {
        const std::array<Vec,8> ring = {{{lo+b,-w,z},{hi-b,-w,z},{hi,-w+b,z},{hi,w-b,z},
            {hi-b,w,z},{lo+b,w,z},{lo,w-b,z},{lo,-w+b,z}}};
        for (int i = 0; i < 8; ++i)
        {
            const int next = (i+1)%8;
            if (k == 0)
                Tri({(lo+hi)*.5,0,z},ring[next],ring[i],Tint(color,.63));
            else
                Quad(previous[i],previous[next],ring[next],ring[i],Tint(color, i%2 ? 1.045 : 1.));
            if (k+1 != static_cast<int>(sections.size())) continue;
            const Color top=Tint(color,1.035);
            if (opening<=0.) { Tri({(lo+hi)*.5,0,z},ring[i],ring[next],top); continue; }

            // Leave an actual opening below the turret. Subdivide long deck
            // edges to make a round, lined recess inside the bevelled hull.
            const Vec hub{centreX,0,z},down{0,0,-.48};
            const int spans=i%2?1:16;
            const Vec edge=ring[next]-ring[i];
            Vec a=ring[i],inner=hub+Unit(a-hub)*opening;
            for (int j=1;j<=spans;++j)
            {
                const Vec outer=ring[i]+edge*(double(j)/spans);
                const Vec end=hub+Unit(outer-hub)*opening;
                Quad(inner,a,outer,end,top);
                Quad(inner,end,end+down,inner+down,0x181511);
                Tri(hub+down,inner+down,end+down,0x070605);
                a=outer;
                inner=end;
            }
        }
        previous = ring;
        ++k;
    }
}

void Mesh::Cast(std::initializer_list<Band> bands, Color color, int sides)
{
    const int start = static_cast<int>(vertices.size()), rows = static_cast<int>(bands.size());
    int row = 0;
    for (const Band& b : bands)
    {
        const Band& below = bands.begin()[std::max(0, row-1)];
        const Band& above = bands.begin()[std::min(rows-1, row+1)];
        for (int j = 0; j < sides; ++j)
        {
            const double t = j * 2. * Pi / sides;
            const auto at = [t](const Band& v) { return Vec{v.x+v.rx*std::cos(t),v.ry*std::sin(t),v.z}; };
            const Vec n = Unit(Cross({-b.rx*std::sin(t), b.ry*std::cos(t), 0}, at(above)-at(below)));
            const int index = Add(at(b), n, Tint(color,.79+.26*Smooth(0,rows-1,row)));
            const int next = start+row*sides+(j+1)%sides;
            if (row)
            {
                Face(index-sides, next-sides, next);
                Face(index-sides, next, index);
            }
        }
        ++row;
    }
    for (int end : {0, rows-1})
    {
        const Band b = bands.begin()[end];
        const int base = start + end*sides;
        for (int j = 0; j < sides; ++j)
        {
            const Vec a = vertices[base+j].Point(), c = vertices[base+(j+1)%sides].Point();
            Tri({b.x,0,b.z}, end ? a : c, end ? c : a, color);
        }
    }
}

void Mesh::Append(const Mesh& source, Vec location, double yaw, double scale)
{
    const int first = static_cast<int>(vertices.size());
    for (const Vertex& v : source.vertices)
        Add(location + RotateZ(v.Point(),yaw)*scale, RotateZ(v.Normal(),yaw), v.color, v.u, v.v);
    for (int i : source.indices) indices.push_back(i + first);
}
}
