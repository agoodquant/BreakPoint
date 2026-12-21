#include "HarbourFace.h"
#include "HarbourNeck.h"
#include "NeckExtension.h"
#include "SkinMoisture.h"
#include "PlayerWork.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
FVector CourtSpace(Harbour::Vec V) {return FVector(V.z,V.x,V.y)*100;}

double BrowWeight(const FVector& P)
{
    const double Span=FMath::Abs(P.Y);
    return FMath::SmoothStep(6.38,8.7,P.X)*FMath::SmoothStep(.55,1.48,Span)*
        (1.-FMath::SmoothStep(4.58,6.22,Span))*FMath::SmoothStep(.92,1.56,P.Z)*
        (1.-FMath::SmoothStep(2.55,3.98,P.Z));
}

FVector BrowMotion(const FVector& P,double Weight,const Harbour::PlayerFocus& Look)
{
    const double Side=FMath::Sign(P.Y);
    const double Inner=1.-FMath::SmoothStep(1.5,4.74,FMath::Abs(P.Y));
    const double Force=Look.Exertion+.25*Look.Squint;
    const double Lift=.157*Side*Look.Brow+.07*Look.Composure+.049*Look.Reaction;
    return FVector(.026*Force,-Side*.086*Force*Inner,
        Lift*(1.-.48*Inner)-Force*(.051+.108*Inner))*Weight;
}
}

