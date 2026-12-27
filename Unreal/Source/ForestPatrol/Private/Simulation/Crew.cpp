#include "Crew.h"

namespace Patrol
{
void CommanderOrder(Battle& war, Field& world, Sherman& tank, Action action, Vec data)
{
    if (!war.commanderAlive || war.Finished()) return;
    if (action==Action::Hatch)
    {
        if (data.x<0.) war.TakeCover(tank);
        else war.ToggleHatch(tank);
    }
    else if (action==Action::Mount) war.ToggleMount(tank);
    else if (action==Action::Clear) war.mark={};
    else if (action==Action::Mark && (!war.mg.Busy() || war.mg.Manned()))
    {
        war.Designate(world,tank,data);
        if (war.mark.time==MarkSeconds)
            tank.events.push_back({EventType::Mark,war.mark.point,war.mark.id});
    }
}

int Crew::Count() const
{
    int n=0;
    for (int seat : seats) n+=seat>=0;
    return n;
}

int Crew::Owner(Seat seat) const
{
    for (int i=0;i<3;++i) if (seats[i]==int(seat)) return i;
    return -1;
}

bool Crew::Can(int slot, Seat seat) const
{
    if (slot<0 || slot>=3 || seats[slot]<0) return false;
    int owner=Owner(seat);
    if (owner<0)
    {
        // An unfilled commander's station falls to the gunner. A commander
        // keeps their own optics if either of the other crew disconnects.
        owner=Owner(seat==Seat::Gunner ? Seat::Driver : Seat::Gunner);
        if (owner<0) owner=0;
    }
    return owner==slot;
}
void Crew::Changed()
{
    ++revision;
    requests.fill(-1);
}

int Crew::Join()
{
    for (int i=1;i<3;++i) if (seats[i]<0)
    {
        for (int role=0;role<3;++role) if (Owner(Seat(role))<0)
        {
            seats[i]=role;
            Changed();
            return i;
        }
    }
    return -1;
}

void Crew::Leave(int slot)
{
    if (slot<=0 || slot>=3 || seats[slot]<0) return;
    seats[slot]=-1;
    Changed();
}

// A hosted room continues when the founder leaves. Keep the promoted
// player's actual job, assigning vacant stations through Can as usual.
int Crew::Depart(int slot)
{
    if (slot!=0) { Leave(slot); return -1; }
    for (int i=1;i<3;++i) if (seats[i]>=0)
    {
        seats[0]=seats[i];
        seats[i]=-1;
        Changed();
        return i;
    }
    return -1;
}

bool Crew::LobbyAction(int slot, Action action, int option)
{
    if (slot<0 || slot>=3 || seats[slot]<0) return false;
    if (action==Action::Lobby && slot==0 && underway)
    {
        underway=false;
        ++round;
        Changed();
        return true;
    }
    if (action==Action::Start && slot==0)
    {
        underway=true;
        ++round;
        Changed();
        return true;
    }
    if (underway) return false;
    if (action==Action::ToggleMission && !slot)
    {
        mission=mission==Mission::Contact ? Mission::Patrol : Mission::Contact;
        ++round;
        Changed();
        return true;
    }
    if (action==Action::ToggleView && !slot)
    {
        view=view==TeamView::Stations ? TeamView::Overhead : TeamView::Stations;
        Changed();
        return true;
    }
    if (action==Action::Decline)
    {
        for (int& who : requests) if (who==slot) who=-1;
        requests[slot]=-1;
        return true;
    }
    if (action!=Action::Choose || option<0 || option>=3 || seats[slot]==option) return false;
    const int other=Owner(Seat(option));
    if (other>=0 && requests[other]!=slot)
    {
        requests[slot]=other;
        return true;
    }
    if (other>=0) seats[other]=seats[slot];
    seats[slot]=option;
    Changed();
    return true;
}

bool Crew::Valid() const
{
    if (seats[0]<0 || (mission!=Mission::Contact && mission!=Mission::Patrol) || view>TeamView::Overhead) return false;
    for (int i=0;i<3;++i)
    {
        if (seats[i]<-1 || seats[i]>2 || requests[i]<-1 || requests[i]>2 || requests[i]==i) return false;
        if (seats[i]>=0 && Owner(Seat(seats[i]))!=i) return false;
        if (requests[i]>=0 && (seats[i]<0 || seats[requests[i]]<0)) return false;
    }
    return true;
}

void Controls::Reset(const Sherman& tank)
{
    received.fill(-2.);
    command={};
    command.shell=tank.gun.round;
    command.gunner={tank.gun.bearing,tank.gun.elevation};
}

void Controls::Sample(const Crew& team, int slot, uint16_t revision, const Orders& input, double time)
{
    if (!team.underway || revision!=team.revision || slot<0 || slot>=3 || team.seats[slot]<0) return;
    if (!input.driver.sight.Valid() || !std::isfinite(input.driver.throttle) || !std::isfinite(input.driver.steer) ||
        !std::isfinite(input.gunner.bearing) || !std::isfinite(input.gunner.elevation) ||
        !std::isfinite(input.spotter.bearing) || !std::isfinite(input.spotter.elevation)) return;
    received[slot]=time;
    if (team.Can(slot,Seat::Driver))
    {
        command.driver={Clamp(input.driver.throttle,-1.,1.),Clamp(input.driver.steer,-1.,1.),input.driver.brake,input.driver.sight};
        command.repair=input.repair;
        command.bow=input.bow;
    }
    if (team.Can(slot,Seat::Gunner))
    {
        command.gunner.bearing=Wrap(input.gunner.bearing);
        command.coax=input.coax;
        command.gunner.elevation=Clamp(input.gunner.elevation,-10.*Deg,25.*Deg);
    }
    if (team.Can(slot,Seat::Commander))
        command.spotter={Wrap(input.spotter.bearing),Clamp(input.spotter.elevation,MGDepression,MGElevation),input.spotter.fire};
}

bool Controls::Trigger(const Crew& team, int slot, uint16_t revision, Action action, const Sherman& tank)
{
    if (!team.underway || revision!=team.revision || !team.Can(slot,Seat::Gunner)) return false;
    if (action==Action::Shoot && tank.gun.reload<=0.) command.gunner.fire=true;
    else if (action==Action::Change) command.shell=tank.gun.round==Shell::AP ? Shell::HE : Shell::AP;
    else return false;
    return true;
}

Orders Controls::Consume(const Crew& team, const Sherman& tank, double time)
{
    for (int i=0;i<3;++i) if (time-received[i]>.45)
    {
        if (team.Can(i,Seat::Driver))
        {
            command.driver={0.,0.,true};
            command.repair=false;
            command.bow=false;
        }
        if (team.Can(i,Seat::Gunner)) { command.gunner={tank.gun.bearing,tank.gun.elevation}; command.coax=false; }
        if (team.Can(i,Seat::Commander)) command.spotter.fire=false;
    }
    const Orders result=command;
    command.gunner.fire=false;
    return result;
}
}
