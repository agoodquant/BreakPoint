#include "HarbourFace.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
FVector CourtSpace(Harbour::Vec V) {return FVector(V.z,V.x,V.y)*100;}
}

void FHarbourExpression::Bind(UProceduralMeshComponent* Head,int32 Face,int32 Left,int32 Right,
                              TConstArrayView<float> NeckWeights)
{
    // A globe is kept spherical. Rotate its optical axis inside the socket
    // so the cornea can track independently of the skull.
    for (int32 E=0;E<2;++E)
    {
        auto& Eye=Eyes[E];
        Eye.Section=E==0 ? Left : Right;
        const auto& Vertices=Head->GetProcMeshSection(Eye.Section)->ProcVertexBuffer;
        const FVector Center=Head->GetProcMeshSection(Eye.Section)->SectionLocalBox.GetCenter();
        Eye.Offset=float(Center.Y*.01);
        for (const auto& V:Vertices)
        {
            Eye.Points.Add(V.Position);
            Eye.RestDepths.Add(V.Position.X);
            Eye.Direction.Add((V.Position-Center).GetSafeNormal());
            Eye.Coordinates.Add(V.UV0);
        }
    }
    // Compute sparse controls from the fitted head. Measurements are cm
    // relative to the eye midpoint. All motion uses the original rest shape.
    SkinSection=Face;
    Lids.Bind(Head,Face);
    for (const auto& V:Head->GetProcMeshSection(Face)->ProcVertexBuffer) Skin.Add(V.Position);
    int32 Index=-1;
    for (const auto& V:Head->GetProcMeshSection(Face)->ProcVertexBuffer)
    {
        const FVector P=V.Position;
        ++Index;
        Normals.Add(V.Normal);
        const double U=FMath::Abs(P.Y);
        const double EyeX=FMath::Abs(U-50.*(FMath::Abs(Eyes[0].Offset)+FMath::Abs(Eyes[1].Offset)));
        // Roll the lids around each eye to a common curved seam. Displacing
        // both rims by a fixed distance would cross them at the corners.
        const double Mask=FMath::SmoothStep(8.13,8.94,P.X)*(1-FMath::SmoothStep(.88,1.57,EyeX));
        const double LidMask=Mask*FMath::SmoothStep(-.91,.01,P.Z)*(1-FMath::SmoothStep(.93,1.74,P.Z));
        const FVector Blink=Lids.CloseAt(P,Skin);
        const double Jaw=FMath::SmoothStep(6.0,9.5,P.X)*FMath::SmoothStep(6.0,7.1,-P.Z)
                        *(1-FMath::SmoothStep(10.4,11.8,-P.Z));
        const double Brow=Mask*FMath::SmoothStep(1.0,1.5,P.Z)*(1-FMath::SmoothStep(2.2,3.4,P.Z));
        // Keep the lip seal intact. The cheeks and corners of the mouth
        // move with the jaw while the eyebrows react independently.
        const double Cheek=FMath::SmoothStep(7.0,8.7,P.X)*FMath::SmoothStep(1.2,2.8,U)
            *(1-FMath::SmoothStep(4.5,6.5,U))*(1-FMath::SmoothStep(.7,2.5,FMath::Abs(P.Z+2.54)));
        const double Corner=FMath::SmoothStep(8.,9.22,P.X)*FMath::SmoothStep(.8,2.42,U)
            *(1-FMath::SmoothStep(2.76,3.97,U))*(1-FMath::SmoothStep(.16,1.51,FMath::Abs(P.Z+5.61)));
        const double Nose=FMath::SmoothStep(10.,10.42,P.X)*(1-FMath::SmoothStep(.67,1.84,U))
            *(1-FMath::SmoothStep(.22,1.34,FMath::Abs(P.Z+3.47)));
        const double Side=FMath::Sign(P.Y);
        const double Upper=LidMask*FMath::SmoothStep(-.47,.81,P.Z);
        const FVector Effort(-.061*Jaw+.032*Cheek,-P.Y*.017*Brow+Side*.033*Nose,
                              -.131*Jaw-.11*Brow+.052*Cheek);
        const FVector Breath(-.031*Jaw,Side*.042*Nose,-.073*Jaw-.025*Corner);
        const FVector Smile(-.061*Corner+.057*Cheek,Side*(.097*Corner+.014*Cheek),
            .196*Corner+.109*Cheek+.042*Brow);
        const FVector Disappointment(.024*Corner,-Side*.027*Corner,
            -.059*Corner-.054*Cheek+(.122-.042*U)*Brow);
        // Use the weight from the unwarped bind pose. Reclassifying skin
        // after it is stretched would grab the underside of a long chin.
        const double Neck=NeckWeights[Index];
        if (Neck>0 || !Blink.IsNearlyZero() || !Effort.IsNearlyZero() || Corner>0 || Nose>0)
            Controls.Add({Index,P,Blink,Effort,V.Normal,Breath,Smile,Disappointment,Neck,Upper});
    }
}