void FHarbourExpression::AttachHair(UProceduralMeshComponent* Head,int32 Section)
{
    HairSection=Section;
    if (Section==INDEX_NONE) return;
    const auto& Brows=Head->GetProcMeshSection(Section+2)->ProcVertexBuffer;
    BrowRoots.Reserve(Brows.Num());
    // Keep each strand attached to the fitted brow through a frown.
    // The two sides of a ribbon need the same anchor at the root.
    TArray<int32> Candidates;
    if (Rig.Ready())
        for (const auto& V:Controls) if (V.Brow>0) Candidates.Add(V.Index);
    int32 Anchor=INDEX_NONE;
    for (int32 I=0;I<Brows.Num();++I)
    {
        const auto& P=Brows[I].Position;
        if (I%8==0 && !Candidates.IsEmpty())
        {
            double Best=4.;
            Anchor=INDEX_NONE;
            for (int32 J:Candidates)
            {
                const double D=(P-Skin[J]).SizeSquared();
                if (D<Best) {Best=D;Anchor=J;}
            }
        }
        BrowRoots.Add({P,BrowWeight(P),Anchor});
    }
    BrowVertices.SetNumUninitialized(Brows.Num());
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
        if (Rig.Ready()) Eye.OpticalNormals.SetNumUninitialized(Vertices.Num());
        for (const auto& V:Vertices)
        {
            Eye.Points.Add(V.Position);
            Eye.RestDepths.Add(V.Position.X);
            Eye.Direction.Add((V.Position-Center).GetSafeNormal());
            Eye.Coordinates.Add(V.UV0);
            Eye.Rim.Add(FColor(189,189,128,255));
        }
    }
    // Compute sparse controls from the fitted head. Measurements are cm
    // relative to the eye midpoint. All motion uses the original rest shape.
    SkinSection=Face;
    Lids.Bind(Head,Face,Rig.Ready());
    for (const auto& Point:Lids.Contact) Rig.Face.Moving[Point.Index]=true;
    for (const auto& V:Head->GetProcMeshSection(Face)->ProcVertexBuffer) Skin.Add(V.Position);
    // A globe centre is not an optical axis. Calibrate each eye to its
    // own lid aperture at rest, keeping a small overlap of the upper
    // iris. The correction remains fixed during a blink or a glance.
    for (auto& Eye:Eyes)
    {
        const auto& Rim=Lids.Eyes[int32(Eye.Offset>0)];
        if (Rim.Upper.Indices.Num()<8 || Rim.Lower.Indices.Num()<8) continue;
        const double Y=FMath::Abs(Eye.Offset)*100.;
        const double Upper=Rim.Upper.Sample(Y,Skin).Z;
        const double Lower=Rim.Lower.Sample(Y,Skin).Z;
        const auto& Box=Head->GetProcMeshSection(Eye.Section)->SectionLocalBox;
        const double Bias=FMath::Lerp(Lower,Upper,.566)-Box.GetCenter().Z;
        Eye.RestPitch=FMath::Asin(FMath::Clamp(Bias/FMath::Max(.78,Box.GetExtent().Z),-.25,.17));
    }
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
        const FVector Blink=Rig.Ready() ? FVector::ZeroVector : Lids.CloseAt(P,Skin);
        const double Jaw=FMath::SmoothStep(6.0,9.5,P.X)*FMath::SmoothStep(6.0,7.1,-P.Z)
                        *(1-FMath::SmoothStep(10.4,11.8,-P.Z));
        const double Brow=BrowWeight(P);
        // The rest of the roster uses the smaller sealed-lip model.
        // Both systems share the same neck and measured blink seam.
        const double Cheek=FMath::SmoothStep(7.0,8.7,P.X)*FMath::SmoothStep(1.2,2.8,U)
            *(1-FMath::SmoothStep(4.5,6.5,U))*(1-FMath::SmoothStep(.7,2.5,FMath::Abs(P.Z+2.54)));
        const double Corner=FMath::SmoothStep(8.,9.22,P.X)*FMath::SmoothStep(.8,2.42,U)
            *(1-FMath::SmoothStep(2.76,3.97,U))*(1-FMath::SmoothStep(.16,1.51,FMath::Abs(P.Z+5.61)));
        const double Nose=FMath::SmoothStep(10.,10.42,P.X)*(1-FMath::SmoothStep(.67,1.84,U))
            *(1-FMath::SmoothStep(.22,1.34,FMath::Abs(P.Z+3.47)));
        const double Side=FMath::Sign(P.Y);
        const double Upper=LidMask*FMath::SmoothStep(-.47,.81,P.Z);
        const FVector Effort(-.061*Jaw+.032*Cheek,Side*.033*Nose,-.131*Jaw+.052*Cheek);
        const FVector Breath(-.031*Jaw,Side*.042*Nose,-.073*Jaw-.025*Corner);
        const FVector Smile(-.061*Corner+.057*Cheek,Side*(.097*Corner+.014*Cheek),
            .248*Corner+.123*Cheek);
        const FVector Disappointment(.024*Corner,-Side*.027*Corner,
            -.059*Corner-.054*Cheek);
        // Use the weight from the unwarped bind pose. Reclassifying skin
        // after it is stretched would grab the underside of a long chin.
        const double Neck=NeckWeights[Index];
        // Elliptical cheek pad in centimetres. Stop at the orbital
        // rim, the nose and the corners of the mouth. Store the
        // derivative as well, so its highlight moves with the tissue.
        const FVector Scale(.218,.468,.354);
        const FVector Local=(P-FVector(7.16,Side*4.29,-3.616))*Scale;
        const double Pad=Rig.Ready()?FMath::Max(0.,1.-Local.SizeSquared()):0.;
        const double Soft=Pad*Pad;
        const FVector Falloff=Local*Scale*(-4.*Pad);
        if (Neck>0 || !Blink.IsNearlyZero() || !Effort.IsNearlyZero() || Corner>0 || Nose>0 || Brow>0 ||
            (Rig.Ready() && (Rig.Face.Moving[Index] || Soft>0)))
            Controls.Add({Index,P,Blink,Effort,V.Normal,Breath,Smile,Disappointment,Neck,
                          Harbour::NeckExtension::Travel(P.X,Neck),Upper,Brow,Soft,Falloff});
    }
    // Wide shots only deform the neck. Keep indices into the same bind
    // pose so a camera cut can still restore every face vertex at once.
    for (int32 I=0;I<Controls.Num();++I)
        if (Controls[I].Neck>0.) NeckControls.Add(I);
    Collar.Bind(Head,SkinSection,NeckWeights,true);
    if (Rig.Ready() && Collar.Section!=INDEX_NONE)
        Neckline=MakeShared<FHarbourNeck>(*Head->GetProcMeshSection(Collar.Section),Collar.Indices,NeckWeights);
}

