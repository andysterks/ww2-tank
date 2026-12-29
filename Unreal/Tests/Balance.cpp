// Native, deterministic matches using the production simulation. No test
// drives a pawn after the briefing or patches combat, perception or terrain.
#include "Squad/Squad.h"
#include <charconv>
#include <cstdio>
#include <string_view>

using namespace Patrol;
using namespace Patrol::Ambush;

namespace
{
int Positive(std::string_view text)
{
    int number=0;
    const auto end=text.data()+text.size();
    const auto parsed=std::from_chars(text.data(),end,number);
    return parsed.ec==std::errc{} && parsed.ptr==end && number>0 && number<=1000000 ? number : 0;
}

bool Run(int seed,int role)
{
    Field world;
    world.Generate();
    Sherman tank;
    Battle battle;
    Match match(world,tank,battle);
    Squad squad(match);
    squad.Start(seed,role);
    squad.SkipBriefing();
    const auto& s=match.state;
    if (s.feet[1].specialty!=Specialty::AntiTank || !s.Deploying()) return false;
    int shots=0, hits=0, seen=0, first=-1, second=-1, third=-1, guns=0;
    int clouds=0, bursts=0, lastCloud=-1, lastBurst=-1;
    int mineHits=0, tracked=-1, wrecked=-1;
    int pakKills=0, unusedKills=0, brakeTicks=0;
    std::array<bool,GunCount> staffed{};
    for (int i=0;!s.Finished() && i<=RoundTicks+DeployTicks;++i)
    {
        squad.Advance({});
        for (int g=0;g<GunCount;++g) staffed[g]=staffed[g] || s.Gunner(g)>=0;
        if (squad.tactic==Tactic::EngageGun) ++brakeTicks;
        if (match.mineStrike) ++mineHits;
        if (tracked<0 && (battle.damage&TrackFault)) tracked=s.ticks;
        if (wrecked<0 && !battle.health) wrecked=int(std::round(RoadAt(tank.hull.position)-StartRoad));
        const auto& clue=squad.smokeSearch;
        if (clue.fired>lastCloud) { ++clouds; lastCloud=clue.fired; }
        if (clue.burst>lastBurst) { ++bursts; lastBurst=clue.burst; }
        for (const auto& e:tank.events)
        {
            if (e.type==EventType::EnemyShot && e.index>=FirstGun) ++guns;
            if (e.type==EventType::Destroyed && e.index>=FirstGun && e.index<FirstGun+GunCount)
            {
                ++pakKills;
                if (!staffed[e.index-FirstGun]) ++unusedKills;
            }
            if (e.index<0 || e.index>=DefenderCount) continue;
            if (e.type==EventType::EnemyShot)
            {
                if (++shots==1)
                {
                    first=s.ticks;
                    seen=squad.contacts[e.index].identified;
                }
                else if (shots==2) second=s.ticks;
                else third=s.ticks;
            }
            if (e.type==EventType::Blast && e.amount==int(Burst::Armor)) ++hits;
        }
    }
    if (!s.Finished() || shots>RocketCount || hits>shots) return false;
    const char* idle=role==Squad::AllComputer?"none":role==2?"commander":role==-2?"engineer":"scout";
    std::printf("%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,", seed,idle,int(s.result),
        s.ticks,battle.health,shots,hits,first,second,third,seen,int(battle.units[1].Up()),guns,int(world.crater.active),clouds,bursts);
    std::printf("%d,%d,%d,%.2f,%.2f,%d,%d,%d\n",mineHits,tracked,wrecked,
        battle.units[FirstGun].road,battle.units[FirstGun+1].road,pakKills,unusedKills,brakeTicks);
    std::fflush(stdout);
    return true;
}
}

int main(int argc,char** argv)
{
    const int first=argc>1?Positive(argv[1]):1, count=argc>2?Positive(argv[2]):120;
    const std::string_view mode=argc>3?argv[3]:"full";
    if (!first || !count || argc>4 || (mode!="full" && mode!="idle" && mode!="all"))
    {
        std::fprintf(stderr,"Usage: Balance.exe [first seed] [layout count] [full|idle|all]\n");
        return 2;
    }
    std::puts("seed,idle,result,ticks,hull,shots,hits,first,second,third,seen,ottoAlive,pak,air,clouds,bursts,"
        "mineHits,trackTick,wreckMetres,firstGun,secondGun,pakKills,unusedKills,brakeTicks");
    for (int seed=first;seed<first+count;++seed)
        for (int role:{Squad::AllComputer,-2,-3,2})
        {
            if (role==Squad::AllComputer ? mode=="idle" : mode=="full") continue;
            if (Run(seed,role)) continue;
            std::fprintf(stderr,"Invalid result at seed %d, role %d\n",seed,role);
            return 1;
        }
    return 0;
}
