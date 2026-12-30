#pragma once

#include "Simulation/Ambush.h"
#include <deque>

namespace Patrol::Art
{
// Presentation-only snapshots. A client records only what it received, and
// never simulates the battle again or sends recorded input back to its room.
class FinalReplay
{
public:
    enum class Finish { Armor, Infantry, Hatch, Checkpoint, Runner, Hold };
    struct Picture
    {
        double time=0.;
        Chassis hull;
        Weapon gun;
        Battle battle;
        Ambush::State raid;
        Crater crater;
    };
    struct Viewpoint { Vec eye, focus; double fov; };
    struct Moment
    {
        Finish finish=Finish::Armor;
        int shooter=-2, subject=-1; // -1 is the Sherman, -2 means an unseen source.
        double fire=0., impact=0., shoulder=1.;
        Vec point;
        int crushed=-1;
        bool strike=false, gunfire=false, ejected=false;
    };
    struct Cue { double time; Event event; };
    static constexpr double Lead=1.85;
    static constexpr double Capacity=5.4;
    static constexpr double Rate=.75;

    void Reset();
    void Record(const Event& event);
    void Observe(double time,const Sherman& tank,const Battle& war,const Ambush::State* raid,const Crater& pit);
    bool Available() const { return sealed && samples.size()>1 && samples.back().time-samples.front().time>=.60; }
    bool Playing() const { return playing; }
    bool Pending() const { return Available() && !viewed; }
    bool Begin(Field& stage,const Field& live);
    // Advance by elapsed wall time. Return only the effects newly crossed
    // by the playhead, including cues on the final simulation tick.
    std::span<const Cue> Advance(double dt,Field& stage,Picture& picture);
    void Dismiss() { playing=false; viewed=true; }
    double Progress() const { return Clamp((position-start)/std::max(.001,stop-start)); }
    double Position() const { return position; }
    const Moment& Story() const { return moment; }
    Viewpoint Camera(const Picture& picture,const Field& field) const;
    size_t Count() const { return samples.size(); }
private:
    void Direct();
    void Sample(Picture& picture);
    std::deque<Picture> samples;
    std::vector<Cue> events;
    std::vector<Event> pending;
    Moment moment;
    size_t index=0,next=0;
    double start=0.,stop=0.,position=0.;
    bool playing=false,sealed=false,viewed=false;
};
}
