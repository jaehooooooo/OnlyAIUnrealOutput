#pragma once
#include "CoreMinimal.h"

// Normalized projector coordinates of the 4000 x 2250 gate at (0,250) in the room photo.
namespace CornerLayout
{
    inline TArray<FVector2D> Print()
    {
        return {{.1521,.3262},{.4631,.3673},{.4642,.7530},{.1551,.8028}};
    }

    // Top left, top seam, top right, bottom left, bottom seam, bottom right.
    inline TArray<FVector2D> Walls()
    {
        return {{.525,.035},{.7797,.0725},{.984,.024},
                {.527,.972},{.7764,.936},{.984,.974}};
    }
}
