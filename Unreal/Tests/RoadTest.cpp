#include "Simulation/Crew.h"
#include "Simulation/Channel.h"
#include "PatrolAim.h"
#include "Art/ShermanArt.h"
#include "Art/Forest.h"
#include "Art/Opposition.h"
#include "Art/Fallen.h"
#include "Art/Spatter.h"
#include "Art/Impact.h"
#include "Art/AmbushArt.h"
#include "Art/CharacterPose.h"
#include "Art/TurretFlight.h"
#include <cstdio>

using namespace Patrol;
static int checks = 0;
static int failed = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failed; std::printf("FAIL [%d] %s\n", __LINE__, #cond); } } while (false)

static void Run(Field& field, Sherman& tank, int ticks, Driver input, Gunner gun = {})
{
    for (int i = 0; i < ticks; ++i) tank.Tick(field, {input, gun});
}

static void CharacterChecks()
{
    using namespace Patrol::Art::Human;
    using namespace Patrol::Ambush;
    const auto unit=[](const Basis& b)
    {
        return std::abs(b.x.Length()-1.)<1.e-6 && std::abs(b.y.Length()-1.)<1.e-6 &&
            std::abs(b.z.Length()-1.)<1.e-6 && Cross(b.x,b.y).Dot(b.z)>.99999;
    };
    const auto connected=[&](const Patrol::Art::Human::Pose& p)
    {
        if (!unit(p.spine.r) || !unit(p.head.r) || !unit(p.neck.r)) return false;
        for (int i=0;i<2;++i)
        {
            const auto& l=p.limb[i];
            const Vec wrist=l.hand.Point({-.084,i?.024:-.024,-.019});
            if (std::abs((l.arm.p-l.elbow.p).Length()-.306)>.0001 ||
                std::abs((l.elbow.p-wrist).Length()-.271)>.004 ||
                std::abs((l.knee.p-l.boot.p).Length()-.421)>.004) return false;
            if (!unit(l.elbow.r) || !unit(l.knee.r) || !unit(l.boot.r) || !unit(l.hand.r)) return false;
            if (p.american) for (const auto& finger:l.fingers) if (!unit(finger.r)) return false;
        }
        return true;
    };
    Sherman tank;
    tank.Place();
    RoofGun mg;
    mg.state=MountState::Manned;
    tank.gun.bearing=.613;
    const Vec axis=Direction(tank.gun.bearing);
    const Vec center=Vec{RingX,0.,CupolaHeight}+axis*CupolaPivot.x+axis.Right()*CupolaPivot.y;
    bool latch=true,alignment=true,anatomy=true;
    for (int a=0;a<=30;++a)
    {
        mg.elevation=MGDepression+(MGElevation-MGDepression)*(a/30.);
        mg.bearing=-Pi+a*.31;
        const auto standing=Commander(1.,1.,mg.elevation,0.,a*.071,-1.,0);
        const auto sight=Turn(mg.bearing);
        const auto mount=Cradle(1.,mg.elevation,0.);
        const auto world=[&](Vec v){ return tank.hull.Point(center+sight.Apply(v)); };
        alignment&=(world(standing.Eyes())-mg.Eye(tank)).Length()<.0001;
        alignment&=(world(mount.Point({1.222,0.,0.}))-mg.Muzzle(tank)).Length()<.0001;
        for (double recoil:{0.,.013})
        {
            const auto operatorPose=Commander(1.,1.,mg.elevation,recoil,a*.08,-1.,0);
            const auto receiver=Cradle(1.,mg.elevation,recoil);
            for (int i=0;i<2;++i)
            {
                const Vec hand=receiver.Point({-.356,i?.091:-.091,-.028});
                latch&=(operatorPose.limb[i].hand.p-hand).Length()<.0001;
            }
            anatomy&=connected(operatorPose);
        }
    }
    CHECK(latch && alignment && anatomy);
    bool collar=true,travel=true;
    for (int n=0;n<=144;++n)
    {
        const double amt=Smooth(.02,.95,n/144.);
        const auto p=Commander(1.,amt,.11*amt,0.,n/60.,-1.,0);
        collar&=std::abs((p.head.p-p.spine.Point({.004,0.,.544})).Length()-.124)<.0001;
        travel&=connected(p) && Cradle(amt,0.,0.).p.FlatSq()>Square(.59);
    }
    CHECK(collar && travel);
    Enemy man;
    man.kind=Unit::Rocket;
    man.player=true;
    man.members=man.hp=1;
    Foot foot;
    foot.ads=1.;
    bool grip=true,stance=true;
    for (int k=0;k<=int(Kit::Glasses);++k)
    {
        foot.kit=Kit(k);
        man.tanker=foot.kit==Kit::Pistol || foot.kit==Kit::Thompson;
        man.rifle=foot.kit!=Kit::Launcher;
        Motion motion;
        for (int n=0;n<200;++n)
        {
            man.prone=n>=80 && n<140;
            man.intent=n>=30 && n<150 ? Maneuver::Crouched : Maneuver::Hold;
            motion.Advance(man,&foot,man.p,1,1./60.);
            const auto p=Infantry(man,0,&foot,motion);
            grip&=connected(p) && (p.launcher==(foot.kit==Kit::Launcher));
            if (n==20) stance&=std::abs(p.Eyes().z-EyeStand)<.088;
            if (n==73) stance&=std::abs(p.Eyes().z-EyeCrouch)<.088;
            if (n==129) stance&=std::abs(p.Eyes().z-EyeProne)<.07 && p.limb[0].knee.p.z>0.;
            if (n==199) stance&=motion.low==0. && motion.crawl==0.;
        }
    }
    CHECK(grip && stance);
    // The third-person model holds long weapons across the chest while
    // screened by a tree. The pose must not modify the simulation's aim.
    Field trees;
    const int trunk=trees.Add(Kind::Spruce,2.,0.);
    const double radius=trees.objects[trunk].radius;
    man={};
    man.kind=Unit::Rocket;
    man.player=true;
    man.members=man.hp=1;
    man.intent=Maneuver::Crouched;
    foot={};
    foot.stance=Stance::Crouch;
    for (const auto kit:{Kit::Rifle,Kit::Launcher,Kit::Glasses,Kit::MP40})
    {
        man.p=trees.Ground({2.-radius-.52,0.,0.});
        man.rifle=kit!=Kit::Launcher;
        Motion motion;
        foot.kit=kit;
        foot.ads=0.;
        motion.Advance(man,&foot,man.p,1,Step,&trees);
        const auto held=Infantry(man,0,&foot,motion);
        CHECK(motion.screened==1. && connected(held));
        if (kit==Kit::Glasses) CHECK(held.weapon.p.z<held.Eyes().z-.12);
        else
        {
            bool clear=true;
            const auto arm=Art::Equipment(kit);
            for (const auto& v:arm.vertices)
            {
                const Vec q=man.p+held.weapon.Point(v.Point());
                clear&=(q-trees.objects[trunk].base).FlatSq()>Square(radius);
            }
            CHECK(clear);
        }
        foot.ads=1.;
        man.p.y=radius+.2;
        for (int k=0;k<25;++k)
        {
            motion.Advance(man,&foot,man.p,1,Step,&trees);
            grip&=connected(Infantry(man,0,&foot,motion));
        }
        const auto ready=Infantry(man,0,&foot,motion);
        CHECK(grip && !motion.screened && !man.aim && ready.weapon.r.x.x>.94);
    }
}

static void Drive()
{
    Field field;
    Sherman tank;
    tank.Place();
    const Driver forward{1.};
    int time = 0;
    double maxTravel = 0.;
    while (tank.hull.speed < 5.98 && time < 800)
    {
        Run(field, tank, 1, forward);
        ++time;
        for (double wheel : tank.hull.wheels) maxTravel = std::max(maxTravel, std::abs(wheel));
    }
    CHECK(time > 350 && time < 550);
    CHECK(maxTravel > .015 && maxTravel <= .155);
    CHECK(tank.hull.gear == 3);
    const double distance = tank.hull.distance;
    Run(field, tank, 300, {0, 0, true});
    CHECK(tank.hull.speed == 0);
    CHECK(tank.hull.distance - distance > 3.7 && tank.hull.distance - distance < 5.1);
    CHECK(tank.hull.tracks[0] == tank.hull.tracks[1]);
    std::printf("Road: %.2f s to 21.6 km/h. Full brake %.2f m. Suspension excursion %.0f mm.\n",
        time * Step, tank.hull.distance - distance, maxTravel * 1000.);
    Run(field, tank, 245, {-1.});
    CHECK(tank.hull.speed == -1.55);
    Run(field, tank, 10, forward);
    CHECK(tank.hull.speed < 0);
    Run(field, tank, 100, forward);
    CHECK(tank.hull.speed > 0);
    tank.Place();
    Run(field, tank, 150, {0., 1.});
    CHECK(tank.hull.yaw > .48 && tank.hull.yaw < .9);
    CHECK(tank.hull.tracks[0] > .8 && std::abs(tank.hull.tracks[1]) < .18);
    CHECK(tank.hull.position.x > .45);
    tank.Place({0., 30.});
    Run(field, tank, 610, forward);
    CHECK(tank.hull.speed < 4.4 && tank.hull.speed > 3.9);
    CHECK(tank.hull.rpm >= 620 && tank.hull.rpm <= 2400);
    const Vec sample{2.3, -4.9, .7};
    CHECK((tank.hull.Inverse(tank.hull.Local(sample)) - sample).Length() < 1.e-8);
}

static void Cover()
{
    Field field;
    Sherman tank;
    tank.Place();
    const int fence = field.Add(Kind::Fence, 4.5, 0., Pi * .5);
    const int shrub = field.Add(Kind::Bush, 7., -.3);
    const int sapling = field.Add(Kind::Sapling, 8., .3);
    const int trunk = field.Add(Kind::Spruce, 12., 0.);
    Run(field, tank, 500, {1.});
    CHECK(field.objects[fence].broken && field.objects[shrub].broken && field.objects[sapling].broken);
    CHECK(!field.objects[trunk].broken);
    CHECK(tank.hull.speed == 0 && tank.hull.position.x > 8.9 && tank.hull.position.x < 9.1);
    Run(field, tank, 200, {-1.});
    CHECK(tank.hull.position.x < 7.3);

    Field lane;
    const int first = lane.Add(Kind::Bush, 7., 0., 0., 2.);
    const int second = lane.Add(Kind::Spruce, 12., 0.);
    CHECK(lane.Trace({1., 0., 2.}, {20., 0., 2.}).index == first);
    const int trimmed[] = {first};
    CHECK(lane.Trace({1., 0., 2.}, {20., 0., 2.},trimmed).index == second);
    CHECK(lane.Trace({1., 0., 2.}, {20., 0., 2.}).index == first);
    lane.objects[first].broken = true;
    CHECK(lane.Trace({1., 0., 2.}, {20., 0., 2.}).index == second);
    CHECK(!lane.Trace({1., 0., 22.}, {20., 0., 22.}).hit);
    // A fired shell must explode at the first live obstacle even when
    // camera occlusion would have cut that obstacle out of the picture.
    Field firingLane;
    const int hedge = firingLane.Add(Kind::Bush,8.,0.,0.,2.);
    const int rail = firingLane.Add(Kind::Fence,8.,1.19);
    const int board = firingLane.Add(Kind::Target,28.,0.);
    tank.Place();
    const auto center = firingLane.objects[board].base + Vec{0.,0.,1.895};
    auto aim = tank.Lay(center);
    Run(firingLane,tank,120,{},aim);
    aim.fire = true;
    Run(firingLane,tank,15,{},aim);
    CHECK(tank.gun.shots == 1 && !tank.gun.inFlight);
    CHECK(firingLane.objects[hedge].broken && firingLane.objects[rail].broken);
    CHECK(tank.gun.hits == 0 && !firingLane.objects[board].broken);
    CHECK(tank.gun.projectile.x < 8.);
    Run(firingLane,tank,490,{},aim);
    CHECK(tank.gun.shots == 2 && tank.gun.hits == 1 && firingLane.objects[board].broken);
    const Contact soil = lane.Trace({1., 1., 9.}, {4., 1., -3.});
    CHECK(soil.hit && soil.index == -1);
    CHECK(std::abs(soil.point.z - Height(soil.point.x, soil.point.y)) < .01);
}

static void Gunnery()
{
    Field field;
    field.Generate();
    Sherman tank;
    tank.Place();
    CHECK(field.targets.size() == 6);
    const int first = field.targets[0];
    const Vec center = field.objects[first].base + Vec{0., 0., 1.895};
    Gunner aim = tank.Lay(center);
    Run(field, tank, 100, {}, aim);
    CHECK((tank.Axis() * (center - tank.Pivot()).Length() + tank.Pivot() - center).Length() < .08);
    const double pitch = tank.hull.pitch.value;
    aim.fire = true;
    Run(field, tank, 9, {}, aim);
    std::printf("Range: %zu objects, %zu targets. First shot at %.0f m, miss %.3f m.\n",
        field.objects.size(), field.targets.size(), center.x, (tank.gun.projectile - center).Length());
    std::printf("Shared forest ID %u\n",field.LayoutId());
    CHECK(field.LayoutId()==4036440004u);
    CHECK(tank.gun.hits == 1 && field.objects[first].broken);
    CHECK(tank.gun.shots == 1 && tank.gun.recoil > .31 && tank.hull.pitch.value > pitch);
    Run(field, tank, 460, {}, aim);
    CHECK(tank.gun.shots == 1 && tank.gun.recoil == 0.);
    Run(field, tank, 14, {}, aim);
    CHECK(tank.gun.shots == 2 && tank.gun.reload > 4.);
    Run(field, tank, 100, {}, {3.1, .8});
    CHECK(tank.gun.bearing < 24. * Deg && tank.gun.bearing > 17. * Deg);
    CHECK(tank.gun.elevation <= 25. * Deg);
    field.Generate();
    CHECK(!field.objects[field.targets[0]].broken);
}

static bool Valid(const Art::Mesh& mesh)
{
    if (mesh.vertices.empty() || mesh.indices.size() % 3 || mesh.indices.empty()) return false;
    for (auto i : mesh.indices)
        if (i < 0 || i >= int(mesh.vertices.size())) return false;
    for (const Art::Vertex& v : mesh.vertices)
        if (!std::isfinite(v.Point().Length()) || !(std::abs(v.Normal().Length() - 1.) < .001)) return false;
    for (size_t i = 0; i < mesh.indices.size(); i += 3)
    {
        const auto p = [&](size_t j) { return mesh.vertices[mesh.indices[i+j]].Point(); };
        if (Art::Cross(p(1)-p(0),p(2)-p(0)).Length() < 1.e-9) return false;
    }
    return true;
}

static void RunningGear()
{
    Field field;
    Sherman tank;
    tank.Place();
    Art::Rig rig;
    Art::Animate(tank,rig);
    size_t triangles = 0;
    for (int i = 0; i < Art::PartCount; ++i)
    {
        auto mesh = Art::MakePart(static_cast<Art::Part>(i));
        CHECK(Valid(mesh));
        triangles += rig[i].size() * mesh.indices.size() / 3;
        const auto fresh=mesh.vertices;
        Art::BurnFinish(mesh,static_cast<Art::Part>(i));
        CHECK(Valid(mesh) && mesh.vertices.size()==fresh.size());
        bool warped=false,repainted=false;
        for (size_t k=0;k<fresh.size();++k)
        {
            warped|=(fresh[k].Point()-mesh.vertices[k].Point()).Length()>.035;
            repainted|=fresh[k].color!=mesh.vertices[k].color;
        }
        CHECK(repainted && warped==(i==int(Art::Part::Body)));
    }
    auto& shoes = rig[int(Art::Part::Shoe)];
    CHECK(rig[int(Art::Part::Wheel)].size() == 12);
    CHECK(rig[int(Art::Part::Bogie)].size() == 6);
    CHECK(shoes.size() == 2*Art::ShoeCount);
    double smallest = 1., biggest = 0.;
    for (int t = 0; t < 520; ++t)
    {
        Run(field,tank,1,{1.,.23},{.31,-.11,t == 245});
        Art::Animate(tank,rig);
        for (int side : {0,1})
        {
            for (int k = 0; k < Art::ShoeCount; ++k)
            {
                const auto point = [&](int i) { return shoes[side*Art::ShoeCount + i%Art::ShoeCount].p; };
                const double step = (point(k+1)-point(k)).Length();
                biggest = std::max(biggest,step);
                smallest = std::min(smallest,step);
            }
        }
        const auto& barrel = rig[int(Art::Part::Gun)][0];
        const Vec tip = tank.hull.Point(barrel.p + Direction(barrel.yaw,barrel.pitch) * Barrel);
        CHECK((tip-tank.Muzzle()).Length() < 1.e-8);
    }
    std::printf("Model: %zu triangles. %zu links. Pitch %.1f to %.1f mm.\n",triangles,shoes.size(),1000.*smallest,1000.*biggest);
    CHECK(smallest > .132 && biggest < .169);
    const double original=tank.gun.elevation;
    Art::Animate(tank,rig,1.);
    for (auto part:{Art::Part::Gun,Art::Part::Mantlet})
        CHECK(std::abs(rig[int(part)][0].pitch+10.*Deg)<1.e-6);
    Art::Animate(tank,rig);
    CHECK(tank.gun.elevation==original && rig[int(Art::Part::Gun)][0].pitch==original);
}

static void Landmarks()
{
    Field field;
    field.Generate();
    for (int i=0; i<=int(Kind::Cottage); ++i)
    {
        const auto model = Art::Scenery(Kind(i), i%4);
        CHECK(!model.hard.vertices.empty() || !model.foliage.vertices.empty());
        if (!model.hard.vertices.empty()) CHECK(Valid(model.hard));
        if (!model.foliage.vertices.empty()) CHECK(Valid(model.foliage));
    }
    // Both sides gained exactly one foot. The planted verge, graded dirt,
    // physics index and painted road must stay aligned with the same curve.
    CHECK(std::abs(GroundTravel.shoulder-.3048)<1.e-8);
    for (double side : {-1.,1.})
    {
        const auto centre=Route(12.);
        CHECK(std::abs(ShoulderDistance(centre.x,centre.y+side*2.4048)-2.1)<1.e-6);
        const auto bend=Route(170.,side*2.4048);
        CHECK(std::abs(ShoulderDistance(bend.x,bend.y)-2.1)<1.e-6);
    }
    std::vector<Vec> grass,flowers,stones;
    Art::CoverPositions(grass,flowers,stones);
    const auto clear=[](Vec p){return RoadDistance(p.x,p.y)>2.39+.3048;};
    CHECK(!grass.empty() && std::all_of(grass.begin(),grass.end(),clear));
    CHECK(!flowers.empty() && std::all_of(flowers.begin(),flowers.end(),clear));
    bool indexed=true;
    int fences=0;
    for (int i=0;i<int(field.objects.size());++i)
    {
        const auto& prop=field.objects[i];
        const Vec pos=prop.base;
        bool found=false;
        field.Nearby(pos,.001,[&](int id,const Prop&){found|=id==i;});
        indexed&=found;
        if (prop.kind!=Kind::Fence) continue;
        ++fences;
        CHECK(std::abs(RoadDistance(pos.x,pos.y)-(pos.y>Bend(pos.x)?3.88:4.15)-.3048)<.01);
    }
    CHECK(indexed && fences>10);
    CHECK(Valid(Art::Wires(field)));
    CHECK(Valid(Art::GrassTuft(2)));
    CHECK(Valid(Art::Pebbles(1)));
    CHECK(Valid(Art::FlowerPatch(3)));
    const auto a = Art::Terrain(4,1), b = Art::Terrain(5,1);
    CHECK(Valid(a) && Valid(b));
    const int stride = 3 * Art::TileWidth + 1;
    for (int j=0;j<stride;++j)
    {
        const auto& left = a.vertices[(j+1)*stride-1];
        const auto& right = b.vertices[j*stride];
        CHECK((left.Point()-right.Point()).Length() < .00001);
        CHECK((left.Normal()-right.Normal()).Length() < .00001);
        CHECK(left.color == right.color);
    }
    static_assert(Art::TileWidth*Art::TileCols == MaxX-MinX);
    static_assert(Art::TileWidth*Art::TileRows == MaxY-MinY);
}

static void RangeLanes()
{
    Field field;
    field.Generate();
    std::vector<Vec> route;
    for (int x=-35; x<=123; ++x)
    {
        route.push_back(Surface(x,Bend(x)));
        route.push_back(Surface(x,92.+Bend(x)));
    }
    for (int i=-90; i<=90; ++i)
    {
        const double x = std::cos(i*Deg)*46.;
        const double y = 46.+std::sin(i*Deg)*46.;
        for (double q : {123.+x,-35.-x}) route.push_back(Surface(q,y+Bend(q)));
    }
    for (int y=12; y<=100; ++y) route.push_back(Surface(Crossing(y),y));
    for (const auto id : field.targets)
    {
        const auto& target = field.objects[id];
        const Vec center = target.base+Vec{0,0,1.895};
        // Check each candidate from a fixed turret offset. Turning the hull on
        // a sloping shoulder changes the muzzle height and the sight line.
        constexpr double offset = .41;
        int clear = 0;
        double best = 0.;
        Vec firingPosition;
        for (Vec point : route)
        {
            const Vec delta = center - point;
            const double distance = std::sqrt(delta.FlatSq());
            if (distance<13. || distance>65. || std::abs(delta.Dot(Direction(target.yaw))) < distance*.6) continue;
            Sherman tank;
            tank.Place(point,std::atan2(delta.y,delta.x)-offset);
            const auto aim = tank.Lay(center);
            tank.gun.bearing = aim.bearing;
            tank.gun.elevation = aim.elevation;
            const Vec start = tank.Pivot();
            if (field.Trace(start,center).index != id) continue;
            ++clear;
            if (distance > best) { best = distance; firingPosition = point; }
        }
        std::printf("Board %d: %d unobstructed road positions, furthest %.1f m.\n",id+1,clear,best);
        CHECK(clear>=5);
        CHECK(best>20.);
        // Exercise elevation, traversal, shell flight and destruction as well
        // as sight lines. Use the longest clear approach to each board.
        const Vec aimVector = center-firingPosition;
        Sherman live;
        live.Place(firingPosition,std::atan2(aimVector.y,aimVector.x)-offset);
        const Gunner orders = live.Lay(center);
        Run(field,live,275,{},orders);
        const auto hit = field.Trace(live.Pivot(),center);
        CHECK(hit.index==id);
        Run(field,live,1,{},{orders.bearing,orders.elevation,true});
        Run(field,live,22,{},orders);
        CHECK(live.gun.hits==1 && field.objects[id].broken);
    }
    for (const int i : field.targets) CHECK(field.objects[i].broken);
}

static void Circuit()
{
    // Drive the actual vehicle around both hairpins, without disabling
    // collision or teleporting. A discontinuity at a tile edge would kick
    // a suspension probe, while a blocked route would stop the odometer.
    Field world;
    world.Generate();
    Sherman tank;
    tank.Place();
    std::vector<Vec> route;
    for (int i=0; i<123; ++i) route.push_back(Surface(i,Bend(i)));
    for (int i=-90; i<90; ++i)
    {
        const double x = 123.+46.*std::cos(i*Deg);
        route.push_back(Surface(x,46.+46.*std::sin(i*Deg)+Bend(x)));
    }
    for (int i=123; i>-35; --i) route.push_back(Surface(i,92.+Bend(i)));
    for (int i=90; i<270; ++i)
    {
        const double x = -35.+46.*std::cos(i*Deg);
        route.push_back(Surface(x,46.+46.*std::sin(i*Deg)+Bend(x)));
    }
    for (int i=-35; i<=4; ++i) route.push_back(Surface(i,Bend(i)));
    size_t next = 0;
    int impacts = 0, elapsed = 0;
    double slope = 0.;
    for (;elapsed<19000 && next<route.size(); ++elapsed)
    {
        while (next<route.size() && (route[next]-tank.hull.position).FlatSq()<Square(5.)) ++next;
        if (next == route.size()) break;
        const auto v = route[next] - tank.hull.position;
        const double steering = Clamp((Wrap(std::atan2(v.y,v.x)-tank.hull.yaw)-.14*tank.hull.yawRate)*4.7,-1.,1.);
        Run(world,tank,1,{.86,steering});
        for (const auto& event : tank.events) impacts += event.type == EventType::Strike;
        slope = std::max(slope,std::abs(tank.hull.pitch.value)/Deg);
    }
    std::printf("Circuit: %.1f m, %.1f s, %d impacts, peak pitch %.1f degrees.\n",tank.hull.distance,elapsed*Step,impacts,slope);
    CHECK(next==route.size());
    CHECK(!impacts);
    CHECK(tank.hull.distance>570.);
    CHECK(slope<24.);
    CHECK(tank.hull.position.FlatSq()<9.);
}

static void FirstBattle()
{
    Field land;
    land.Generate();
    Sherman tank;
    Battle war;
    war.Start(land,tank,Mission::Contact);
    CHECK(war.count==1 && war.Remaining()==1);
    for (int id:land.targets) CHECK(land.objects[id].broken);
    Orders cmd;
    cmd.shell=Shell::AP;
    cmd.gunner=tank.Lay(war.units[0].AimAt());
    for (int i=0; i<300; ++i) tank.Tick(land,cmd,&war);
    CHECK(war.outcome==Outcome::Waiting);
    CHECK(war.elapsed==0. && war.health==MaxHealth);
    Contact reticle=war.Predict(land,tank);
    CHECK(reticle.actor==0 && reticle.part==0);
    war.Designate(land,tank,war.units[0].AimAt());
    CHECK(war.mark.id==0 && war.mark.time==MarkSeconds);
    bool moved=false, fired=false;
    for (int i=0; i<1200 && !war.Finished(); ++i)
    {
        cmd.gunner=tank.Lay(war.units[0].AimAt());
        cmd.gunner.fire=true;
        tank.Tick(land,cmd,&war);
        if (i==10)
        {
            CHECK(tank.gun.hits==1);
            CHECK(tank.gun.travel>27. && tank.gun.travel<40.);
            CHECK(war.units[0].hp==19);
            CHECK(war.Remaining()==1);
        }
        moved|=std::abs(war.units[0].drive)>.5;
        fired|=war.units[0].shots>0;
    }
    std::printf("First Contact: %.2fs, %d AP rounds, %d incoming, %d integrity.\n",
        war.elapsed,tank.gun.shots,war.units[0].shots,war.health);
    CHECK(moved && fired);
    CHECK(war.outcome==Outcome::Won && war.Remaining()==0);
    CHECK(tank.gun.shots==2 && war.elapsed>4.8);
    CHECK(war.mark.time==0.);
    war.Start(land,tank,Mission::Contact);
    cmd.gunner.fire=false;
    cmd.driver.steer=.1;
    tank.Tick(land,cmd,&war);
    cmd.driver={};
    for (int i=0; i<5000 && !war.Finished(); ++i) tank.Tick(land,cmd,&war);
    CHECK(war.health==0 && war.outcome==Outcome::Lost);
    war.Start(land,tank,Mission::Range);
    CHECK(!war.count && !war.Active());
    CHECK(tank.gun.round==Shell::HE && !tank.gun.shots);
    for (int id:land.targets) CHECK(!land.objects[id].broken);
}

static void DamageModel()
{
    const auto slope=ArmorTest(Unit::Panther,0.,{-590.,0.,0.},false,112);
    CHECK(!slope.through && slope.thickness>135. && slope.side==Plate::Front);
    CHECK(ArmorTest(Unit::Panther,0.,{-1.,0.,0.},true,112).through);
    CHECK(ArmorTest(Unit::Panther,0.,{0.,1.,0.},false,112).through);
    CHECK(!ArmorTest(Unit::Tiger,0.,{-1.,.61,0.},false,112).through);
    CHECK(ArmorTest(Unit::Tiger,0.,{1.,0.,0.},false,112).side==Plate::Rear);
    CHECK(ArmorTest(Unit::Sherman,0.,{-1.,0.,0.},false,210).through);
    CHECK(!ArmorTest(Unit::Sherman,0.,{-1.,0.,0.},false,43).through);
    Field land;
    Sherman tank;
    Battle war;
    war.Start(land,tank,Mission::Contact);
    Enemy shooter;
    shooter.kind=Unit::Luchs;
    war.Incoming(tank,shooter,tank.hull.Point({2.,0.,1.45}),{-99.,0.,0.});
    CHECK(war.health==MaxHealth);
    war.Incoming(tank,shooter,tank.hull.Point({2.,1.1,.6}),{-99.,0.,0.});
    CHECK(war.damage==TrackFault);
    shooter.kind=Unit::Panzer;
    war.Incoming(tank,shooter,tank.hull.Point({-2.,0.,1.23}),{80.,0.,0.});
    CHECK(war.damage==(TrackFault|EngineFault));
    CHECK(war.health==MaxHealth-37);
    war.units[0].gunDisabled=100.;
    Orders cmd;
    cmd.shell=Shell::AP;
    cmd.driver.throttle=1.;
    for (int i=0;i<700;++i) tank.Tick(land,cmd,&war);
    CHECK(tank.hull.distance==0. && war.repair==0.);
    cmd.driver={};
    cmd.repair=true;
    for (int i=0;i<2100;++i) tank.Tick(land,cmd,&war);
    CHECK(war.repair==0. && (war.damage&TrackFault));
    war.Service(land,tank);
    CHECK(war.mechanic==1 && war.door>0.);
    for (int i=0;i<166;++i) tank.Tick(land,cmd,&war);
    CHECK(war.WorkingOutside() && war.BesideTrack(tank,war.servicePoint));
    for (int i=0;i<400;++i) tank.Tick(land,cmd,&war);
    CHECK(war.repair>=3.99 && war.repair<4.1 && (war.damage&TrackFault));
    war.Incoming(tank,shooter,tank.hull.Point({1.,0.,2.2}),{-91.,0.,0.});
    CHECK(war.repair==0. && (war.damage&TraverseFault));
    for (int i=0;i<500;++i) tank.Tick(land,cmd,&war);
    CHECK(!war.repair && (war.damage&TrackFault));
    for (int i=0;i<460;++i) tank.Tick(land,cmd,&war);
    CHECK(war.repair>4.5 && (war.damage&TrackFault));
    for (int i=0;i<60;++i) tank.Tick(land,cmd,&war);
    CHECK(war.damage==(EngineFault|TraverseFault));
    CHECK(war.health==MaxHealth-74);
    cmd.repair=false;
    war.Service(land,tank);
    for (int i=0;i<167;++i) tank.Tick(land,cmd,&war);
    CHECK(!war.mechanic);
    cmd.shell=Shell::HE;
    cmd.gunner.fire=true;
    tank.Tick(land,cmd,&war);
    CHECK(tank.gun.shots==0 && tank.gun.reload>2.3);
    for (int i=0;i<250;++i) tank.Tick(land,cmd,&war);
    CHECK(tank.gun.shots==1 && tank.gun.projectileRound==Shell::HE);
    CHECK(war.health==MaxHealth-74);
}

static void RoofGunChecks()
{
    Field land;
    Sherman tank;
    Battle b;
    Orders order;
    order.shell=Shell::AP;
    auto tick=[&](int n) { for (int i=0;i<n;++i) tank.Tick(land,order,&b); };
    auto open=[&](){
        order.spotter={};
        b.Start(land,tank,Mission::Contact);
        b.units[0].gunDisabled=b.units[0].decision=90.;
        b.ToggleMount(tank);
        CHECK(!b.mg.Busy());
        b.ToggleHatch(tank);
        tick(25);
        b.ToggleMount(tank);
        CHECK(!b.mg.Busy());
        tick(int(HatchSeconds/Step)-25);
        b.ToggleMount(tank);
        CHECK(b.mg.state==MountState::Mounting && b.Exposed());
    };
    open();
    order.spotter.fire=true;
    tick(239);
    CHECK(b.Exposed() && !b.mg.Manned() && b.mg.rounds==100);
    tick(1);
    CHECK(b.mg.Manned() && b.mg.rounds==100);
    tick(1);
    CHECK(b.mg.rounds==99 && !tank.gun.shots && tank.gun.reload==0.);
    tick(11);
    CHECK(b.mg.rounds==99);
    tick(1);
    CHECK(b.mg.rounds==98);
    b.TakeCover(tank);
    tick(100);
    b.ToggleMount(tank);
    b.ToggleHatch(tank);
    CHECK(b.mg.state==MountState::Dismounting && b.Outside() && b.mg.rounds==98);
    tick(65);
    CHECK(!b.mg.Busy() && b.Exposed() && !b.hatchOpen && b.mg.rounds==98);
    tick(int(HatchSeconds/Step));
    CHECK(!b.Exposed() && !b.hatch);
    open();
    b.ToggleHatch(tank);
    tick(240);
    CHECK(b.mg.state==MountState::Dismounting && b.Exposed());
    tick(164);
    CHECK(b.mg.Busy() && b.Outside());
    tick(int(HatchSeconds/Step)+1);
    CHECK(!b.mg.Busy() && b.commanderAlive && !b.hatch);
    for (int manned:{0,1})
    {
        open();
        if (manned) { tick(240); b.ToggleMount(tank); }
        CHECK(b.mg.Busy() && !b.mg.Manned() && b.Exposed());
        b.Incoming(tank,b.units[0],b.CommanderEye(tank)-Vec{0,0,.39},{-640.,0.,0.});
        CHECK(!b.commanderAlive && !b.mg.Busy() && b.hatchOpen && b.health>0);
    }
    open();
    tick(240);
    b.mg.rounds=1;
    b.mg.spare=1;
    order.spotter.fire=true;
    tick(11);
    CHECK(!b.mg.rounds && b.mg.loading>5.);
    tick(510);
    CHECK(!b.mg.rounds && b.mg.loading>0.);
    tick(5);
    CHECK(b.mg.rounds==100 && !b.mg.spare);
    b.mg.rounds=1;
    tick(620);
    CHECK(!b.mg.rounds && !b.mg.loading && !tank.gun.shots);
    open();
    tick(240);
    auto& target=b.units[0];
    auto aim=[&](Vec point) {
        order.spotter=b.mg.Lay(tank,point);
        b.mg.bearing=order.spotter.bearing;
        b.mg.elevation=order.spotter.elevation;
        b.mg.interval=0.;
        return b.SightMG(land,tank);
    };
    CHECK(aim(target.AimAt()).actor==0);
    order.spotter.fire=true;
    tick(1);
    CHECK(target.hp==Stats(Unit::Panzer).hp && !target.wear.count);
    target.kind=Unit::Rocket;
    target.hp=26;
    target.aim=Pi;
    target.members=3;
    target.p=Surface(23.,0.);
    CHECK(aim(target.AimAt()).actor==0);
    const int trunk=land.Add(Kind::Spruce,8.,.25);
    CHECK(aim(target.AimAt()).index==trunk);
    order.spotter.fire=true;
    b.OperateMG(land,tank,order.spotter);
    CHECK(target.hp==26 && !land.objects[trunk].broken);
    land.objects[trunk].broken=true;
    aim(target.AimAt());
    order.spotter.fire=true;
    b.OperateMG(land,tank,order.spotter);
    CHECK(target.members==2 && target.hp==13 && target.fallen[0].cause==Fall::Shot);
    CHECK(target.intent==Maneuver::Displacing);
    target={};
    target.kind=Unit::Gun88;
    target.hp=48;
    target.members=3;
    target.p=Surface(25.,0.);
    target.aim=Pi;
    CHECK(aim(target.Soldier(0)+Vec{0,0,.91}).part==1);
    target.aim=0.;
    for (int j=0;j<2;++j)
    {
        CHECK(aim(target.Soldier(j)+Vec{0,0,.91}).part==2+j);
        order.spotter.fire=true;
        b.OperateMG(land,tank,order.spotter);
        CHECK(target.fallen[j].cause==Fall::Shot && target.Up()==(j==0));
    }
    CHECK(!tank.gun.shots && !tank.gun.hits && !target.members);
    Crew team;
    team.Join();
    team.Join();
    team.underway=true;
    Controls state;
    state.Reset(tank);
    state.Sample(team,1,team.revision,order,1.);
    CHECK(!state.Consume(team,tank,1.01).spotter.fire);
    state.Sample(team,2,team.revision,order,1.1);
    CHECK(state.Consume(team,tank,1.3).spotter.fire);
    CHECK(!state.Consume(team,tank,1.7).spotter.fire);
    CHECK(team.Depart(0)==1 && team.Valid() && team.Can(0,Seat::Driver) && team.Can(0,Seat::Gunner));
    CHECK(team.Can(2,Seat::Commander) && team.Join()==1 && team.Valid());
    std::array<uint8_t,64> data{};
    Channel::Output out{data.data()};
    order.driver.sight={BowAim::Arc,BowAim::Low};
    out.Sample(team.revision,order);
    CHECK(out.size==Channel::MotionSize);
    Channel::Input input{{data.data(),size_t(out.size)}};
    Orders decoded;
    CHECK(input.Byte()==Channel::Motion && input.Short()==team.revision && input.Sample(decoded));
    CHECK(decoded.spotter.fire && std::abs(decoded.spotter.bearing-order.spotter.bearing)<.00001);
    CHECK(std::abs(decoded.driver.sight.yaw-BowAim::Arc)<1.e-6 &&
        std::abs(decoded.driver.sight.pitch-BowAim::Low)<1.e-6);
    Channel::Input truncated{{data.data()+3,size_t(Channel::FootMotionSize-3)}};
    CHECK(!truncated.Sample(decoded));
    order.driver.sight.pitch=.095;
    out.size=0;
    out.Sample(team.revision,order);
    Channel::Input forbidden{{data.data()+3,size_t(out.size-3)}};
    CHECK(!forbidden.Sample(decoded));
    out.size=0;
    out.Cue(team.round,{EventType::MachineGun,{1.,2.,3.},-1,-2.,3});
    CHECK(out.size==Channel::EffectSize);
    Channel::Input event{{data.data(),size_t(out.size)}};
    Event cue{};
    CHECK(event.Byte()==Channel::Effect && event.Short()==team.round && event.Cue(cue));
    CHECK(cue.type==EventType::MachineGun && cue.index==-1 && cue.amount==3 && cue.point.z==3.);
    CHECK(Art::RoofReceiver().vertices.size()>600 && Art::Pintle().vertices.size()>50);
}

static void CrewProtection()
{
    Field land;
    Sherman tank;
    Battle b;
    b.Start(land,tank,Mission::Contact);
    Orders hold;
    hold.shell=Shell::AP;
    hold.gunner=tank.Lay(b.units[0].AimAt());
    auto run=[&](int frames){
        for (int i=0;i<frames;++i) tank.Tick(land,hold,&b);
    };
    auto raise=[&](){
        b.Start(land,tank,Mission::Contact);
        b.units[0].reload=90.;
        b.ToggleHatch(tank);
        CHECK(b.outcome==Outcome::Fighting && !b.Exposed());
        run(int(HatchSeconds/Step));
        CHECK(b.Outside() && b.Exposed());
    };
    raise();
    b.ToggleHatch(tank);
    run(int(HatchSeconds/Step)/2);
    CHECK(!b.Exposed() && !b.Outside());
    run(703);
    CHECK(b.commanderAlive && !b.hatchOpen && b.hatch==0.);
    raise();
    b.units[0].decision=40.;
    const int cover=land.Add(Kind::Cottage,17.,b.units[0].p.y*.44);
    CHECK(land.Trace(b.units[0].SmallArmsMuzzle(),b.CommanderEye(tank)).index==cover);
    run(690);
    CHECK(b.commanderAlive);
    land.objects[cover].broken=true;
    b.Designate(land,tank,b.units[0].AimAt());
    CHECK(b.mark.id==0);
    int rounds=0;
    for (int i=0;i<920 && b.commanderAlive;++i)
    {
        run(1);
        for (const Event& e:tank.events) rounds+=e.type==EventType::SmallArms;
    }
    std::printf("Spotter under fire: %d small arms rounds, %.2fs, %d hp.\n",rounds,b.elapsed,b.health);
    CHECK(rounds>0 && !b.commanderAlive && b.hatchOpen && !b.mark.time);
    CHECK(b.health==MaxHealth && !b.Finished());
    b.ToggleHatch(tank);
    b.Designate(land,tank,b.units[0].AimAt());
    run(90);
    CHECK(!b.commanderAlive && b.hatch==1. && !b.mark.time);
    hold.gunner.fire=true;
    run(23);
    CHECK(tank.gun.shots==1);
    hold.gunner.fire=false;
    // A swept round can pass over a closed cupola, or strike an exposed
    // commander even if the crew have only just begun to close it.
    auto sweep=[&](){
        Enemy& bot=b.units[0];
        bot.projectile=tank.hull.Point({4.,.35,3.32});
        bot.velocity=tank.hull.Forward()*-640.;
        bot.inFlight=true;
        bot.flight=.03;
        run(1);
    };
    raise();
    b.ToggleHatch(tank);
    sweep();
    CHECK(!b.commanderAlive && b.health==MaxHealth && !b.units[0].inFlight);
    b.Start(land,tank,Mission::Contact);
    b.outcome=Outcome::Fighting;
    sweep();
    CHECK(b.commanderAlive && b.units[0].inFlight && b.health==MaxHealth);
    raise();
    b.Incoming(tank,b.units[0],tank.hull.Point({.65,.35,2.68}),{-599.,0.,0.});
    CHECK(!b.commanderAlive && b.health==MaxHealth-37 && b.wear.spots[0].turret);
    // Let an actual 88 traverse, acquire and fire. There is no coaxial
    // weapon to account for the loss of an exposed observer in this run.
    for (bool sideOn : {false,true})
    {
        b.Start(land,tank,Mission::Contact);
        b.units[0].kind=Unit::Gun88;
        b.units[0].hp=Stats(Unit::Gun88).hp;
        b.units[0].reload=.2;
        hold.gunner.bearing=sideOn ? -.5*Pi : 0.;
        b.ToggleHatch(tank);
        run(390);
        CHECK(b.commanderAlive && !b.units[0].shots && !land.objects[cover].broken);
        land.objects[cover].broken=true;
        run(490); // The gun slews onto target before its 2.7 s lock.
        std::printf("Exposed vs 88: %d shots, %d scars, %d hp, strike %.2f %.2f %.2f, commander %s.\n",
            b.units[0].shots,b.wear.count,b.health,b.wear.spots[0].p.x,b.wear.spots[0].p.y,
            b.wear.spots[0].p.z,b.commanderAlive?"safe":"lost");
        CHECK(b.units[0].shots==1 && b.health>0 && b.wear.spots[0].turret);
        CHECK(b.commanderAlive!=sideOn);
    }
    // With the rocket kept unloaded only the assistant has a clear rifle
    // shot. Removing that soldier should leave the observer safe.
    for (bool assistant : {false,true})
    {
        b.Start(land,tank,Mission::Contact);
        land.objects[cover].broken=true;
        Enemy& team=b.units[0];
        team.kind=Unit::Rocket;
        team.hp=assistant ? 26 : 13;
        team.members=assistant ? 3 : 1;
        team.p=Route(25.,1.);
        team.reload=90.;
        hold.gunner.bearing=0.;
        b.ToggleHatch(tank);
        int rifleShots=0;
        for (int i=0;i<840 && b.commanderAlive;++i)
        {
            run(1);
            for (const Event& event:tank.events) rifleShots+=event.type==EventType::SmallArms;
        }
        CHECK(!team.shots && b.health==MaxHealth);
        CHECK(assistant ? rifleShots>0 && !b.commanderAlive : !rifleShots && b.commanderAlive);
    }
    b.Start(land,tank,Mission::Contact);
    CHECK(!b.wear.count && !b.hatch && b.commanderAlive);
}

static void ImpactLocations()
{
    Field land;
    Sherman tank;
    Battle war;
    // Same height, same direction. The track can be broken whilst the
    // plate between the tracks takes the regular frontal damage.
    for (double across : {0.,-1.21,1.21})
    {
        war.Start(land,tank,Mission::Contact);
        auto& p=war.units[0];
        p.yaw=Pi;
        tank.gun.projectileRound=Shell::AP;
        tank.gun.velocity={590.,0.,0.};
        const auto hit=war.Trace(land,p.p+Vec{-6.,across,.68},p.p+Vec{0.,across,.68});
        CHECK(hit.actor==0 && hit.part==0);
        CHECK(war.Impact(land,tank,hit)==Burst::Armor);
        CHECK((p.damage&TrackFault)==(across ? TrackFault : 0));
        CHECK(p.wear.TrackSide()==(across>0.? -1 : across<0. ? 1 : 0));
        CHECK(p.hp==(across ? 97 : 14));
        CHECK(tank.events.back().type==(across ? EventType::TrackHit : EventType::Hit));
    }
    CHECK(!ArmorTest(Unit::Panzer,0.,{-1.,.09,0.},false,112,{1.,-1.45,1.}).through);
    CHECK(ArmorTest(Unit::Panzer,0.,{-1.,.09,0.},false,112,{2.96,-.6,1.}).through);
    CHECK(ArmorTest(Unit::Sherman,0.,{1.,0.,0.},false,43,{-2.91,0.,1.4}).through);
    CHECK(!ArmorTest(Unit::Sherman,0.,{-1.,0.,0.},false,43,{2.91,0.,1.4}).through);
    war.Start(land,tank,Mission::Patrol);
    auto& heavy=war.units[6];
    heavy.yaw=0.;
    tank.gun.projectileRound=Shell::AP;
    tank.gun.velocity={590.,0.,0.};
    war.Impact(land,tank,{heavy.p+Vec{-3.16,0.,1.43},-1,true,6,0});
    CHECK(heavy.hp==35 && (heavy.damage&EngineFault));
    war.Start(land,tank,Mission::Patrol);
    auto& cat=war.units[4];
    tank.gun.projectileRound=Shell::AP;
    tank.gun.velocity=Direction(cat.yaw)*-590.;
    const Vec nose=cat.p+Direction(cat.yaw)*3.43+Vec{0,0,1.4};
    const Contact hit={nose,-1,true,4,0};
    CHECK(war.Impact(land,tank,hit)==Burst::Ricochet && cat.hp==Stats(cat.kind).hp);
    CHECK(cat.wear.count==1 && cat.wear.spots[0].type==ScarType::Spall && !cat.wear.Pierced());
    cat.aim=Wrap(cat.yaw+Pi*.5);
    tank.gun.velocity=Direction(cat.aim)*-590.;
    const Vec top=cat.p+Direction(cat.aim)*1.49+Vec{0,0,2.33};
    CHECK(war.Impact(land,tank,{top,-1,true,4,1})==Burst::Armor);
    CHECK(cat.wear.Pierced() && cat.wear.spots[1].turret);
    CHECK((cat.wear.spots[1].p-Vec{1.49,0.,.48}).Length()<.01);
    tank.gun.projectileRound=Shell::HE;
    for(int i=0;i<6;++i) CHECK(war.Impact(land,tank,hit)==Burst::HighExplosive);
    CHECK(cat.wear.count==Wear::Capacity && cat.wear.Pierced());
    CHECK(cat.wear.spots[Wear::Capacity-1].type==ScarType::Scorch);
    auto& bot=war.units[0];
    tank.Place({2.,3.,0.},.56);
    tank.gun.bearing=.953;
    const Vec local=Vec{RingX,0,TurretBase}+Direction(tank.gun.bearing)*1.22+Vec{0,0,.49};
    war.Incoming(tank,bot,tank.hull.Point(local),Direction(.56+tank.gun.bearing)*-620.);
    CHECK(war.wear.Pierced() && war.wear.spots[0].turret);
    CHECK((war.wear.spots[0].p-Vec{1.22,0.,.49}).Length()<.01);
    war.Start(land,tank,Mission::Contact);
    CHECK(war.units[0].wear.count==0 && !war.wear.Pierced());
}

static void GroundAftermath()
{
    Field land;
    const Vec center=Ambush::Lane(346.5),uphill=Direction(RouteHeading(346.5));
    land.crater={center,true};
    const int col=int((center.x-MinX)/Art::TileWidth),row=int((center.y-MinY)/Art::TileWidth);
    const auto ground=Art::Terrain(col,row,land.crater);
    // Measure against the triangles actually sent to the renderer, including
    // the interiors of the pool triangles rather than just their vertices.
    const auto clearance=[&](Vec p) {
        constexpr int n=Art::TerrainSteps*Art::TileWidth;
        const double u=(p.x-MinX-col*Art::TileWidth)*Art::TerrainSteps;
        const double v=(p.y-MinY-row*Art::TileWidth)*Art::TerrainSteps;
        if (!(u>=0. && u<n && v>=0. && v<n)) return -1.;
        const int cell=int(v)*n+int(u);
        const auto* triangle=&ground.indices[cell*6+(u-int(u)>=v-int(v) ? 0 : 3)];
        const Vec a=ground.vertices[triangle[0]].Point();
        const Vec b=ground.vertices[triangle[1]].Point();
        const Vec c=ground.vertices[triangle[2]].Point();
        const Vec normal=Art::Cross(b-a,c-a);
        return (p-a).Dot(normal)/normal.z;
    };
    const auto checkMarks=[&](const Art::Mesh& pool,double lift) {
        double lo=1.e6,hi=-1.e6,error=0.;
        for (size_t i=0;i<pool.indices.size();i+=3)
        {
            const Vec a=pool.vertices[pool.indices[i]].Point();
            const Vec b=pool.vertices[pool.indices[i+1]].Point();
            const Vec c=pool.vertices[pool.indices[i+2]].Point();
            for (Vec p:{a,b,c,(a+b)*.5,(a+c)*.5,(b+c)*.5,(a+b+c)*(1./3.)})
            {
                lo=std::min(lo,p.z);
                hi=std::max(hi,p.z);
                error=std::max(error,std::abs(clearance(p)-lift));
            }
        }
        CHECK(!pool.indices.empty() && error<.0001);
        return hi-lo;
    };
    const auto checkPool=[&](const Art::Fallen& body) {
        Art::Mesh pool;
        body.DrawGround(pool);
        return checkMarks(pool,.004);
    };
    // Flying drops have no ground mark until they land. A new pit must move
    // earlier marks onto the new triangles, without replaying the spray.
    Art::Spatter spray;
    const Vec at=center+uphill*2.16;
    spray.Spray(Surface(at.x,at.y)+Vec{0.,0.,1.24},RouteHeading(346.5),false,747u);
    CHECK(!spray.Advance(.09,{}) && spray.Ground().indices.empty());
    Art::Mesh inFlight,settled;
    spray.DrawAir(inFlight,at+Vec{2.,2.,1.});
    CHECK(!inFlight.indices.empty());
    for (int t=0;t<135;++t) spray.Advance(1./60.,{});
    spray.DrawAir(settled,at+Vec{2.,2.,1.});
    CHECK(settled.indices.empty() && !spray.Ground().indices.empty());
    CHECK(!spray.Advance(.05,{}) && spray.Advance(.05,land.crater));
    CHECK(checkMarks(spray.Ground(),.005)>.32);
    CHECK(!spray.Advance(.1,land.crater));
    const auto rifle=Art::HatchSpatter(.58,false),rocket=Art::HatchSpatter(-2.65,true);
    CHECK(!rifle.indices.empty() && rocket.indices.size()>rifle.indices.size());
    for (const auto* steel:{&rifle,&rocket})
    {
        bool rim=false,deck=false,above=false;
        for (const auto& v:steel->vertices)
        {
            above|=v.z>CupolaHinge+.06;
            rim|=v.z>CupolaHeight-TurretBase+.04 && (v.Point()-CupolaPivot).FlatSq()<Square(.42);
            deck|=v.z<1. && v.z>.79;
        }
        CHECK(rim && deck && !above);
    }
    spray.Spray(at+Vec{0.,0.,1.2},0.,true,509u);
    spray.Advance(.31,land.crater);
    Art::Mesh explosive;
    spray.DrawAir(explosive,at+Vec{2.,2.,1.});
    CHECK(explosive.indices.size()>inFlight.indices.size());
    Enemy man;
    man.kind=Unit::Rocket;
    man.player=man.tanker=man.rifle=true;
    man.p=land.Ground(center+uphill*3.73);
    man.aim=Wrap(RouteHeading(346.5)+Pi);
    man.CasualtyAt(0,man.p,Direction(man.aim),false);
    auto loss=man.fallen[0];
    Art::Fallen body,late;
    body.Start(loss,408,&land,Art::Layer::Tanker);
    CHECK(std::abs(body.Location().z-land.Elevation(loss.p)-.875)<.001);
    Art::Mesh air;
    body.Advance(.28);
    body.DrawGround(air);
    CHECK(air.indices.empty());
    for (int t=0;t<221;++t) body.Advance(1./60.,land.crater);
    const auto pose=body.BodyPose();
    const Vec hip=body.Location(),head=hip+pose.head.p,boot=hip+pose.limb[0].boot.p;
    CHECK(body.Resting() && (hip-center).FlatSq()<(loss.p-center).FlatSq());
    CHECK(head.z+.34<boot.z && clearance(head)>.06 && clearance(head)<.27);
    CHECK(clearance(hip)>.12 && clearance(hip)<.23 && clearance(boot)>.04 && clearance(boot)<.18);
    for (const auto& limb:pose.limb)
    {
        CHECK(clearance(hip+limb.knee.p)>.062 && clearance(hip+limb.elbow.p)>.046);
        CHECK((limb.boot.p-limb.thigh.p).Length()>.48);
    }
    const double span=checkPool(body);
    CHECK(span>.19);
    loss.age=Casualty::Duration;
    late.Start(loss,408,&land,Art::Layer::Tanker);
    CHECK(!late.Advance(.1,land.crater) && (late.Location()-hip).Length()<.00001);
    CHECK(std::abs(checkPool(late)-span)<.00001);

    // The opposite slope previously folded a boot under the ribcage.
    man.p=land.Ground(center-uphill*3.73);
    man.aim=RouteHeading(346.5);
    man.CasualtyAt(0,man.p,uphill,false);
    Art::Fallen reverse;
    reverse.Start(man.fallen[0],408,&land,Art::Layer::Tanker);
    reverse.Advance(3.5);
    const Vec settling=reverse.Location();
    reverse.Advance(.1);
    CHECK((reverse.Location()-settling).Length()<.008);
    CHECK(checkPool(reverse)>.18);
    const auto other=reverse.BodyPose();
    CHECK((other.limb[0].boot.p-other.limb[1].boot.p).Length()>.175);
    for (int i=0;i<2;++i)
    {
        const auto& limb=other.limb[i];
        CHECK(clearance(reverse.Location()+limb.knee.p)>.062);
        CHECK((limb.boot.p-limb.thigh.p).Length()>.48);
        const Vec outward=other.spine.r.y*(i?1.:-1.);
        CHECK(limb.elbow.p.Dot(outward)>.18 && limb.hand.p.Dot(outward)>.14);
    }

    // A strike can also remove the ground under a body that already stopped
    // moving. Wake only nearby bodies, without replaying the original shot.
    const Crater pit=land.crater;
    land.crater={};
    Art::Fallen old,far;
    old.Start({center,0.,0.,Fall::Shot,Casualty::Duration},38,&land);
    far.Start({Surface(-48.,-12.),0.,0.,Fall::Shot,Casualty::Duration},65,&land);
    const Vec before=old.Location();
    CHECK(old.Resting() && !far.Advance(.1,pit));
    CHECK(old.Advance(.1,pit) && old.Location().z<before.z && (old.Location()-before).FlatSq()<.001);
    old.DrawGround(air);
    CHECK(air.indices.empty());
    old.Advance(4.,pit);
    CHECK(old.Resting() && old.Location().z<before.z-1.15 && clearance(old.Location())>.11);
    checkPool(old);
    CHECK(!old.Advance(.5,pit));
    land.crater=pit;
    Art::Fallen above;
    loss.p.z+=2.1;
    loss.age=0.;
    above.Start(loss,17,&land,Art::Layer::Captain,Art::Fallen::Origin::Elevated);
    CHECK(std::abs(above.Location().z-loss.p.z-.875)<.001);
    std::printf("Crater wall: head to boot %.2f m, pool height change %.2f m.\n",boot.z-head.z,span);
}

static void FireAndMove()
{
    Field land;
    Sherman tank;
    Battle war;
    war.Start(land,tank,Mission::Patrol);
    CHECK(war.Remaining()==7);
    war.count=1;
    Enemy& bot=war.units[0];
    bot=war.units[1];
    bot.p=Route(15.);
    bot.origin=15.;
    bot.aim=Pi;
    tank.gun.projectileRound=Shell::AP;
    const Vec head=bot.AimAt();
    const Contact gap=war.Trace(land,bot.p+Vec{-3.,0.,1.03},bot.p+Vec{3.,0.,1.03});
    CHECK(gap.actor<0);
    const Contact direct=war.Trace(land,head+Vec{-3.},head+Vec{3.});
    CHECK(direct.actor==0 && direct.part==0);
    war.Impact(land,tank,direct);
    CHECK(bot.members==2 && bot.hp==13);
    CHECK(bot.fallen[0].cause==Fall::Shot && bot.fallen[1].cause==Fall::None);
    const Vec firstLoss=bot.fallen[0].p;
    war.Impact(land,tank,{{head.x-1.,head.y,head.z},-1,true});
    CHECK(bot.hp==13);
    tank.gun.projectileRound=Shell::HE;
    const int shrub=land.Add(Kind::Bush,bot.p.x-1.3,bot.p.y);
    const Contact brush=war.Trace(land,bot.p+Vec{-3.,0.,1.1},bot.p+Vec{2.,0.,1.1});
    CHECK(brush.index==shrub);
    war.Impact(land,tank,brush);
    CHECK(bot.hp==0 && bot.members==0);
    CHECK(bot.fallen[1].cause==Fall::Thrown && (firstLoss-bot.fallen[0].p).Length()==0.);
    Enemy adjacent=war.units[1];
    war.units[0]=adjacent;
    war.Impact(land,tank,{adjacent.Soldier(1)+Vec{0.,0.,.85},-1,true,0,1});
    CHECK(!bot.Up() && bot.fallen[1].cause==Fall::Blast);
    CHECK(bot.fallen[0].tube && !bot.fallen[1].tube);
    Art::Fallen close,slow;
    close.Start(bot.fallen[1],57);
    slow.Start({adjacent.Soldier(0),0.,0.,Fall::Shot,0.,true},32);
    CHECK(close.Advance(.42) && slow.Advance(.42));
    CHECK(close.Location().z>slow.Location().z+1.);
    Art::Mesh bodies;
    close.Advance(4.); slow.Advance(4.);
    close.Draw(bodies); slow.Draw(bodies);
    CHECK(close.Resting() && !slow.Advance(.1) && bodies.indices.size()>300);
    auto previous=bot.fallen[1];
    previous.age=Casualty::Duration;
    Art::Fallen late;
    late.Start(previous,57);
    CHECK(late.Resting() && !late.Advance(.02) && (late.Location()-close.Location()).Length()<.0001);
    Field timber;
    const int trunk=timber.Add(Kind::Spruce,2.31,0.,0.,1.87);
    const Casualty hit{Surface(1.,0.),0.,0.,Fall::Blast};
    Art::Fallen free,blocked;
    free.Start(hit,498);
    blocked.Start(hit,498,&timber);
    bool clipped=false;
    for (int i=0;i<65;++i)
    {
        free.Advance(.01);
        blocked.Advance(.01);
        const Prop& tree=timber.objects[trunk];
        clipped|=(blocked.Location()-tree.base).FlatSq()<Square(tree.radius+.153);
    }
    CHECK(!clipped && (free.Location()-blocked.Location()).Length()>.4);
    bool grounded=true;
    for (const auto& v:bodies.vertices)
        grounded &= std::abs(v.z-Height(v.x,v.y))<.92 && std::abs(v.Normal().Length()-1.)<.001;
    CHECK(grounded);
    bot=war.units[1];
    bot.p=Route(15.);
    bot.aim=Pi;
    land.objects[shrub].broken=true;
    const int logs=land.Add(Kind::Logs,bot.p.x-1.7,bot.p.y,Pi*.5);
    war.Impact(land,tank,{bot.p+Vec{-3.,0.,.93},logs,true});
    CHECK(bot.hp==26);
    land.objects[logs].broken=true;
    bot.origin=15.;
    war.outcome=Outcome::Fighting;
    Orders cmd;
    cmd.shell=Shell::AP;
    bool moved=false, down=false, back=false;
    for (int i=0;i<1200;++i)
    {
        tank.Tick(land,cmd,&war);
        moved |= bot.drive>2. && bot.shots;
        down |= bot.Low();
        back |= bot.intent==Maneuver::Returning;
    }
    CHECK(moved && down && back && bot.shots>=2);
    std::printf("Rocket team: %d launches, %.1fm on foot.\n",bot.shots,bot.travelled);
    land.Generate();
    war.Start(land,tank,Mission::Patrol);
    for (int i=0; i<war.count; ++i)
    {
        const Enemy& enemy=war.units[i];
        int lanes=0;
        for (int j=8; j<60; ++j)
        {
            const Vec eye=Route(enemy.road-j)+Vec{0,0,2.25};
            lanes+=war.Trace(land,eye,enemy.AimAt()).actor==i;
        }
        CHECK(lanes>=4);
        std::printf("Patrol sector %d: %d engagement points.\n",i+1,lanes);
    }
}

static void CrewTest()
{
    Field land;
    Sherman tank;
    Battle battle;
    battle.Start(land,tank,Mission::Patrol);
    Crew team;
    CHECK(team.Valid() && team.Count()==1);
    CHECK(team.Can(0,Seat::Driver) && team.Can(0,Seat::Gunner) && team.Can(0,Seat::Commander));
    CHECK(team.Join()==1);
    CHECK(team.Can(1,Seat::Gunner) && team.Can(1,Seat::Commander) && !team.Can(1,Seat::Driver));
    CHECK(team.Join()==2 && team.Join()==-1);
    CHECK(team.Can(2,Seat::Commander) && !team.Can(1,Seat::Commander));
    CHECK(team.LobbyAction(0,Action::Choose,1) && team.seats[0]==0);
    CHECK(team.LobbyAction(1,Action::Choose,0) && team.seats[0]==1 && team.seats[1]==0);
    CHECK(team.Valid() && !team.LobbyAction(1,Action::Start));
    CHECK(!team.LobbyAction(2,Action::ToggleMission) && !team.LobbyAction(2,Action::ToggleView));
    const uint16_t beforeChoice=team.revision;
    CHECK(!team.LobbyAction(0,Action::ToggleMission) && team.mission==Mission::Patrol);
    CHECK(team.revision==beforeChoice);
    Crew legacy=team;
    legacy.mission=Mission::Contact;
    CHECK(!legacy.Valid());
    legacy.mission=Mission::Range;
    CHECK(!legacy.Valid());
    CHECK(team.LobbyAction(0,Action::ToggleView) && team.view==TeamView::Overhead);
    const uint16_t stale=team.revision;
    CHECK(team.LobbyAction(0,Action::Start));
    CHECK(!team.LobbyAction(0,Action::Choose,0));
    Controls drive;
    drive.Reset(tank);
    Orders input;
    input.driver.throttle=9.;
    input.gunner.bearing=.37;
    drive.Sample(team,1,stale,input,1.);
    CHECK(!drive.command.driver.throttle);
    drive.Sample(team,1,team.revision,input,1.);
    CHECK(drive.command.driver.throttle==1. && drive.command.gunner.bearing!=.37);
    drive.Sample(team,0,team.revision,input,1.);
    CHECK(drive.command.gunner.bearing==.37);
    CHECK(!drive.Trigger(team,2,team.revision,Action::Shoot,tank));
    CHECK(drive.Trigger(team,0,team.revision,Action::Shoot,tank));
    CHECK(drive.Consume(team,tank,1.15).gunner.fire && !drive.Consume(team,tank,1.16).gunner.fire);
    CHECK(!drive.Consume(team,tank,1.65).driver.throttle);
    Snapshot frame{team,555,tank.hull,tank.gun,battle};
    frame.battle.mark={{1.,2.,3.},1.,5};
    for (auto& enemy:frame.battle.units) enemy.inFlight=true;
    const auto bytes=frame.Encode(2);
    std::printf("Three crew, seven enemies, live mark and seven rounds: %zu bytes per state.\n",bytes.size());
    CHECK(bytes.size()>400 && bytes.size()<920);
    Snapshot copy;
    int slot=-1;
    CHECK(copy.Decode(bytes,slot) && slot==2 && copy.serial==555);
    CHECK(copy.battle.units[4].kind==Unit::Panther && copy.battle.mark.id==5);
    CHECK(copy.Encode(slot)==bytes);
    auto training=bytes;
    training[16]=0; // First Contact on the old LAN wire.
    CHECK(!copy.Decode(training,slot));
    CHECK(copy.team.mission==Mission::Patrol && copy.Encode(slot)==bytes);
    // All rounds and all armor marks can be present in one baseline.
    frame.gun.inFlight=true;
    frame.battle.hatchOpen=true;
    frame.battle.hatch=.82;
    for (Enemy& bot : frame.battle.units)
        if (!bot.Tank()) for (int victim=0;victim<2;++victim)
            bot.CasualtyAt(victim,bot.p,{},true);
    frame.battle.units[1].fallen[0].age=Casualty::Duration;
    for (int n=0; n<Wear::Capacity; ++n)
    {
        frame.battle.wear.Record({-2.79,-1.26,1.01},ScarType::Breach,false);
        for (Enemy& bot:frame.battle.units) if (bot.kind!=Unit::Rocket)
            bot.wear.Record({1.12,-.52,.62},ScarType(n%3),n%2!=0);
    }
    frame.battle.hatch=1.;
    frame.battle.mg.state=MountState::Dismounting;
    frame.battle.mg.closeAfter=true;
    frame.battle.mg.remaining=.885;
    frame.battle.repair=12.75; // Longer internal repairs still fit the network snapshot.
    frame.battle.mg.rounds=41;
    const auto full=frame.Encode(2);
    std::printf("Full damage snapshot: %zu bytes.\n",full.size());
    CHECK(full.size()>bytes.size() && full.size()<=1000);
    CHECK(copy.Decode(full,slot) && copy.Encode(slot)==full && copy.battle.Exposed());
    CHECK(copy.battle.mg.closeAfter && copy.battle.mg.rounds==41 && copy.battle.mg.remaining>.88);
    CHECK(copy.battle.wear==frame.battle.wear && copy.battle.units[0].wear==frame.battle.units[0].wear);
    CHECK(std::abs(copy.battle.repair-12.75)<.001);
    // The same replicated finishing hit must select the same animation
    // and tumble variant without adding any bytes to the wire format.
    {
        auto sample=frame;
        int losses=0;
        for (int n=-120;n<=120;++n)
        {
            auto& hit=sample.battle.wear.spots.back();
            hit.p.y=n*.01;
            const auto seed=Art::TurretFlight::Select(Unit::Sherman,sample.battle.wear);
            CHECK(copy.Decode(sample.Encode(2),slot) && seed==Art::TurretFlight::Select(Unit::Sherman,copy.battle.wear));
            losses+=seed!=0;
        }
        CHECK(losses>0 && losses<50);
        CHECK(copy.Decode(full,slot));
    }
    CHECK(copy.battle.units[1].fallen[1].cause==Fall::Blast);
    CHECK(copy.battle.units[1].fallen[0].tube && copy.battle.units[1].fallen[0].age==Casualty::Duration);
    CHECK(copy.battle.units[3].fallen[0].crouching && !copy.battle.units[3].fallen[1].tube);
    frame.battle.hatchOpen=frame.battle.commanderAlive=false;
    CHECK(frame.Encode(2).empty());
    frame.battle.mg={};
    CHECK(copy.Decode(frame.Encode(2),slot) && !copy.battle.commanderAlive && !copy.battle.Exposed());
    CHECK(copy.Decode(bytes,slot) && !copy.battle.wear.count);
    bool safe=true;
    for (size_t i=0;i<bytes.size();++i) safe &= !copy.Decode({bytes.data(),i},slot);
    CHECK(safe);
    auto damaged=bytes;
    damaged[1]=240;
    CHECK(!copy.Decode(damaged,slot));
    damaged=bytes;
    damaged.push_back(0);
    CHECK(!copy.Decode(damaged,slot));
    copy.hull.yaw=-Pi+.01;
    tank.hull.yaw=Pi-.01;
    copy.Present(tank,battle,.021,false);
    CHECK(std::abs(tank.hull.yaw)>3.12);
    team.Leave(1);
    CHECK(team.Count()==2 && team.Can(0,Seat::Driver) && !team.Can(2,Seat::Gunner));
    CHECK(team.Join()==1 && team.Can(1,Seat::Driver));
    team.Leave(2);
    CHECK(team.Can(0,Seat::Commander));
    CHECK(team.LobbyAction(0,Action::Lobby) && !team.underway);
}

static void ArmorArt()
{
    // The first shot in the real mission must meet a visible piece of armor.
    Field land;
    Sherman tank;
    Battle war;
    war.Start(land,tank,Mission::Contact);
    const auto entry=war.Predict(land,tank);
    tank.gun.projectileRound=Shell::AP;
    tank.gun.velocity=tank.Axis()*MuzzleSpeed;
    war.Impact(land,tank,entry);
    auto mark=Art::Damage(Unit::Panzer,war.units[0].wear,false);
    CHECK(mark.breached && mark.vent.x>2.2 && mark.vent.x<3.1);
    CHECK(Art::Damage(Unit::Panzer,war.units[0].wear,true).surface.indices.empty());
    Wear overlapping=war.units[0].wear;
    const auto first=overlapping.spots[0];
    overlapping.Record(first.p,first.type,false);
    CHECK(Art::Damage(Unit::Panzer,overlapping,false).surface.indices.size()==mark.surface.indices.size());
    overlapping.Record(first.p,ScarType::Scorch,false);
    const auto layer=Art::Damage(Unit::Panzer,overlapping,false);
    CHECK(layer.breached && layer.surface.indices.size()==mark.surface.indices.size());
    Wear scuffed;
    scuffed.Record({2.,-1.29,.54},ScarType::Track,false);
    for (int j=0;j<8;++j) scuffed.Record({1.,.04*j,1.2},ScarType::Breach,false);
    CHECK(scuffed.TrackSide()==-1 && scuffed.count==Wear::Capacity && scuffed.Pierced());
    std::printf("Armor scar at %.2f %.2f %.2f, %zu triangles.\n",mark.vent.x,mark.vent.y,mark.vent.z,mark.surface.indices.size()/3);
    for (Unit model : {Unit::Sherman,Unit::Tiger,Unit::Panther,Unit::Luchs,Unit::Panzer})
    {
        const auto& spec=Stats(model);
        Wear wear;
        wear.Record({spec.length*.5,-.35,1.31},ScarType::Breach,false);
        wear.Record({-.41,spec.width*.357,.46},ScarType::Breach,true);
        for (bool top : {false,true})
        {
            const auto item=Art::Damage(model,wear,top);
            if (model==Unit::Sherman)
            {
                const auto scar=Art::Damage(model,wear,top,true);
                CHECK(scar.breached && !scar.surface.indices.empty());
            }
            CHECK(item.breached && item.surface.indices.size()>270 && item.surface.indices.size()<300000);
            bool valid=true;
            for (auto& v:item.surface.vertices) valid&=v.Point().Length()<5. && std::abs(v.Normal().Length()-1.)<.001;
            for (int index:item.surface.indices) valid&=index>=0 && size_t(index)<item.surface.vertices.size();
            CHECK(valid);
        }
    }
    for (double dt:{.01,1./30.,1./60.,.10})
    {
        Art::Flight flight;
        Art::Mesh m;
        flight.Fire({3.,0.,2.});
        flight.Visit({11.,0.,2.});
        flight.Paint(m,{-5.,2.,7.});
        CHECK(m.indices.size()>0 && flight.active);
        flight.Visit({13.,0.,2.},true);
        flight.Visit({34.,0.,2.});
        CHECK(!flight.active && flight.head.x==13.);
        flight.Age(dt);
        m={};
        flight.Paint(m,{-5.,2.,7.});
        bool ok=!m.vertices.empty();
        for (const auto& v:m.vertices) ok&=v.x>=2.99 && v.x<13.12;
        CHECK(ok);
        flight.Age(.15);
        m={};
        flight.Paint(m,{-5.,2.,7.});
        CHECK(m.vertices.empty());
    }
}

static void PatrolArt()
{
    Field world;
    Sherman tank;
    Battle war;
    war.Start(world,tank,Mission::Patrol);
    for (int i=0;i<war.count;++i)
    {
        Enemy e=war.units[i];
        Art::Formation rig;
        int triangles=0;
        for (int j=0; j<Art::EnemyParts;++j)
        {
            const auto m=Art::EnemyShape(e.kind,Art::Layer(j));
            bool valid=m.indices.size()%3==0;
            triangles+=int(m.indices.size()/3);
            for (int k:m.indices) valid &= k>=0 && k<int(m.vertices.size());
            for (const auto& v:m.vertices)
                valid &= v.Point().Length()<8. && std::abs(v.Normal().Length()-1.)<.001;
            CHECK(valid);
        }
        CHECK(triangles>=500);
        e.travelled=4.23;
        e.aim=-1.21;
        e.elevation=.073;
        Art::Assemble(e,rig);
        if (e.Tank())
        {
            const auto& links=rig[int(Art::Layer::Link)];
            CHECK(links.size()>=120 && links.size()%2==0);
            const size_t half=links.size()/2;
            bool pitch=true;
            for (size_t j=0;j<links.size();++j)
            {
                const size_t k=(j/half)*half+(j+1)%half;
                const double gap=(links[k].p-links[j].p).Length();
                pitch &= gap>.127 && gap<.176;
            }
            CHECK(pitch);
            CHECK(rig[int(Art::Layer::Disc)].size()>=12);
        }
        if (e.kind!=Unit::Rocket)
        {
            const Art::Pose tube=rig[int(Art::Layer::Barrel)].at(0);
            CHECK((tube.p-e.Breech()).Length()<.001);
        }
        else
        {
            CHECK(rig[int(Art::Layer::Leg)].size()==4);
            e.members=2;
            Art::Assemble(e,rig);
            CHECK(rig[int(Art::Layer::Leg)].size()==2);
            CHECK(rig[int(Art::Layer::Commander)].size()==1);
        }
        e.members=e.hp=0;
        Art::Assemble(e,rig);
        CHECK(rig[int(Art::Layer::Leg)].empty());
    }
}

// Run the whole patrol using only driver and gunner orders. This catches
// roadblocks at wrecks, impossible firing lanes and unwinnable reload races.
static void FullPatrol()
{
    Field world;
    world.Generate();
    Sherman tank;
    Battle war;
    war.Start(world,tank,Mission::Patrol);
    int at=0;
    int contact=0;
    int blocked=0;
    Orders orders;
    for (int tick=0;tick<31500 && !war.Finished();++tick)
    {
        const Vec here=tank.hull.position;
        while (at<565 && (Route(at)-here).FlatSq()<Square(4.65)) ++at;
        while (contact<war.count && !war.units[contact].Up()) ++contact;
        if (contact>=war.count) break;
        const Enemy& next=war.units[contact];
        double lane=0.;
        for (int i=0;i<war.count;++i)
        {
            const Enemy& e=war.units[i];
            if (e.kind!=Unit::Rocket && !e.Up())
                lane+=(e.offset<0.?1.98:-1.98)*(1.-Smooth(4.2,14.,std::abs(at-e.road)));
        }
        const Vec ahead=Route(at,lane)-here;
        const double steer=Clamp((Wrap(std::atan2(ahead.y,ahead.x)-tank.hull.yaw)-.14*tank.hull.yawRate)*4.7,-1.,1.);
        const double distance=(next.p-here).Length();
        Vec point=next.AimAt();
        if (next.Tank()) point.z=next.p.z+Stats(next.kind).bodyHeight+.37;
        const bool shot=distance<58. && war.Trace(world,tank.Pivot(),point).actor==contact;
        const bool wait=shot || (next.sees && distance<51. && next.kind!=Unit::Rocket);
        orders.driver=wait ? Driver{0.,0.,true}:Driver{.85,steer};
        orders.repair=(war.damage&TrackFault)!=0;
        if (orders.repair!=bool(war.mechanic)) war.Service(world,tank);
        if (orders.repair) orders.driver={};
        orders.shell=next.Tank()?Shell::AP:Shell::HE;
        orders.gunner=tank.Lay(point);
        if (shot && tank.gun.reload<=0. && std::abs(tank.hull.speed)<.21 &&
            std::abs(orders.gunner.elevation-tank.gun.elevation)<.004 &&
            std::abs(Wrap(orders.gunner.bearing-tank.gun.bearing))<.005)
        {
            const Contact target=war.Predict(world,tank);
            orders.gunner.fire=target.actor==contact && (next.kind!=Unit::Panther || target.part==1);
        }
        tank.Tick(world,orders,&war);
        for (const auto& event:tank.events)
        {
            blocked+=event.type==EventType::Strike;
            if (event.type==EventType::Destroyed || event.type==EventType::Wounded || event.type==EventType::CrewLost)
                std::printf("  %.1fs at m%d, sector %d, %d hp, %d shots, %d hostiles left.\n",war.elapsed,at,contact+1,war.health,tank.gun.shots,war.Remaining());
        }
    }
    std::printf("Patrol: %d/%d cleared, %.2fs, %.1fm, %d collisions, next road %dm.\n",war.count-war.Remaining(),war.count,war.elapsed,
        tank.hull.distance,blocked,at);
    CHECK(war.outcome==Outcome::Won);
    CHECK(war.Remaining()==0);
    CHECK(tank.hull.distance>370.);
}

static void WreckAndSight()
{
    Field land;
    Sherman tank;
    Battle match;
    match.Start(land,tank,Mission::Contact);
    Enemy& target=match.units[0];
    target.p=Route(22.);
    target.yaw=target.aim=Pi;
    const Vec eye=tank.hull.Point({-.28,-.32,3.18});
    const Vec request=target.AimAt();
    const int tree=land.Add(Kind::Spruce,11.,target.p.y*.5);
    match.Designate(land,tank,request);
    CHECK(match.mark.id<0 && match.mark.point.x<12.);
    const double first=match.mark.time;
    match.Designate(land,tank,{1.e40,0.,1.e40});
    CHECK(match.mark.time==first && match.mark.id<0);
    CHECK(match.Observe(land,eye,request-eye).index==tree);
    land.objects[tree].broken=true;
    match.Designate(land,tank,request);
    CHECK(match.mark.id==0 && match.mark.time==MarkSeconds);
    target.hp=0;
    CHECK(match.Obstructed(target.p-Vec{5.91},target.p-Vec{5.51}));
    CHECK(!match.Obstructed(target.p-Vec{5.51},target.p-Vec{5.91}));
    CHECK(!match.Obstructed(target.p+Vec{-1.,3.22},target.p+Vec{0.,3.22}));
    CHECK(match.Obstructed(target.p+Vec{-1.,3.22},target.p+Vec{0.,3.22},0.,-.31));
    CHECK(match.Trace(land,eye,request).actor==0);
    Art::Formation rig;
    Art::Assemble(target,rig);
    CHECK(rig[int(Art::Layer::Hull)].empty() && !rig[int(Art::Layer::BurntHull)].empty());
    CHECK(rig[int(Art::Layer::Turret)].empty() && !rig[int(Art::Layer::BurntTurret)].empty());
    match.Start(land,tank,Mission::Contact);
    Orders cmd;
    cmd.shell=Shell::AP;
    cmd.gunner=tank.Lay(match.units[0].AimAt());
    match.outcome=Outcome::Fighting;
    match.units[0].gunDisabled=45.;
    match.Designate(land,tank,match.units[0].AimAt());
    for (int i=0; i<1210; ++i) tank.Tick(land,cmd,&match);
    CHECK(match.mark.time==0.);
}

#include "AmbushCases.h"
#include "SquadCases.h"
#include "SpecialistCases.h"
#include "CasualtyCases.h"
#include "TacticsCases.h"
#include "ReplayCases.h"
#include "BlastCases.h"
#include "CookoffCases.h"
#include "TurretImpactCases.h"
#include "HandlingCases.h"

static void RangeResponse()
{
    for (auto kind:{Unit::Sherman,Unit::Panzer,Unit::Luchs,Unit::Tiger,Unit::Panther,Unit::Gun88})
    {
        auto nearShot=StrengthAt(kind,10.),middle=StrengthAt(kind,80.),farShot=StrengthAt(kind,195.);
        CHECK(nearShot.penetration>middle.penetration && middle.penetration>farShot.penetration);
        CHECK(nearShot.power>middle.power && middle.power>farShot.power);
    }
    CHECK(StrengthAt(Unit::Rocket,6.).power==StrengthAt(Unit::Rocket,260.).power);
    CHECK(StrengthAt(Unit::Rocket,6.).penetration==StrengthAt(Unit::Rocket,260.).penetration);
    Field land;
    Battle war;
    Sherman tank;
    auto shoot=[&](double range,Shell shell,Unit target) {
        war.Start(land,tank,Mission::Contact);
        auto& enemy=war.units[0];
        enemy.kind=target;
        enemy.hp=Stats(target).hp;
        enemy.yaw=Pi;
        tank.gun.velocity={590.,0.,0.};
        tank.gun.projectileRound=shell;
        tank.gun.travel=range;
        const Vec nose=enemy.p+Vec{-Stats(target).length*.5,0,1.38};
        war.Impact(land,tank,{nose,-1,true,0,0});
        return Stats(target).hp-enemy.hp;
    };
    const int close=shoot(10.,Shell::AP,Unit::Panzer);
    const int distant=shoot(180.,Shell::AP,Unit::Panzer);
    std::printf("Sherman AP at 10/180 m, same Panzer IV plate: %d/%d.\n",close,distant);
    CHECK(close==92 && distant==71);
    const int nearHE=shoot(10.,Shell::HE,Unit::Panzer);
    CHECK(nearHE==5 && shoot(180.,Shell::HE,Unit::Panzer)==nearHE);
    CHECK(shoot(10.,Shell::AP,Unit::Tiger)>0);
    CHECK(shoot(220.,Shell::AP,Unit::Tiger)==0);
    CHECK(shoot(10.,Shell::AP,Unit::Panther)==0);
    auto incoming=[&](double range,Unit gun) {
        war.Start(land,tank,Mission::Ambush);
        Enemy attacker;
        attacker.kind=gun;
        attacker.shotDistance=range;
        war.Incoming(tank,attacker,tank.hull.Point({2.90,0.,1.42}),{-590.,0.,0.});
        return MaxHealth-war.health;
    };
    const int shortGun=incoming(15.,Unit::Gun88),longGun=incoming(150.,Unit::Gun88);
    CHECK(shortGun>longGun && longGun>80);
    const int rocket=incoming(8.,Unit::Rocket);
    CHECK(rocket==47 && rocket==incoming(150.,Unit::Rocket));
    for (double fps:{30.,60.,120.})
    {
        for (double distance:{8.,70.,180.})
        {
            Art::BeltTrace trace;
            trace.Start({0.,0.,0.},{distance,0,0},true);
            int frames=0;
            while (trace.Showing() && frames<96)
            {
                Art::Mesh m;
                trace.Paint(m,{-1.84,0.,.184},1./fps);
                CHECK(!m.vertices.empty() && !m.indices.empty());
                CHECK(m.vertices[0].x>=-.0001 && m.vertices[2].x<=distance+.0001);
                ++frames;
            }
            CHECK(frames>=3 && frames<fps*.3);
        }
    }
}

int main()
{
    ReplayChecks::Run();
    BlastChecks::Run();
    CookoffChecks::Run();
    TurretImpactChecks::Run();
    Ambush::Checks::All();
    Ambush::HandlingChecks::All();
    Ambush::CasualtyChecks::Run();
    Ambush::TacticsChecks::Run();
    Ambush::SquadChecks::All();
    Ambush::SquadChecks::Specialists();
    RangeResponse();
    for (int hz:{30,60,120})
    {
        Handwheel dial;
        double turn=0.;
        for (int i=0;i<hz/10;++i) turn+=dial.Turn(1.,1./hz,1.,false);
        CHECK(std::abs(turn/Deg-.135)<.0001);
        for (int i=hz/10;i<hz*2;++i) turn+=dial.Turn(1.,1./hz,1.,false);
        CHECK(std::abs(turn/Deg-17.113)<.0001);
        CHECK(dial.Turn(0.,.1,1.,false)==0.);
        CHECK(std::abs(dial.Turn(-1.,.1,4.,false)/Deg+.03375)<.00001);
        CHECK(std::abs(dial.Turn(1.,.1,4.,true)/Deg-.0097875)<.00001);
        for (bool vertical : {false,true})
        {
            PintleAim mount;
            double tap=0., sweep=0., fine=0., mouse=0., slowMouse=0.;
            for (int i=0;i<hz;++i)
            {
                const double move=mount.Move(0.,1.,1./hz,false,vertical,false)/Deg;
                if (i<hz/10) tap+=move;
                sweep+=move;
            }
            CHECK(std::abs(tap-(vertical ? .195 : .4))<.0001);
            CHECK(std::abs(sweep-(vertical ? 12.88005 : 27.154))<.0001);
            CHECK(mount.Move(0.,0.,1./hz,false,vertical,false)==0.);
            for (int i=0;i<hz;++i) fine+=mount.Move(0.,-1.,1./hz,true,vertical,false)/Deg;
            CHECK(std::abs(fine+(vertical ? 1.95 : 4.)*.21)<.0001);
            for (int i=0;i<hz;++i)
            {
                mouse+=mount.Move(100./hz,0.,1./hz,false,vertical,false);
                slowMouse+=mount.Move(100./hz,0.,1./hz,true,vertical,false);
            }
            CHECK(std::abs(mouse-(vertical ? .071 : .093))<1.e-8 && std::abs(slowMouse-mouse*.21)<1.e-8);
            CHECK(std::abs(mount.Move(10.,0.,1./hz,true,vertical,true)-1.344)<1.e-8);
        }
    }
    CharacterChecks();
    RoofGunChecks();
    ArmorArt();
    CrewProtection();
    ImpactLocations();
    WreckAndSight();
    PatrolArt();
    FullPatrol();
    CrewTest();
    FirstBattle();
    DamageModel();
    GroundAftermath();
    FireAndMove();
    Circuit();
    RangeLanes();
    Landmarks();
    RunningGear();
    Drive();
    Cover();
    Gunnery();
    std::printf("%d/%d checks passed\n", checks - failed, checks);
    return failed != 0;
}
