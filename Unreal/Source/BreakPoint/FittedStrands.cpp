#include "PlayerLook.h"
#include "CourtGroom.h"
#include "StrokeBreath.h"
#include "HarbourFace.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryReader.h"

namespace
{
float Hairline(const FVector& P,bool Coils)
{
    return Harbour::CourtGroom::Taper(float(P.X),float(FMath::Abs(P.Y)),float(P.Z),Coils);
}

// Scalp ribbons follow the head rigidly. Keep the eyebrows separate
// so an expression can move them without re-uploading the whole groom.
struct FLocks
{
    TArray<FVector> Vertices,Normals;
    TArray<int32> Faces;
    TArray<FColor> Colors;

    TArray<FVector2D> RibbonUV;
    TArray<FProcMeshTangent> Tangents;
    bool Trimmed=false;
    bool FibreLight=false;

    int32 Vertex(const FVector& P,const FVector& Normal,FLinearColor Ink,
                 const FVector& Along,float Side,float T)
    {
        int32 Index=Vertices.Add(P);
        const FVector N=Normal.GetSafeNormal();
        Normals.Add(N);
        if (FibreLight)
        {
            // Linear 8-bit colour leaves very few levels in near-black
            // hair. Store the square root and decode it in the shader.
            Ink.R=FMath::Sqrt(Ink.R);
            Ink.G=FMath::Sqrt(Ink.G);
            Ink.B=FMath::Sqrt(Ink.B);
            RibbonUV.Emplace(Side,T);
            FVector Axis=FVector::VectorPlaneProject(Along,N).GetSafeNormal();
            if (Axis.IsNearlyZero())
            {
                const FVector Reference=FMath::Abs(N.Z)<.93 ? FVector::UpVector : FVector::ForwardVector;
                Axis=FVector::CrossProduct(N,Reference).GetSafeNormal();
            }
            Tangents.Emplace(Axis,false);
        }
        Colors.Add(Ink.ToFColor(false));
        return Index;
    }

    void Draw(UProceduralMeshComponent* Head,UMaterialInterface* Brush)
    {
        const int32 Id=Head->GetNumSections();
        Head->CreateMeshSection(Id,Vertices,Faces,Normals,RibbonUV,Colors,Tangents,false);
        Head->SetMaterial(Id,Brush);
    }

    void Ribbon(const FVector* P,int32 Knots,int32 Kind,FVector Normal,FLinearColor Dye,
                FRandomStream& Random,bool Small,bool Coils)
    {
        const float Length=float(FVector::Dist(P[0],P[Knots-1]));
        if (Length<.012f) return;
        int32 Segments=Kind==0 ? (Small ? 3 : (Length>1.1f || Coils ? 7 : 4)) :
                       Kind==1 ? 3 : Length>.58f ? 3 : 1;
        Segments=FMath::Min(Segments,Knots-1);
        float Radius=Kind==0 ? (Small ? .138f : Coils?.068f:.052f) :
                     Kind==1 ? .0081f : .0094f;
        if (Trimmed && Kind==0)
        {
            float Arc=0;
            for (int K=1;K<Knots;++K) Arc+=float(FVector::Dist(P[K-1],P[K]));
            Segments=FMath::Min(Harbour::CourtGroom::Steps(Arc,Length,Small),Knots-1);
            Radius=Harbour::CourtGroom::Radius(Hairline(P[0],Coils),Coils,Small);
        }
        Radius*=Random.FRandRange(.72f,1.28f);
        FVector Initial=FVector::CrossProduct(Normal,P[1]-P[0]).GetSafeNormal();
        if (Initial.IsNearlyZero()) Initial=FVector::CrossProduct(Normal,FVector::RightVector).GetSafeNormal();
        FVector Last=Initial;
        const double Twist=Random.FRandRange(-.56f,.56f);
        const float Gain=Random.FRandRange(.81f,1.23f);
        const bool Brow=Trimmed && Kind==1;
        const float Tail=Brow ? Harbour::CourtGroom::BrowTail(float(FMath::Abs(P[0].Y))) : 0.f;
        const int32 Base=Vertices.Num();
        for (int32 J=0;J<=Segments;++J)
        {
            float U=float(J)/Segments;
            int32 K=FMath::RoundToInt(U*(Knots-1));
            FVector Along=(P[FMath::Min(Knots-1,K+1)]-P[FMath::Max(0,K-1)]).GetSafeNormal();
            FVector Right=FVector::CrossProduct(Normal,Along).GetSafeNormal();
            if (FVector::DotProduct(Right,Last)<0) Right*=-1.;
            Right=(Right+Last*.28).GetSafeNormal();
            Last=Right;
            FVector Across=Right+Normal*Twist;
            float Width=Radius*(1.f-.971f*U*U);
            const float Light=Kind==0 ? .47f+.57f*U+.24f*FMath::Sin(UE_PI*U) : 1.09f+.32f*U;
            FLinearColor Ink=Dye*(Gain*Light);
            if (Brow)
            {
                // Finer, lighter vellus hairs blend the tail into the temple.
                Width*=1.f-Tail*(.21f+.20f*U);
                Ink+=FLinearColor(.043f,.023f,.014f,0.f)*((.11f+.95f*Tail)*(1.f+U)*Gain);
            }
            FVector Centre=Normal;
            if (FibreLight)
            {
                const FVector Rise=FVector::VectorPlaneProject(Normal,Along).GetSafeNormal();
                Centre=Normal*.57+Rise*.43;
            }
            int32 A=Vertex(P[K]-Across*Width,Centre-Right*.23,Ink,Along,-1.f,U);
            Vertex(P[K]+Across*Width,Centre+Right*.24,Ink*1.115f,Along,1.f,U);
            if (A==Base) continue;
            if (FVector::DotProduct(FVector::CrossProduct(Across,Along),Normal)>0)
                Faces.Append({A-2,A,A-1,A-1,A,A+1});
            else
                Faces.Append({A-2,A-1,A,A-1,A+1,A});
        }
    }
};

FVector ReadGuide(FMemoryReader& File,double Unit)
{
    int16 X,Y,Z;
    File<<X<<Y<<Z;
    return FVector(X,Y,Z)*Unit;
}
}

