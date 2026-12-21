#include "HarbourFace.h"
#include "Engine/Texture2D.h"
#include "PlayerLook.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"

namespace
{
// Preserve the two lines between mastoid and clavicle when extending a
// cropped head into a moving collar. Use the same radial derivative for
// the shading normal, including the shallow hollow behind each tendon.
void ShapeThroat(FVector& P,FVector& Normal,double Jaw,bool Fitted)
{
    const double Depth=-P.Z;
    const double Gain=(1.-Jaw)*FMath::SmoothStep(5.21,9.17,Depth)*(1.-FMath::SmoothStep(15.8,19.1,Depth));
    if (Gain<=0) return;
    const FVector Ray(P.X+3.86,P.Y,0);
    const double Radius=Ray.Size();
    if (Radius<2.8) return;
    const FVector Out=Ray/Radius;
    const double Side=FMath::Sign(P.Y);
    const FVector Across(-FMath::Abs(Out.Y),Side*Out.X,0);
    const double Angle=FMath::Atan2(FMath::Abs(Ray.Y),Ray.X);
    const double Path=1.76-.107*(Depth-5.5);
    const double U=(Angle-Path)/.191,V=(Angle-Path-.29)/.218;
    // With a moving muscle the bind shape only needs a faint ridge
    // under the ear. A second full ridge would remain fixed on a turn.
    const double Rest=Fitted ? .27 : 1.;
    const double Tendon=Rest*.296*FMath::Exp(-U*U);
    const double Groove=-Rest*.124*FMath::Exp(-V*V);
    const double Slope=-2.*(Tendon*U/.191+Groove*V/.218);
    const double Throat=FMath::Exp(-FMath::Square(Angle/.29)-FMath::Square((Depth-12.4)/1.64));
    P+=Out*(Gain*(Tendon+Groove+.218*Throat));
    Normal=(Normal-(Across/Radius-FVector::UpVector*.107)*(Gain*Slope)
        +Across*(Gain*Throat*5.18*Angle/Radius)-FVector::UpVector*(Gain*.16*Throat*(Depth-12.4))).GetSafeNormal();
}

struct FHeadPart
{
    FString Name;
    FBox Bounds{ForceInit};
    TArray<FVector> Points,Normals;
    TArray<FProcMeshTangent> Tangents;
    TArray<FVector2D> UV;
    TArray<int32> Faces;

    TArray<FColor> Pigment;

