#pragma once
#include "Art/ShermanArt.h"
#include "Simulation/Battle.h"

namespace Patrol::Art
{
enum class Layer { Hull, Turret, Barrel, Disc, Link, Commander, Loader, Leg, BurntHull, BurntTurret, BurntLid, BurntBarrel,
    Scout, Binoculars, Tanker, Captain, Mechanic, ProneLauncher, ProneRifle, PronePistol, ProneThompson,
    ProneScout, ProneBinoculars,
    CrawlLeg, KneelingFront, KneelingRear, Count };
constexpr int EnemyParts=int(Layer::Count);
using Formation=std::array<std::vector<Pose>,EnemyParts>;
Mesh EnemyShape(Patrol::Unit kind, Layer piece);
Mesh WreckSteel(Patrol::Unit kind,bool barrel);
Mesh TankerPart(Layer piece);
void Assemble(const Enemy& unit, Formation& parts,bool includePeople=true);
}
