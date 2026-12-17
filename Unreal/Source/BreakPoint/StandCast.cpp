#include "StandCast.h"
#include "VenueModel.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

bool FStandFace::FResolution::Read(FArchive& File)
{
    static_assert(sizeof(FSample)==9*sizeof(float));
    if (File.TotalSize()-File.Tell()<8) return false;
    int32 N=0,M=0;
    File << N << M;
    if (N<32 || N>16000 || M<16 || M>24000 ||
        int64(sizeof(FSample))*N+12LL*M>File.TotalSize()-File.Tell()) return false;
    Samples.SetNumUninitialized(N);
    Indices.SetNumUninitialized(3*M);
    File.Serialize(Samples.GetData(),sizeof(FSample)*N);
    File.Serialize(Indices.GetData(),sizeof(int32)*3*M);
    if (File.IsError()) return false;
    for (auto I:Indices) if (I<0 || I>=N) return false;
    for (const auto& P:Samples)
    {
        const double Length=P.NX*P.NX+P.NY*P.NY+P.NZ*P.NZ;
        if (!(FMath::Abs(P.X)<23 && FMath::Abs(P.Y)<23 && FMath::Abs(P.Z)<23 &&
              Length<1.002 && P.Roots>=-.001f && P.Roots<=1.001f && FMath::Abs(P.U)<1.01 && FMath::Abs(P.V)<1.01)) return false;
    }
    return true;
}

bool FStandFace::FGuides::Read(FArchive& File)
{
    static_assert(sizeof(FLock)==24);
    if (File.TotalSize()-File.Tell()<4) return false;
    int32 CountInFile=0;
    File<<CountInFile;
    if (CountInFile<1 || CountInFile>2600 ||
        int64(sizeof(FLock))*CountInFile>File.TotalSize()-File.Tell()) return false;
    Locks.SetNumUninitialized(CountInFile);
    File.Serialize(Locks.GetData(),sizeof(FLock)*CountInFile);
    return !File.IsError();
}

void FStandFace::FGuides::Add(FVenueModel& Model,FVector Origin,double Width,FLinearColor Hair,
                              bool Cap,bool Brow) const
{
    FRandomStream Rng(514);
    for (const FLock& Strand:Locks)
    {
        const FVector Root=Strand.Point(1);
        if (Cap && Root.Z>2.78) continue;
        const FVector Normal=Strand.Point(0).GetSafeNormal();
        const FVector Axis=Strand.Point(3)-Root;
        FVector Across=FVector::CrossProduct(Normal,Axis).GetSafeNormal();
        if (Across.IsNearlyZero()) continue;
        const float Light=Rng.FRandRange(.67f,1.24f);
        const double Thickness=(Brow?.055:.187)*Rng.FRandRange(.71f,1.31f);
        const int32 Offset=Model.Points.Num();
        for (int32 J=0;J<3;++J)
        {
            const float Value=J==0 ? .62f : J==1 ? .98f : 1.16f;
            const FVector Point=Strand.Point(J+1);
            const FVector Anchor=Origin+FVector(Point.X,Point.Y*Width,Point.Z);
            const FVector Edge=Across*(Thickness*(J==2?.068:J==0?.842:1.));
            Model.Point(Anchor-Edge,Normal-Across*.34,Hair*(Value*Light));
            Model.Point(Anchor+Edge,Normal+Across*.29,Hair*(Value*Light*1.12f));
            if (J==0) continue;
            const int32 I=Offset+(J-1)*2;
            // (normal x tangent) x tangent points inwards. UE reads
            // the clockwise surface when viewed from outside the head.
            Model.Triangles.Append({I,I+1,I+2,I+1,I+3,I+2});
        }
    }
}

