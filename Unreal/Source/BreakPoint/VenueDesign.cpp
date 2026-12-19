#include "VenueDesign.h"
#include "HarbourCourt.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
constexpr uint32 PaintTable[][3]={
    // Wall, joints, kick plate and lower reveal.
    {0x10243b,0x223733,0x103523},{0x192f4a,0x203432,0x163527},
    {0x0a182b,0x182925,0x08281c},{0x325774,0x4a5851,0x1b5738},
    {0x4de0bd,0xd1c3aa,0xe1dcac},{0x2f556b,0xb07652,0x204d33},
    {0xe6e5df,0xe1bc92,0xe9e2cd},
    // Seats, stand facings and sun umbrellas.
    {0x235179,0x9b8d7e,0x2a503f},{0x184367,0xb4ae9b,0x244436},
    {0x24537c,0xc7bda7,0x214634},{0x21567c,0xc0b096,0x305543},
    {0x1d425d,0x91887b,0x274632},{0x37475a,0x938679,0x475344},
    {0x3c4957,0x938778,0x485e4a},{0x14455e,0xa49a80,0xebe2c4},
    {0x153c56,0x204336,0x204f39},{0x547384,0x946a4e,0x547062}
};

FLinearColor SRGB(uint32 C)
{
    return FLinearColor::FromSRGBColor(FColor(uint8(C>>16),uint8(C>>8),uint8(C)));
}

void Assemble(FClubGeometry& Out,Harbour::Vec C,const std::vector<Harbour::Vec>& P,const std::vector<int32_t>& T)
{
    int32 Start=Out.Points.Num();
    Out.Points.Reserve(Start+int32(P.size()));
    const FColor Color=FLinearColor(FMath::Sqrt(C.x),FMath::Sqrt(C.y),FMath::Sqrt(C.z)).ToFColor(false);
    Out.Normals.AddZeroed(int32(P.size()));
    for (const auto& V:P)
    {
        Out.Points.Emplace(100.*V.y,100.*V.x,100.*V.z);
        Out.Colors.Add(Color);
    }
    for (size_t K=0;K<T.size();K+=3)
    {
        const int32 A=Start+T[K],B=Start+T[K+1],D=Start+T[K+2];
        auto N=FVector::CrossProduct(Out.Points[D]-Out.Points[A],Out.Points[B]-Out.Points[A]);
        Out.Normals[A]+=N;
        Out.Normals[B]+=N;
        Out.Normals[D]+=N;
        Out.Faces.Append({A,B,D});
    }
    for (int32 I=Start;I<Out.Normals.Num();++I) Out.Normals[I].Normalize();
}
}

const TCHAR* FVenueDesign::Name(int32 Surface)
{
    const TCHAR* Titles[]={TEXT("Harbour Club"),TEXT("Solana"),TEXT("Westmere")};
    return Titles[FMath::Clamp(Surface,0,2)];
}

void FVenueDesign::Bind(int32 Part,const FLinearColor& Tint)
{
    const FColor Base=Tint.ToFColor(true);
    const uint32 RGB=(uint32(Base.R)<<16)|(uint32(Base.G)<<8)|Base.B;
    for (const auto& Palette:PaintTable)
    {
        if (Palette[0]!=RGB) continue;
        Slots.Add({Part,{Tint,SRGB(Palette[1]),SRGB(Palette[2])}});
        return;
    }
}

void FVenueDesign::Build(UProceduralMeshComponent* Arena)
{
    auto* Finish=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_Masonry.M_Masonry"));
    if (!Finish) return;
    const TCHAR* Files[]={TEXT("Harbour.bin"),TEXT("Solana.bin"),TEXT("Westmere.bin")};
    for (int32 Id=0;Id<3;++Id)
    {
        const auto File=FPaths::Combine(FPaths::ProjectContentDir(),TEXT("Match"),Files[Id]);
        TArray<uint8> Data;
        FClubGeometry Batch;
        if (!FFileHelper::LoadFileToArray(Data,*File) || !Harbour::LoadClub({Data.GetData(),size_t(Data.Num())},
            [&](int32,Harbour::Vec Color,const auto& Points,const auto& Faces)
            { Assemble(Batch,Color,Points,Faces); }))
        {
            UE_LOG(LogTemp,Error,TEXT("BREAKPOINT_VENUE Missing or incomplete %s"),Files[Id]);
            continue;
        }
        Surrounds[Id]=Arena->GetNumSections();
        Arena->CreateMeshSection(Surrounds[Id],Batch.Points,Batch.Faces,Batch.Normals,
            TArray<FVector2D>(),Batch.Colors,TArray<FProcMeshTangent>(),false);
        Arena->SetMaterial(Surrounds[Id],Finish);
        Arena->SetMeshSectionVisible(Surrounds[Id],false);
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_VENUE %s faces=%d slots=%d"),
               Name(Id),Batch.Faces.Num()/3,Slots.Num());
    }
}

void FVenueDesign::Select(UProceduralMeshComponent* Arena,int32 Surface)
{
    for (int32 I=0;I<3;++I)
        if (Surrounds[I]!=INDEX_NONE)
            Arena->SetMeshSectionVisible(Surrounds[I],Surface==I);
    for (auto& S:Slots)
    {
        if (auto* Paint=Cast<UMaterialInstanceDynamic>(Arena->GetMaterial(S.Part)))
            Paint->SetVectorParameterValue(TEXT("Color"),S.Tints[FMath::Clamp(Surface,0,2)]);
    }
}

bool FVenueDesign::Complete() const
{
    return Surrounds[0]>=0 && Surrounds[1]>=0 && Surrounds[2]>=0 && Slots.Num()>=15;
}
