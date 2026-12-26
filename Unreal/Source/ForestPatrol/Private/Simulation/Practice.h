#pragma once
#include "Ambush.h"

namespace Patrol::Ambush
{
// An offline drill. Match still owns all weapons, exposure, damage and
// movement. Only the starting distance and simulated crew inputs differ.
struct Practice
{
    static constexpr int Defender=1, Observer=2;
    Match match;
    uint32_t seed=0;
    bool hold=false;
    int next=0, crewRole=-1;

    Practice(Field& land,Sherman& tank,Battle& war) : match(land,tank,war) {}
    void Start(uint32_t layout,int role=-1);
    void Advance(const Input& movement,const Orders& orders={});
};
}