bool FStandFace::Fit(int32 Index,UMaterialInterface* Base,UObject* Outer)
{
    constexpr const TCHAR* Profiles[]={
        TEXT("Seat00"),TEXT("Seat01"),TEXT("Seat02"),TEXT("Seat03"),
        TEXT("Seat04"),TEXT("Seat05"),TEXT("Seat06"),TEXT("Seat07"),
        TEXT("Home"),TEXT("Visitor"),TEXT("Tour02"),TEXT("Tour03"),
        TEXT("Tour04"),TEXT("Tour05"),TEXT("Tour06"),TEXT("Tour08")};
    static_assert(UE_ARRAY_COUNT(Profiles)==Count);
    if (Index<0 || Index>=Count) return false;
    const FString Name=Profiles[Index];
#if WITH_EDITOR
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("StandCast");
#else
    const FString Folder=FPaths::ProjectContentDir()/TEXT("HarbourPlayers/Athletes");
#endif
    TArray<uint8> Raw;
    if (!FFileHelper::LoadFileToArray(Raw,*(Folder/(Name+TEXT(".head")))) ||
        Raw.Num()<20) return false;
    const bool FullHall=FMemory::Memcmp(Raw.GetData(),"BP03",4)==0;
    if (!FullHall && FMemory::Memcmp(Raw.GetData(),"BP02",4)!=0) return false;
    FMemoryReader Reader(Raw);
    Reader.Seek(4);
    if (!Lower.Read(Reader) || !Official.Read(Reader) || (FullHall && !Balcony.Read(Reader)) ||
        !Haircut.Read(Reader) || !Brows.Read(Reader) || Reader.Tell()!=Raw.Num()) return false;
    const FString Path=FString::Printf(TEXT("/Game/HarbourPlayers/%s_Skin.%s_Skin"),*Name,*Name);
    auto* Portrait=LoadObject<UTexture2D>(nullptr,*Path,nullptr,LOAD_NoWarn);
    if (!Portrait) return false;
    Fabric=UMaterialInstanceDynamic::Create(Base,Outer);
    if (!Fabric) return false;
    Fabric->SetTextureParameterValue(TEXT("Complexion"),Portrait);
    return true;
}

void FStandFace::Append(FVenueModel& Model,FVector Center,bool Near,double Width,FLinearColor Hair,bool Cap,bool Upper) const
{
    const auto& Part=Near ? Official : Upper && !Balcony.Samples.IsEmpty() ? Balcony : Lower;
    const int32 Begin=Model.Points.Num();
    // Width is applied about the eye line, including the separate eye geometry.
    for (const auto& P:Part.Samples)
    {
        const FVector Normal(P.NX,P.NY/Width,P.NZ);
        const float Jaw=.61f+.39f*FMath::SmoothStep(-14.f,-7.f,P.Z);
        const float Mouth=P.X>7.5f && FMath::Abs(P.Y)<2.9f && P.Z>-7.3f && P.Z<-4.7f ?
            .51f+.49f*FMath::SmoothStep(8.5f,10.f,P.X) : 1.f;
        const int32 Id=Model.Point(Center+FVector(P.X,P.Y*Width,P.Z),
            Normal.IsNearlyZero() ? FVector::ForwardVector : Normal,FLinearColor::White*(Jaw*Mouth*1.13f));
        // The face shader multiplies the map. Darken it under the hair
        // using scalp coverage transferred from the original guide roots.
        auto& Vertex=Model.Points[Id];
        const float Density=FMath::SmoothStep(.06f,.89f,P.Roots);
        const FLinearColor RootColor(Hair.R*2.32f,Hair.G*2.49f,Hair.B*2.61f,Vertex.Shade.A);
        Vertex.Shade=FMath::Lerp(Vertex.Shade,RootColor,Density);
        Vertex.Detail={double(P.U)-(Near?2.:3.),P.V};
    }
    for (const auto Index:Part.Indices) Model.Triangles.Add(Begin+Index);
    if (Upper) return;
    if (Near)
    {
        Haircut.Add(Model,Center,Width,Hair,Cap,false);
        Brows.Add(Model,Center,Width,Hair*.72f,false,true);
    }
    for (int Sign:{-1,1})
    {
        const FVector Eye=Center+FVector(8.25,Sign*3.14*Width,.48);
        Model.Ellipse(Eye,{1.338,1.316*Width,1.31},FLinearColor(.30f,.26f,.22f),Near?14:6);
        Model.Ellipse(Eye+FVector(1.256,-.056*Sign,-.098),{.135,.601*Width,.603},
            FLinearColor(.062f,.039f,.021f),Near?12:6);
        if (!Near) continue;
        Model.Ellipse(Eye+FVector(1.36,-.062*Sign,-.098),{.059,.33*Width,.332},
            FLinearColor(.012f,.009f,.007f),10);
        Model.Ellipse(Eye+FVector(1.402,-.21,.16),{.044,.098,.106},
            FLinearColor(.92f,.967f,1.f),6);
    }
}
