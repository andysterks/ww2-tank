// One WebAssembly instance per hosted Sherman. The web server only owns
// connections, clocks and invitations. The game owns all combat and seats.
#include "Channel.h"

namespace
{
using namespace Patrol;
Field land;
Sherman tank;
Battle war;
Crew team;
Controls controls;
Ambush::Match match(land,tank,war);
bool ambush=false;
double clockNow=0.;
uint32_t serial=0;
std::array<uint8_t,Channel::MaxFrame> packet;
std::vector<Event> effects;
size_t nextEffect=0;

int commander()
{
    for (int i=0;i<3;++i) if (team.Can(i,Seat::Commander)) return i;
    return -1;
}
void collect()
{
    for (const auto& effect:tank.events) if (effects.size()<128) effects.push_back(effect);
    tank.events.clear();
}
void reset()
{
    war.Start(land,tank,team.mission);
    effects.clear();
    nextEffect=0;
    controls.Reset(tank);
}
void roster(int previous)
{
    if (previous!=commander())
    {
        war.TakeCover(tank);
        collect();
    }
    controls.Reset(tank);
}
}

#define ROOM(NAME) extern "C" __attribute__((export_name(#NAME)))
ROOM(version) int version() { return Snapshot::Version; }
ROOM(address) uint8_t* address() { return packet.data(); }
ROOM(init) uint32_t init(int mode,uint32_t seed,int previousLayout,int steel)
{
    // One simulation per room. The Store and launcher may update on
    // different dates, so keep the older road and movement together.
    GroundTravel=previousLayout ? TravelRules{0.,3.24,5.16,1.92,.87,14.,14.,14.} : TravelRules{};
    GroundTravel.turretImpacts=steel!=0;
    GroundTravel.legacyAmbush=mode==1;
    GroundTravel.timberGates=mode==1 || mode==2;
    land.Generate();
    ambush=mode!=0;
    if (ambush) match.Init(seed);
    else reset();
    return land.LayoutId();
}
ROOM(join) int join(int steel)
{
    // An older Patrol build cannot represent an already fallen repairer.
    // Never change a rule on a rejected join or re-arm it on a disconnect.
    if (!steel && war.DriverLost()) return -3;
    if (ambush)
    {
        const int slot=match.state.active ? -2 : match.Join();
        if (slot>=0 && !steel) GroundTravel.turretImpacts=false;
        return slot;
    }
    const int before=commander();
    const int slot=team.Join();
    if (slot>=0)
    {
        if (!steel) GroundTravel.turretImpacts=false;
        roster(before);
    }
    return slot;
}
ROOM(leave) int leave(int slot)
{
    if (ambush)
    {
        match.Depart(slot);
        collect();
        return -1;
    }
    const int before=commander();
    const int promoted=team.Depart(slot);
    roster(promoted==before ? 0 : before==0 && promoted>0 ? -1 : before);
    return promoted;
}
ROOM(receive) int receive(int slot, int length)
{
    if (length!=Channel::MotionSize && length!=Channel::OrderSize && length!=Channel::FootMotionSize) return -1;
    Channel::Input in{{packet.data(),size_t(length)}};
    const int type=in.Byte();
    const uint16_t revision=in.Short();
    if (ambush)
    {
        if (slot<0 || slot>=Ambush::Capacity || !match.state.people[slot].Present()) return -1;
        if (type==Channel::FootMotion)
        {
            Ambush::Input command;
            if (!in.FootPacket(command)) return -1;
            match.Move(slot,revision,command);
        }
        else if (type==Channel::Motion)
        {
            Orders command;
            if (!in.Sample(command)) return -1;
            match.Sample(slot,revision,command);
        }
        else
        {
            const Action action=Action(in.Byte());
            const Vec data=in.Point();
            if (type!=Channel::Order || !in.Done() || action>Action::Salvage) return -1;
            const bool publish=match.Command(slot,revision,action,data);
            collect();
            return publish;
        }
        return 0;
    }
    if (slot<0 || slot>2 || team.seats[slot]<0) return -1;
    if (revision!=team.revision) return 0;
    if (type==Channel::Motion)
    {
        Orders cmd;
        if (!in.Sample(cmd)) return -1;
        controls.Sample(team,slot,revision,cmd,clockNow);
        return 0;
    }
    const Action action=Action(in.Byte());
    const Vec data=in.Point();
    if (type!=Channel::Order || !in.Done() || (action>Action::Mount && action!=Action::Dismount)) return -1;
    const int before=commander();
    const uint16_t round=team.round;
    if (team.LobbyAction(slot,action,int(data.x)))
    {
        if (round!=team.round) reset();
        else if (revision!=team.revision) roster(before);
        return 1;
    }
    if (!team.underway || war.Finished()) return 0;
    if (action==Action::Dismount && revision==team.revision && team.Can(slot,Seat::Driver))
    {
        war.Service(land,tank);
        return 0;
    }
    if (!controls.Trigger(team,slot,revision,action,tank) && team.Can(slot,Seat::Commander))
    {
        CommanderOrder(war,land,tank,action,data);
        collect();
    }
    return 0;
}
ROOM(tick) int tick(int steps)
{
    if (ambush)
    {
        for (int i=0;i<std::min(steps,10) && match.state.active && !match.state.Finished();++i)
        {
            match.Advance();
            collect();
        }
        return match.state.active && !match.state.Finished();
    }
    for (int i=0;i<std::min(steps,10) && team.underway && !war.Finished();++i)
    {
        clockNow+=Step;
        tank.Tick(land,controls.Consume(team,tank,clockNow),&war);
        collect();
    }
    return team.underway && !war.Finished();
}
ROOM(effect) int effect()
{
    if (nextEffect==effects.size())
    {
        effects.clear();
        nextEffect=0;
        return 0;
    }
    Channel::Output out{packet.data()};
    out.Cue(ambush ? match.state.round : team.round,effects[nextEffect++]);
    return out.size;
}
ROOM(frame) int frame(int slot, int baseline)
{
    if (slot<0 || (ambush ? slot>=Ambush::Capacity || !match.state.people[slot].Present() :
        slot>2 || team.seats[slot]<0)) return 0;
    Snapshot snapshot{team,++serial,tank.hull,tank.gun,war};
    const auto bytes=ambush ? Ambush::Frame{match.state,snapshot}.Encode(slot) : snapshot.Encode(slot);
    if (bytes.empty()) return 0;
    Channel::Output out{packet.data()};
    out.Byte(baseline ? Channel::Baseline : Channel::State);
    out.Short(int(bytes.size()));
    for (uint8_t byte:bytes) out.Byte(byte);
    if (baseline)
        for (int i=0;i<int(land.objects.size());++i)
            if (land.objects[i].broken && land.objects[i].kind!=Kind::Target)
            {
                if (out.size+2>Channel::MaxFrame) return 0;
                out.Short(i);
            }
    return out.size;
}
