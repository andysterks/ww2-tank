#pragma once

#include "CoreMinimal.h"

// Canvas drawing and pointer hit testing share a centred, scaled coordinate
// system. The side panels stay clear of the menu at narrow aspect ratios.
namespace Patrol::Layout
{
constexpr double ButtonY = 205., HalfHeight = 22., HalfWidth = 86.;
inline double ButtonX(int32 Index) { return 186.*(Index-1); }
inline float Scale(int32 Width, int32 Height)
{
    return FMath::Max(.35f,FMath::Min(Width/1400.f,Height/830.f));
}
inline int32 ButtonAt(FVector2D Position, int32 Width, int32 Height)
{
    const auto P = (Position-FVector2D(Width*.5,Height*.5))/Scale(Width,Height);
    if (FMath::Abs(P.Y-ButtonY)>HalfHeight) return INDEX_NONE;
    for (int32 Index=0; Index<3; ++Index)
        if (FMath::Abs(P.X-ButtonX(Index))<=HalfWidth) return Index;
    return INDEX_NONE;
}
}
