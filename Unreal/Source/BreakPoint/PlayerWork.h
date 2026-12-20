#pragma once

#include "CoreMinimal.h"
#include "Async/ParallelFor.h"
#include "Misc/CommandLine.h"

// Submit only independent ranges of an already sized vertex buffer.
// Each call joins before the next pass reads/welds those vertices. Mesh
// sections, materials and transforms stay on the game thread.
struct FPlayerWork
{
    static bool Enabled()
    {
        static const bool UseWorkers=FPlatformMisc::NumberOfCores()>=4 &&
            !FParse::Param(FCommandLine::Get(),TEXT("BPSerialPlayers"));
        return UseWorkers;
    }

    template<class Work>
    static void Ranges(int32 Count,int32 Grain,const Work& Run)
    {
        const int32 Groups=FMath::Min(4,Count/Grain);
        if (Groups<2 || !Enabled())
        {
            Run(0,Count);
            return;
        }
        ParallelFor(TEXT("BreakPoint.Player"),Groups,1,[&](int32 Group)
        {
            Run(Group*Count/Groups,(Group+1)*Count/Groups);
        });
    }

    template<class Work>
    static void ForEach(int32 Count,int32 Grain,const Work& Run)
    {
        Ranges(Count,Grain,[&](int32 Begin,int32 End)
        {
            for (int32 I=Begin;I<End;++I) Run(I);
        });
    }
};
