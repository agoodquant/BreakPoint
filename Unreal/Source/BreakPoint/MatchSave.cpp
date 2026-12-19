#include "HarbourGameMode.h"
#include "PlayerRecords.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace
{
FString RecordPath(bool Test)
{
    return FPaths::ProjectSavedDir()/(Test?TEXT("TourCheck/Harbour.dat"):TEXT("SaveGames/Harbour.dat"));
}

FString CupPath(bool Test)
{
    return FPaths::ProjectSavedDir()/(Test?TEXT("TourCheck/Cup.dat"):TEXT("SaveGames/Cup.dat"));
}

bool ReadCup(Harbour::CupCheckpoint& Cup,bool Test)
{
    TArray<FString> Lines;
    const FString Path=CupPath(Test);
    const int64 Size=IFileManager::Get().FileSize(*Path);
    if (Size<=0 || Size>12288 || !FFileHelper::LoadFileToStringArray(Lines,*Path)) return false;
    Harbour::CupCheckpoint::Data Values;
    for (const FString& Line:Lines)
    {
        int32 Number=0;
        if (!LexTryParseString(Number,*Line)) return false;
        Values.push_back(Number);
    }
    return Cup.Decode(Values);
}

template<class Record>
bool WriteRecord(const FString& Path,const Record& Values)
{
    TArray<FString> Lines;
    for (int32 V:Values) Lines.Add(FString::FromInt(V));
    IFileManager& Files=IFileManager::Get();
    Files.MakeDirectory(*FPaths::GetPath(Path),true);
    const FString Temp=Path+TEXT(".tmp");
    return FFileHelper::SaveStringArrayToFile(Lines,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) &&
           Files.Move(*Path,*Temp,true,false);
}
}

void AHarbourGameMode::LoadRecords()
{
    if (!bSaveRecords) return;
    TArray<FString> Lines;
    Harbour::PlayerRecords::Data Values{};
    const FString Path=RecordPath(bDiagnosticMode);
    if (IFileManager::Get().FileSize(*Path)<512 &&
        FFileHelper::LoadFileToStringArray(Lines,*Path) &&
        Lines.Num()>0 && Lines.Num()<=int32(Values.size()))
    {
        bool Parsed=true;
        for (int32 I=0;I<Lines.Num();++I) Parsed&=LexTryParseString(Values[I],*Lines[I]);
        if (Parsed && Harbour::PlayerRecords::Matches(Values[0],Lines.Num()))
            Harbour::PlayerRecords::Decode(Tennis,bNight,Values);
    }
    ReadCup(Tennis.SavedCup,bDiagnosticMode);
    Tennis.Load(FMath::RandRange(1,99999999));
}

void AHarbourGameMode::SaveRecords()
{
    if (!bSaveRecords) return;
    if (!WriteRecord(RecordPath(bDiagnosticMode),Harbour::PlayerRecords::Encode(Tennis,Tennis.InFinal()?bPriorNight:bNight)))
        UE_LOG(LogTemp,Warning,TEXT("Unable to write local Break Point records"));
    if (LastCupRevision!=Tennis.CupRevision)
    {
        Tennis.SaveError=!WriteRecord(CupPath(bDiagnosticMode),Tennis.SavedCup.Encode());
        if (!Tennis.SaveError) LastCupRevision=Tennis.CupRevision;
        else UE_LOG(LogTemp,Warning,TEXT("Unable to save Harbour Cup progress"));
    }
}
