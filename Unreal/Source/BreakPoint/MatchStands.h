#pragma once
#include "CoreMinimal.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

template<class Rack>
void LoadMatchStands(Rack& Target)
{
    TArray<uint8> Pcm;
    if (FFileHelper::LoadFileToArray(Pcm,*(FPaths::ProjectContentDir()/TEXT("Match/Contacts.bin"))) &&
        Target.LoadContacts(Pcm.GetData(),Pcm.Num()))
    {
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_SOUND layered contacts loaded"));
    }
    else
    {
        UE_LOG(LogTemp,Warning,TEXT("BREAKPOINT_SOUND using generated contact effects"));
    }
    Pcm.Reset();
    if (!FFileHelper::LoadFileToArray(Pcm,*(FPaths::ProjectContentDir()/TEXT("Match/Stand.bin"))) ||
        !Target.LoadStands(Pcm.GetData(),Pcm.Num()))
    {
        UE_LOG(LogTemp,Warning,TEXT("BREAKPOINT_STANDS using synthesized audience"));
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_STANDS audience %d frames"),Pcm.Num()/2);
}