void FHarbourExpression::Animate(UProceduralMeshComponent* Head,const Harbour::Pose& Pose,Harbour::Vec NeckAnchor,bool Close,bool Evening)
{
    const auto& Frame=Pose.bone[3];
    const FQuat Facing=FRotationMatrix::MakeFromXZ(CourtSpace(Frame.front),CourtSpace(Frame.up)).ToQuat();
    const FVector Center=CourtSpace(Pose.joint[3]);
    Head->SetRelativeLocationAndRotation(Center,Facing);
    if (!Close && !Detailed) return;
    if (Detailed!=Close && HairSection!=INDEX_NONE)
    {
        Head->SetMeshSectionVisible(HairSection,Close);
        Head->SetMeshSectionVisible(HairSection+1,!Close);
    }
    if (Detailed!=Close && Lids.Section!=INDEX_NONE) Head->SetMeshSectionVisible(Lids.Section,Close);
    Detailed=Close;
    if (!Close) { Focus.Blink=0; Focus.Exertion=0; }

    if (auto* SkinMaterial=Cast<UMaterialInstanceDynamic>(Head->GetMaterial(SkinSection)))
        SkinMaterial->SetScalarParameterValue(TEXT("Exertion"),Focus.Perspiration);
    for (auto& Eye:Eyes)
    {
        if (auto* Cornea=Cast<UMaterialInstanceDynamic>(Head->GetMaterial(Eye.Section)))
        {
            // A smaller aperture for sunlit courts and a near fixation.
            const float Radius=(Evening?.087f:.066f)-.0038f*Focus.Vergence;
            Cornea->SetScalarParameterValue(TEXT("PupilRadius"),Radius);
        }
        const float Yaw=Focus.EyesX-FMath::Atan(Eye.Offset*Focus.Vergence);
        const FQuat EyeRotation=FRotator(FMath::RadiansToDegrees(-Focus.EyesY),FMath::RadiansToDegrees(Yaw),0).Quaternion();
        for (int32 I=0;I<Eye.Direction.Num();++I)
        {
            const FVector Iris=EyeRotation.UnrotateVector(Eye.Direction[I]);
            Eye.Coordinates[I]=FVector2D(.5+.5*Iris.Y,.5-.5*Iris.Z);
        }
        // Retract the cornea slightly under the closing lids.
        const float Closure=FMath::SmoothStep(.48f,.95f,Focus.Blink);
        for (int32 I=0;I<Eye.Points.Num();++I)
            Eye.Points[I].X=Eye.RestDepths[I]-.12*Closure;
        Head->UpdateMeshSection(Eye.Section,Eye.Points,TArray<FVector>(),Eye.Coordinates,TArray<FColor>(),TArray<FProcMeshTangent>());
    }
    // The base of the neck stays in the shirt while the skull turns to
    // follow the toss. Only skin below the jaw participates in this bend.
    const FVector Pivot(-3.86,0.,-15.12);
    const auto& Chest=Pose.bone[1];
    const FQuat Torso=FRotationMatrix::MakeFromXZ(CourtSpace(Chest.front),CourtSpace(Chest.up)).ToQuat();
    const FQuat Relative=Facing.Inverse()*Torso;
    const FVector Base=Facing.UnrotateVector(CourtSpace(NeckAnchor)-Center);
    for (const auto& V:Controls)
    {
        const double Shut=Focus.Blink+(Close?Focus.Squint:0.)*(1.-Focus.Blink);
        FVector P=V.Rest+V.Blink*Shut+V.Effort*Focus.Exertion;
        if (Close)
        {
            P+=V.Breath*Focus.Breath;
            P+=(Focus.Reaction>0 ? V.Smile*Focus.Reaction : V.Disappointment*(-Focus.Reaction));
            P.Z+=.773*V.Lid*Focus.LidFollow*(1.-Shut);
        }
        if (V.Neck>0)
        {
            // Interpolate the centreline and turn the cross section about
            // it. Mixing two full skin positions would squeeze the throat
            // shut as the shoulders turn away from the chin.
            const FVector Spine(Pivot.X,0,P.Z);
            const FVector Anchor=Base+Relative.RotateVector(Spine-Pivot);
            const auto Turn=FQuat::FastLerp(FQuat::Identity,Relative,V.Neck).GetNormalized();
            P=FMath::Lerp(Spine,Anchor,V.Neck)+Turn.RotateVector(P-Spine);
            // The front of the neck slips inside the V-neck before it
            // reaches the chest panel. Ease it inward below the binding.
            const FVector Local=Relative.UnrotateVector(P-Base);
            const double Under=FMath::SmoothStep(1.8,5.35,-Local.Z);
            const double Front=FMath::SmoothStep(2.25,5.64,Local.X);
            if (Under*Front>0)
                P-=Relative.RotateVector(FVector(2.27*Under*Front*V.Neck,0.,0.));
            Normals[V.Index]=Turn.RotateVector(V.Normal);
        }
        Skin[V.Index]=P;
    }
    if (Close) Lids.Update(Head,Skin,Focus.Blink+Focus.Squint*(1.-Focus.Blink));
    Head->UpdateMeshSection(SkinSection,Skin,Normals,TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>());
}
