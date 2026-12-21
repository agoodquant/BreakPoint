#pragma once
#include "CoreMinimal.h"
#include "StrokeExpression.h"
#include "MouthLight.h"

class UProceduralMeshComponent;

// The two fitted athletes use sparse actions in eye-relative centimetres.
// Bind once per equipment change. Nothing here advances the match clock.
struct FFinalistRig
{
    struct FKey
    {
        int32 Index;
        FVector3f Delta,Normal;
    };
    struct FPart
    {
        TArray<FKey> Channels[int(Harbour::FaceAction::Count)];
        TArray<FVector3f> Shift,Slope;
        TBitArray<> Moving;
        bool Read(FArchive& Source,int32 Count);
        void Sample(const Harbour::StrokeExpression& Pose);
    };
    struct FMargin { int32 Index=INDEX_NONE; FVector Rest{}; };
    FMargin Margin[2][Harbour::MouthLight::Columns];
    TArray<FVector2D> Exposure;
    // Two visibility radii on the folding skin. Indices refer to the
    // source head until the face splits off from the skull during bind.
    struct FLidLight {int32 Index; FVector2D Open,ToHalf,ToClosed;};
    TArray<FLidLight> LidLight;
    bool ReadLidLight(FArchive& Source,const uint8* Visibility,int32 Count);
    void ShadeLids(TArray<FVector2D>& Visibility,const Harbour::StrokeExpression& Pose) const;
    FPart Face,Dentition;
    int32 ToothSection=INDEX_NONE;
    TArray<FVector> Rest,Normals,Teeth,Directions;
    bool Ready() const {return ToothSection!=INDEX_NONE;}
    bool Bind(UProceduralMeshComponent* Head,int32 Skin,int32 TeethIndex,const FString& Path);
    void Update(UProceduralMeshComponent* Head,const Harbour::StrokeExpression& Pose);
};