    bool Read(FMemoryReader& File,int32 Version)
    {
        int32 N=0,Triangles=0;
        const int64 Start=File.Tell();
        int32 Length=0;
        File << Length;
        if (File.IsError() || Length < -256 || Length>256) return false;
        File.Seek(Start);
        File << Name << N << Triangles;
        if (File.IsError() || N<=0 || N>200000 || Triangles<=0 || Triangles>400000 ||
            File.TotalSize()-File.Tell()<44LL*N+12LL*Triangles) return false;
        Points.Reserve(N);
        Normals.Reserve(N);
        Tangents.Reserve(N);
        UV.Reserve(N);
        for (int32 I=0;I<N;++I)
        {
            FVector3f Point,Normal,Tangent;
            FVector2f Tex;
            File << Point << Normal << Tangent << Tex;
            if (Point.ContainsNaN() || Normal.ContainsNaN() || Tangent.ContainsNaN() || Tex.ContainsNaN()) return false;
            Bounds+=FVector(Point);
            Points.Emplace(Point);
            Normals.Emplace(Normal);
            Tangents.Emplace(FVector(Tangent),false);
            UV.Emplace(Tex);
        }
        Faces.SetNumUninitialized(3*Triangles);
        for (auto& Index:Faces)
        {
            File << Index;
            if (!Points.IsValidIndex(Index)) return false;
        }
        if (Version==2 && Name.StartsWith(TEXT("head_")))
        {
            if (File.TotalSize()-File.Tell()<3LL*N) return false;
            Pigment.Reserve(N);
            for (int32 I=0;I<N;++I)
            {
                uint8 Brow,Beard,Moustache;
                File<<Brow<<Beard<<Moustache;
                Pigment.Emplace(Brow,Beard,Moustache,0);
            }
        }
        return !File.IsError();
    }
};

bool ApplySkin(UMaterialInstanceDynamic& Material,int32 Identity,bool Relief)
{
    auto Bind=[&Material](const FString& Leaf,const FName Parameter)
    {
        const FString Path=TEXT("/Game/HarbourPlayers/")+Leaf+TEXT(".")+Leaf;
        UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*Path,nullptr,LOAD_NoWarn);
        if (!Texture) return false;
        Material.SetTextureParameterValue(Parameter,Texture);
        return true;
    };
    if (Relief)
    {
        const FString Slot=UTF8_TO_TCHAR(Harbour::Profile(Identity).Slot);
        if (!Bind(Slot+TEXT("_Press"),TEXT("Press")) || !Bind(Slot+TEXT("_Lift"),TEXT("Lift")))
            return false;
    }
    const int32 Source=PlayerLook::BlendSource[Identity];
    for (const bool First:{true,false})
    {
        const FString Prefix=First ? TEXT("First") : TEXT("Second");
        const FString Name=UTF8_TO_TCHAR(Harbour::Profile(First?Identity:Source).Slot);
        for (const TCHAR* Kind:{TEXT("_Skin"), TEXT("_N"), TEXT("_AO")})
            if (!Bind(Name+Kind,FName(*(Prefix+Kind)))) return false;
    }
    Material.SetScalarParameterValue(TEXT("Blend"),PlayerLook::BlendAmount[Identity]);
    Material.SetVectorParameterValue(TEXT("Fiber"),PlayerLook::Color(Harbour::Profile(Identity).HairColor));
    return true;
}

}

FString HarbourFace::PlayerDirectory()
{
#if WITH_EDITOR
    return FPaths::ProjectSavedDir()/TEXT("Players");
#else
    return FPaths::ProjectContentDir()/TEXT("HarbourPlayers/Athletes");
#endif
}

