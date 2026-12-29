#include "Squad.h"
#include "Art/AmbushArt.h"

namespace Patrol::Ambush
{
namespace
{
double Yaw(Vec v) { return std::atan2(v.y,v.x); }
double Turn(double from,double to,double rate) { return Wrap(from+Clamp(Wrap(to-from),-rate,rate)); }

bool RearClear(const Match& match)
{
    const auto& h=match.tank.hull;
    const Vec back=h.position-h.Forward()*3.25;
    if (match.war.Obstructed(h.position,back,h.yaw,h.yaw)) return false;
    bool clear=true;
    match.land.Nearby(back,8.8,[&](int,const Prop& prop) {
        if (!prop.Solid()) return;
        const Vec v=h.Inverse(prop.base-h.position);
        if (v.x<0. && v.x>-6.1-prop.radius && std::abs(v.y)<1.48+prop.radius) clear=false;
    });
    return clear;
}
}

void Squad::Observe()
{
    auto& s=match.state;
    const auto& tank=match.tank;
    const auto& h=tank.hull;
    const auto& w=match.war;
    const int now=s.ticks;
    // Only computer crew generate sightings. Human players report their
    // own observations via a mark, without an invisible second observer.
    const auto watching=[&](int station) {
        const int slot=s.AtStation(station);
        return slot!=human && s.Can(slot,station);
    };
    const bool driver=watching(0), gunner=watching(1);
    const bool observer=watching(2) && w.commanderAlive;
    // A separate head sweep lets the commander search while the gunner
    // trains on an earlier sighting. A shot behind trees cues a search.
    double look=1.43*std::sin(now*.0078);
    if (now<searchUntil) look=Wrap(danger-h.yaw);
    else if (now%1200>930) look=2.82;
    else if (target>=0 && now-contacts[target].seen<140) look=Wrap(Yaw(contacts[target].point-h.position)-h.yaw);
    scan=Turn(scan,look,.176);
    CheckSmoke(driver,gunner,observer);
    const Vec top=w.Outside()?w.CommanderEye(tank):h.Point({RingX,0.,2.65});
    const Vec driverEye=h.Point({1.94,-.63,1.69});
    const Vec gunEye=tank.Pivot();
    int choice=-1;
    double best=0.;
    // A gun and a soldier must both be in the view of a living crewman.
    // The commander can see over cover that still blocks the cannon.
    const auto observe=[&](double delta,const auto& sample) {
        double exposed=0.;
        if (driver && std::abs(delta)<32.*Deg) exposed=sample(driverEye,72.);
        if (gunner && exposed<3. && std::abs(Wrap(delta-tank.gun.bearing))<.43)
            exposed=std::max(exposed,sample(gunEye,109.));
        if (observer && exposed<3. && std::abs(Wrap(delta-scan))<(w.Outside()?1.56:.96))
            exposed=std::max(exposed,sample(top,w.Outside()?119.:85.));
        return exposed;
    };
    for (int id=0;id<FirstGun+GunCount;++id)
    {
        if (id>=DefenderCount && id<FirstGun) continue;
        auto& sight=contacts[id];
        const auto& source=w.units[id];
        const bool emplacement=id>=FirstGun;
        sight.clear=false;
        sight.clearBore=false;
        // A mounted soldier is represented by the carriage. Neither its
        // acquisition time nor its priority depends on the gunner's presence.
        if (!source.Up() || source.down || (!emplacement && s.feet[id].gun>=0)) { sight={}; continue; }
        const Vec origin=source.p;
        const Vec v=origin-h.position;
        const double d=v.Length();
        const double bearing=Yaw(v);
        const double delta=Wrap(bearing-h.yaw);
        const bool flash=source.flash>0. && source.shots!=sight.shots;
        sight.shots=source.shots;
        if (flash && d<134.)
        {
            sight.fired=now;
            if (!CheckingHit(now))
            {
                // Sound suggests a sector to sweep, never a range or a
                // precise bearing to a hidden shooter.
                danger=Wrap(std::round(bearing/(Pi/6.))*(Pi/6.)+dice.Range(-.12,.12));
                searchUntil=now+210;
            }
            if (!emplacement && d<56. && s.feet[id].kit!=Kit::Launcher) buttonUp=now+382;
            if ((w.damage&TrackFault) && d<108.) safeAfter=std::max(safeAfter,now+530);
        }
        const bool fired=now-sight.fired<105;
        // Sample the shield and carriage at their real size, separately
        // from the helmet, shoulders and torso of free-moving infantry.
        const Foot* body=emplacement?nullptr:&s.feet[id];
        const Vec lean=body?Direction(body->yaw).Right()*body->lean:Vec{};
        const double height=body?body->EyeHeight():1.32;
        const Vec silhouette=emplacement?origin+Direction(source.aim)*.28:origin;
        const double width=emplacement?.65:.155;
        const auto sample=[&](Vec from,double reach) {
            if (d>reach || d<1.75) return 0.;
            const Vec side=Direction(emplacement?source.aim:bearing).Right();
            const auto visible=[&](double fraction,double offset=0.) {
                const Vec p=silhouette+lean*fraction+Vec{0,0,height*fraction}+side*offset;
                const auto hit=w.Trace(match.land,from,p,{},true,id);
                if (hit.hit) return 0.;
                return Visibility(from,p);
            };
            // A helmet in a gap is too little evidence for a centre-mass
            // shot. Each observer must independently see enough of the body.
            return .56*visible(1.)+.9*visible(.71)+.49*(visible(.7,-width)+visible(.7,width))+.56*visible(.39);
        };
        double exposed=observe(delta,sample);
        // An exposed repairman can call out a contact, but has to turn his
        // head first. A footfall alone never creates a firing solution.
        if (body && mechanic>=0 && s.people[mechanic].Alive() && s.people[mechanic].OnFoot())
        {
            const int who=s.people[mechanic].Man();
            const auto& worker=s.feet[who];
            const Vec eye=FootEye(w.units[who],worker);
            const Vec line=origin-eye;
            const double t=Clamp((h.position-eye).Dot(line)/std::max(1.,line.Dot(line)));
            if (line.FlatSq()<Square(29.) && std::abs(Wrap(Yaw(line)-worker.yaw))<1.15 &&
                (eye+line*t-h.position).FlatSq()>Square(1.58))
                exposed=std::max(exposed,sample(eye,34.));
        }
        const bool moving=body && body->velocity.FlatSq()>Square(1.24);
        const bool prone=body && body->stance==Stance::Prone;
        const bool crouched=body && body->stance==Stance::Crouch;
        const double posture=emplacement?.83:prone?.24:crouched?.57:1.;
        const double notice=posture*(moving?1.8:1.)*(fired?3.2:1.)*(d<24.?1.8:1.);
        const double reach=emplacement || fired ? 118. : moving?100.:prone?32.:crouched?60.:85.;
        const double needed=emplacement?1.38:prone?2.06:crouched?1.74:1.38;
        if (exposed>=needed && d<reach)
        {
            sight.evidence=Clamp(sight.evidence+.1*notice*Square(exposed/3.)/(.30+.009*d));
            if (sight.evidence>=.999 || (sight.identified && sight.evidence>.68 && now-sight.seen<110))
            {
                if (!sight.identified || now-sight.seen>110) sight.acquired=now;
                sight.identified=sight.clear=true;
                sight.seen=now;
                sight.point=emplacement?source.Breech():origin+lean*.65+Vec{0,0,height*.65};
                sight.velocity=body?body->velocity:Vec{};
                sight.emplacement=emplacement;
                sight.antiTank=emplacement || body->kit==Kit::Launcher;
                sight.moving=moving;
                if (emplacement)
                {
                    const auto ray=w.Trace(match.land,gunEye,sight.point,{},false);
                    const double elevation=tank.Lay(sight.point).elevation;
                    sight.clearBore=d>7. && d<103. && elevation>-10.*Deg && elevation<25.*Deg &&
                        ray.actor==id && Visibility(gunEye,sight.point)>=.33;
                }
                if (body && (w.damage&TrackFault))
                {
                    safeAfter=std::max(safeAfter,now+342);
                    if (mechanic>=0)
                    {
                        nearbyEnemy=id;
                        evadeUntil=now+435;
                    }
                }
            }
        }
        else
        {
            sight.evidence=Clamp(sight.evidence-.18);
            sight.velocity={};
        }
        if (now-sight.seen>265) sight.identified=false;
        if (!sight.identified) continue;
        const double distance=(sight.point-h.position).Length();
        // Give an impact time to be investigated even with no commander.
        // A rifle on the other flank cannot lure the gun back immediately.
        const bool heavy=sight.clear && sight.antiTank;
        if (CheckingHit(now) && !heavy &&
            (!sight.clear || std::abs(Wrap(Yaw(sight.point-h.position)-danger))>Pi*.25)) continue;
        // Stay on a clear gun long enough to finish the shot. Two
        // alternately firing shields must not keep resetting the lay.
        const double focus=id==target?(sight.clearBore?5.:.84):0.;
        const double score=(sight.clear?5.:.65)+(sight.clear && fired?4.:0.)+(heavy?9.:0.)+
            (sight.clearBore?1.4:0.)+focus+Clamp((67.-distance)/21.,0.,3.)-std::min(3.,.016*(now-sight.seen));
        if (score>best) { best=score; choice=id; }
    }
    if (choice!=target)
    {
        target=choice;
        focusSince=now;
        aimAgain=0;
        burstEnd=0;
        burstNext=now+99;
    }
}

double Squad::RoadLine(double road) const
{
    // Carry the chosen line through the curve. Ease across just once at
    // a different point each run, then straighten for the checkpoint.
    const double normal=approachLine+(returnLine-approachLine)*Smooth(changeAt,changeAt+34.,road);
    const double distance=road-struckAt;
    const double shift=Smooth(0.,19.,distance)*(1.-Smooth(48.,74.,distance));
    return (normal+(recoveryLine-normal)*shift)*Smooth(0.,34.,road)*(1.-Smooth(361.,386.,road));
}

Driver Squad::Steer()
{
    const auto& h=match.tank.hull;
    const auto& state=match.state;
    const int now=state.ticks;
    const double road=RoadAt(h.position);
    const bool onBend=road>148. && road<220.;
    const bool urgent=state.Seconds()<(FinishRoad-road)/4.6+12.;
    const bool damaged=now-attack<335;
    const double siren=state.air.SirenAge(now);
    const bool warned=state.air.Incoming(now) && siren>=.45;
    const Sighting* contact=target<0?nullptr:&contacts[target];
    const bool nearby=contact && (contact->point-h.position).FlatSq()<Square(42.);
    const bool dangerSeen=contact && (nearby || contact->antiTank || now-contact->fired<190);
    const bool underFire=damaged || (dangerSeen && match.tank.gun.reload>2.55 &&
        (contact->emplacement || now-contact->fired<250 || match.war.health<MaxHealth/2));
    const bool alert=damaged || (contact && now-contact->seen<112);
    const double aim=contact && !damaged ? Yaw(contact->point-h.position) : danger;
    const double error=Wrap(aim-h.yaw);
    const double heading=RouteHeading(road);
    const double across=(h.position-Lane(road)).Dot(Direction(heading).Right());
    const bool room=!onBend && road>StartRoad+9. && road<FinishRoad-9. && std::abs(across)<1.75;
    if (warned)
    {
        // Sound alone means get moving along the route. Only a free,
        // exposed commander looking at the aircraft can call it ahead.
        // Commit early, without tracking a bomb or reading its aim point.
        const int spotter=state.AtStation(2);
        const auto& w=match.war;
        if (siren<1.55 && now%10==0 && !diveReverse && room && !urgent &&
            spotter!=human && state.Can(spotter,2) && w.commanderAlive && w.Outside() && !w.mg.Busy())
        {
            const Vec eye=w.CommanderEye(match.tank);
            const Vec plane=Art::Dive(state.air,-state.air.Until(now)*Step).plane.p;
            const double bearing=Wrap(Yaw(plane-eye)-h.yaw);
            diveReverse=std::abs(bearing)<Pi*.32 && std::abs(Wrap(bearing-scan))<1.42 &&
                !match.land.Trace(eye,plane).hit && RearClear(match);
        }
        if (diveReverse && (!room || !RearClear(match))) diveReverse=false;
        if (diveReverse)
        {
            tactic=Tactic::Withdraw;
            stalled=now;
            backing=reverseUntil=-1;
            return {-1.,Clamp(Wrap(heading-h.yaw)*2.2+across*.16,-.78,.78)};
        }
    }
    // Once someone has positively identified the shield, treat the PaK
    // as ready to fire. Never ask whether a defender is operating it.
    // Move up to open a blocked shot, brake for the lay, and keep the
    // front plate toward the threat while the gunner works.
    const int gunner=state.AtStation(1);
    const bool battery=contact && contact->emplacement && contact->clear;
    const bool engaging=battery && state.Can(gunner,1) && !assist[gunner] &&
        !warned && !urgent && now-focusSince<(gunner==human?550:1550);
    if (engaging && contact->clearBore)
    {
        backing=reverseUntil=-1;
        stalled=now;
        tactic=Tactic::EngageGun;
        const double turn=Wrap(Yaw(contact->point-h.position)-h.yaw);
        const bool pivot=std::abs(across)<1.55 && std::abs(turn)>.16 && std::abs(turn)<1.25 &&
            std::abs(h.speed)<.75 && (now-focusSince<110 || match.tank.gun.reload>1.5);
        if (pivot) return {0.,Clamp((turn-.19*h.yawRate)*3.,-.73,.73)};
        return {0.,0.,true};
    }
    // Reverse to buy a reload while presenting the glacis. Never back
    // through the bend, into the start barrier or out of time.
    if (!warned && !battery && underFire && now>=reverseAgain && room && !urgent &&
        std::abs(Wrap(aim-heading))<1.83 && std::abs(across)<1.55 && RearClear(match))
    {
        backing=now+315;
        reverseAgain=now+1040;
        retreatFrom=road;
    }
    if (!warned && now<backing && !urgent && road>retreatFrom-3.45 && room && RearClear(match))
    {
        tactic=Tactic::Withdraw;
        const double yaw=heading+Clamp(Wrap(aim-heading)+across*.21,-.78,.78);
        return {-.94,Clamp((Wrap(yaw-h.yaw)-.17*h.yawRate)*3.3,-1.,1.)};
    }
    backing=-1;
    if (!warned && !battery && alert && !urgent && !onBend && std::abs(across)<2. &&
        (damaged || (now-focusSince<263 && (dangerSeen || match.tank.gun.reload<.55))))
    {
        // Keep the front plate between the hit and the crew. Limit pivot
        // near the shoulder; the independently traversing turret takes over.
        const double yaw=heading+Clamp(Wrap(aim-heading),-1.14,1.14);
        const double steer=Clamp((Wrap(yaw-h.yaw)-.18*h.yawRate)*3.8,-1.,1.);
        tactic=Tactic::Face;
        if (std::abs(error)<.16 || std::abs(steer)<.09) return {0.,0.,true};
        return {0.,steer};
    }

    tactic=Tactic::Advance;
    if (now<reverseUntil) return {-.97,Clamp(Wrap(heading-h.yaw)*2.2+across*.16,-.78,.78)};
    if (road>progress+.32 || std::abs(h.speed)>.91 || match.land.crater.Drag(h.position)>.38)
    {
        progress=road;
        stalled=now;
    }
    if (now-stalled>275)
    {
        // A blocked shoulder is no reason to try the same detour twice.
        // The bowl itself is always traversable in low gear.
        if (std::abs(bypass)>.01 && std::abs(RoadAt(match.land.crater.center)-road)<22.) bypass=.001;
        reverseUntil=now+208;
        stalled=now+208;
        progress=road;
    }
    double next=road+1.;
    // Advance the look-ahead along the actual diversion. Measuring from
    // the old centreline can put the target behind a tank on the shoulder.
    Vec aimPoint;
    for (;;)
    {
        // A real crater takes precedence over the precautionary line.
        const double detour=Detour(next);
        const double shift=detour+RoadLine(next)*(1.-Smooth(0.,1.,std::abs(detour)));
        aimPoint=Lane(next)+Direction(RouteHeading(next)).Right()*shift;
        const Vec delta=aimPoint-h.position;
        if (next>=FinishRoad || (delta.FlatSq()>=Square(5.) && delta.Dot(Direction(heading))>1.2)) break;
        next+=.75;
    }
    const double angle=Wrap(Yaw(aimPoint-h.position)-h.yaw);
    const double steer=Clamp((angle-.14*h.yawRate)*4.7,-1.,1.);
    const double pace=warned?1.:urgent?.98:engaging?.48:nearby?.69:.865;
    return {std::abs(angle)>.71?.21:pace,steer};
}

// The bow gun has its own sight and limited ball mount. A commander can
// keep watching a flank while the driver engages someone crossing the road.
void Squad::BowFire(Orders& order)
{
    const auto& t=match.tank;
    const auto& h=t.hull;
    const auto& s=match.state;
    const auto& w=match.war;
    const int now=s.ticks;
    const Vec socket=h.Point(BowAim::Socket);
    const Vec eye=h.Point({1.94,-.63,1.69});
    int choice=-1;
    double best=-1.e6;
    BowAim want;
    for (int id=0;id<DefenderCount;++id)
    {
        const auto& sight=contacts[id];
        if (!sight.clear || !sight.identified || sight.emplacement || !w.units[id].Up() || w.units[id].down) continue;
        // The driver reacts to the last sample rather than tracking
        // each change of direction perfectly through the narrow port.
        const Vec targetPoint=sight.point-sight.velocity*.11;
        const Vec local=h.Inverse(targetPoint-socket);
        if (local.x<2.3 || local.x>69.) continue;
        const double yaw=Yaw(local)+.012;
        const double pitch=std::atan2(local.z,std::sqrt(local.FlatSq()))+.013+.16/148.;
        if (std::abs(yaw)>BowAim::Arc || pitch<BowAim::Low || pitch>BowAim::High) continue;
        const Vec sightLine=h.Inverse(sight.point-eye);
        if (std::abs(Yaw(sightLine))>28.*Deg || std::abs(sightLine.z)>.21*sightLine.x ||
            w.Trace(match.land,eye,sight.point,{},true,id).hit ||
            w.Trace(match.land,socket,targetPoint,{},true,id).hit ||
            Visibility(eye,sight.point)<.36) continue;
        const double priority=(sight.antiTank?42.:0.)+(bowFocus==id?11.:0.)-local.x;
        if (priority<=best) continue;
        best=priority;
        choice=id;
        want={yaw,pitch};
    }
    if (choice!=bowFocus) { bowFocus=choice; bowSince=now; }
    const int elapsed=now-bowSince;
    // Let short, imperfect bursts walk across the sight line.
    const int burst=std::max(0,elapsed-96)/207;
    const double phase=bowSince*.432+1.95*choice+burst*2.37;
    const double spread=(burst==0?.033:burst==1?.021:.011)+.0031*std::abs(h.speed)+.029*std::abs(h.yawRate);
    const double horizontal=std::cos(phase)*spread;
    const double vertical=std::sin(phase)*spread*.64;
    const double aim=choice<0?0.:horizontal+.005*std::sin(.041*elapsed);
    const double lift=choice<0?0.:vertical+.003*std::sin(.056*elapsed);
    auto& optic=order.driver.sight;
    optic.yaw=Approach(h.sight.yaw,Clamp(want.yaw+aim,-BowAim::Arc,BowAim::Arc),Step*.69);
    optic.pitch=Approach(h.sight.pitch,Clamp(want.pitch+lift,BowAim::Low,BowAim::High),Step*.46);
    order.bow=choice>=0 && elapsed>=96 && (elapsed-96)%207<42 &&
        std::abs(optic.yaw-want.yaw-aim)<.013 && std::abs(optic.pitch-want.pitch-lift)<.009 &&
        std::abs(h.yawRate)<.32;
}

void Squad::Engage()
{
    auto& s=match.state;
    auto& w=match.war;
    const auto& t=match.tank;
    const int now=s.ticks, gunner=s.AtStation(1), commander=s.AtStation(2);
    const bool manned=commander!=human && s.Can(commander,2) && !assist[commander] &&
        (s.Busy(1) || (TankSide() && s.people[human].Alive() && s.people[human].OnFoot()));
    const bool autoGun=gunner!=human && s.Can(gunner,1) && !assist[gunner];
    const bool duck=now<buttonUp || now-attack<312 || ((w.damage&TrackFault) && (now-attack<610 || now<safeAfter));
    if (manned)
    {
        if (duck && w.hatchOpen && !w.mg.closeAfter)
            match.Command(commander,s.revision,Action::Hatch,{-1.});
        else if (!duck && !w.hatchOpen && w.hatch<.001 && !w.mg.Busy())
            match.Command(commander,s.revision,Action::Hatch);
        else if (!duck && w.Outside() && !w.mg.Busy() && target>=0 && !contacts[target].emplacement &&
            (!TankSide() || called==target || now-focusSince>113))
            match.Command(commander,s.revision,Action::Mount);
    }
    Orders order;
    const auto aimAhead=now<searchUntil?Wrap(danger-t.hull.yaw):0.;
    order.gunner={aimAhead,-.012};
    order.spotter={scan,-.023};
    bool shoot=false;
    if (target>=0)
    {
        const Sighting& sight=contacts[target];
        const double d=(sight.point-t.hull.position).Length();
        const bool closeLauncher=sight.clear && sight.identified && sight.antiTank && !sight.emplacement && d<40.;
        const int coaxDelay=closeLauncher?45:83;
        if (now>=aimAgain)
        {
            // A rushed first round is less precise, especially on the move.
            // Allow the gunner to correct on subsequent shots.
            const double motion=std::abs(t.hull.speed)*.12+(sight.moving?.72:0.);
            const bool steady=sight.emplacement && std::abs(t.hull.speed)<.9 && now-focusSince>=100;
            const double miss=steady?(now-focusSince<410?1.24:.48):(now-focusSince<410?3.75:.69);
            const double error=(miss+motion)*(.53+d/92.);
            const Vec right=Direction(Yaw(sight.point-t.hull.position)).Right();
            gunError=right*dice.Range(-error,error)+Vec{0,0,dice.Range(-.17,.13)*error};
            mgError=right*dice.Range(-.59,.59)+Vec{0,0,dice.Range(-.31,.29)};
            aimAgain=now+114;
        }
        const Vec aim=sight.point+gunError+sight.velocity*(d/MuzzleSpeed);
        order.gunner=t.Lay(aim);
        const auto& gun=t.gun;
        const bool aligned=std::abs(Wrap(order.gunner.bearing-gun.bearing))<.019 &&
            std::abs(order.gunner.elevation-gun.elevation)<.009;
        const bool live=sight.clear && now-focusSince>120;
        // Check the bore, not just the commander's higher sight line.
        const int settle=sight.emplacement?186:now-sight.fired<235?157:257;
        // On a bend the gunner can finish aiming before the driver has
        // stopped. Wait out that last bit of travel for a steady HE shot.
        const bool braking=tactic==Tactic::EngageGun && std::abs(t.hull.speed)>=.12;
        shoot=live && (!sight.emplacement || (sight.clearBore && !braking)) &&
            now-focusSince>=settle && aligned && d>7. && d<103. && gun.reload==0. &&
            std::abs(t.hull.yawRate)<.19 && !match.land.Trace(t.Pivot(),aim).hit &&
            Visibility(t.Pivot(),sight.point)>=.33;
        // Use the coaxial against exposed infantry between main rounds,
        // during the initial lay and at ranges too close for the cannon.
        const int tracking=now-focusSince;
        if (autoGun && sight.clear && !sight.emplacement && d>3.7 && d<98. && fireRequest<0 &&
            tracking>=coaxDelay && ((closeLauncher && tracking<110) || gun.reload>.36 || d<8. ||
            (d<19. && tracking<146)) && !shoot)
        {
            const Vec burst=sight.point+mgError*(1.+.21*std::abs(t.hull.speed))+
                sight.velocity*(d/790.-(tracking<320?.19:.08));
            const Vec muzzle=w.GunMuzzle(t,Mount::Coax);
            const Vec v=t.hull.Inverse(burst-muzzle);
            const double yaw=Wrap(Yaw(v)+.009);
            const double pitch=std::atan2(v.z,std::sqrt(v.FlatSq()))+.16/148.;
            order.gunner={yaw,Clamp(pitch,-10.*Deg,25.*Deg)};
            order.coax=(tracking-coaxDelay)%175<57 && std::abs(Wrap(yaw-gun.bearing))<.022 &&
                std::abs(pitch-gun.elevation)<.015 && !w.Trace(match.land,muzzle,burst,{},true,target).hit &&
                Visibility(muzzle,sight.point)>=.33;
        }
        // Pass along what the observer can actually see. Use the same
        // fixed world point and occlusion check as a player's mark.
        if (manned && TankSide() && s.people[human].Alive() && sight.clear &&
            now-focusSince>=45 && now-lastCall>=235 &&
            (called!=target || w.mark.time<4. || (sight.point-w.mark.point).FlatSq()>Square(4.)) &&
            (!w.mg.Busy() || w.mg.Manned()) && !match.land.Trace(w.CommanderEye(t),sight.point+Vec{0,0,.21}).hit)
        {
            match.Command(commander,s.revision,Action::Mark,sight.point+Vec{0,0,.21});
            lastCall=now;
            called=target;
        }
        if (manned && w.mg.Manned() && !sight.emplacement)
        {
            const Vec point=sight.point+mgError+sight.velocity*(d/865.);
            order.spotter=w.mg.Lay(t,point);
            const bool aimed=std::abs(Wrap(order.spotter.bearing-w.mg.bearing))<.027 &&
                std::abs(order.spotter.elevation-w.mg.elevation)<.018;
            if (now>=burstNext && aimed && live)
            {
                burstEnd=now+53;
                burstNext=now+185;
            }
            order.spotter.fire=aimed && live && d>8. && now<burstEnd && !match.land.Trace(w.mg.Pivot(t),point).hit &&
                Visibility(w.mg.Pivot(t),sight.point)>=.33;
        }
    }
    // Visible threats and a human commander's orders take precedence.
    if (autoGun && !shoot && fireRequest<0 && (target<0 || !contacts[target].clear) && smokeSearch.Recent(now))
        SweepSmoke(order);
    const bool requested=autoGun && commander==human && s.Can(commander,2) && w.mark.time>0.;
    if (!requested)
    {
        fireRequest=-1;
        request=ShotRequest::None;
    }
    else if (w.mark.time==MarkSeconds) fireRequest=now;
    if (autoGun)
    {
        // A fresh human commander's mark is a request for one round.
        // The location stays fixed even if the marked soldier moves.
        if (fireRequest>=0)
        {
            order.coax=false;
            const Vec aim=w.mark.point;
            const Vec delta=aim-t.Pivot();
            const auto& gun=t.gun;
            order.gunner=t.Lay(aim);
            const bool aligned=std::abs(Wrap(order.gunner.bearing-gun.bearing))<.012 &&
                std::abs(order.gunner.elevation-gun.elevation)<.006;
            const bool limit=order.gunner.elevation<=-10.*Deg || order.gunner.elevation>=25.*Deg;
            const bool blocked=delta.Length()<=7. || limit || match.land.Trace(t.Pivot(),aim-delta*.01).hit;
            request=blocked?ShotRequest::Blocked:ShotRequest::Aiming;
            shoot=!blocked && now-fireRequest>=40 && aligned && !gun.reload && std::abs(t.hull.yawRate)<.19;
            if (shoot)
            {
                fireRequest=-1;
                request=ShotRequest::Fired;
            }
        }
        match.Sample(gunner,s.revision,order);
        if (shoot) match.Command(gunner,s.revision,Action::Shoot);
    }
    if (manned) match.Sample(commander,s.revision,order);
}

void Squad::Recover(int slot)
{
    auto& s=match.state;
    const auto& p=s.people[slot];
    const int id=p.Man();
    const auto& man=match.war.units[id];
    const auto& h=match.tank.hull;
    Input tools;
    tools.yaw=Yaw(h.position-man.p);
    if (match.war.damage&TrackFault)
    {
        const auto& body=s.feet[id];
        if (s.ticks<evadeUntil && body.support==Support::Ground)
        {
            // Break line of sight first. Return fire only on a confirmed
            // contact with a clear shot, never on the noise bearing.
            const Sighting* sight=nearbyEnemy>=0?&contacts[nearbyEnemy]:nullptr;
            const Vec eye=FootEye(man,body);
            const Vec origin=sight && s.ticks-sight->seen<342?sight->point:h.position+Direction(danger)*12.;
            const Vec away=h.Inverse(h.position-origin);
            const Vec cover=std::abs(away.x)>std::abs(away.y)*1.45 ?
                Vec{std::copysign(3.64,away.x),std::copysign(.83,away.y),0.} :
                Vec{std::copysign(1.25,away.x),std::copysign(2.28,away.y),0.};
            const Vec dest=h.Point(cover);
            if ((dest-man.p).FlatSq()>Square(.82))
            {
                if (body.stance!=Stance::Stand) match.Command(slot,s.revision,Action::Posture);
                escape[p.role].Follow(match,id,tools,dest,true);
            }
            else
            {
                if (body.stance!=Stance::Crouch) match.Command(slot,s.revision,Action::Posture,{1.});
                const Vec v=origin-eye;
                tools.yaw=Turn(body.yaw,Yaw(v),.064);
                tools.pitch=Approach(body.pitch,std::atan2(v.z,std::sqrt(v.FlatSq())),.05);
                tools.aiming=true;
                if (sight && sight->clear && body.ads>.9 && std::abs(Wrap(Yaw(v)-body.yaw))<.031 &&
                    v.FlatSq()<Square(26.) && !match.land.Trace(eye,origin).hit &&
                    Visibility(eye,origin)>=.33)
                {
                    match.Move(slot,s.revision,tools);
                    match.Command(slot,s.revision,body.rounds?Action::FireFoot:Action::Reload);
                }
            }
        }
        else if (s.ticks<lookUntil && body.support==Support::Ground)
        {
            tools.yaw=Turn(body.yaw,heardFrom,.042);
            tools.pitch=Approach(body.pitch,0.,.024);
            // Glance over a shoulder without throwing away a nearly complete
            // repair. Only a sighting or incoming fire sends him to cover.
            tools.tool=body.task==Task::Repair;
        }
        else if (s.feet[id].support!=Support::Ground || match.war.BesideTrack(match.tank,man.p))
            tools=ReachTrack(match.tank,match.war,man,s.feet[id]);
        else
        {
            const Vec q=h.Point({.23,match.war.wear.TrackSide()*2.17,.0});
            escape[p.role].Follow(match,id,tools,q,false);
        }
    }
    else if (AtHull(match.tank,man.p))
    {
        // The player may have taken the wheel during the repair. Use
        // the first vacant station, respecting transfers in progress.
        for (int seat:{0,1,2})
            if (!s.Busy(seat))
            {
                match.Command(slot,s.revision,Action::Transfer,{double(seat)});
                break;
            }
    }
    else if (s.Busy(0) && (h.position-man.p).FlatSq()>Square(12.))
    {
        // Left behind by a moving player. Take the shortcut to the flags
        // until the tank stops nearby or the driver needs help again.
        Survivor(slot);
        return;
    }
    else escape[p.role].Follow(match,id,tools,h.Point({.5,2.21,0.}),true);
    match.Move(slot,s.revision,tools);
}

void Squad::Survivor(int slot)
{
    const auto& s=match.state;
    const auto& p=s.people[slot];
    Input cmd;
    if (s.feet[p.Man()].stance!=Stance::Stand) match.Command(slot,s.revision,Action::Posture);
    if (s.feet[p.Man()].Riding())
    {
        const auto& h=match.tank.hull;
        const Vec flag=Route(FinishRoad)-h.position;
        cmd.yaw=Wrap(h.yaw+std::copysign(Pi*.5,flag.Dot(h.Right())));
        cmd.forward=1.;
    }
    else escape[p.role].Follow(match,p.Man(),cmd,Route(FinishRoad),true);
    match.Move(slot,s.revision,cmd);
}

void Squad::DriveCrew()
{
    // A station change or a hold order can skip Steer on this tick.
    tactic=Tactic::Advance;
    auto& s=match.state;
    auto& war=match.war;
    if (!war.health)
    {
        tactic=Tactic::Dismounted;
        for (int i=0;i<Capacity;++i)
        {
            const auto& p=s.people[i];
            if (i!=human && p.Alive() && !p.Defender() && p.OnFoot() && !p.reached && !assist[i] && !s.feet[p.Man()].down) Survivor(i);
        }
        return;
    }
    const int driver=s.AtStation(0);
    const Player* player=human>=0?&s.people[human]:nullptr;
    if (!player || !player->Alive() || driver==human || player->reached) hold=false;
    const bool waitForPlayer=player && !player->Defender() && player->Alive() && !player->reached &&
        (player->OnFoot() || player->next==ExitSeat);
    int outside=-1;
    for (int i=0;i<Capacity;++i)
    {
        const auto& p=s.people[i];
        if (i!=human && p.Alive() && !p.Defender() && p.OnFoot()) outside=i;
    }
    Guard(outside);
    if (escaping) { Evacuate(); return; }
    if (s.ticks%10==0) Observe();
    if (outside>=0)
    {
        tactic=Tactic::Recover;
        if (s.people[outside].next<0 && !assist[outside] && !s.feet[s.people[outside].Man()].down) Recover(outside);
    }
    else if (!s.Busy(0) && !waitForPlayer)
    {
        // The commander can take a casualty's place. He still has to
        // dismount the machine gun, close his hatch and clear the seat.
        for (int seat:{2,1})
        {
            const int candidate=s.AtStation(seat);
            if (candidate==human || !s.Can(candidate,seat)) continue;
            match.Command(candidate,s.revision,Action::Transfer,{0.});
            break;
        }
    }
    if (s.Can(driver,0))
    {
        const int commander=s.AtStation(2);
        if (!s.Busy(1) && !waitForPlayer && commander!=human && s.Can(commander,2))
            match.Command(commander,s.revision,Action::Transfer,{1.});
    }
    if (driver!=human && s.Can(driver,0) && !assist[driver])
    {
        Orders order;
        if (waitForPlayer || outside>=0 || (hold && !(war.damage&TrackFault)))
        {
            stalled=s.ticks;
            order.driver.brake=true;
        }
        else if (war.damage&TrackFault)
        {
            tactic=Tactic::Recover;
            order.driver.brake=true;
            if (war.sinceHit>=3.46 && s.ticks>=safeAfter && target<0 && std::abs(match.tank.hull.speed)<.11)
                match.Command(driver,s.revision,Action::Dismount);
        }
        else if ((war.damage&EngineFault) && war.sinceHit>5. && target<0 &&
            !(s.air.Incoming(s.ticks) && s.air.SirenAge(s.ticks)>=0.) &&
            s.Seconds()>RepairSeconds+8.+(FinishRoad-RoadAt(match.tank.hull.position))/4.7)
        {
            tactic=Tactic::Recover;
            order.repair=order.driver.brake=true;
            stalled=s.ticks;
        }
        else order.driver=Steer();
        if (!order.repair) BowFire(order);
        match.Sample(driver,s.revision,order);
    }
    if (s.Busy(0) || outside>=0 || waitForPlayer || (war.damage&TrackFault)) Engage();
}
}
