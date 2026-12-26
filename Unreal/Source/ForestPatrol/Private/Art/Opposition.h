#pragma once
#include "Art/ShermanArt.h"
#include "Simulation/Battle.h"

namespace Patrol::Art
{
enum class Layer { Hull, Turret, Barrel, Disc, Link, Commander, Loader, Leg, BurntHull, BurntTurret, Count };
constexpr int EnemyParts=int(Layer::Count);
using Formation=std::array<std::vector<Pose>,EnemyParts>;
Mesh EnemyShape(Patrol::Unit kind, Layer piece);
void Assemble(const Enemy& unit, Formation& parts);
}
