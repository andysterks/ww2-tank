#pragma once

#include "Art/Form.h"

namespace Patrol::Art
{
constexpr int TileWidth = 24;
constexpr int TileCols = 13, TileRows = 8;
// World grid shared by the visible ground and articulated contacts. Each
// square is split from its low X, low Y corner to its high X, high Y corner.
constexpr int TerrainSteps = 3;
inline Vec TerrainVertex(int x,int y,const Crater& crater)
{
    Vec point=Surface(x/double(TerrainSteps),y/double(TerrainSteps));
    point.z+=crater.Offset(point);
    return point;
}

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
