#include "FinalistRig.h"
#include "PlayerWork.h"
#include "Algo/BinarySearch.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"

bool FFinalistRig::FPart::Read(FArchive& Source,int32 Count)
{
    int32 Bound=0;
    Source<<Bound;
    if (Source.IsError() || Bound!=Count || Bound<=0 || Bound>MAX_uint16) return false;
    Moving.Init(false,Count);
    for (auto& Channel:Channels)
    {
        int32 Size=0;
        Source<<Size;
        if (Source.IsError() || Size<0 || Size>Count || Source.TotalSize()-Source.Tell()<14LL*Size)
            return false;
        Channel.Reserve(Size);
        for (int32 J=0;J<Size;++J)
        {
            uint16 Index;
            int16 X,Y,Z,A,B,C;
            Source<<Index<<X<<Y<<Z<<A<<B<<C;
            if (Index>=Count || (J>0 && Index<=Channel.Last().Index)) return false;
            Moving[Index]=true;
            Channel.Add({int32(Index),FVector3f(X,Y,Z)/8192.f,FVector3f(A,B,C)/16384.f});
        }
    }
    Shift.SetNumZeroed(Count);
    Slope.SetNumZeroed(Count);
    return !Source.IsError() && !Channels[int(Harbour::FaceAction::Open)].IsEmpty();
}

void FFinalistRig::FPart::Sample(const Harbour::StrokeExpression& Pose)
{
    // Bind verifies that the keys in each action are sorted. Workers
    // own disjoint vertices, adding actions in the same order even when
    // the eyelid, cheek and brow all pull on the same piece of skin.
    FPlayerWork::Ranges(Shift.Num(),4096,[&](int32 Begin,int32 End)
    {
        FMemory::Memzero(Shift.GetData()+Begin,(End-Begin)*sizeof(FVector3f));
        FMemory::Memzero(Slope.GetData()+Begin,(End-Begin)*sizeof(FVector3f));
        for (int32 Channel=0;Channel<int32(Harbour::FaceAction::Count);++Channel)
        {
            const float Weight=Pose.Weights[Channel];
            if (FMath::Abs(Weight)<.0001f) continue;
            const auto& Keys=Channels[Channel];
            const int32 First=Begin ? Algo::LowerBoundBy(Keys,Begin,&FKey::Index) : 0;
            const int32 Last=End==Shift.Num() ? Keys.Num() : Algo::LowerBoundBy(Keys,End,&FKey::Index);
            for (int32 I=First;I<Last;++I)
            {
                const auto& Key=Keys[I];
                Shift[Key.Index]+=Key.Delta*Weight;
                Slope[Key.Index]+=Key.Normal*Weight;
            }
        }
    });
}

bool FFinalistRig::ReadLidLight(FArchive& Source,const uint8* Visibility,int32 N)
{
    int32 Count=0;
    Source<<Count;
    if (Source.IsError() || Count<=0 || Count>N || Source.TotalSize()-Source.Tell()<6LL*Count)
        return false;
    LidLight.Reserve(Count);
    for (int32 I=0;I<Count;++I)
    {
        uint16 Index;
        uint8 A,B,C,D;
        Source<<Index<<A<<B<<C<<D;
        if (Index>=N || (I && Index<=LidLight.Last().Index)) return false;
        const FVector2D Open(Visibility[2*Index]/255.,Visibility[2*Index+1]/255.);
        LidLight.Add({int32(Index),Open,FVector2D(A/255.,B/255.)-Open,FVector2D(C/255.,D/255.)-Open});
    }
    return !Source.IsError();
}

void FFinalistRig::ShadeLids(TArray<FVector2D>& Visibility,const Harbour::StrokeExpression& Pose) const
{
    using Key=Harbour::FaceAction;
    const double Half=Pose[Key::HalfBlink],Closed=Pose[Key::CloseEyes];
    for (const auto& Light:LidLight)
        Visibility[Light.Index]=Light.Open+Light.ToHalf*Half+Light.ToClosed*Closed;
}

