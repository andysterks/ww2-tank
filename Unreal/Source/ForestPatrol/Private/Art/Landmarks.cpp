#include "Art/Forest.h"
#include <string_view>

namespace Patrol::Art
{
constexpr Color BeamWood = 0x735038, FenceWood = 0x8e6942, Tar = 0x372d23, Cream = 0xe4d4a2;

static void Letters(Mesh& m, std::string_view word, double z, double size)
{
    // Five rows of stencil lettering on the reverse faces of the arrows.
    const std::string_view alphabet = "ABEGILNQRSTUO";
    const int glyph[][5] = {
        {2,5,7,5,5},{6,5,6,5,6},{7,4,6,4,7},{7,4,5,5,7},{7,2,2,2,7},
        {4,4,4,4,7},{5,7,7,7,5},{2,5,5,7,3},{6,5,6,5,5},{7,4,7,1,7},
        {7,2,2,2,2},{5,5,5,5,7},{2,5,5,5,2}
    };
    double y = -double(word.size()*2-1)*size;
    for (char letter : word)
    {
        const auto index = alphabet.find(letter);
        if (index == alphabet.npos) continue;
        for (int row=0; row<5; ++row)
        {
            for (int col=0; col<3; ++col)
            {
                if (!(glyph[index][row] & (4>>col))) continue;
                const Vec a{-.141,y+col*size,z+(2-row)*size};
                const Vec w{0,size*.51,0}, h{0,0,size*.51};
                m.Quad(a+w-h,a-w-h,a-w+h,a+w+h,Tar);
            }
        }
        y += 4*size;
    }
}

static void Board(Mesh& m)
{
    m.Box({0,0,1.22},{.156,.162,2.99},BeamWood);
    for (double sign : {-1.,1.})
    {
        const double z = 2.129+sign*.237;
        m.Box({-.101,0,z},{.072,1.658,.382},sign>0?Cream:0xc9bf94);
        m.Tri({-.137,sign*.826,z-.19},{-.137,sign*.826,z+.19},{-.137,sign*1.082,z},Cream);
        m.Tri({-.138,sign*1.082,z},{-.138,sign*.826,z+.19},{-.138,sign*.826,z-.19},Cream);
        for (double side : {-1.,1.}) m.Tube({-.14,.781*side,z},{-.155,.781*side,z},.024,Tar,6);
    }
    Letters(m,"BASTOGNE",2.366,.045);
    Letters(m,"ARLON",1.892,.054);
}

static void Target(Mesh& m)
{
    for (double side : {-1.,1.})
    {
        m.Box({0,side*.61,.535},{.153,.129,1.768},BeamWood);
        m.Beam({.936,side*.61,-.04},{0.,side*.61,1.057},.074,.071,FenceWood);
    }
    for (int i=-4; i<=4; ++i)
        m.Box({0.,i*.208,1.895},{.099,.204,1.878},i%2?0x584b35:0x6b5b40);
    constexpr Color rings[] = {0xe6d5a2,0x9d3921,0xeadfb5,0x95321b,0x211f19};
    for (int i=0; i<5; ++i)
    {
        const double x = .055+.007*i;
        m.Tube({-x,0,1.895},{x,0,1.895},.888-.174*i,rings[i],40);
    }
}

static void Cabin(Mesh& m)
{
    m.Box({0,0,.41},{8.52,6.97,3.1},0x615548);
    m.Box({0,0,2.731},{8.361,6.851,3.054},0xd2b784);
    // Stone course, oak framing and a slate gable roof.
    for (int i = 0; i < 3; ++i)
        for (int j=-5; j<=5; ++j)
            for (double side : {-1.,1.})
                m.Box({j*.753,side*3.453,.59+.294*i},{.731,.203,.277},Tint(0x817669,.95+.068*std::sin(j+i*8.)));
    for (double s : {-1.,1.})
    {
        m.Tri({s*4.18,-3.43,4.249},{s*4.18,3.43,4.249},{s*4.18,0,6.595},0xa88861);
        m.Tri({s*4.18,0,6.595},{s*4.18,3.43,4.249},{s*4.18,-3.43,4.249},0xa88861);
        m.Beam({0,s*3.991,3.974},{0,0,6.691},9.42,.257,0x46433d);
        m.Box({0,s*3.889,3.901},{9.34,.147,.242},Tar);
        for (int j=0; j<12; ++j)
        {
            const double t = j/12.;
            m.Box({0.,s*3.991*(1.-t),4.14+2.718*t},{9.416,.042,.053},0x554f45);
        }
        for (int i=-2; i<=2; ++i)
        {
            const double x = i*2.049;
            m.Box({x,s*3.43,2.725},{.15,.201,2.799},BeamWood);
        }
        m.Box({0,s*3.431,3.738},{8.39,.182,.174},BeamWood);
        m.Box({0,s*3.431,1.502},{8.39,.182,.145},BeamWood);
        for (double x : {-3.12,-1.01,1.01,3.12})
        {
            if (x < 0 && x > -1.1)
            {
                m.Box({x,s*3.548,1.337},{1.37,.213,2.84},Tar);
                for (int j = -2; j<=2; ++j)
                    m.Box({x+j*.215,s*3.674,1.241},{.2,.048,2.474},BeamWood);
                continue;
            }
            m.Box({x,s*3.476,2.732},{1.081,.123,1.392},Cream);
            m.Box({x,s*3.541,2.732},{.923,.051,1.24},0x29332d);
            m.Box({x,s*3.588,2.732},{.059,.068,1.279},Cream);
            m.Box({x,s*3.588,2.819},{.953,.063,.057},Cream);
            m.Box({x,s*3.557,2.041},{1.214,.291,.101},BeamWood);
        }
        m.Box({s*4.204,0,2.821},{.155,.19,7.139},BeamWood);
        m.Box({s*4.204,0,4.139},{.134,6.887,.177},BeamWood);
    }
    m.Box({0,0,6.821},{9.611,.364,.213},0x4f463c);
    m.Box({-2.831,.766,6.17},{.779,.664,2.837},0x955737);
    m.Box({-2.831,.766,7.578},{.944,.826,.151},0xa6896b);
    for (double x : {-3.053,-2.646}) m.Tube({x,.766,7.589},{x,.766,7.917},.153,Tar,12);
}

Mesh Built(Kind kind, int variant)
{
    Mesh m;
    switch (kind)
    {
        case Kind::Fence:
            m.Box({-1.327,0,.44},{.145,.148,1.568},BeamWood);
            for (double z : {.42,.94})
            {
                m.Box({0,-.102,z},{2.748,.082,.139},Tint(FenceWood,.9+variant*.047));
                m.Tube({-1.327,-.139,z},{-1.327,-.166,z},.021,Tar,6);
            }
            break;
        case Kind::Logs:
            for (int row=0; row<4; ++row)
            {
                for (int i=0; i<5-row; ++i)
                {
                    const double x = std::sin(i+row*1.36)*.175;
                    const Vec p{x,(i-2+row*.5)*.413,.184+.364*row};
                    const Vec dx{2.045,0.,0.};
                    m.Tube(p-dx,p+dx,.205,Tint(BeamWood,.78+.139*std::cos(i*5.+row)),11);
                    for (double s : {-1.,1.})
                    {
                        const Vec end = p+dx*s;
                        m.Tube(end,end+Vec{s*.009,0,0},.169,0xc5975a,11);
                        m.Tube(end,end+Vec{s*.013,0,0},.095,0x986639,11);
                        m.Tube(end,end+Vec{s*.017,0,0},.077,0xb9804e,11);
                    }
                }
            }
            for (double x : {-1.278,1.278})
                for (double y : {-1.04,1.04}) m.Box({x,y,.441},{.127,.113,1.498},BeamWood);
            break;
        case Kind::Post:
            m.Tube({0,0,-.4},{0,0,6.912},.151,BeamWood,9,.103);
            for (double z : {5.975,6.58})
            {
                m.Box({0,0,z},{.147,2.184,.109},FenceWood);
                for (double s : {-1.,1.})
                {
                    m.Beam({0,0,z-.387},{0,.718*s,z},.048,.041,Tar);
                    m.Tube({0,.931*s,z},{0,.931*s,z+.213},.066,0xb2b8a0,8);
                }
            }
            break;
        case Kind::Sign: Board(m); break;
        case Kind::Target: Target(m); break;
        case Kind::Cottage: Cabin(m); break;
        default: break;
    }
    return m;
}

Mesh Wires(const Field& field)
{
    Mesh m;
    const Prop* last = nullptr;
    for (const auto& p : field.objects)
    {
        if (p.kind != Kind::Post) continue;
        if (last && !last->broken && !p.broken)
        {
            for (double sign : {-1.,1.})
            {
                auto point = [&](const Prop& pole) {
                    return pole.base + Vec{0,0,6.749} + Direction(pole.yaw).Right()*(.931*sign);
                };
                const Vec a = point(*last), b = point(p);
                Vec prev = a;
                for (int i=1; i<=12; ++i)
                {
                    const double t = i/12.;
                    const Vec v = a+(b-a)*t-Vec{0,0,.851*4.*t*(1.-t)};
                    m.Tube(prev,v,.014,0x251d17,4,-1.,false);
                    prev = v;
                }
            }
        }
        last = &p;
    }
    return m;
}
}