bool HarbourFace::Create(UProceduralMeshComponent* Head,int32 Identity,UMaterialInterface* Paint,FHarbourExpression& Expression)
{
    const FString Slot=UTF8_TO_TCHAR(Harbour::Profile(Identity).Slot);
    TArray<uint8> Bytes;
    FString FileName=PlayerDirectory()/(Slot+TEXT(".look"));
#if WITH_EDITOR
    if (!FPaths::FileExists(FileName)) FileName=PlayerDirectory()/(Slot+TEXT(".bin"));
#endif
    if (!FPaths::FileExists(FileName) || !FFileHelper::LoadFileToArray(Bytes,*FileName)) return false;
    FMemoryReader File(Bytes);
    if (Bytes.Num()>32*1024*1024) return false;
    int32 Version=0,Count=0;
    File << Version << Count;
    if ((Version!=1 && Version!=2) || Count<3 || Count>32) return false;
    TArray<FHeadPart> Parts;
    Parts.SetNum(Count);
    for (auto& Part:Parts)
        if (!Part.Read(File,Version)) return false;
    if (File.Tell()!=Bytes.Num()) return false;

    const bool Fitted=Harbour::StrokeExpression::Fitted(Identity);
    auto* Skin=Fitted ? LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/HarbourPlayers/M_Finals.M_Finals"),nullptr,LOAD_NoWarn) : nullptr;
    const bool Relief=Skin!=nullptr;
    if (!Skin) Skin=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/HarbourPlayers/M_TourFace.M_TourFace"),nullptr,LOAD_NoWarn);
    if (!Skin) return false;

    // Find the eye globes and the skin independently of the preset's slot order.
    // Left/right names vary across editor versions. The two globe centres give
    // us a stable scale and origin in centimetres, even with different statures.
    FHeadPart* Surface=nullptr;
    TArray<FHeadPart*> Eyes;
    for (auto& Part:Parts)
    {
        if (!Surface || Part.Bounds.GetSize().Z>Surface->Bounds.GetSize().Z) Surface=&Part;
        const auto Size=Part.Bounds.GetSize();
        if (Part.Name.Contains(TEXT("eye")) && Size.GetMin()>1.65 && Size.GetMax()<3.6)
            Eyes.Add(&Part);
    }
    if (!Surface || Eyes.Num()!=2)
    {
        UE_LOG(LogTemp,Warning,TEXT("BP_FACE %s needs two eyeballs, found %d"),*Slot,Eyes.Num());
        return false;
    }
    const auto A=Eyes[0]->Bounds.GetCenter(),B=Eyes[1]->Bounds.GetCenter();
    const FVector Mid=(A+B)*.5;
    const double Separation=FVector::Dist(A,B);
    if (Separation<4.7 || Separation>8.5) return false;
    const FVector Width=(A-B).GetSafeNormal2D();
    FVector Front=FVector::CrossProduct(Width,FVector::UpVector);
    if (FVector::DotProduct(Front,Mid-Surface->Bounds.GetCenter())<0) Front*=-1;
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Front);
    const double Scale=6.28/Separation;
    auto Map=[&](const FVector& Direction)
    {
        return FVector(FVector::DotProduct(Direction,Front),FVector::DotProduct(Direction,Right),Direction.Z);
    };
    auto* EyePaint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/HarbourPlayers/M_Eyes.M_Eyes"),nullptr,LOAD_NoWarn);
    if (!EyePaint) return false;
    auto* Dental=Fitted ? LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/HarbourPlayers/M_Dental.M_Dental"),nullptr,LOAD_NoWarn) : nullptr;
    int32 Section=0,SkinIndex=INDEX_NONE,TeethIndex=INDEX_NONE;
    TArray<int32> Globes;
    TArray<float> NeckWeights;
    NeckWeights.Reserve(Surface->Points.Num());
    for (auto& Part:Parts)
    {
        const bool Eye=Eyes.Contains(&Part);
        const bool Teeth=Part.Name.Contains(TEXT("teeth"));
        TArray<FVector2D> Atlas;
        if (Eye) Atlas=Part.UV;
        if (&Part!=Surface && !Eye && !Teeth) continue;
        for (int32 I=0;I<Part.Points.Num();++I)
        {
            const FVector Offset=Map(Part.Points[I]-Mid)*Scale;
            if (Eye)
            {
                const FVector Iris=Map(Part.Points[I]-Part.Bounds.GetCenter()).GetSafeNormal();
                Part.UV[I]=FVector2D(.5+Iris.Y*.5,.5-Iris.Z*.5);
            }
            // Fit the eyes at the original gaze line. Taper the lower neck
            // into the independent neck joint inside the shirt collar.
            FVector P=Offset+FVector(8.25,0,.48);
            FVector N=Map(Part.Normals[I]).GetSafeNormal();
            if (&Part==Surface)
            {
                // Lower the upper lid slightly toward the limbus. Fade out
                // before the inner canthus and the brow, preserving the orbit.
                const double DX=(FMath::Abs(P.Y)-3.14)/1.32;
                const double DZ=(P.Z-.88)/.46;
                const double Weight=FMath::Exp(-DX*DX-DZ*DZ)*FMath::SmoothStep(8.6,9.2,P.X);
                P.Z-=.067*Weight;
                P.X+=.034*Weight;

                // Continue the neck to a narrow ring well beneath the jersey.
                // Keep the chin and jaw at the original MetaHuman proportions.
                // Below the chin the raw neck joins the shoulders at a
                // different height on every athlete. A height-only warp
                // would pull the jaw down and leave the beard suspended.
                const double Jaw=FMath::SmoothStep(3.65,6.21,P.X)*
                                 (1-FMath::SmoothStep(13.22,16.04,-P.Z));
                // A longer falloff at the nape keeps the head from sitting
                // on a rigid column. The front only moves below the mandible.
                const double FrontWeight=FMath::SmoothStep(-3.4,4.35,P.X);
                const double T=(1-Jaw)*FMath::SmoothStep(5.91+4.81*FrontWeight,13.38+1.54*FrontWeight,-P.Z);
                NeckWeights.Add(float(T));
                const FVector Radial=FVector(P.X+1.51,P.Y,0).GetSafeNormal();
                const double Lower=FMath::SmoothStep(11.68,16.51,-P.Z);
                P.X=FMath::Lerp(P.X,-3.86+Radial.X*(5.49+.64*Lower),T);
                P.Y=FMath::Lerp(P.Y,Radial.Y*(5.62+.74*Lower),T);
                P.Z-=T*3.04;
                N=FMath::Lerp(N,Radial,T*.89).GetSafeNormal();
                ShapeThroat(P,N,Jaw,Fitted);
            }
            if (Eye) P.X-=.07;
            Part.Points[I]=P;
            Part.Normals[I]=N;
            Part.Tangents[I].TangentX=Map(Part.Tangents[I].TangentX).GetSafeNormal();
        }
        if (&Part==Surface)
        {
            TArray<int32> Trimmed;
            for (int32 I=0;I<Part.Faces.Num();I+=3)
            {
                if (Part.Points[Part.Faces[I]].Z<-24 || Part.Points[Part.Faces[I+1]].Z<-24 ||
                    Part.Points[Part.Faces[I+2]].Z<-24) continue;
                Trimmed.Append(&Part.Faces[I],3);
            }
            Part.Faces=MoveTemp(Trimmed);
        }
        if (!Part.Faces.Num()) return false;
        if (&Part==Surface)
        {
            SkinIndex=Section;
            if (!Part.Pigment.Num()) Part.Pigment.Init(FColor(0,0,0,0),Part.Points.Num());
        }
        if (Eye) Globes.Add(Section);
        Head->CreateMeshSection(Section,Part.Points,Part.Faces,Part.Normals,Part.UV,Part.Pigment,Part.Tangents,false);
        if (Eye)
        {
            auto& V=Head->GetProcMeshSection(Section)->ProcVertexBuffer;
            for (int32 I=0;I<V.Num();++I) V[I].UV1=Atlas[I];
        }
        if (Teeth) TeethIndex=Section;
        UMaterialInterface* Material=Eye ? EyePaint : Teeth ? (Dental ? Dental : Paint) : Skin;
        auto* Instance=UMaterialInstanceDynamic::Create(Material,Head);
        if (&Part==Surface && !ApplySkin(*Instance,Identity,Relief)) return false;
        const FLinearColor Tone=PlayerLook::FaceTint(Identity);
        Instance->SetVectorParameterValue(TEXT("Color"),Teeth ? FLinearColor(.49f,.43f,.35f) : Tone);
        if (Eye)
        {
            constexpr uint32 Iris[]={0x5d3922,0x492e1b,0x566467,0x675033,0x58331e,0x663816,
                                     0x412d1c,0x413024,0x472818,0x422e1b,0x51665d,0x49261c};
            Instance->SetVectorParameterValue(TEXT("Iris"),PlayerLook::Color(Iris[Identity]));
        }
        Head->SetMaterial(Section++,Instance);
    }
    if (Globes.Num()!=2 || SkinIndex==INDEX_NONE) return false;
    if (Fitted && Dental)
    {
        const bool Ready=Expression.Rig.Bind(Head,SkinIndex,TeethIndex,PlayerDirectory()/(Slot+TEXT(".act")));
        UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_EXPRESSIONS %s ready=%d"),*Slot,int32(Ready));
    }
    Expression.Bind(Head,SkinIndex,Globes[0],Globes[1],NeckWeights);
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_FACE %s sections=%d eye distance=%.2f cm"),*Slot,Section,Separation);
    return true;
}
