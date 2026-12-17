#include "StadiumSky.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"

namespace
{
UMaterialInstanceDynamic* CreateFinish(UProceduralMeshComponent* Surface,const TCHAR* Name)
{
    const FString Asset=FString::Printf(TEXT("/Game/Harbour/%s.%s"),Name,Name);
    auto* Source=LoadObject<UMaterialInterface>(nullptr,*Asset,nullptr,LOAD_NoWarn);
    return Source ? UMaterialInstanceDynamic::Create(Source,Surface) : nullptr;
}

void Vault(UProceduralMeshComponent* Surface,UMaterialInterface* Paint)
{
    // The unlit material reconstructs the direction of the viewing ray.
    // A cube avoids seams at the horizon without tessellating a dome.
    TArray<FVector> Vertices;
    for (int32 K=0;K<8;++K)
        Vertices.Add(FVector((K&1)?1.:-1.,(K&2)?1.:-1.,(K&4)?1.:-1.)*63000.);
    const TArray<int32> Triangles{
        0,1,5,0,5,4, 1,3,7,1,7,5, 3,2,6,3,6,7, 2,0,4,2,4,6, 4,5,7,4,7,6, 0,2,3,0,3,1};
    Surface->CreateMeshSection(0,Vertices,Triangles,TArray<FVector>(),TArray<FVector2D>(),
        TArray<FColor>(),TArray<FProcMeshTangent>(),false);
    Surface->SetMaterial(0,Paint);
}

struct FMount
{
    int32 Role;
    float X,Y,Z,NX,NY,Width,Height,Seed;
    bool Read(FArchive& Reader)
    {
        Reader << Role << X << Y << Z << NX << NY << Width << Height << Seed;
        return !Reader.IsError() && (Role==0 || Role==1) &&
               FMath::Abs(X)<40 && FMath::Abs(Y)<40 && Z>5 && Z<22 &&
               FMath::IsNearlyEqual(NX*NX+NY*NY,1.f,.002f) &&
               Width>0.f && Width<7.f && Height>.1f && Height<6.f && Seed>=0.f && Seed<=1.f;
    }
};

struct FMountBatch
{
    TArray<FVector> Vertices,Normals;
    TArray<FVector2D> Coords,Direction,Room;
    TArray<int32> Faces;

    void Add(const FMount& M)
    {
        const bool Flying=M.Role==1;
        const int32 Columns=Flying ? 19 : 1,Rows=Flying ? 6 : 1;
        const FVector Center=FVector(M.Y,M.X,M.Z)*100.;
        const FVector Inside(M.NY,M.NX,0.);
        const FVector Along=Flying ? FVector(.42289,.90618,0.) : FVector(-Inside.Y,Inside.X,0.);
        const FVector2D Tag=Flying ? FVector2D(M.Seed*9.3,0.) : FVector2D(Inside.X,Inside.Y);
        for (int32 J=0;J<=Rows;++J)
        for (int32 I=0;I<=Columns;++I)
        {
            const double U=double(I)/Columns,V=double(J)/Rows;
            const double H=Flying ? -.24*U-.135*U*U : .5*M.Height;
            const FVector P=Center+Along*((U-(Flying?0.:.5))*M.Width*100.)+
                FVector(0.,0.,(H-M.Height*V)*100.);
            const int32 End=Vertices.Add(P);
            Normals.Add(Inside);
            Coords.Emplace(U,1.-V);
            Direction.Add(Tag);
            Room.Emplace(M.Width/M.Height,M.Seed);
            if (!I || !J) continue;
            const int32 A=End-Columns-2,B=A+1;
            Faces.Append({A,B,End,A,End,End-1});
        }
    }
    void Build(UProceduralMeshComponent* Surface,int32 Part,UMaterialInterface* Paint) const
    {
        Surface->CreateMeshSection(Part,Vertices,Faces,Normals,Coords,Direction,Room,TArray<FVector2D>(),
            TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        Surface->SetMaterial(Part,Paint);
        Surface->SetMeshSectionVisible(Part,false);
    }
};

bool Mounts(UProceduralMeshComponent* Surface,UMaterialInterface* Glass,UMaterialInterface* Cloth)
{
    TArray<uint8> Bytes;
    const FString File=FPaths::ProjectContentDir()/TEXT("Match/Roof.bin");
    if (!FFileHelper::LoadFileToArray(Bytes,*File) || Bytes.Num()<16 || Bytes.Num()>262144 ||
        FMemory::Memcmp(Bytes.GetData(),"BPR1",4)!=0) return false;
    FMemoryReader Reader(Bytes);
    Reader.Seek(4);
    FMountBatch Layers[3][2];
    for (int32 Id=0;Id<3;++Id)
    {
        int32 Count=0;
        Reader<<Count;
        if (Count<2 || Count>2048 || Reader.TotalSize()-Reader.Tell()<36LL*Count) return false;
        for (int32 K=0;K<Count;++K)
        {
            FMount M;
            if (!M.Read(Reader)) return false;
            Layers[Id][M.Role].Add(M);
        }
        if (Layers[Id][0].Faces.IsEmpty() || Layers[Id][1].Faces.IsEmpty()) return false;
    }
    if (Reader.Tell()!=Reader.TotalSize()) return false;
    for (int32 Id=0;Id<3;++Id)
    {
        Layers[Id][0].Build(Surface,1+Id*2,Glass);
        Layers[Id][1].Build(Surface,2+Id*2,Cloth);
    }
    return true;
}
}

void FStadiumSky::Build(UProceduralMeshComponent* Surface)
{
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetCastShadow(false);
    Surface->SetHiddenInSceneCapture(true);
    Surface->bVisibleInReflectionCaptures=false;
    Surface->bVisibleInRealTimeSkyCaptures=false;
    Surface->SetReceivesDecals(false);
    Canopy=Surface;
    Horizon=CreateFinish(Surface,TEXT("M_Horizon"));
    Glass=CreateFinish(Surface,TEXT("M_ClubGlass"));
    Cloth=CreateFinish(Surface,TEXT("M_Pennant"));
    if (Horizon.IsValid()) Vault(Surface,Horizon.Get());
    if (!Glass.IsValid() || !Cloth.IsValid() || !Mounts(Surface,Glass.Get(),Cloth.Get()))
    {
        UE_LOG(LogTemp,Warning,TEXT("BREAKPOINT_SKYLINE missing roof detail"));
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_SKYLINE sections=%d"),Surface->GetNumSections());
}

void FStadiumSky::Select(int32 Court,bool Night)
{
    if (Active==Court && Night==Evening) return;
    UProceduralMeshComponent* Surface=Canopy.Get();
    if (!Surface) return;
    Active=Court;
    Evening=Night;
    for (auto* Material:{Horizon.Get(),Glass.Get(),Cloth.Get()})
    {
        if (!Material) continue;
        Material->SetScalarParameterValue(TEXT("Night"),Night?1.f:0.f);
        Material->SetScalarParameterValue(TEXT("Court"),float(Court));
    }
    for (int32 I=1;I<Surface->GetNumSections();++I)
        Surface->SetMeshSectionVisible(I,(I-1)/2==Court);
}
