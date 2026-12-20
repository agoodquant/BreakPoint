#include "HarbourFacesCommandlet.h"

#if WITH_EDITOR
#include "MetaHumanCharacterEditorSubsystem.h"
#include "AssetCompilingManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "Misc/ScopeExit.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryWriter.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
bool SaveSurface(UMetaHumanCharacter* Character,const FMetaHumanCharacterEditorData& Data,
                 EFaceTextureType Type,const FString& Filename)
{
    const FImage* Image=Data.CachedSynthesizedImages.Find(Type);
    FImage Copy;
    if (!Image || !Image->RawData.Num())
    {
        UTexture2D* Texture=Character->SynthesizedFaceTextures.FindRef(Type);
        if (!Texture || !Texture->Source.IsValid() || !Texture->Source.GetMipImage(Copy,0)) return false;
        Image=&Copy;
    }
    UE_LOG(LogTemp,Display,TEXT("BP_FACE map %s %dx%d format %d"),*Filename,Image->SizeX,Image->SizeY,int32(Image->Format));
    return FImageUtils::SaveImageByExtension(*Filename,*Image);
}

// Bake the limbs for retargeting in the local authoring tool. Only the
// exposed portions of the athlete are needed. The kit has separate geometry.
bool BakeLimbs(USkeletalMesh* Body,const FString& Base)
{
    if (!Body || !Body->GetImportedModel() || Body->GetImportedModel()->LODModels.IsEmpty()) return false;
    const FReferenceSkeleton& Skeleton=Body->GetRefSkeleton();
    const auto& Bind=Skeleton.GetRefBonePose();
    TArray<FTransform> Component;
    TArray<uint8> Bytes;
    FMemoryWriter Out(Bytes);
    int32 Count=Skeleton.GetNum(),Version=1;
    Out << Version << Count;
    bool bFoundHands=false;
    for (int32 I=0;I<Count;++I)
    {
        const int32 Parent=Skeleton.GetParentIndex(I);
        FTransform Bone=Parent==INDEX_NONE ? Bind[I] : Bind[I]*Component[Parent];
        Component.Add(Bone);
        FString Name=Skeleton.GetBoneName(I).ToString();
        FVector3f P(Bone.GetLocation());
        Out << Name << P;
        if (Name==TEXT("hand_r") || Name==TEXT("upperarm_r") || Name==TEXT("calf_r") || Name==TEXT("thigh_r"))
            UE_LOG(LogTemp,Display,TEXT("BP_LIMBS joint %s %s"),*Name,*P.ToString());
        if (Name==TEXT("hand_r")) bFoundHands=true;
    }
    if (!bFoundHands) return false;
    const auto& Model=Body->GetImportedModel()->LODModels[0];
    int32 Sections=Model.Sections.Num();
    Out << Sections;
    for (const auto& Section:Model.Sections)
    {
        FString Name=Body->GetMaterials()[Section.MaterialIndex].MaterialSlotName.ToString();
        TArray<int32> Indices,Source;
        TArray<int32> Remap;
        Remap.Init(INDEX_NONE,Section.SoftVertices.Num());
        for (uint32 I=0;I<Section.NumTriangles*3;I+=3)
        {
            int32 Tri[3];
            bool Keep=true;
            for (int32 J=0;J<3;++J)
            {
                const int32 K=int32(Model.IndexBuffer[Section.BaseIndex+I+J])-int32(Section.BaseVertexIndex);
                if (!Section.SoftVertices.IsValidIndex(K)) return false;
                Tri[J]=K;
                const auto& V=Section.SoftVertices[K];
                const int32 B=int32(Section.BoneMap[V.InfluenceBones[0]]);
                const FVector3f P=V.Position;
                int32 Ancestor=B;
                bool Limb=false;
                while (Ancestor!=INDEX_NONE)
                {
                    const FName Joint=Skeleton.GetBoneName(Ancestor);
                    if (Joint==TEXT("upperarm_l") || Joint==TEXT("upperarm_r")) {Limb=true;break;}
                    if (Joint==TEXT("thigh_l") || Joint==TEXT("thigh_r"))
                    {
                        Limb=P.Z<float(Component[Ancestor].GetLocation().Z)-10.f;
                        break;
                    }
                    Ancestor=Skeleton.GetParentIndex(Ancestor);
                }
                if (!Limb) {Keep=false; break;}
            }
            if (!Keep) continue;
            for (int32 Vertex:Tri)
            {
                if (Remap[Vertex]==INDEX_NONE) Remap[Vertex]=Source.Add(Vertex);
                Indices.Add(Remap[Vertex]);
            }
        }
        int32 N=Source.Num(),M=Indices.Num();
        Out << Name << N << M;
        for (int32 K:Source)
        {
            const auto& V=Section.SoftVertices[K];
            FVector3f P=V.Position,Normal(V.TangentZ),Tangent=V.TangentX;
            FVector2f UV=V.UVs[0];
            int32 Bone=Section.BoneMap[V.InfluenceBones[0]];
            Out << P << Normal << Tangent << UV << Bone;
        }
        for (int32 K:Indices) Out << K;
        UE_LOG(LogTemp,Display,TEXT("BP_LIMBS %s vertices=%d triangles=%d"),*Name,N,M/3);
    }
    return !Out.IsError() && FFileHelper::SaveArrayToFile(Bytes,*(Base+TEXT(".limbs")));
}

