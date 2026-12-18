#include "FloodlightShadows.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "StrokePose.h"

namespace
{
// The first two values identify skeleton joints. The final segment
// follows the string bed. Its low opacity accounts for open space.
struct FCaster
{
    int32 A,B;
    double First,Last,Strength;
};
constexpr FCaster FloodShadowCasters[]={
    {0,1,16.,14.,.91},{1,2,14.,13.,.99},{10,13,8.9,8.9,.39},{2,3,6.5,10.,.83},
    {4,5,9.,7.1,.88},{7,8,9.,7.1,.88},{5,6,6.,4.2,.93},{8,9,6.,4.2,.93},
    {10,11,5.9,4.9,.73},{11,12,4.7,3.5,.76},{13,14,5.9,4.9,.73},{14,15,4.7,3.5,.76},
    {15,16,1.7,1.6,.49},{16,17,9.4,8.2,.32}
};
constexpr int32 FloodShadowSection=2;
}

void FFloodlightShadows::Capture(int32 End,const FTransform& World,const Harbour::Pose& Pose)
{
    auto ToCourt=[&](Harbour::Vec P){return World.TransformPosition(FVector(P.z,P.x,P.y)*100.);};
    for (int32 I=0;I<16;++I) Bones[End][I]=ToCourt(Pose.joint[I]);
    const auto Shaft=Pose.bone[16].up;
    Bones[End][16]=ToCourt(Pose.joint[16]+Shaft*.316f);
    Bones[End][17]=ToCourt(Pose.joint[16]+Shaft*.597f);
}

// Project the posed body onto a horizontal court. Each segment spans one
// transparent quad. Its shader softens the silhouette by the angular size
// of the light. No extra shadow-map renders or per-bone materials.
void FFloodlightShadows::Render(UProceduralMeshComponent* Floor,bool Night)
{
    if (!Night)
    {
        if (Visible) Floor->SetMeshSectionVisible(FloodShadowSection,false);
        Visible=false;
        return;
    }
    const bool Initial=Points.IsEmpty();
    UMaterialInterface* Material=nullptr;
    if (Initial)
    {
        Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Harbour/M_FloodPrint.M_FloodPrint"),nullptr,LOAD_NoWarn);
        if (!Material) return;
        constexpr int32 N=4*2*4*UE_ARRAY_COUNT(FloodShadowCasters);
        Points.SetNumUninitialized(N);
        Plane.SetNumUninitialized(N);
        Start.SetNumUninitialized(N);
        Finish.SetNumUninitialized(N);
        Optics.SetNumUninitialized(N);
        for (int32 I=0;I<N;I+=4) Faces.Append({I,I+1,I+2,I,I+2,I+3});
    }
    int32 At=0;
    for (const auto& Figure:Bones)
    for (int32 L=0;L<4;++L)
    {
        const FVector Light=Mount(L);
        const double D=FVector::DistSquared(Figure[0],Light);
        const double Energy=.093*FMath::Min(1.1,4300000./FMath::Max(1000.,D));
        FVector Projected[18];
        for (int32 I=0;I<18;++I)
        {
            const FVector P=Figure[I];
            const double Rise=(P.Z-.239)/FMath::Max(320.,Light.Z-P.Z);
            Projected[I]=P+(P-Light)*Rise;
        }
        for (auto& Bone:FloodShadowCasters)
        {
            const FVector A=Projected[Bone.A],B=Projected[Bone.B];
            const double Length=FVector::Dist2D(A,B);
            const FVector Along=Length>.01 ? (B-A)/Length : FVector(1.,0.,0.);
            const FVector Across(-Along.Y,Along.X,0.);
            const double PenA=2.39+Figure[Bone.A].Z*.072,PenB=2.39+Figure[Bone.B].Z*.072;
            const double Radius=FMath::Max(Bone.First+PenA,Bone.Last+PenB)+1.71;
            for (int32 Corner=0;Corner<4;++Corner,++At)
            {
                const double X=Corner==1 || Corner==2 ? Length+Radius : -Radius;
                const double Y=Corner>=2 ? Radius : -Radius;
                Points[At]=A+Along*X+Across*Y;
                Plane[At]=FVector2D(X,Y);
                Start[At]=FVector2D(Length,Bone.First);
                Finish[At]=FVector2D(Bone.Last,PenA);
                Optics[At]=FVector2D(PenB,Energy*Bone.Strength);
            }
        }
    }
    check(At==Points.Num());
    const TArray<FVector> Normals;
    const TArray<FProcMeshTangent> Tangents;
    if (Initial)
    {
        Floor->CreateMeshSection(FloodShadowSection,Points,Faces,Normals,Plane,Start,Finish,Optics,{},Tangents,false);
        Floor->SetMaterial(FloodShadowSection,Material);
    }
    else Floor->UpdateMeshSection(FloodShadowSection,Points,Normals,Plane,Start,Finish,Optics,{},Tangents);
    if (!Visible) Floor->SetMeshSectionVisible(FloodShadowSection,true);
    Visible=true;
}