bool FFinalistRig::Bind(UProceduralMeshComponent* Head,int32 Skin,int32 TeethIndex,const FString& Path)
{
    if (TeethIndex==INDEX_NONE || !FPaths::FileExists(Path)) return false;
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes,*Path) || Bytes.Num()<20 || Bytes.Num()>12*1024*1024) return false;
    FMemoryReader Source(Bytes);
    uint32 Tag=0,Channels=0;
    int32 N=0;
    Source<<Tag<<Channels<<N;
    auto& Vertices=Head->GetProcMeshSection(Skin)->ProcVertexBuffer;
    const auto& Mouth=Head->GetProcMeshSection(TeethIndex)->ProcVertexBuffer;
    if (Tag!=0x32435441 || Channels!=uint32(Harbour::FaceAction::Count) ||
        N<=0 || N>MAX_uint16 || N!=Vertices.Num() || Source.TotalSize()-Source.Tell()<2LL*N) return false;
    const auto* Visibility=Bytes.GetData()+Source.Tell();
    Source.Seek(Source.Tell()+2LL*N);
    if (!ReadLidLight(Source,Visibility,N) || !Face.Read(Source,N) || !Dentition.Read(Source,Mouth.Num()) ||
        Source.IsError() || Source.Tell()!=Source.TotalSize()) return false;
    // Bind the margins by UV so neither the bake order nor a repack
    // of the fitted player changes which skin drives the mouth light.
    for (int32 I=0;I<Harbour::MouthLight::Columns;++I)
    for (int32 Side=0;Side<2;++Side)
    {
        const FVector2D Target(Harbour::MouthLight::U(I),Harbour::MouthLight::V(I,Side==0));
        double Best=.012*.012;
        auto& Lip=Margin[Side][I];
        for (int32 J=0;J<Vertices.Num();++J)
        {
            const double Error=(Vertices[J].UV0-Target).SizeSquared();
            if (Error<Best)
            {
                Best=Error;
                Lip={J,Vertices[J].Position};
            }
        }
        if (Lip.Index==INDEX_NONE) return false;
    }
    Exposure.SetNumUninitialized(Mouth.Num());
    for (int32 I=0;I<N;++I)
        Vertices[I].UV1=FVector2D(Visibility[2*I]/255.,Visibility[2*I+1]/255.);
    ToothSection=TeethIndex;
    for (const auto& V:Mouth)
    {
        Rest.Add(V.Position);
        Normals.Add(V.Normal);
    }
    Teeth.SetNumUninitialized(Mouth.Num());
    Directions.SetNumUninitialized(Mouth.Num());
    return true;
}

void FFinalistRig::Update(UProceduralMeshComponent* Head,const Harbour::StrokeExpression& Pose)
{
    Face.Sample(Pose);
    Dentition.Sample(Pose);
    Harbour::MouthLight Rim;
    const auto ToPoint=[](FVector V)
    {
        return Harbour::MouthLight::Point{float(V.X),float(V.Y),float(V.Z)};
    };
    for (int32 I=0;I<Harbour::MouthLight::Columns;++I)
    {
        const auto Posed=[&](const FMargin& Lip)
        {
            return ToPoint(Lip.Rest+FVector(Face.Shift[Lip.Index]));
        };
        Rim.Top[I]=Posed(Margin[0][I]);
        Rim.Bottom[I]=Posed(Margin[1][I]);
    }
    FPlayerWork::ForEach(Teeth.Num(),900,[&](int32 I)
    {
        Teeth[I]=Rest[I]+FVector(Dentition.Shift[I]);
        Exposure[I]=FVector2D(Rim.Exposure(ToPoint(Teeth[I])),0.);
        Directions[I]=(Normals[I]+FVector(Dentition.Slope[I])).GetSafeNormal();
    });
    Head->UpdateMeshSection(ToothSection,Teeth,Directions,{},Exposure,{},{},{},{});
    if (auto* Dental=Cast<UMaterialInstanceDynamic>(Head->GetMaterial(ToothSection)))
    {
        using Key=Harbour::FaceAction;
        const float Light=FMath::Clamp(Pose[Key::Open]+.4f*Pose[Key::Lift],0.f,1.f);
        // The incisors catch a little reflected court light as the jaw
        // drops. A small slit at rest should stay in shadow.
        Dental->SetScalarParameterValue(TEXT("Opening"),Light);
    }
}