bool Bake(const FString& Source,const FString& Slot,bool Sitting=false)
{
    auto* Original=LoadObject<UMetaHumanCharacter>(nullptr,*Source);
    if (!Original) return false;
    // Work on a temporary character. Do not change a preset, request cloud rigging,
    // or save the Creator asset into this checkout.
    TStrongObjectPtr<UMetaHumanCharacter> Copy(DuplicateObject<UMetaHumanCharacter>(Original,GetTransientPackage()));
    UMetaHumanCharacter* Character=Copy.Get();
    Character->PreviewMaterialType=EMetaHumanCharacterSkinPreviewMaterial::Editable;
    auto* Editor=UMetaHumanCharacterEditorSubsystem::Get();
    if (!Editor || !Editor->TryAddObjectToEdit(Character)) return false;
    ON_SCOPE_EXIT { Editor->RemoveObjectToEdit(Character); };
    auto* Info=Editor->GetMetaHumanCharacterEditorData(Character);
    if (!Info || (*Info)->bTextureSourceValidationFailed) return false;
    FAssetCompilingManager::Get().FinishAllCompilation();
    const auto& Data=Info->Get();
    USkeletalMesh* Face=Data.FaceMesh;
    if (!Face || !Face->GetImportedModel() || Face->GetImportedModel()->LODModels.IsEmpty()) return false;
    const auto& Model=Face->GetImportedModel()->LODModels[0];
    const FString Folder=FPaths::ProjectSavedDir()/(Sitting ? TEXT("StandCast") : TEXT("Players"));
    IFileManager::Get().MakeDirectory(*Folder,true);
    const FString Base=Folder/Slot;
    if (!Sitting && !BakeLimbs(Data.BodyMesh,Base))
    {
        UE_LOG(LogTemp,Warning,TEXT("BP_LIMBS could not prepare %s"),*Slot);
        if (FParse::Param(FCommandLine::Get(),TEXT("LimbsOnly"))) return false;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("LimbsOnly"))) return true;
    UE_LOG(LogTemp,Display,TEXT("BP_FACE %s %s sections=%d cached=%d"),*Slot,*Source,Model.Sections.Num(),Data.CachedSynthesizedImages.Num());
    if (!SaveSurface(Character,Data,EFaceTextureType::Basecolor,Base+TEXT("_Skin.png"))) return false;
    if (!Sitting)
    {
        SaveSurface(Character,Data,EFaceTextureType::Normal,Base+TEXT("_N.png"));
        SaveSurface(Character,Data,EFaceTextureType::Cavity,Base+TEXT("_AO.png"));
    }
    TArray<uint8> Bytes;
    FMemoryWriter Out(Bytes);
    int32 Version=1,Count=Model.Sections.Num();
    Out << Version << Count;
    for (const auto& Section:Model.Sections)
    {
        FString Name=Face->GetMaterials()[Section.MaterialIndex].MaterialSlotName.ToString();
        int32 N=Section.SoftVertices.Num(),Triangles=int32(Section.NumTriangles);
        Out << Name << N << Triangles;
        FBox3f Bounds(ForceInit);
        for (const auto& V:Section.SoftVertices)
        {
            FVector3f Point=V.Position,Normal(V.TangentZ),Tangent=V.TangentX;
            FVector2f UV=V.UVs[0];
            Bounds+=Point;
            Out << Point << Normal << Tangent << UV;
        }
        for (int32 I=0;I<Triangles*3;++I)
        {
            int32 Index=int32(Model.IndexBuffer[Section.BaseIndex+I])-int32(Section.BaseVertexIndex);
            if (Index<0 || Index>=N) return false;
            Out << Index;
        }
        UE_LOG(LogTemp,Display,TEXT("BP_FACE %s %d %s %s"),*Name,N,*Bounds.Min.ToString(),*Bounds.Max.ToString());
    }
    return !Out.IsError() && FFileHelper::SaveArrayToFile(Bytes,*(Base+TEXT(".bin")));
}
}
#endif

