#include "Art/FinalReplay.h"
#include "Art/BlastArmor.h"
#include "Art/Cookoff.h"
#include <limits>

namespace Patrol::Art
{
namespace
{
constexpr int ShermanId=-1, Unseen=-2;
constexpr double ZoomOut=1.32;
bool ValidActor(const Battle& battle,int id) { return id>=0 && id<battle.count; }
Vec Midpoint(const Enemy& actor)
{
    return actor.p+Vec{0.,0.,actor.Tank()?1.44:actor.prone?.31:actor.Low()?.74:1.11};
}
double Angle(double a,double b,double t) { return a+Wrap(b-a)*t; }
Vec Blend(Vec a,Vec b,double t) { return a+(b-a)*t; }
}

void FinalReplay::Reset()
{
    samples.clear();
    events.clear();
    pending.clear();
    index=next=0;
    moment={};
    position=start=stop=0.;
    playing=sealed=viewed=false;
}

void FinalReplay::Record(const Event& event)
{
    // LAN effects can arrive just after the packet with the final score.
    if (viewed || playing || pending.size()>=64) return;
    if (sealed)
    {
        if (!samples.empty() && events.size()<512) events.push_back({samples.back().time,event});
        return;
    }
    pending.push_back(event);
}

void FinalReplay::Observe(double time,const Sherman& tank,const Battle& war,const Ambush::State* raid,const Crater& pit)
{
    if (sealed || war.mission==Mission::Range || (raid && (!raid->active || raid->ready))) return;
    if (!samples.empty() && time<samples.back().time) Reset();
    const bool finished=raid ? raid->Finished() : war.Finished();
    const bool fired=!pending.empty();
    for (const auto& event:pending) events.push_back({time,event});
    pending.clear();
    // Events force a sample, even for short shots between two poses. The
    // memory bound also applies to 4x spectator mode and rapid-fire bursts.
    if (!samples.empty() && !finished && !fired && time-samples.back().time<1./35.-1.e-6) return;
    while (!samples.empty() && (time-samples.front().time>Capacity || samples.size()>=256)) samples.pop_front();
    if (!samples.empty() && time==samples.back().time) samples.pop_back();
    auto& still=samples.emplace_back();
    still.time=time;
    still.hull=tank.hull;
    still.gun=tank.gun;
    still.battle=war;
    if (raid) still.raid=*raid;
    still.crater=pit;
    const auto first=std::lower_bound(events.begin(),events.end(),samples.front().time,
        [](const Cue& c,double t){return c.time<t;});
    events.erase(events.begin(),std::max(first,events.end()-std::min<size_t>(events.size(),448)));
    sealed=finished;
}

void FinalReplay::Direct()
{
    const auto& last=samples.back();
    const auto& battle=last.battle;
    moment={};
    moment.point=last.hull.position+Vec{0,0,1.26};
    moment.fire=moment.impact=last.time;
    start=std::max(samples.front().time,last.time-4.05);
    stop=last.time+ZoomOut;
    if (last.raid.result==Ambush::Result::Reached)
    {
        // A dismounted survivor can cross long after the Sherman was lost.
        moment.finish=Finish::Checkpoint;
        for (int i=0;i<Ambush::Capacity;++i)
        {
            const auto& p=last.raid.people[i];
            if (!p.Alive() || p.Defender() || !p.reached || !p.OnFoot() || !ValidActor(battle,p.Man())) continue;
            const auto& before=samples[samples.size()-2].raid.people[i];
            if (before.reached && battle.health) continue;
            moment.finish=Finish::Runner;
            moment.subject=p.Man();
            moment.point=Midpoint(battle.units[p.Man()]);
            if (!before.reached) break;
        }
        // Finish the runner's fade as the last foot lands, before a
        // stationary mid-stride pose would be visible.
        stop=last.time+(moment.finish==Finish::Runner?.21:.75);
        return;
    }
    if (last.raid.result==Ambush::Result::Time) moment.finish=Finish::Hold;
    bool tankKill=false;
    // Only follow a casualty who actually fell in the closing exchange.
    // A late death on foot takes precedence over a wreck from earlier.
    for (size_t s=samples.size()-1;s>0 && samples[s].time>=last.time-.42;--s)
    {
        const auto& a=samples[s-1].battle;
        const auto& b=samples[s].battle;
        if (a.health && !b.health) { tankKill=true; break; }
        for (int i=0;i<b.count;++i)
        {
            if (!ValidActor(a,i) || !a.units[i].Up() || b.units[i].Up()) continue;
            const auto& actor=a.units[i];
            if (last.raid.active && !actor.tanker) continue;
            tankKill=actor.Tank();
            moment.subject=i;
            moment.finish=actor.Tank() || FieldGun(actor.kind) ? Finish::Armor : Finish::Infantry;
            moment.point=Midpoint(actor);
            moment.impact=samples[s].time;
            break;
        }
        if (moment.subject>=0) break;
    }
    // If the flying casting ended the match, the knockout can be four
    // seconds earlier than the casualty. Follow that turret all the way
    // down. Do not let a more recent rifle shot take over this ending.
    if (moment.finish==Finish::Infantry && moment.subject>=0)
    {
        const auto& dead=battle.units[moment.subject];
        const bool crushed=std::any_of(dead.fallen.begin(),dead.fallen.end(),[](const Casualty& f)
        {
            return f.cause==Fall::Crushed && f.age<.42;
        });
        if (crushed) for (size_t s=samples.size()-1;s>0;--s)
        {
            const auto& a=samples[s-1].battle;
            const auto& b=samples[s].battle;
            if (last.time-samples[s].time<TurretFlight::Release-.09) continue;
            for (int i=-1;i<b.count;++i)
            {
                if (i<0 ? (!a.health || b.health) :
                    (!ValidActor(a,i) || !b.units[i].Tank() || !a.units[i].Up() || b.units[i].Up())) continue;
                if (battle.wrecks[i+1].ticks<0) continue;
                if (!TurretFlight::Select(i<0?Patrol::Unit::Sherman:b.units[i].kind,i<0?b.wear:b.units[i].wear)) continue;
                moment.crushed=moment.subject;
                moment.subject=i;
                moment.finish=Finish::Armor;
                moment.impact=moment.fire=samples[s].time;
                moment.point=i<0?last.hull.position+Vec{0.,0.,1.26}:Midpoint(b.units[i]);
                moment.ejected=true;
                start=std::max(samples.front().time,moment.impact-1.15);
                stop=std::max(last.time+1.3,moment.impact+TurretFlight::ReplayTail);
                return;
            }
        }
    }
    if (moment.subject<0 && battle.health && last.raid.result==Ambush::Result::NoCrew)
    {
        for (auto i=events.rbegin();i!=events.rend() && i->time>=last.time-.42;++i)
        {
            if (i->event.type!=EventType::CommanderLost) continue;
            moment.finish=Finish::Hatch;
            moment.point=i->event.point;
            moment.impact=i->time;
            break;
        }
    }
    // Let the largest vent and its follow-up clear. Keep the shorter
    // endings for men on foot, field guns and older abandoned wrecks.
    if (tankKill)
    {
        const auto* victim=moment.subject<0?nullptr:&battle.units[moment.subject];
        moment.ejected=TurretFlight::Select(victim?victim->kind:Patrol::Unit::Sherman,
            victim?victim->wear:battle.wear)!=0;
        stop=last.time+(moment.ejected?TurretFlight::ReplayTail:Cookoff::ReplayTail);
    }
    // Match impact to source by projectile owner, so a rifle firing across
    // the same engagement cannot steal the rocket's lead-in.
    const Cue* impact=nullptr;
    for (auto iter=events.rbegin();iter!=events.rend() && iter->time>=moment.impact-.56;++iter)
    {
        const auto& e=iter->event;
        if (e.type!=EventType::Blast || (e.point-moment.point).Length()>5.4) continue;
        impact=&*iter;
        break;
    }
    if (impact)
    {
        const auto& hit=impact->event;
        moment.impact=impact->time;
        if (hit.amount==int(Burst::AirBomb))
        {
            moment.strike=true;
            // A direct kill throws up several seconds of dust. Trade some
            // of the approach for a readable view of the exposed interior.
            const bool torn=moment.subject==ShermanId &&
                BlastArmor::From(battle.wear,!battle.health,last.gun.bearing).Torn();
            if (torn) start=std::max(start,last.time-2.18);
            stop=last.time+(moment.ejected?TurretFlight::ReplayTail:torn?5.05:tankKill?Cookoff::ReplayTail:2.18);
            return;
        }
        if (hit.amount==int(Burst::Mine)) return;
        if (hit.index==ShermanId || ValidActor(battle,hit.index))
        {
            const auto launch=hit.index==ShermanId ? EventType::Shot : EventType::EnemyShot;
            for (auto i=events.rbegin();i!=events.rend() && i->time>=moment.impact-3.;++i)
            {
                if (i->event.type!=launch || i->event.index!=hit.index || i->time>moment.impact) continue;
                moment.shooter=hit.index;
                moment.fire=i->time;
                start=std::max(samples.front().time,std::min(start,moment.fire-1.84));
                break;
            }
        }
        return;
    }
    const bool personnel=moment.finish==Finish::Infantry || moment.finish==Finish::Hatch;
    if (!personnel && moment.finish!=Finish::Hold) return;
    for (auto i=events.rbegin();i!=events.rend() && i->time>=last.time-(moment.finish==Finish::Hold?2.35:.38);++i)
    {
        const auto& e=i->event;
        if (e.type!=EventType::SmallArms && e.type!=EventType::MachineGun) continue;
        if (e.type==EventType::SmallArms && !ValidActor(battle,e.index)) continue;
        if (personnel && (e.point-moment.point).Length()>1.92) continue;
        moment.shooter=e.type==EventType::MachineGun?ShermanId:e.index;
        moment.fire=i->time;
        moment.gunfire=true;
        if (moment.finish==Finish::Hold) moment.point=e.point;
        break;
    }
    // When the Sherman was lost earlier, a surviving runner can still be
    // racing the clock. Follow that attempt instead of an old wreck.
    if (moment.finish==Finish::Hold)
    {
        const Vec flags=Ambush::Lane(Ambush::FinishRoad);
        double best=battle.health?(last.hull.position-flags).FlatSq():std::numeric_limits<double>::max();
        for (const auto& p:last.raid.people)
        {
            if (!p.Alive() || p.Defender() || !p.OnFoot() || p.reached || !ValidActor(battle,p.Man())) continue;
            const auto& runner=battle.units[p.Man()];
            const double distance=(runner.p-flags).FlatSq();
            if (distance>=best) continue;
            moment.subject=p.Man();
            best=distance;
        }
        if (moment.subject>=0)
        {
            moment.point=Midpoint(battle.units[moment.subject]);
            stop=last.time+.21;
        }
        else stop=last.time+.55;
    }
}

bool FinalReplay::Begin(Field& stage,const Field& live)
{
    if (playing || !Available()) return false;
    Direct();
    // Choose one open shoulder from the recorded firing position. A
    // nearby field gun often occupies the other side of a rocket team.
    const auto pose=std::lower_bound(samples.begin(),samples.end(),moment.fire,
        [](const Picture& a,double time){return a.time<time;});
    if (pose!=samples.end() && ValidActor(pose->battle,moment.shooter))
    {
        const auto& shooter=pose->battle.units[moment.shooter];
        const Vec side=Direction(shooter.aim).Right();
        for (int i=0;i<pose->battle.count;++i)
        {
            const auto& gun=pose->battle.units[i];
            if (!FieldGun(gun.kind) || (gun.p-shooter.p).FlatSq()>Square(5.)) continue;
            if ((gun.p-shooter.p).Dot(side)>0.) moment.shoulder=-1.;
        }
        if ((pose->hull.position-shooter.p).FlatSq()<Square(5.))
            moment.shoulder=(pose->hull.position-shooter.p).Dot(side)>0.?-1.:1.;
    }
    playing=viewed=true;
    position=start;
    index=next=0;
    stage=live;
    while (next<events.size() && events[next].time<start) ++next;
    // Reverse only the scenery changes crossed by this cut, on a private copy.
    for (size_t i=next;i<events.size();++i)
    {
        const auto& e=events[i].event;
        if (e.type==EventType::Crack && e.index>=0 && size_t(e.index)<stage.objects.size()) stage.objects[e.index].broken=false;
    }
    while (index+1<samples.size() && samples[index+1].time<=position) ++index;
    stage.crater=samples[index].crater;
    return true;
}

void FinalReplay::Sample(Picture& picture)
{
    while (index+1<samples.size() && samples[index+1].time<=position) ++index;
    picture=samples[index];
    if (index+1>=samples.size()) return;
    const auto& b=samples[index+1];
    const double t=Clamp((position-picture.time)/(b.time-picture.time));
    // Interpolate continuous movement only. A casualty, a seat change, a
    // shot or a crater must never appear on the wrong side of its event.
    auto lerp=[&](double& a,double end){ a+=(end-a)*t; };
    auto& h=picture.hull;
    if (!b.crater.active || picture.crater.active)
    {
        h.position=Blend(h.position,b.hull.position,t);
        lerp(h.pitch.value,b.hull.pitch.value);
        lerp(h.roll.value,b.hull.roll.value);
        lerp(h.ride.value,b.hull.ride.value);
    }
    h.yaw=Angle(h.yaw,b.hull.yaw,t);
    lerp(h.speed,b.hull.speed);
    lerp(h.rpm,b.hull.rpm);
    lerp(h.distance,b.hull.distance);
    lerp(h.sight.yaw,b.hull.sight.yaw);
    lerp(h.sight.pitch,b.hull.sight.pitch);
    for (size_t i=0;i<h.tracks.size();++i) lerp(h.tracks[i],b.hull.tracks[i]);
    for (size_t i=0;i<h.wheels.size();++i) lerp(h.wheels[i],b.hull.wheels[i]);
    auto& gun=picture.gun;
    gun.bearing=Angle(gun.bearing,b.gun.bearing,t);
    lerp(gun.elevation,b.gun.elevation);
    if (gun.shots==b.gun.shots) lerp(gun.recoil,b.gun.recoil);
    if (gun.inFlight && b.gun.inFlight) gun.projectile=Blend(gun.projectile,b.gun.projectile,t);
    auto& war=picture.battle;
    lerp(war.elapsed,b.battle.elapsed);
    lerp(war.hatch,b.battle.hatch);
    war.mg.bearing=Angle(war.mg.bearing,b.battle.mg.bearing,t);
    lerp(war.mg.elevation,b.battle.mg.elevation);
    for (int i=0;i<std::min(war.count,b.battle.count);++i)
    {
        auto& a=war.units[i];
        const auto& e=b.battle.units[i];
        if (a.kind!=e.kind) continue;
        if (a.inFlight && e.inFlight) a.projectile=Blend(a.projectile,e.projectile,t);
        if (!a.Up() || !e.Up() || (e.p-a.p).Length()>2.) continue;
        a.p=Blend(a.p,e.p,t);
        a.yaw=Angle(a.yaw,e.yaw,t);
        a.aim=Angle(a.aim,e.aim,t);
        lerp(a.elevation,e.elevation);
        lerp(a.lean,e.lean);
        lerp(a.travelled,e.travelled);
        if (a.shots==e.shots) lerp(a.recoil,e.recoil);
    }
    if (!picture.raid.active) return;
    for (int i=0;i<Ambush::Capacity;++i)
    {
        auto& a=picture.raid.feet[i];
        const auto& body=b.raid.feet[i];
        lerp(a.travel,body.travel);
        lerp(a.lean,body.lean);
        lerp(a.ads,body.ads);
        a.velocity=Blend(a.velocity,body.velocity,t);
        if (a.task==body.task) lerp(a.remaining,body.remaining);
    }
    for (size_t i=0;i<picture.raid.lids.size();++i)
        lerp(picture.raid.lids[i].lift,b.raid.lids[i].lift);
}

std::span<const FinalReplay::Cue> FinalReplay::Advance(double dt,Field& stage,Picture& picture)
{
    if (!playing) return {};
    position=std::min(stop,position+std::max(0.,dt)*Rate);
    Sample(picture);
    stage.crater=picture.crater;
    const size_t at=next;
    while (next<events.size() && events[next].time<=position)
    {
        const auto& e=events[next++].event;
        if (e.type==EventType::Crack && e.index>=0 && size_t(e.index)<stage.objects.size())
            stage.objects[e.index].broken=true;
    }
    if (position>=stop) playing=false;
    return std::span<const Cue>(events).subspan(at,next-at);
}

FinalReplay::Viewpoint FinalReplay::Camera(const Picture& picture,const Field& field) const
{
    const auto& war=picture.battle;
    const auto& hull=picture.hull;
    const double t=Progress();
    const double glide=Smooth(0.,1.,t);
    constexpr Vec up{0.,0.,1.};
    auto lens=[&](Vec eye,Vec focus,double fov)
    {
        // Keep the camera above both the bank and the lip of a new crater.
        eye.z=std::max(field.Elevation(eye)+.51,eye.z);
        for (double d:{.25,.48,.72})
        {
            const auto p=Blend(eye,focus,d);
            eye.z+=std::max(0.,(field.Elevation(p)+.22-p.z)/(1.-d));
        }
        return Viewpoint{eye,focus,fov};
    };
    const bool subject=ValidActor(war,moment.subject);
    const auto& finish=samples.back();
    const double endBearing=finish.hull.yaw;
    const Vec along=Direction(endBearing);
    const Vec tankCenter=hull.position+up*1.39;
    if (moment.finish==Finish::Checkpoint)
    {
        // Begin alongside the advancing tank and let it drive past the lens.
        const Vec finishPoint=finish.hull.position;
        const Vec eye=finishPoint+along*(2.8-5.*glide)+along.Right()*(-7.9-.82*glide)+up*(2.09+1.5*glide);
        const Vec follow=tankCenter+along*(1.7-.79*glide)+up*(.17*glide);
        const double behind=std::max(0.,(finishPoint-hull.position).Dot(along)-8.2);
        return lens(eye-along*behind,follow,54.+9.*glide);
    }
    if ((moment.finish==Finish::Runner || (moment.finish==Finish::Hold && !moment.gunfire)) && subject)
    {
        const auto& runner=war.units[moment.subject];
        const Vec p=Midpoint(runner);
        const Vec path=finish.battle.units[moment.subject].p-samples.front().battle.units[moment.subject].p;
        const Vec f=path.FlatSq()>1.?Direction(std::atan2(path.y,path.x)):Direction(runner.yaw);
        return lens(p+f*(-3.6+1.55*glide)+f.Right()*(1.77+1.32*glide)+up*.73,p+f*(1.5-.92*glide),58.);
    }
    const double switchAt=moment.gunfire ? moment.fire-.24 : moment.fire+Clamp((moment.impact-moment.fire)*.28,.064,.155);
    if (position<switchAt && moment.shooter!=Unseen)
    {
        // Keep the shooter on one side of frame and the target downrange.
        // The weapon can turn independently. Do not attach the lens to recoil.
        const bool own=moment.shooter==ShermanId;
        if (own || ValidActor(war,moment.shooter))
        {
            const Enemy* actor=own?nullptr:&war.units[moment.shooter];
            const bool infantry=actor && actor->kind==Unit::Rocket;
            const bool fieldGun=actor && FieldGun(actor->kind);
            const Vec origin=own?tankCenter+up*.81:actor->Breech();
            Vec toward=moment.point-origin;
            if (moment.finish==Finish::Armor && moment.subject==ShermanId) toward=tankCenter-origin;
            const Vec forward=Direction(std::atan2(toward.y,toward.x));
            const Vec side=forward.Right()*moment.shoulder;
            const double push=Smooth(start,switchAt,position);
            const double back=infantry?1.91-.51*push:fieldGun?3.92-.76*push:6.88-1.82*push;
            const double across=infantry?1.46-.44*push:fieldGun?2.73-.59*push:4.39-1.26*push;
            const double rise=infantry?.51-.23*push:fieldGun?1.44-.42*push:2.14-.82*push;
            const Vec eye=origin-forward*back+side*across+up*rise;
            const Vec focus=origin+forward*(infantry?1.42:3.2)+side*(infantry?.32:.65)
                +up*(Clamp(toward.z/std::max(1.,toward.Length()),-.28,.28)*(infantry?1.44:3.2)-(infantry?.057:.26));
            return lens(eye,focus,infantry?61.-6.*push:61.-4.*push);
        }
    }
    if (moment.finish==Finish::Hatch)
    {
        const auto& last=finish.battle;
        const Vec source=ValidActor(last,moment.shooter)?last.units[moment.shooter].p:moment.point+along*4.;
        const Vec look=Direction(std::atan2(source.y-moment.point.y,source.x-moment.point.x));
        const Vec p=moment.point+hull.position-finish.hull.position;
        return lens(p+look*3.7+look.Right()*(2.7-1.15*glide)+up*1.32,p-up*.26,57.);
    }
    if ((moment.finish==Finish::Infantry || moment.finish==Finish::Hold) && subject)
    {
        const auto& man=war.units[moment.subject];
        const Vec p=man.Up()?Midpoint(man):moment.point;
        const double landing=Smooth(moment.impact,moment.impact+.99,position);
        const Vec fromHull=moment.point-finish.hull.position;
        const Vec front=fromHull.FlatSq()<Square(6.)?Direction(std::atan2(fromHull.y,fromHull.x)):
            Direction(finish.battle.units[moment.subject].aim);
        return lens(p+front*2.65-front.Right()*(3.54-.89*glide)+up*(1.12+.44*landing),
            p-up*(.54*landing),54.);
    }
    if (moment.strike && moment.subject==ShermanId)
    {
        const auto hit=BlastArmor::From(finish.battle.wear,!finish.battle.health,finish.gun.bearing);
        if (hit.Torn())
        {
            // Approach from the torn side. Leave the crater in frame while
            // the hull falls, then close in as the dust lifts.
            const double reveal=moment.ejected?0.:Smooth(moment.impact+3.01,stop-.42,position);
            const double rise=Smooth(moment.impact+.03,moment.impact+1.13,position)*(1.-reveal);
            const Vec front=along*(hit.Front()?1.:-1.);
            const Vec side=along.Right()*hit.Side();
            const Vec gap=hull.Point(hit.InQuarter({1.29,-.76,1.67}));
            const Vec focus=Blend(tankCenter,gap,.89*reveal)+up*(3.34*rise);
            const Vec offset=front*(7.1-4.76*reveal-1.06*glide)+side*(9.5-5.43*reveal)
                +up*(4.36+1.6*glide-2.55*reveal);
            return lens(focus+offset*(1.+.55*rise)-up*(4.61*rise),focus,56.+12.*rise-8.*reveal);
        }
    }
    const auto* actor=subject?&war.units[moment.subject]:nullptr;
    const Vec p=actor?Midpoint(*actor):tankCenter;
    const Vec toward=Direction(subject?finish.battle.units[moment.subject].yaw:endBearing);
    const auto& finalBattle=finish.battle;
    double sign=ValidActor(finalBattle,moment.shooter) &&
        (finalBattle.units[moment.shooter].p-moment.point).Dot(toward.Right())>0.?1.:-1.;
    // Prefer the clear side of the telephone line when both sides of
    // a wreck are available. Use only the final pose, so this choice cannot
    // oscillate while the target moves or the replay camera pulls back.
    if (actor && actor->Tank() && !finalBattle.units[moment.subject].Up())
    {
        double closest=Square(23.);
        const Vec spot=finalBattle.units[moment.subject].p;
        field.Nearby(spot,23.,[&](int,const Prop& prop) {
            if (prop.kind!=Kind::Post || prop.broken) return;
            const Vec delta=spot-prop.base;
            if (delta.FlatSq()>=closest) return;
            closest=delta.FlatSq();
            const Vec normal=Direction(prop.yaw).Right();
            const double side=normal.Dot(toward.Right())*normal.Dot(delta);
            if (std::abs(side)>.05) sign=side>0.?1.:-1.;
        });
    }
    const double arc=moment.strike?1.2:1.;
    const double tail=Smooth(moment.impact-.13,stop,position);
    const Vec eye=p+toward*(6.9-2.3*glide)+toward.Right()*(sign*(8.4-1.2*glide)*arc)
        +up*(1.74+1.6*glide+1.18*tail+(moment.strike?2.75:0.));
    const bool venting=moment.finish==Finish::Armor && (actor?actor->Tank() && !finalBattle.units[moment.subject].Up():!finalBattle.health);
    const double rise=venting?.21+.79*Smooth(moment.impact-.05,moment.impact+.92,position):0.;
    // Pull back without climbing so high that we lose the tracks.
    const double room=moment.strike?.81:.976;
    return lens(eye+(eye-p-up*2.67)*(room*rise),p+up*(.24+.27*tail+3.04*rise),57.+12.5*rise);
}
}