int32 PlayerLook::Strands(UProceduralMeshComponent* Head,int32 Skin,int32 Identity)
{
    const auto& Profile=Harbour::Profile(Identity);
    const FString Folder=HarbourFace::PlayerDirectory();
    const FString Name=FString(UTF8_TO_TCHAR(Profile.Slot));
    const FString Path=Folder/(Name+TEXT(".style"));
    TArray<uint8> Bytes;
    if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(Bytes,*Path) || Bytes.Num()>8*1024*1024) return INDEX_NONE;
    FMemoryReader File(Bytes);
    int32 Version=0,Count=0,Groups=0;
    File<<Version<<Count<<Groups;
    auto* Surface=Head->GetProcMeshSection(Skin);
    if (Version!=1 || !Surface || Count!=Surface->ProcVertexBuffer.Num() ||
        Count<100 || Count>File.TotalSize()-File.Tell() || Groups<2 || Groups>4) return INDEX_NONE;
    auto* Brush=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/HarbourPlayers/M_Hair.M_Hair"),nullptr,LOAD_NoWarn);
    if (!Brush) return INDEX_NONE;
    TArray<uint8> Coverage;
    Coverage.SetNumUninitialized(Count);
    File.Serialize(Coverage.GetData(),Count);
    const bool Fitted=Harbour::StrokeBreath::Fitted(Identity);
    auto* Fibre=Fitted && Groups==2 ? LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/HarbourPlayers/M_CourtHair.M_CourtHair"),nullptr,LOAD_NoWarn) : nullptr;
    FLocks Full,Low,Brows;
    Full.Trimmed=Low.Trimmed=Fitted;
    Brows.Trimmed=Fitted && Groups==2;
    Full.FibreLight=Fibre!=nullptr;
    const auto Dye=PlayerLook::Color(Profile.HairColor);
    const bool Coils=Profile.Hair==Harbour::Haircut::Curl;
    FRandomStream Random(516+Identity),Small(61+Identity);
    for (int32 I=0;I<Groups;++I)
    {
        int32 Kind=0,Total=0,Knots=0;
        File<<Kind<<Total<<Knots;
        if (Kind!=I || Total<1 || Total>22000 || Knots<2 || Knots>16 ||
            File.TotalSize()-File.Tell()<6LL*Total*(Knots+1)) return INDEX_NONE;
        for (int J=0;J<Total;++J)
        {
            const FVector N=ReadGuide(File,1./16384.);
            FVector Positions[16];
            for (int K=0;K<Knots;++K) Positions[K]=ReadGuide(File,1./512.);
            (Kind==1 ? Brows : Full).Ribbon(Positions,Knots,Kind,N,Dye,Random,false,Coils);
            if (!Kind && J%9==0) Low.Ribbon(Positions,Knots,Kind,N,Dye,Small,true,Coils);
        }
    }
    if (File.IsError() || File.Tell()!=Bytes.Num()) return INDEX_NONE;
    // Use the skin's own triangles for the roots, so all four density
    // channels follow the same surface through blinks, movement and LOD.
    for (int32 I=0;I<Count;++I)
    {
        auto& V=Surface->ProcVertexBuffer[I];
        V.Color.A=Fitted ? uint8(FMath::RoundToInt(255.f*Harbour::CourtGroom::Density(
            Coverage[I]/255.f,Hairline(V.Position,Coils)))) : Coverage[I];
    }
    const int32 Part=Head->GetNumSections();
    Full.Draw(Head,Fibre ? Fibre : Brush);
    Low.Draw(Head,Brush);
    Brows.Draw(Head,Brush);
    Head->SetMeshSectionVisible(Part+1,false);
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_GROOM %s close=%d far=%d"),*Name,Full.Vertices.Num(),Low.Vertices.Num());
    return Part;
}
