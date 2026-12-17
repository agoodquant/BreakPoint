#if WITH_EDITOR
#include "CoreMinimal.h"
#include "GroomAsset.h"
#include "AssetCompilingManager.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryWriter.h"

namespace
{
const FString GroomRoot=TEXT("/MetaHumanCharacter/Optional/Grooms/");

// The root projection is performed once, off line, in fit_grooms.py. Keep a
// position and UV reference for mapping to different head proportions.
bool BindSurface(const FString& Folder,const FString& MeshName,const FString& Label)
{
    const FString Path=GroomRoot+TEXT("GroomMesh/")+MeshName+TEXT(".")+MeshName;
    auto* Head=LoadObject<USkeletalMesh>(nullptr,*Path);
    if (!Head) return false;
    FAssetCompilingManager::Get().FinishAllCompilation();
    if (!Head->GetImportedModel() || Head->GetImportedModel()->LODModels.IsEmpty()) return false;
    const auto& Model=Head->GetImportedModel()->LODModels[0];
    int32 Count=0,SectionIndex=INDEX_NONE;
    for (int32 I=0;I<Model.Sections.Num();++I)
    {
        const auto N=Model.Sections[I].SoftVertices.Num();
        if (N>Count) { Count=N; SectionIndex=I; }
    }
    if (SectionIndex<0) return false;
    const auto& Section=Model.Sections[SectionIndex];
    TArray<uint8> Bytes;
    FMemoryWriter Out(Bytes);
    int32 Faces=int32(Section.NumTriangles);
    Out<<Count<<Faces;
    FBox3f Bounds(ForceInit);
    for (const auto& Vertex:Section.SoftVertices)
    {
        FVector3f P=Vertex.Position;
        FVector2f UV=Vertex.UVs[0];
        Out<<P<<UV;
        Bounds+=P;
    }
    for (int32 J=0;J<3*Faces;++J)
    {
        int32 I=int32(Model.IndexBuffer[Section.BaseIndex+J])-int32(Section.BaseVertexIndex);
        if (I<0 || I>=Count) return false;
        Out<<I;
    }
    UE_LOG(LogTemp,Display,TEXT("BP_GROOM base %d verts %s %s"),Count,*Bounds.Min.ToString(),*Bounds.Max.ToString());
    return !Out.IsError() && FFileHelper::SaveArrayToFile(Bytes,*(Folder/(Label+TEXT(".ref"))));
}

// Reduce each selected style to a stratified subset of curves. These editor
// working files are separate from the packed, head-relative runtime data.
bool Style(const FString& Folder,const FString& Family,const FString& Name,int32 Budget,int32 Knots)
{
    FString Path=GroomRoot+TEXT("GroomAssets/")+Family+TEXT("/")+Name+TEXT("/")+Name+TEXT(".")+Name;
    UGroomAsset* Groom=LoadObject<UGroomAsset>(nullptr,*Path);
    if (!Groom || !Groom->CanRebuildFromDescription()) return false;
    const auto& Groups=Groom->GetHairDescriptionGroups().HairGroups;
    int32 Total=0;
    for (const auto& Group:Groups) Total+=int32(Group.Strands.GetNumCurves());
    if (!Total) return false;
    FRandomStream Random(133);
    TArray<FVector3f> Points;
    FBox3f Roots(ForceInit);
    for (const auto& Group:Groups)
    {
        const auto& Strands=Group.Strands;
        const auto& Data=Strands.StrandsPoints.PointsPosition;
        // Raw hair groups store consecutive points. The derived CurvesOffset
        // table is populated later, when the full strand resources are built.
        int32 Cursor=0;
        for (int32 I=0;I<int32(Strands.GetNumCurves());++I)
        {
            const int32 First=Cursor,Count=Strands.StrandsCurves.CurvesCount[I];
            Cursor+=Count;
            if (Cursor>Data.Num()) return false;
            if (Count<2 || Random.RandHelper(Total)>=Budget) continue;
            Roots+=Data[First];
            for (int32 K=0;K<Knots;++K)
            {
                const float F=float(K*(Count-1))/(Knots-1);
                const int32 J=FMath::Min(Count-2,int32(F));
                Points.Add(FMath::Lerp(Data[First+J],Data[First+J+1],F-J));
            }
        }
    }
    TArray<uint8> Bytes;
    FMemoryWriter Out(Bytes);
    int32 Curves=Points.Num()/Knots;
    TSet<FIntVector> Distinct;
    for (int32 I=0;I<Points.Num();I+=Knots)
    {
        const FVector3f Root=Points[I]*512.f;
        Distinct.Add(FIntVector(FMath::RoundToInt(Root.X),FMath::RoundToInt(Root.Y),FMath::RoundToInt(Root.Z)));
    }
    if (Curves<15 || Distinct.Num()<Curves/4)
    {
        UE_LOG(LogTemp,Error,TEXT("BP_GROOM invalid roots %s %d / %d"),*Name,Distinct.Num(),Curves);
        return false;
    }
    Out<<Curves<<Knots;
    Out.Serialize(Points.GetData(),Points.Num()*sizeof(FVector3f));
    UE_LOG(LogTemp,Display,TEXT("BP_GROOM %s %d of %d roots %s %s"),
        *Name,Curves,Total,*Roots.Min.ToString(),*Roots.Max.ToString());
    return Curves && !Out.IsError() && FFileHelper::SaveArrayToFile(Bytes,*(Folder/(Name+TEXT(".guide"))));
}
}

bool PrepareTennisGrooms()
{
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Salon");
    IFileManager::Get().MakeDirectory(*Folder,true);
    if (!BindSurface(Folder,TEXT("MH_Groom_Head"),TEXT("Surface")) ||
        !BindSurface(Folder,TEXT("SKM_Groom_Head_Legacy01"),TEXT("Legacy1")) ||
        !BindSurface(Folder,TEXT("SKM_Groom_Head_Legacy02"),TEXT("Legacy2"))) return false;
    auto Group=[&](const TCHAR* Family,std::initializer_list<const TCHAR*> List,int Budget,int Knots)
    {
        for (auto Label:List)
        {
            if (!Style(Folder,Family,Label,Budget,Knots))
            {
                UE_LOG(LogTemp,Error,TEXT("BP_GROOM could not prepare %s"),Label);
                return false;
            }
            CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
        }
        return true;
    };
    return Group(TEXT("Hair"),{TEXT("Hair_S_SweptUp"),TEXT("Hair_S_Messy"),TEXT("Hair_S_CurlyFade"),
            TEXT("Hair_S_Casual"),TEXT("Hair_S_SlickBack"),TEXT("Hair_S_360Waves"),TEXT("Hair_S_AfroFade"),
            TEXT("Hair_S_CoilBuzzCut"),TEXT("Hair_S_Coil"),TEXT("Hair_S_BrushCut")},32000,11)
        && Group(TEXT("Eyebrows"),{TEXT("Eyebrows_M_Thick"),TEXT("Eyebrows_M_Natural"),
            TEXT("Eyebrows_M_Full"),TEXT("Eyebrows_M_Dense"),TEXT("Eyebrows_M_SlightArch")},6000,5)
        && Group(TEXT("Beards"),{TEXT("Beard_S_Stubble"),TEXT("Beard_S_Uneven"),TEXT("Beard_S_Full")},18000,5)
        && Group(TEXT("Mustaches"),{TEXT("Mustache_S_Stubble"),TEXT("Mustache_S_Full")},5000,5);
}
#endif
