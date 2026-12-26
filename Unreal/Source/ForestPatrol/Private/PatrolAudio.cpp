#include "PatrolAudio.h"
#include "PatrolMode.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"

namespace Patrol::View
{
void Soundscape::Start(APatrolTank& Owner)
{
    const TCHAR* Names[] = {TEXT("medium"),TEXT("tracks"),TEXT("servo"),TEXT("birds"),TEXT("wind"),
        TEXT("gun"),TEXT("impact"),TEXT("explosion"),TEXT("wood"),TEXT("case"),TEXT("reload"),TEXT("bounce"),
        TEXT("crash"),TEXT("ring"),TEXT("impact"),TEXT("gun")};
    static_assert(UE_ARRAY_COUNT(Names)==int(Cue::Count));
    for (int Id=0; Id<int(Cue::Count); ++Id)
    {
        const FString Path = FString::Printf(TEXT("/Game/Patrol/S_%s.S_%s"),Names[Id],Names[Id]);
        USoundWave* Sound = LoadObject<USoundWave>(nullptr,*Path);
        ensureAlwaysMsgf(Sound,TEXT("Missing Forest Patrol sound %s."),*Path);
        auto* Channel = NewObject<UAudioComponent>(&Owner);
        Channel->bAutoActivate = false;
        Channel->bAllowSpatialization = false;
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
    for (UAudioComponent* Channel : Clips)
        if (Channel) Channel->SetPaused(Value);
}

void Soundscape::Reset()
{
    CaseDelay = BurstDelay = ImpactGain = CrackDelay = RingTime = 0.;
    for (int Id=int(Cue::Cannon); Id<int(Cue::Count); ++Id)
        if (Clips[Id]) Clips[Id]->Stop();
}

void Soundscape::Stop()
{
    for (UAudioComponent* Channel : Clips)
        if (Channel) Channel->Stop();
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
        case EventType::MachineGun:
            Play(Cue::Fifty,Inside?.49f:.38f,float(1.86+.092*std::sin(What.point.z*23.)));
            break;
        case EventType::SmallArms:
            Play(Cue::Rifle,.315f,float(1.72+.15*std::sin(What.point.z*17.))); break;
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

void Soundscape::Update(const Sherman& Tank, bool Inside, double Delta)
{
    if (Quiet)
    {
        // Muting during a shot must not queue the casing or impact indefinitely.
        CaseDelay = BurstDelay = RingTime = 0.;
        return;
    }
    RingTime=std::max(0.,RingTime-Delta);
    const auto& H = Tank.hull;
    const double Power = Clamp((H.rpm-620.)/1780.);
    const double Motion = Clamp(std::abs(H.speed)/6.+std::abs(H.yawRate)*.48);
    const auto Layer = [&](Cue Name, double Gain, double Pitch, float Cutoff) {
        auto* Channel = Clips[int(Name)];
        const double Duck=Inside ? 1.-.61*Smooth(0.,.73,RingTime) : 1.;
        Channel->SetVolumeMultiplier(float(std::max(.001,Gain*Duck)));
        Channel->SetPitchMultiplier(float(Pitch));
        Channel->SetLowPassFilterEnabled(Inside);
        if (Inside) Channel->SetLowPassFilterFrequency(Cutoff);
        if (!Channel->IsPlaying()) Channel->Play();
    };
    Layer(Cue::Engine,(Inside?.31:.211)+.147*Power,.76+Power*.54,2160.f);
    Layer(Cue::Tracks,.38*std::sqrt(Motion),.58+Motion*.72,2800.f);
    Layer(Cue::Servo,.155*Clamp(std::abs(Tank.gun.traverse)/(.39)),.87,3110.f);
    Layer(Cue::Birds,Inside?.037:.127,1.,2100.f);
    Layer(Cue::Breeze,Inside?.051:.145,.89,1030.f);

    if (CaseDelay > 0. && (CaseDelay-=Delta) <= 0.) Play(Cue::Case,Inside?.43f:.26f);
    if (BurstDelay > 0. && (BurstDelay-=Delta) <= 0.) Play(Cue::Burst,float(ImpactGain)*.83f);
    CrackDelay -= Delta;
}
}
