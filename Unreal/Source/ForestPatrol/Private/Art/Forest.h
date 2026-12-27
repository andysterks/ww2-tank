#pragma once

#include "Art/Form.h"

namespace Patrol::Art
{
constexpr int TileWidth = 24;
constexpr int TileCols = 13, TileRows = 8;

enum class SurfaceType { Paint, Floor, Bark, Needles, Leaves, Grass, Smoke, Flash, Solid, Count };
struct Feature
{
    Mesh hard;
    Mesh foliage;
    SurfaceType leafType = SurfaceType::Leaves;
};

Mesh Terrain(int col, int row,const Crater& crater={});
Feature Scenery(Kind kind, int variant);
Mesh Wires(const Field& field);
Mesh GrassTuft(int variant);
Mesh FlowerPatch(int variant);
Mesh Pebbles(int variant);
void CoverPositions(std::vector<Vec>& grass, std::vector<Vec>& flowers, std::vector<Vec>& stones);
}