void FHarbourExpression::FinishSkin(UProceduralMeshComponent* Head)
{
    // Fit the hair and cap before splitting the skull. The moving
    // features must inherit any changes to the hairline or eyebrow mask.
    TArray<float> Mask;
    Mask.Init(0.f,Skin.Num());
    for (const auto& V:Controls)
        if (V.Neck==0.) Mask[V.Index]=1.f;
    // Include the stationary wedges around the jaw. Otherwise the
    // shadow of the shoulder would stop at the last animated triangle.
    if (Rig.Ready())
        for (int32 I=0;I<Skin.Num();++I)
            if (Skin[I].Z<2.25) Mask[I]=1.f;
    Features.Bind(Head,SkinSection,Mask,Rig.Ready(),Rig.Ready() ? &Rig : nullptr);
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_SKIN face=%d neck=%d source=%d"),
           Features.Indices.Num(),Collar.Indices.Num(),Skin.Num());
}

void FHarbourExpression::FSkinPatch::Bind(UProceduralMeshComponent* Head,int32 Base,TConstArrayView<float> Weights,
                                          bool RotateNormals,FFinalistRig* LightRig)
{
    const auto* Source=Head->GetProcMeshSection(Base);
    check(Source && Weights.Num()==Source->ProcVertexBuffer.Num());
    FProcMeshSection Remainder=*Source,Moving;
    Remainder.ProcIndexBuffer.Reset();
    TArray<int32> Remap;
    Remap.Init(INDEX_NONE,Weights.Num());
    const auto& Index=Source->ProcIndexBuffer;
    for (int32 I=0;I<Index.Num();I+=3)
    {
        if (!Weights[Index[I]] && !Weights[Index[I+1]] && !Weights[Index[I+2]])
        {
            Remainder.ProcIndexBuffer.Append(&Index[I],3);
            continue;
        }
        for (int32 J=I;J<I+3;++J)
        {
            const int32 K=Index[J];
            if (Remap[K]==INDEX_NONE)
            {
                const auto& V=Source->ProcVertexBuffer[K];
                Remap[K]=Moving.ProcVertexBuffer.Add(V);
                Moving.SectionLocalBox+=V.Position;
                Indices.Add(K);
            }
            Moving.ProcIndexBuffer.Add(Remap[K]);
        }
    }
    if (Indices.IsEmpty()) return;
    check(Moving.ProcIndexBuffer.Num()+Remainder.ProcIndexBuffer.Num()==Index.Num());
    Points.SetNumUninitialized(Indices.Num());
    if (RotateNormals) Directions.SetNumUninitialized(Indices.Num());
    if (LightRig)
    {
        for (auto& Fold:LightRig->LidLight) Fold.Index=Remap[Fold.Index];
        LightRig->LidLight.RemoveAll([](const auto& Fold){return Fold.Index==INDEX_NONE;});
        Visibility.Reserve(Indices.Num());
        for (const auto& V:Moving.ProcVertexBuffer) Visibility.Add(V.UV1);
        Shade.SetNumUninitialized(Visibility.Num());
    }
    Section=Head->GetNumSections();
    Head->SetProcMeshSection(Base,Remainder);
    Head->SetProcMeshSection(Section,Moving);
    Head->SetMaterial(Section,Head->GetMaterial(Base));
}

void FHarbourExpression::FSkinPatch::Gather(TConstArrayView<FVector> Skin,TConstArrayView<FVector> Normals)
{
    for (int32 I=0;I<Points.Num();++I) Points[I]=Skin[Indices[I]];
    for (int32 I=0;I<Directions.Num();++I) Directions[I]=Normals[Indices[I]];
}

void FHarbourExpression::FSkinPatch::Update(UProceduralMeshComponent* Head,TConstArrayView<FVector> Skin,
                                            TConstArrayView<FVector> Normals,const FHarbourFaceLight* Light)
{
    if (Section==INDEX_NONE) return;
    Gather(Skin,Normals);
    if (Light)
    {
        FPlayerWork::ForEach(Shade.Num(),2150,[&](int32 I)
        {
            Shade[I]=Visibility[I];
            Light->Shade(Shade[I],Points[I],Directions[I]);
        });
    }
    Head->UpdateMeshSection(Section,Points,Directions,{},Light ? Shade : Visibility,{},{},{},{});
}

