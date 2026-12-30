#include "PatrolAudio.h"
#include "PatrolMode.h"
#include "PatrolScene.h"
#include "Simulation/Battle.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"

namespace Patrol::View
{
void Soundscape::Start(APatrolTank& Owner)
{
    const TCHAR* Names[] = {TEXT("medium"),TEXT("tracks"),TEXT("servo"),TEXT("birds"),TEXT("wind"),
        TEXT("gun"),TEXT("impact"),TEXT("explosion"),TEXT("wood"),TEXT("case"),TEXT("reload"),TEXT("bounce"),
        TEXT("crash"),TEXT("ring"),TEXT("impact"),TEXT("pull"),TEXT("step1"),TEXT("step2"),
        TEXT("step3"),TEXT("report"),TEXT("bolt"),TEXT("gun"),TEXT("vault"),
        TEXT("mp40"),TEXT("siren"),TEXT("medium"),TEXT("tracks"),TEXT("report"),TEXT("step1"),TEXT("step2"),TEXT("step3"),TEXT("gun"),TEXT("mp40"),
        TEXT("m2a"),TEXT("m2b"),TEXT("m2a"),TEXT("m2b"),TEXT("m2a"),TEXT("m2b"),
        TEXT("dirt1"),TEXT("dirt2"),TEXT("dirt3"),TEXT("he"),TEXT("he"),TEXT("he"),
        TEXT("m1919a"),TEXT("m1919b"),TEXT("m1919c"),TEXT("m1919d"),
        TEXT("m1919c"),TEXT("m1919a"),TEXT("m1919d"),TEXT("m1919b"),
        TEXT("steel1"),TEXT("steel2"),TEXT("steel3"),TEXT("steel4"),TEXT("steel5"),
        TEXT("explosion"),TEXT("he"),TEXT("report"),TEXT("impact"),TEXT("steel2"),TEXT("cookfire"),TEXT("blowoff")};
    static_assert(UE_ARRAY_COUNT(Names)==int(Cue::Count));
    for (int Id=0; Id<int(Cue::Count); ++Id)
    {
        const FString Path = FString::Printf(TEXT("/Game/Patrol/S_%s.S_%s"),Names[Id],Names[Id]);
        USoundWave* Sound = LoadObject<USoundWave>(nullptr,*Path);
        ensureAlwaysMsgf(Sound,TEXT("Missing Forest Patrol sound %s."),*Path);
        auto* Channel = NewObject<UAudioComponent>(&Owner);
        Channel->bAutoActivate = false;
        const bool World=Id>=int(Cue::EngineWorld);
        Channel->bAllowSpatialization=World;
        if (World)
        {
            Channel->bOverrideAttenuation=true;
            FSoundAttenuationSettings Settings;
            Settings.bAttenuate=false;
            Settings.bSpatialize=true;
            Settings.NonSpatializedRadiusStart=240.f;
            Settings.NonSpatializedRadiusEnd=110.f;
            Channel->SetAttenuationOverrides(Settings);
        }
        Channel->SetSound(Sound);
        Channel->SetVolumeMultiplier(.001f);
        Channel->RegisterComponent();
        Clips[Id] = Channel;
        if (Id < int(Cue::Cannon)) Channel->Play();
    }
}

void Soundscape::Play(Cue Id, float Gain, float Pitch)
{
    if (Quiet) return;
    auto* Clip = Clips[int(Id)];
    Clip->SetVolumeMultiplier(Gain);
    Clip->SetPitchMultiplier(Pitch);
    Clip->Play();
}

void Soundscape::Mute(bool Value)
{
    if (Value == Quiet) return;
    Quiet = Value;
    if (Value) for (auto& A : arrivals) A.delay=0.;
    for (UAudioComponent* Channel : Clips)
        if (Channel) Channel->SetPaused(Value);
}

void Soundscape::Reset()
{
    for (auto& A : arrivals) A.delay=0.;
    shots=impacts=bursts=bowShots=coaxShots=steelShots=0;
    SirenPlaying=false;
    BurningVehicle=-1;
    CaseDelay = BurstDelay = ImpactGain = CrackDelay = RingTime = 0.;
    DuckTime=0.;
    Outside=false;
    for (int Id=int(Cue::Cannon); Id<int(Cue::Count); ++Id)
        if (Clips[Id]) Clips[Id]->Stop();
}

void Soundscape::Stop()
{
    for (UAudioComponent* Channel : Clips)
        if (Channel) Channel->Stop();
}

void Soundscape::Arrive(const Arrival& A)
{
    if (A.clip==Cue::Blowoff)
    {
        const double Power=Clamp(A.gain);
        DuckTime=std::max(DuckTime,.73*Power);
        RingTime=std::max(RingTime,1.04*Power);
    }
    auto* Clip=Clips[int(A.clip)];
    Clip->SetWorldLocation(Cm(A.at));
    Clip->SetLowPassFilterEnabled(A.cutoff>0.f);
    if (A.cutoff>0.f) Clip->SetLowPassFilterFrequency(A.cutoff);
    Play(A.clip,A.gain,A.pitch);
}

void Soundscape::Schedule(Cue Id,Vec At,double Delay,double Gain,double Pitch,bool Cabin)
{
    if (Quiet || Gain<.012) return;
    // The .30 receivers cycle inside the fighting compartment. The .50
    // and impacts outside the hull sound more muffled through the armor.
    const bool InsideGun=Id>=Cue::Bow1 && Id<=Cue::Steel5;
    const Arrival Sound{Id,At,Delay,float(Gain),float(Pitch),Cabin?(InsideGun?4050.f:2450.f):0.f};
    if (Delay<.012) { Arrive(Sound); return; }
    for (auto& A : arrivals)
        if (A.delay<=0.) { A=Sound; return; }
    // A full MG burst can fill the delay line. Keep the pressure wave.
    if (Id==Cue::Blowoff)
        *std::min_element(std::begin(arrivals),std::end(arrivals),
            [](const Arrival& A,const Arrival& B){return A.gain<B.gain;})=Sound;
}

bool Soundscape::Heavy(const Event& What,Vec Ear,Vec Muzzle,bool Cabin,bool Soil)
{
    const double Range=(What.point-Ear).Length();
    if (What.type==EventType::MachineGun)
    {
        const Mount Gun=FiredFrom(What.amount);
        const bool Roof=Gun==Mount::Roof;
        // Separate voice pools let both .30s fire together without
        // restarting the other gun's mechanical tail on each shot.
        int& Count=Roof?shots:(Gun==Mount::Bow?bowShots:coaxShots);
        const int First=int(Roof?Cue::Fifty1:(Gun==Mount::Bow?Cue::Bow1:Cue::Coax1));
        const double Distance=(Muzzle-Ear).Length();
        const double Pitch=(Roof?1.:Gun==Mount::Bow?.977:1.006)+.022*std::sin(2.47*Count);
        const double Volume=Roof?(Cabin?.43:.76):(Cabin?.59:.575);
        Schedule(Cue(First+Count++%(Roof?6:4)),Muzzle,Distance/343.,
            Volume/(1.+.019*Distance),Pitch,Cabin);
        if ((What.amount&3)==2) Armor(What,Ear,Cabin,(What.point-Muzzle).Length()/870.);
        if ((What.amount&3)==1 && Soil)
            Schedule(Cue(int(Cue::Dirt1)+impacts++%3),What.point,
                (What.point-Muzzle).Length()/870.+Range/343.,
                (Cabin?.21:.55)*(Roof?1.:.81)/(1.+.046*Range),(Roof?.96:1.07)+.07*std::sin(1.35*Count),Cabin);
        return true;
    }
    if (What.type==EventType::Blast && Explosive(Burst(What.amount)))
    {
        const bool Air=What.amount==int(Burst::AirBomb);
        const double Power=(Air?1.15:.98)*(Cabin && Range<5.?.36:Cabin?.78:1.);
        const double Tone=(Air?.78:What.amount==int(Burst::Mine)?.9:1.)+.036*std::sin(2.11*bursts);
        Schedule(Cue(int(Cue::HE1)+bursts++%3),What.point,Range/343.,Power/(1.+Range*.009),Tone,Cabin);
        return true;
    }
    return false;
}

void Soundscape::Armor(const Event& What,Vec Ear,bool Cabin,double Flight)
{
    const bool Belt=What.type==EventType::MachineGun;
    if (!Belt && !OnSteel(What.amount)) return;
    const SmallArm Weapon=Belt ? (FiredFrom(What.amount)==Mount::Roof?SmallArm::Browning50:SmallArm::Browning30) :
        ImpactWeapon(What.amount);
    const bool Light=Weapon<SmallArm::Rifle, HeavyRound=Weapon==SmallArm::Browning50;
    const int Strike=steelShots++;
    const bool Hull=Cabin && !Belt;
    const double Range=Hull?0.:(What.point-Ear).Length();
    const double Gain=Hull?1.:(Cabin?.49:.78)/(1.+Range*.053);
    const double Delay=Flight+Range/343.;
    const double Pitch=1.+.057*std::sin(Strike*9.1+What.point.z);
    // Rotate the ringing voices so an automatic burst leaves the previous
    // impact ringing. A heavier hit also transmits a dull knock into the hull.
    Schedule(Cue(int(Cue::Steel1)+Strike%3),What.point,Delay,
        Gain*(Light?.34:HeavyRound?.52:.47),Pitch*(Light?1.11:HeavyRound?.84:.99),Cabin);
    if (!Light)
        Schedule(Cue(int(Cue::Steel4)+Strike%2),What.point,Delay,
            Gain*(HeavyRound?.53:Weapon==SmallArm::Rifle?.26:.35),Pitch*(HeavyRound?.88:1.16),Cabin);
}

void Soundscape::OnEvent(const Sherman& Tank, const Event& What, bool Inside)
{
    if (Quiet) return;
    switch (What.type)
    {
        case EventType::Shot:
            Play(Cue::Cannon,.94f,.95f);
            CaseDelay = .37;
            break;
        case EventType::EnemyShot:
            Play(Cue::Impact,float(Clamp(1.-(What.point-Tank.hull.position).Length()/125.,.16,.57)),.54f);
            break;
        case EventType::Hatch: Play(Cue::Clank,.37f,What.amount?.75f:.54f); break;
        case EventType::Mount: Play(Cue::Clank,.28f,What.amount==2?1.24f:.84f); break;
        case EventType::Belt: Play(What.amount?Cue::Clank:Cue::Reload,.44f,.94f); break;
        case EventType::SmallArms:
            Armor(What,Tank.hull.position,Inside);
            Play(Cue::Rifle,Inside?.17f:.315f,float(1.72+.15*std::sin(What.point.z*17.))); break;
        case EventType::CommanderLost: Play(Cue::Case,.48f,.64f); break;
        case EventType::Glance: Play(Cue::Clank,.45f,1.22f); break;
        case EventType::Deflect:
        case EventType::Wounded:
        case EventType::CrewLost:
        {
            const bool Bounce=What.type==EventType::Deflect;
            const float Pitch=float(1.+.055*std::sin(What.point.z*23.+What.direction));
            Play(Bounce?Cue::Ring:Cue::Crash,Inside?1.22f:.53f,Pitch);
            Play(Cue::Impact,Inside?.46f:.81f,Bounce?.92f:.72f);
            if (Inside) RingTime=.83;
            break;
        }
        case EventType::Swap: Play(Cue::Clank,.34f,.74f); break;
        case EventType::Repaired: Play(Cue::Clank,.22f,1.14f); break;
        case EventType::Blast:
        {
            const double Range = (What.point-Tank.hull.position).Length();
            if (What.amount==int(Burst::InfantryAP))
            {
                Play(Cue::Impact,float(Clamp(.45-Range*.004,.08,.39)),.89f);
                break;
            }
            // A nearby hull strike already has a dry, immediate impact. Keep
            // the exterior boom below the loose steel rattling in the cabin.
            ImpactGain = Clamp(1.-Range/205.,.17,.85)*(Inside && Range<5. && What.index>=0 ? .29 : 1.);
            BurstDelay = std::max(.017,Range/343.);
            break;
        }
        case EventType::Load: Play(Cue::Reload,.54f); break;
        case EventType::Clutch: Play(Cue::Clank,.072f,.62f); break;
        case EventType::Strike: Play(Cue::Impact,.37f,.71f); break;
        case EventType::Crack:
            if (CrackDelay <= 0. && (What.point-Tank.hull.position).FlatSq() < 128.)
            {
                Play(Cue::Wood,.43f,.92f);
                CrackDelay = .55;
            }
            break;
        default: break;
    }
}

void Soundscape::Listen(bool Infantry,Vec Eyes)
{
    if (!Infantry && Outside)
    {
        Clips[int(Cue::EngineWorld)]->Stop();
        Clips[int(Cue::TracksWorld)]->Stop();
    }
    Outside=Infantry;
    Position=Eyes;
}

void Soundscape::Walk(int StepNumber,double Speed,Vec At,double Distance)
{
    if (Quiet || Distance>22.) return;
    const bool Far=Distance>.01;
    const Cue Sound=Cue(int(Far?Cue::DistantStep1:Cue::Step1)+StepNumber%3);
    if (Far) Clips[int(Sound)]->SetWorldLocation(Cm(At));
    const double Strength=Clamp(.05+Speed*.092,.08,.54)*(Far?.54*Clamp(1.-Distance/22.):1.);
    Play(Sound,float(Strength),float(.91+.053*std::sin(StepNumber*7.62)+.036*Speed));
}

void Soundscape::Dive(double Age,bool Interior)
{
    auto* Clip=Clips[int(Cue::Siren)];
    if (Age<0. || Age>=8.3)
    {
        if (SirenPlaying) Clip->Stop();
        SirenPlaying=false;
        return;
    }
    Clip->SetVolumeMultiplier(Interior?.49f:.63f);
    if (Quiet || SirenPlaying) return;
    Clip->Play(float(Age));
    SirenPlaying=true;
}

void Soundscape::NearMiss(double Strength)
{
    if (Quiet || CrackDelay>0.) return;
    Play(Cue::Wood,float(.24+.45*Strength),float(1.58+.34*Strength));
    CrackDelay=.17;
    DuckTime=std::max(DuckTime,.19*Strength);
}

void Soundscape::OnFootEvent(const Sherman& Tank,const Event& What,Vec Ear,Vec Source,bool OwnShot,bool SMG)
{
    if (Quiet) return;
    const double Range=(Source-Ear).Length();
    const float Falloff=float(1./(1.+.019*Range));
    if (What.type==EventType::SmallArms)
    {
        Armor(What,Ear,false);
        if (SMG)
        {
            if (!OwnShot) Clips[int(Cue::MP40Far)]->SetWorldLocation(Cm(Source));
            Play(OwnShot?Cue::MP40:Cue::MP40Far,OwnShot?.93f:.72f*Falloff,
                float(1.+.042*std::sin(Tank.hull.rpm+What.direction*83.)));
            if (OwnShot) DuckTime=.19;
            return;
        }
        const bool Rifle=What.index<3;
        const float Pitch=float((Rifle?1.:What.index==5?1.33:1.21)+.021*std::sin(What.direction*43.));
        if (OwnShot)
        {
            // Keep the immediate report centred even if the replicated
            // muzzle trails a fast head turn. The bolt cycles underneath.
            Play(Cue::RifleNear,Rifle?.98f:.78f,Pitch);
            if (Rifle) Play(Cue::Cycle,.34f);
            DuckTime=Rifle?.32:.17;
        }
        else
        {
            Clips[int(Cue::RifleFar)]->SetWorldLocation(Cm(Source));
            Play(Cue::RifleFar,.76f*Falloff,Pitch*.966f);
        }
    }
    else if (What.type==EventType::EnemyShot || What.type==EventType::Shot)
    {
        if (OwnShot)
        {
            Play(Cue::GunNear,1.f,What.index<3?1.19f:1.07f);
            Play(Cue::RifleNear,.61f,What.index<3?.83f:.73f);
            DuckTime=.42;
            return;
        }
        Clips[int(Cue::Report)]->SetWorldLocation(Cm(Source));
        Play(Cue::Report,.98f*Falloff,What.type==EventType::Shot?.86f:What.index<3?1.32f:.96f);
    }
    else if (What.type==EventType::Blast)
    {
        ImpactGain=Clamp(1.-(What.point-Ear).Length()/186.,.085,.96);
        BurstDelay=std::max(.017,(What.point-Ear).Length()/343.);
    }
    else if (What.type==EventType::Crack && CrackDelay<=0. && (What.point-Ear).Length()<11.)
    {
        Play(Cue::Wood,.42f,.89f);
        CrackDelay=.38;
    }
    else if (What.type==EventType::CrewLost)
    {
        Play(Cue::Crash,.71f*Falloff,.73f);
    }
    else if ((What.type==EventType::Deflect || What.type==EventType::Wounded) &&
        (Tank.hull.position-Ear).Length()<71.) Play(Cue::Clank,.62f*Falloff,.66f);
}

void Soundscape::Update(const Sherman& Tank, bool Inside, double Delta,bool Wreck,
    std::span<const Art::Cookoff> Fires,bool Slow)
{
    if (Quiet)
    {
        // Muting during a shot must not queue the casing or impact indefinitely.
        CaseDelay = BurstDelay = RingTime = DuckTime = 0.;
        return;
    }
    for (auto& A : arrivals)
        if (A.delay>0. && (A.delay-=Delta)<=0.) Arrive(A);
    RingTime=std::max(0.,RingTime-Delta);
    DuckTime=std::max(0.,DuckTime-Delta);
    // The animation owns the clock, including slow motion. Use distinct
    // voices so the sharp follow-up never cuts off a pressure wave's tail.
    const Vec Ear=Outside?Position:Tank.hull.position;
    double Nearest=100.;
    int Source=-1;
    for (size_t Index=0;Index<Fires.size();++Index)
    {
        const auto& Fire=Fires[Index];
        if (!Fire.Active()) continue;
        const double Distance=(Fire.roof.p-Ear).Length();
        if (Fire.age>=Fire.charges.front().time+Distance/343. && Distance<Nearest)
        {
            Nearest=Distance;
            Source=int(Index);
        }
        if (Fire.flight.Landed(Fire.previous,Fire.age))
        {
            const auto At=Fire.flight.strike;
            const double Range=(At-Ear).Length();
            const double Delay=std::max(0.,Range/343.-(Fire.age-Fire.flight.landing));
            const double Gain=(Inside?.53:.89)/(1.+Range*.022);
            const double Speed=Slow?.88:1.;
            Schedule(Cue::Crash,At,Delay,.88*Gain,Speed*.65,Inside);
            Schedule(Cue::Dirt2,At,Delay+.019,Gain,Speed*.64,Inside);
            Schedule(Cue::Clank,At,Delay+.165,.66*Gain,Speed*.69,Inside);
        }
        for (size_t I=0;I<Fire.charges.size();++I)
        {
            const auto C=Fire.charges[I];
            if (!Fire.Fired(C)) continue;
            const auto At=Fire.sources[I].p;
            const double Range=(At-Ear).Length();
            const double Delay=std::max(0.,Range/343.-(Fire.age-C.time));
            const double Gain=(Inside?.61:.91)*C.power/(1.+Range*.025);
            const double Speed=Slow?.86:1.;
            if (C.time==Art::TurretFlight::Release && Fire.flight.seed)
            {
                // The pressure wave and the first rip of steel are one transient.
                // Leave space for it instead of stacking a second HE peak on top.
                Schedule(Cue::Blowoff,At,Delay,(Inside?1.59:2.04)/(1.+Range*.012),Slow?.92:1.,Inside);
                continue;
            }
            if (I==0) Schedule(Cue::CookoffLid,At,Delay,.68*Gain,Speed*.79,Inside);
            if (C.power>.72)
                Schedule(I==0?Cue::Cookoff:Cue::CookoffBlast,At,Delay,Gain,Speed*(I==0?.91:.83),Inside);
            else
                Schedule(C.side?Cue::CookoffCrack:Cue::CookoffSnap,At,Delay,Gain*.94,
                    Speed*(.78+.31*(1.-C.power)),Inside);
        }
    }
    // Keep one continuous flame bed at the closest wreck. Seek to its
    // current age after a replay, so returning never repeats the ignition.
    auto* Bed=Clips[int(Cue::Cookfire)];
    if (Source!=BurningVehicle && BurningVehicle>=0) Bed->Stop();
    if (Source>=0)
    {
        const auto& Fire=Fires[Source];
        Bed->SetWorldLocation(Cm(Fire.roof.p));
        Bed->SetVolumeMultiplier(float((Inside?.37:.77)*(1.-Smooth(68.,100.,Nearest))/(1.+.042*Nearest)));
        Bed->SetLowPassFilterEnabled(Inside);
        if (Inside) Bed->SetLowPassFilterFrequency(1920.f);
        if (Source!=BurningVehicle)
        {
            Bed->SetPitchMultiplier(Slow?.75f:1.f);
            Bed->Play(float(Fire.age-Fire.charges.front().time-Nearest/343.));
        }
    }
    BurningVehicle=Source;
    const auto& H = Tank.hull;
    const double Power = Clamp((H.rpm-620.)/1780.);
    const double Motion = Clamp(std::abs(H.speed)/6.+std::abs(H.yawRate)*.48);
    const auto Layer = [&](Cue Name, double Gain, double Pitch, float Cutoff) {
        auto* Channel = Clips[int(Name)];
        const double Duck=Inside ? 1.-.61*Smooth(0.,.73,RingTime) : 1.-.61*Smooth(0.,.24,DuckTime);
        if (Wreck && Name!=Cue::Birds && Name!=Cue::Breeze) Gain=0.;
        Channel->SetVolumeMultiplier(float(std::max(.001,Gain*Duck)));
        Channel->SetPitchMultiplier(float(Pitch));
        Channel->SetLowPassFilterEnabled(Inside);
        if (Inside) Channel->SetLowPassFilterFrequency(Cutoff);
        if (!Channel->IsPlaying()) Channel->Play();
    };
    if (Outside)
    {
        const double Distance=(H.position-Position).Length();
        const double Weight=Clamp(1.-Distance/165.)/(1.+Distance*.039);
        Clips[int(Cue::EngineWorld)]->SetWorldLocation(Cm(H.position-H.Forward()*1.34));
        Clips[int(Cue::TracksWorld)]->SetWorldLocation(Cm(H.position));
        Layer(Cue::EngineWorld,Weight*(.26+.31*Power),.76+Power*.54,2160.f);
        Layer(Cue::TracksWorld,Weight*.51*std::sqrt(Motion),.58+Motion*.72,2800.f);
    }
    Layer(Cue::Engine,Outside?0.:(Inside?.31:.211)+.147*Power,.76+Power*.54,2160.f);
    Layer(Cue::Tracks,Outside?0.:.38*std::sqrt(Motion),.58+Motion*.72,2800.f);
    Layer(Cue::Servo,Outside?0.:.155*Clamp(std::abs(Tank.gun.traverse)/(.39)),.87,3110.f);
    Layer(Cue::Birds,Inside?.037:.127,1.,2100.f);
    Layer(Cue::Breeze,Inside?.051:.145,.89,1030.f);

    if (CaseDelay > 0. && (CaseDelay-=Delta) <= 0.) Play(Cue::Case,Inside?.43f:.26f);
    if (BurstDelay > 0. && (BurstDelay-=Delta) <= 0.) Play(Cue::Burst,float(ImpactGain)*.83f);
    CrackDelay -= Delta;
}
}
