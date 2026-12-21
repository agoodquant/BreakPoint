#include "HarbourFacesCommandlet.h"

#if WITH_EDITOR
#include "DNAUtils.h"
#include "Engine/Texture2D.h"
#include "RigInstance.h"
#include "RigLogic.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryWriter.h"
#include "FacialPerformance.h"

// Authoring only. Evaluate the installed facial rig at LOD 0 and fit a
// small set of compound actions to our two local athletes. No DNA reader,
// joint hierarchy or source mesh is needed in the game.
namespace FinalistBake
{
using Harbour::FaceAction;
struct FDrive { const TCHAR* Key; float Weight; };

bool Apply(FRigInstance& Rig,const TMap<FString,uint16>& Controls,FaceAction Shape)
{
    bool Valid=true;
    auto Set=[&](FString Name,float Weight)
    {
        if (const auto* Index=Controls.Find(Name)) Rig.SetRawControl(*Index,Weight);
        else
        {
            UE_LOG(LogTemp,Error,TEXT("BP_ACT Missing control %s"),*Name);
            Valid=false;
        }
    };
    const auto Pair=[&](std::initializer_list<FDrive> Keys)
    {
        for (const FDrive& D:Keys)
        {
            Set(FString(D.Key)+TEXT("L"),D.Weight);
            Set(FString(D.Key)+TEXT("R"),D.Weight);
        }
    };

    // These are maxima, not the pose of a player at rest. The runtime
    // scores each action independently against the recorded shot clock.
    switch (Shape)
    {
    case FaceAction::Open:
        Set(TEXT("jawOpen"),.345f);
        Set(TEXT("tongueUp"),.122f);
        Set(TEXT("neckDigastricDown"),.143f);
        break;
    case FaceAction::Blow:
        Pair({{TEXT("mouthFunnelU"),.243f},{TEXT("mouthFunnelD"),.261f},
              {TEXT("mouthLipsBlow"),.173f},{TEXT("mouthCornerNarrow"),.15f}});
        break;
    case FaceAction::Stretch:
        Pair({{TEXT("mouthStretch"),.37f},{TEXT("mouthLowerLipDepress"),.275f},
              {TEXT("mouthDimple"),.145f}});
        break;
    case FaceAction::Lift:
        Pair({{TEXT("mouthUpperLipRaise"),.37f},{TEXT("noseWrinkle"),.17f},
              {TEXT("noseNasolabialDeepen"),.39f}});
        break;
    case FaceAction::Clench:
        Pair({{TEXT("jawClench"),.8f},{TEXT("jawChinCompress"),.29f},
              {TEXT("mouthLipsTightenU"),.148f},{TEXT("mouthLipsTightenD"),.148f}});
        break;
    case FaceAction::Seal:
        Pair({{TEXT("mouthLipsPress"),.46f},{TEXT("mouthPressU"),.284f},
              {TEXT("mouthPressD"),.27f},{TEXT("jawChinRaiseD"),.14f}});
        break;
    case FaceAction::Flare:
        Pair({{TEXT("noseNostrilDilate"),.75f},{TEXT("noseWrinkleUpper"),.077f}});
        break;
    case FaceAction::Frown:
        Pair({{TEXT("browDown"),.76f},{TEXT("eyeSquintInner"),.253f}});
        break;
    case FaceAction::Focus:
        Pair({{TEXT("eyeLidPress"),.265f},{TEXT("eyeCheekRaise"),.457f},
              {TEXT("eyeFaceScrunch"),.116f}});
        break;
    case FaceAction::Question:
        Pair({{TEXT("browRaiseIn"),.335f}});
        Set(TEXT("browRaiseOuterL"),.325f);
        Set(TEXT("browRaiseOuterR"),.16f);
        break;
    case FaceAction::Delight:
        Set(TEXT("mouthCornerPullL"),.52f);
        Set(TEXT("mouthCornerPullR"),.36f);
        Pair({{TEXT("mouthCornerUp"),.138f},{TEXT("eyeCheekRaise"),.18f},
              {TEXT("noseNasolabialDeepen"),.132f}});
        break;
    case FaceAction::Dismay:
        Pair({{TEXT("mouthCornerDepress"),.47f},{TEXT("jawChinRaiseU"),.213f},
              {TEXT("mouthCheekSuck"),.16f}});
        break;
    case FaceAction::Breath:
        Set(TEXT("neckThroatExhale"),.83f);
        Set(TEXT("neckDigastricUp"),.28f);
        break;
    case FaceAction::Swallow:
        Set(TEXT("neckSwallowPh2"),.6f);
        Set(TEXT("neckSwallowPh3"),.4f);
        Set(TEXT("neckThroatUp"),.24f);
        break;
    case FaceAction::BraceL: Set(TEXT("neckMastoidContractL"),1.f); break;
    case FaceAction::BraceR: Set(TEXT("neckMastoidContractR"),1.f); break;
    case FaceAction::Shift:
        Set(TEXT("jawRight"),.23f);
        Set(TEXT("mouthUpperLipShiftRight"),.084f);
        break;
    case FaceAction::Curl:
        Set(TEXT("mouthUpperLipRaiseL"),.27f);
        Set(TEXT("noseWrinkleL"),.173f);
        Set(TEXT("noseNasolabialDeepenL"),.146f);
        break;
    case FaceAction::TightenL:
    case FaceAction::TightenR:
    {
        // Narrow the lower lid from the cheek. Leave the upper margin
        // free to follow the ball or roll over the globe on a blink.
        const TCHAR* Side=Shape==FaceAction::TightenL ? TEXT("L") : TEXT("R");
        // Focus already compresses the lids. Preserve the aperture
        // when a high shoulder and that bilateral control coincide.
        Set(FString(TEXT("eyeSquintInner"))+Side,.225f);
        Set(FString(TEXT("eyeCheekRaise"))+Side,.203f);
        Set(FString(TEXT("noseWrinkle"))+Side,.305f);
        Set(FString(TEXT("noseNasolabialDeepen"))+Side,.313f);
        Set(FString(TEXT("browDown"))+Side,.108f);
        Set(FString(TEXT("mouthUpperLipRaise"))+Side,.104f);
        break;
    }
    case FaceAction::HalfBlink:
    case FaceAction::CloseEyes:
        // Separate samples keep the upper lid outside the cornea
        // halfway through closure and capture the crease as it unfolds.
        Pair({{TEXT("eyeBlink"),Shape==FaceAction::CloseEyes ? 1.f : .5f}});
        break;
    case FaceAction::LookUp:
        Pair({{TEXT("eyeLookUp"),.68f},{TEXT("eyeUpperLidUp"),.79f},{TEXT("eyeLowerLidUp"),.49f}});
        break;
    case FaceAction::LookDown:
        Pair({{TEXT("eyeLookDown"),.65f},{TEXT("eyeLowerLidDown"),.69f},{TEXT("eyeBlink"),.34f}});
        break;
    default: return false;
    }
    return Valid;
}

// Take the channels for the inner brow, lower lids, cheeks, nose
// and mouth from the local rig. The authoring step retains only their
// central half. No editor textures or paths are needed in a replay.
bool SaveRegions(const FString& Output)
{
    IFileManager::Get().MakeDirectory(*Output,true);
    for (const TCHAR* Group:{TEXT("1_msk_01"),TEXT("1_msk_02"),TEXT("2_msk_01"),TEXT("2_msk_03"),
                            TEXT("3_msk_01"),TEXT("3_msk_02"),TEXT("13_msk_01")})
    {
        const FString Name=FString(TEXT("T_head_wm"))+Group;
        const FString Path=TEXT("/MetaHumanCharacter/Lookdev_UHM/Skin/Textures/Skin_Animated/")+Name+TEXT(".")+Name;
        UTexture2D* Region=LoadObject<UTexture2D>(nullptr,*Path);
        FImage Raw,Image;
        if (!Region || !Region->Source.IsValid() || !Region->Source.GetMipImage(Raw,0) ||
            Raw.SizeX!=2048 || Raw.SizeY!=2048) return false;
        Raw.CopyTo(Image,ERawImageFormat::BGRA8,EGammaSpace::Linear);
        TArray<uint8> Crop;
        Crop.Reserve(1024*1024*4);
        for (int32 Row=352;Row<1376;++Row)
            Crop.Append(Image.RawData.GetData()+4*(2048*Row+512),1024*4);
        if (!FFileHelper::SaveArrayToFile(Crop,*(Output/(Name+TEXT(".bgra"))))) return false;
    }
    return true;
}

using FSkeleton=TArray<FTransform>;
bool Transforms(const IDNAReader& DNA,const FRigLogic& Solver,const FRigInstance& Rig,FSkeleton& Out)
{
    const auto Neutral=Solver.GetNeutralJointValues();
    const auto Delta=Rig.GetJointOutputs();
    if (Neutral.Num()!=10*DNA.GetJointCount() || Delta.Num()!=Neutral.Num()) return false;
    Out.Reset(DNA.GetJointCount());
    for (uint16 I=0;I<DNA.GetJointCount();++I)
    {
        const auto* Rest=Neutral.GetData()+10*I;
        const auto* Offset=Delta.GetData()+10*I;
        auto Group=[](const float* V){return FVector(V[0],V[1],V[2]);};
        auto Spin=[](const float* V){return FQuat(V[3],V[4],V[5],V[6]);};
        const FTransform Local((Spin(Rest)*Spin(Offset)).GetNormalized(),Group(Rest)+Group(Offset),
                               Group(Rest+7)+Group(Offset+7));
        const uint16 Parent=DNA.GetJointParentIndex(I);
        if (Parent>I && Parent!=MAX_uint16) return false;
        Out.Add(Parent<I ? Local*Out[Parent] : Local);
    }
    return true;
}

// Skin in the rig's native frame. Apply any corrective deltas before the
// joint transforms. Retain the UV wedges, including both sides of a seam,
// for correspondence with the separately fitted heads and dental meshes.
bool Mesh(FArchive& File,const IDNAReader& DNA,uint16 Part,const FSkeleton& Rest,FRigLogic& Solver,
          const TMap<FString,uint16>& Controls)
{
    uint32 Vertices=DNA.GetVertexPositionCount(Part);
    uint32 Layouts=DNA.GetVertexLayoutCount(Part);
    UE_LOG(LogTemp,Display,TEXT("BP_ACT %s positions=%u layout=%u weights=%u correctives=%d"),
        *DNA.GetMeshName(Part),Vertices,Layouts,DNA.GetSkinWeightsCount(Part),DNA.GetBlendShapeTargetCount(Part));
    if (!Vertices || !Layouts || Vertices!=DNA.GetSkinWeightsCount(Part)) return false;
    File<<Vertices<<Layouts;
    TArray<FVector> Points,Positions;
    for (uint32 I=0;I<Vertices;++I)
    {
        const FVector P=DNA.GetVertexPosition(Part,I);
        Points.Add(P);
        FVector3f Packed(P);
        File<<Packed;
    }
    for (uint32 I=0;I<Layouts;++I)
    {
        auto Link=DNA.GetVertexLayout(Part,I);
        auto UV=DNA.GetVertexTextureCoordinate(Part,Link.TextureCoordinate);
        File<<Link.Position<<UV.U<<UV.V;
    }
    FSkeleton Joints;
    for (uint32 Id=0;Id<uint32(FaceAction::Count);++Id)
    {
        FRigInstance Pose(&Solver);
        Pose.SetLOD(0);
        if (!Apply(Pose,Controls,FaceAction(Id))) return false;
        Solver.Calculate(&Pose);
        if (!Transforms(DNA,Solver,Pose,Joints)) return false;
        Positions=Points;
        const auto Shapes=Pose.GetBlendShapeOutputs();
        for (uint16 B=0;B<DNA.GetBlendShapeTargetCount(Part);++B)
        {
            const float Weight=Shapes[DNA.GetBlendShapeChannelIndex(Part,B)];
            if (Weight==0.f) continue;
            const auto Affected=DNA.GetBlendShapeTargetVertexIndices(Part,B);
            for (int32 K=0;K<Affected.Num();++K)
                Positions[Affected[K]]+=DNA.GetBlendShapeTargetDelta(Part,B,K)*Weight;
        }
        double Peak=0.;
        for (uint32 I=0;I<Vertices;++I)
        {
            const auto Index=DNA.GetSkinWeightsJointIndices(Part,I);
            const auto Weights=DNA.GetSkinWeightsValues(Part,I);
            FVector Delta=FVector::ZeroVector;
            for (int32 J=0;J<Index.Num();++J)
            {
                const auto K=Index[J];
                const FVector Local=Rest[K].InverseTransformPosition(Positions[I]);
                Delta+=(Joints[K].TransformPosition(Local)-Positions[I])*Weights[J];
            }
            Delta+=Positions[I]-Points[I];
            if (Delta.ContainsNaN()) return false;
            Peak=FMath::Max(Peak,Delta.Size());
            FVector3f Packed(Delta);
            File<<Packed;
        }
        UE_LOG(LogTemp,Display,TEXT("BP_ACT %d max %.4f cm"),Id,Peak);
    }
    return !File.IsError();
}
}

