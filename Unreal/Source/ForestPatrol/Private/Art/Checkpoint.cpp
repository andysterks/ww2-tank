#include "Art/AmbushArt.h"

namespace Patrol::Art
{
namespace Roadside
{
constexpr Color Wood=0x765233, Mark=0xe7b04d, Black=0x2b2d25, White=0xe7dcb6, Red=0x984836;

void Star(Mesh& m,Vec c,double radius)
{
    for (int i=0;i<10;++i)
    {
        auto sample=[&](int n) {const double a=n*Pi/5., r=radius*(n%2?.397:1.);
            return c+Vec{0.,r*std::sin(a),r*std::cos(a)};};
        m.Tri(c,sample(i),sample(i+1),White);
    }
}

Mesh Gate(double side)
{
    Mesh m;
    m.Box({0,0,1.911},{.21,.21,4.084},Wood);
    for (int i=0;i<9;++i)
        m.Box({-.095,0,.932+i*.263},{.04,.219,.249},i%2?White:Red);
    m.Box({-.011,0,3.373},{.186,.979,.852},Black);
    m.Box({-.108,0,3.373},{.016,.918,.789},0x475138);
    Star(m,{-.118,0,3.373},.36);
    for (int i=0;i<13;++i)
    {
        const Color stripe=i%2?White:Red;
        const auto point=[&](int col,int line) {
            return Vec{.095*std::sin(.85*col),side*(.09+col*.144),3.995-.061*line+.07*std::sin(col*.61)-.015*col};
        };
        for (int k=0;k<10;++k)
        {
            const Color color=k<4 && i<7?0x324c65:stripe;
            m.Quad(point(k,i),point(k+1,i),point(k+1,i+1),point(k,i+1),color);
            m.Quad(point(k,i),point(k,i+1),point(k+1,i+1),point(k+1,i),color);
        }
    }
    for (int row=0;row<4;++row)
        for (int k=0;k<5;++k)
            m.Ellipsoid({-.217,side*(.021+k*.109),3.95-row*.098}, {.006,.018,.019},White,6,4);
    for (int j=0;j<3;++j) for (int k=0;k<4-j%2;++k)
        m.Ellipsoid({-.491,.529*k+.25*(j%2)-.175,.085+j*.178},{.202,.319,.114},
            Tint(0x897755,1.-.093*std::sin(j*3.+k)),9,5,side*1.52);
    return m;
}
Mesh Arrow(double turn)
{
    Mesh m;
    m.Box({0,0,.818},{.075,.092,1.79},Wood);
    m.Box({-.018,0,1.462},{.088,.649,.61},Black);
    m.Box({-.066,0,1.462},{.009,.597,.56},0xc99641);
    m.Box({-.073,0,1.462},{.009,.542,.511},0x3a392b);
    const Vec up={0,0,.205*std::cos(turn)};
    const Vec tip=Vec{-.084,0,1.462}+up+Vec{0,.205*std::sin(turn)};
    const Vec cross{0,.177*std::cos(turn),-.177*std::sin(turn)};
    for (double sign:{-1.,1.})
    {
        m.Beam(tip,Vec{-.084,0,1.462}+cross*sign,.042,.047,Mark);
    }
    m.Beam(tip,Vec{-.084,0,1.462}-up-Vec{0,.205*std::sin(turn)},.043,.047,Mark);
    for (double h:{.774,.904,1.034}) m.Box({-.042,0,h},{.015,.103,.078},Mark);
    return m;
}
}

Mesh Waymarkers()
{
    Mesh m;
    for (double s:{-1.,1.})
        m.Append(Roadside::Gate(s),Route(Ambush::FinishRoad,s*3.89),RouteHeading(Ambush::FinishRoad));
    for (double d:{-4.,24.,59.,91.,117.,142.,218.,245.,269.,303.,334.,361.})
    {
        const double arc=Wrap(RouteHeading(d+22.)-RouteHeading(d));
        const double delta=Clamp(arc*2.21,-1.34,1.34);
        const Vec p=Route(d,arc>.075?-3.69:3.69);
        m.Append(Roadside::Arrow(delta),p,RouteHeading(d));
    }
    for (double sign:{-1.,1.})
    {
        const double s=sign<0.?Ambush::FirstGate:Ambush::SecondGate;
        const double yaw=RouteHeading(s);
        const Vec p=Route(s)+Direction(yaw).Right()*(sign*1.17);
        m.Append(Roadside::Arrow(-sign*1.53),Surface(p.x,p.y)+Vec{0,0,.78},yaw);
    }
    return m;
}
}