void FHarbourExpression::EyesAt(UProceduralMeshComponent* Head,float Blink,bool Evening)
{
    // The iris rotates. The two lid shadows must stay with the socket.
    // Encode signed distances, then shade *after* interpolation so the
    // tear line stays much finer than the spacing of the globe vertices.
    for (auto& Eye:Eyes)
    {
        const float Yaw=FMath::Clamp(Focus.EyesX-FMath::Atan(Eye.Offset*Focus.Vergence),-.367f,.367f);
        const FQuat EyeRotation=FRotator(FMath::RadiansToDegrees(Eye.RestPitch-Focus.EyesY),
                                         FMath::RadiansToDegrees(Yaw),0).Quaternion();
        const FVector Axis=EyeRotation.GetAxisX();
        if (auto* Cornea=Cast<UMaterialInstanceDynamic>(Head->GetMaterial(Eye.Section)))
        {
            // Left and right converge independently as the ball nears
            // the strings. Keep the iris plane attached to each axis.
            Cornea->SetVectorParameterValue(TEXT("IrisAxis"),FLinearColor(Axis.X,Axis.Y,Axis.Z,0));
            const float Radius=(Evening?.089f:.071f)-.0039f*Focus.Vergence+.0038f*Focus.Exertion;
            Cornea->SetScalarParameterValue(TEXT("PupilRadius"),Radius);
        }
        const float Closure=FMath::SmoothStep(.39f,.924f,Blink);
        const auto& Lid=Lids.Eyes[int32(Eye.Offset>0)];
        const bool Bound=Lid.Upper.Indices.Num()>=8 && Lid.Lower.Indices.Num()>=8;
        const auto Pack=[](double X){return uint8(FMath::Clamp(FMath::RoundToInt(128.+77.*X),0,255));};
        for (int32 I=0;I<Eye.Direction.Num();++I)
        {
            const FVector Iris=EyeRotation.UnrotateVector(Eye.Direction[I]);
            Eye.Coordinates[I]=FVector2D(.5+.5*Iris.Y,.5-.5*Iris.Z);
            if (!Eye.OpticalNormals.IsEmpty())
            {
                // The wet cornea has a tighter radius than the rest of
                // the globe. Move the crown with the gaze while keeping
                // the socket and the lid seal in the skull's frame.
                const FVector& D=Eye.Direction[I];
                const double Rise=.412*FMath::SmoothStep(.6,.96,Iris.X);
                Eye.OpticalNormals[I]=(D+(D*Iris.X-Axis)*Rise).GetSafeNormal();
            }
            auto& P=Eye.Points[I];
            P.X=Eye.RestDepths[I]-.184*Closure;
            if (Bound && Eye.Direction[I].X>-.13)
            {
                const double Y=FMath::Abs(P.Y);
                const double Top=Lid.Upper.Sample(Y,Skin).Z-P.Z;
                const double Lower=P.Z-Lid.Lower.Sample(Y,Skin).Z;
                Eye.Rim[I]=FColor(Pack(Top),Pack(Lower),Pack(Y-3.14),255);
            }
        }
        Head->UpdateMeshSection(Eye.Section,Eye.Points,Eye.OpticalNormals,Eye.Coordinates,Eye.Rim,TArray<FProcMeshTangent>());
    }
}