bool PrepareFinalistActions()
{
    using namespace FinalistBake;
    const auto Path=FPaths::EnginePluginsDir()/TEXT("MetaHuman/MetaHumanCoreTechLib/Content/ArchetypeDNA/SKM_Face.dna");
    const auto Reader=LoadDNAFromFile(Path);
    if (!Reader || !Reader->GetJointCount()) return false;
    const auto& DNA=*Reader;
    uint16 Face=MAX_uint16,Teeth=MAX_uint16;
    for (uint16 I=0;I<DNA.GetMeshCount();++I)
    {
        const auto Name=DNA.GetMeshName(I);
        if (Name==TEXT("head_lod0_mesh")) Face=I;
        if (Name==TEXT("teeth_lod0_mesh")) Teeth=I;
    }
    if (Face==MAX_uint16 || Teeth==MAX_uint16) return false;
    TMap<FString,uint16> Controls;
    for (uint16 I=0;I<DNA.GetRawControlCount();++I)
    {
        FString Label=DNA.GetRawControlName(I);
        Label.RemoveFromStart(TEXT("CTRL_expressions."));
        Controls.Add(Label,I);
    }
    UE_LOG(LogTemp,Display,TEXT("BP_ACT joints=%d controls=%d"),DNA.GetJointCount(),Controls.Num());
    FRigLogic Solver(&DNA);
    FRigInstance Neutral(&Solver);
    Neutral.SetLOD(0);
    Solver.Calculate(&Neutral);
    FSkeleton Rest;
    if (!Transforms(DNA,Solver,Neutral,Rest)) return false;
    TArray<uint8> Bytes;
    FMemoryWriter File(Bytes);
    uint32 Version=1,Count=uint32(FaceAction::Count);
    File<<Version<<Count;
    if (!Mesh(File,DNA,Face,Rest,Solver,Controls) || !Mesh(File,DNA,Teeth,Rest,Solver,Controls)) return false;
    const FString Out=FPaths::ProjectSavedDir()/TEXT("Players/Actions.tmp");
    return FFileHelper::SaveArrayToFile(Bytes,*Out) &&
           SaveRegions(FPaths::ProjectSavedDir()/TEXT("Players/Regions"));
}
#endif