UHarbourFacesCommandlet::UHarbourFacesCommandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
}

int32 UHarbourFacesCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    if (FParse::Param(*Params,TEXT("FinalistActions")))
    {
        extern bool PrepareFinalistActions();
        if (PrepareFinalistActions()) return 0;
        UE_LOG(LogTemp,Error,TEXT("BP_ACT Could not prepare the finalist expressions."));
        return 1;
    }
    if (FParse::Param(*Params,TEXT("TennisGrooms")))
    {
        extern bool PrepareTennisGrooms();
        return PrepareTennisGrooms()?0:1;
    }
    if (FParse::Param(*Params,TEXT("Grandstand")))
    {
        // Extra faces use their own temporary files. Never overwrite the
        // player's chosen Home or Visitor during a venue rebuild.
        const TCHAR* Sources[]={TEXT("Ada"),TEXT("Asha"),TEXT("Grace"),TEXT("Jelena"),
            TEXT("Aoi"),TEXT("Sunita"),TEXT("Etta"),TEXT("Walter")};
        int32 First=0,Last=UE_ARRAY_COUNT(Sources)-1;
        FParse::Value(*Params,TEXT("First="),First);
        FParse::Value(*Params,TEXT("Last="),Last);
        if (First<0 || Last<First || Last>=int32(UE_ARRAY_COUNT(Sources))) return 1;
        for (int32 Id=First;Id<=Last;++Id)
        {
            const FString Asset=FString::Printf(TEXT("/MetaHumanCharacter/Optional/Presets/%s.%s"),Sources[Id],Sources[Id]);
            const FString Slot=FString::Printf(TEXT("Seat%02d"),Id);
            if (!Bake(Asset,Slot,true))
            {
                UE_LOG(LogTemp,Error,TEXT("BP_FACE failed for %s"),*Asset);
                return 1;
            }
            CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
        }
        UE_LOG(LogTemp,Display,TEXT("BP_FACE grandstand complete"));
        return 0;
    }
    for (int32 Index=0;Index<12;++Index)
    {
        const FString Slot=Index==0 ? TEXT("Home") : Index==1 ? TEXT("Visitor") :
            FString::Printf(TEXT("Tour%02d"),Index);
        FString Source;
        if (!FParse::Value(*Params,*(Slot+TEXT("=")),Source)) continue;
        if (!Bake(Source,Slot))
        {
            UE_LOG(LogTemp,Error,TEXT("BP_FACE failed for %s"),*Source);
            return 1;
        }
        CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
    }
    UE_LOG(LogTemp,Display,TEXT("BP_FACE complete"));
    return 0;
#else
    return 1;
#endif
}