void FHarbourExpression::Animate(UProceduralMeshComponent* Head,const Harbour::Pose& Pose,Harbour::Vec NeckAnchor,bool Close,bool Evening)
{
    const auto& Frame=Pose.bone[3];
    const FQuat Facing=FRotationMatrix::MakeFromXZ(CourtSpace(Frame.front),CourtSpace(Frame.up)).ToQuat();
    const FVector Center=CourtSpace(Pose.joint[3]);
    Head->SetRelativeLocationAndRotation(Center,Facing);
    // Parent transforms and the moving lens are independent of the
    // local skin. Hold the actual mesh on a paused replay or still.
    if (Rig.Ready() && Sample.Reuse(Pose,NeckAnchor,Focus,Close,Evening)) return;
    const bool FaceUpdate=Close || Detailed;
    if (Detailed!=Close && HairSection!=INDEX_NONE)
    {
        Head->SetMeshSectionVisible(HairSection,Close);
        Head->SetMeshSectionVisible(HairSection+1,!Close);
        Head->SetMeshSectionVisible(HairSection+2,Close);
    }
    if (Detailed!=Close && Lids.Section!=INDEX_NONE) Head->SetMeshSectionVisible(Lids.Section,Close);
    if (Detailed!=Close && Rig.Ready()) Head->SetMeshSectionVisible(Rig.ToothSection,Close);
    Detailed=Close;
    if (Close && Rig.Ready()) Rig.Update(Head,Focus.Actions);
    const float Blink=Close ? Focus.Blink : 0.f;
    const float Work=Close ? Focus.Exertion : 0.f;
    if (Close && !BrowRoots.IsEmpty())
    {
        for (int32 I=0;I<BrowRoots.Num();++I)
        {
            const auto& V=BrowRoots[I];
            BrowVertices[I]=V.Rest+(V.Anchor==INDEX_NONE ? BrowMotion(V.Rest,V.Weight,Focus) :
                                     FVector(Rig.Face.Shift[V.Anchor]));
        }
        Head->UpdateMeshSection(HairSection+2,BrowVertices,TArray<FVector>(),TArray<FVector2D>(),
            TArray<FColor>(),TArray<FProcMeshTangent>());
    }

    if (auto* SkinMaterial=Cast<UMaterialInstanceDynamic>(Head->GetMaterial(SkinSection)))
    {
        SkinMaterial->SetScalarParameterValue(TEXT("Exertion"),Focus.Perspiration);
        if (Rig.Ready() && FaceUpdate)
        {
            using Key=Harbour::FaceAction;
            const auto& A=Focus.Actions;
            const float Cheek=A[Key::Focus]+.59f*A[Key::Delight]+.31f*A[Key::Lift];
            const FLinearColor Crease(A[Key::Frown],Cheek,A[Key::Open],A[Key::Question]);
            const FLinearColor Pull(A[Key::TightenL],A[Key::TightenR],A[Key::Clench],A[Key::Blow]);
            SkinMaterial->SetVectorParameterValue(TEXT("Expression"),Close ? Crease : FLinearColor::Transparent);
            SkinMaterial->SetVectorParameterValue(TEXT("CheekPull"),Close ? Pull : FLinearColor::Transparent);
            const auto Water=[&](int Side)
            {
                const auto Drop=Harbour::SkinMoisture::At(Focus.SurfaceTime,Side,Focus.Perspiration,
                    Frame.right.y,Focus.CheekLag.Dot(Frame.right));
                return FLinearColor(Drop.U,Drop.V,Drop.Radius,Drop.Trail);
            };
            SkinMaterial->SetVectorParameterValue(TEXT("LeftDrop"),Close ? Water(1) : FLinearColor::Transparent);
            SkinMaterial->SetVectorParameterValue(TEXT("RightDrop"),Close ? Water(-1) : FLinearColor::Transparent);
        }
    }

    // The base of the neck stays in the shirt while the skull turns to
    // follow the toss. Only skin below the jaw participates in this bend.
    const FVector Pivot(-3.86,0.,-15.12);
    const auto& Chest=Pose.bone[1];
    const FQuat Torso=FRotationMatrix::MakeFromXZ(CourtSpace(Chest.front),CourtSpace(Chest.up)).ToQuat();
    const FQuat Relative=Facing.Inverse()*Torso;
    const FQuat Bend=Rig.Ready() ? FHarbourNeck::SkinRotation(Relative) : Relative;
    const double Tension=Rig.Ready() ? Harbour::NeckExtension::Tension(Chest,Frame) : 0.;
    const FVector Base=Facing.UnrotateVector(CourtSpace(NeckAnchor)-Center);
    const double Tuck=Rig.Ready() ? Harbour::NeckExtension::Tuck(Chest,Frame,Base.X-Pivot.X) : 0.;
    const FVector Lag=Facing.UnrotateVector(CourtSpace(Focus.CheekLag));
    const double Shut=Blink+(Close?Focus.Squint:0.)*(1.-Blink);
    const int32 Count=FaceUpdate ? Controls.Num() : NeckControls.Num();
    FPlayerWork::ForEach(Count,2150,[&](int32 I)
    {
        const auto& V=Controls[FaceUpdate ? I : NeckControls[I]];
        FVector P=V.Rest+V.Blink*Shut;
        FVector Normal=V.Normal;
        if (Rig.Ready())
        {
            if (Close)
            {
                const double Weight=1.-.42*V.Neck;
                P+=FVector(Rig.Face.Shift[V.Index])*Weight;
                Normal+=FVector(Rig.Face.Slope[V.Index])*Weight;
                if (V.Soft>0.)
                {
                    P+=Lag*V.Soft;
                    // Inverse-transpose of I + Lag * gradient^T.
                    Normal-=V.Falloff*(FVector::DotProduct(Normal,Lag)/
                                      (1.+FVector::DotProduct(V.Falloff,Lag)));
                }
                Normal=Normal.GetSafeNormal();
            }
            Normals[V.Index]=Normal;
        }
        else if (Close)
        {
            P+=V.Effort*Work+V.Breath*Focus.Breath;
            P+=(Focus.Reaction>0 ? V.Smile*Focus.Reaction : V.Disappointment*(-Focus.Reaction));
            P+=V.Smile*(Focus.Composure*(1.+.29*FMath::Sign(V.Rest.Y)));
            if (V.Brow>0) P+=BrowMotion(V.Rest,V.Brow,Focus);
            P.Z+=.773*V.Lid*Focus.LidFollow*(1.-Shut);
        }
        if (V.Neck>0)
        {
            // Interpolate the centreline and turn the cross section about
            // it. Mixing two full skin positions would squeeze the throat
            // shut as the shoulders turn away from the chin.
            const FVector Spine(Pivot.X,0,P.Z);
            FVector Anchor=Base+Relative.RotateVector(Spine-Pivot);
            if (Tuck>0.) Anchor.Z-=Tuck*Harbour::NeckExtension::Throat(P.X);
            const auto Turn=FQuat::FastLerp(FQuat::Identity,Bend,V.Neck).GetNormalized();
            P=FMath::Lerp(Spine,Anchor,V.Neck)+Turn.RotateVector(P-Spine);
            // Slip beneath the binding, then resolve the exposed skin
            // along the chest radius. Keep the height and twist intact.
            const FVector Local=Relative.UnrotateVector(P-Base);
            const double Under=FMath::SmoothStep(1.8,5.35,-Local.Z);
            const double Front=FMath::SmoothStep(2.25,5.64,Local.X);
            FVector Slip(2.27*Under*Front*V.Neck,0.,0.);
            if (Tension>0. && V.ThroatTravel>0.)
            {
                const FVector Radial(Local.X-Slip.X,Local.Y,0.);
                Slip+=Radial*Harbour::NeckExtension::RadialFraction(Radial.Size(),Tension*V.ThroatTravel);
            }
            if (Rig.Ready())
            {
                const FVector ToAxis(Local.X-Slip.X,Local.Y-Slip.Y,0.);
                using Harbour::NeckExtension;
                const double Taper=NeckExtension::Taper(ToAxis.X,ToAxis.Y,Local.Z,V.Neck,Focus.Brace);
                const FVector Fitted=ToAxis*(1.-Taper);
                Slip+=ToAxis*Taper-Fitted*NeckExtension::CollarSupport(Fitted.X,Fitted.Y,Local.Z,V.Neck);
            }
            if (!Slip.IsZero()) P-=Relative.RotateVector(Slip);
            Normals[V.Index]=Turn.RotateVector(Normal);
        }
        Skin[V.Index]=P;
    });
    if (Close && Rig.Ready()) Lids.Seal(Skin,Shut);
    if (FaceUpdate) EyesAt(Head,Blink,Evening);
    if (Close) Lids.Update(Head,Skin,Focus.Blink+Focus.Squint*(1.-Focus.Blink));
    TOptional<FHarbourFaceLight> Contact;
    if (Close && Rig.Ready()) Contact.Emplace(Pose);
    const FHarbourFaceLight* Light=Contact.IsSet() ? &Contact.GetValue() : nullptr;
    if (Neckline && FaceUpdate)
    {
        Collar.Gather(Skin,Normals);
        Neckline->Present(Head,Collar.Section,Collar.Points,Collar.Directions,Relative,Bend,Base,
                          Close ? Focus.Actions : Harbour::StrokeExpression{},Light);
    }
    else Collar.Update(Head,Skin,Normals);
    if (FaceUpdate)
    {
        if (Rig.Ready() && Features.Section!=INDEX_NONE)
            Rig.ShadeLids(Features.Visibility,Close ? Focus.Actions : Harbour::StrokeExpression{});
        Features.Update(Head,Skin,Normals,Light);
    }
}
