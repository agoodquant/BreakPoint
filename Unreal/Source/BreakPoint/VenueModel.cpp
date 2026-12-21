#include "VenueModel.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescriptionBuilder.h"
#include "StaticMeshAttributes.h"

int32 FVenueModel::Point(FVector P,FVector N,FLinearColor Tint)
{
    Tint.A=Motion*float(FMath::Clamp((P.Z-Seat-28.)/72.,0.,1.));
    return Points.Add({P,N.GetSafeNormal(),Tint});
}

void FVenueModel::Link(int32 A,int32 B,int32 Sides)
{
    for (int32 I=0;I<Sides;++I)
    {
        int32 J=(I+1)%Sides;
        Triangles.Append({A+I,B+I,A+J,A+J,B+I,B+J});
    }
}

void FVenueModel::Form(FVector Center,FLinearColor Color,int32 Sides,std::initializer_list<FLayer> Layers)
{
    const auto& L=Layers.begin();
    int32 Start=Points.Num();
    for (int32 K=0;K<int32(Layers.size());++K)
    {
        const FLayer& Ring=L[K];
        const FLayer& A=L[FMath::Max(0,K-1)];
        const FLayer& B=L[FMath::Min(K+1,int32(Layers.size())-1)];
        for (int32 I=0;I<Sides;++I)
        {
            double Theta=UE_DOUBLE_TWO_PI*I/Sides,C=FMath::Cos(Theta),S=FMath::Sin(Theta);
            FVector V(Ring.Depth*C+Ring.X,Ring.Width*S+Ring.Y,Ring.Z);
            FVector U(-Ring.Depth*S,Ring.Width*C,0.);
            FVector W((B.Depth-A.Depth)*C+B.X-A.X,(B.Width-A.Width)*S+B.Y-A.Y,B.Z-A.Z);
            Point(Center+V,FVector::CrossProduct(U,W),Color*Ring.Occlusion);
        }
        if (K) Link(Start+(K-1)*Sides,Start+K*Sides,Sides);
    }
}

void FVenueModel::Ellipse(FVector Center,FVector Scale,FLinearColor Color,int32 Sides)
{
    const double X=Scale.X,Y=Scale.Y,Z=Scale.Z;
    Form(Center,Color,Sides,{{-Z,.02*X,.02*Y,0,0,.65f},{-.61*Z,X*.79,Y*.79,0,0,.81f},
        {0.,X,Y},{.72*Z,X*.69,Y*.69},{Z,.02*X,.02*Y}});
}

void FVenueModel::Limb(FVector A,FVector B,double First,double Last,FLinearColor Color,int32 Sides)
{
    const FVector Axis=(B-A).GetSafeNormal();
    FVector P,Q;
    Axis.FindBestAxisVectors(P,Q);
    if (FVector::DotProduct(FVector::CrossProduct(P,Q),Axis)<0) Q=-Q;
    int32 Start=Points.Num();
    for (int32 Row=0;Row<3;++Row)
    {
        double T=.5*Row;
        FVector Center=FMath::Lerp(A,B,T);
        double R=FMath::Lerp(First,Last,T)*(Row==1 ? 1.082 : 1.);
        for (int32 K=0;K<Sides;++K)
        {
            double Angle=UE_DOUBLE_TWO_PI*K/Sides;
            FVector N=P*FMath::Cos(Angle)+Q*FMath::Sin(Angle);
            Point(Center+N*R,N+Axis*(.23*(Row-1)),Color*(Row==0 ? .88f : 1.f));
        }
        if (Row) Link(Start+(Row-1)*Sides,Start+Row*Sides,Sides);
    }
}

void FVenueModel::Contour(FVector Start,FVector End,FVector Across,FLinearColor Shade,int32 Segments,
                           std::initializer_list<FBand> Bands)
{
    const FVector Along=(End-Start).GetSafeNormal();
    const double Length=FVector::Distance(Start,End);
    FVector Out=FVector::CrossProduct(Along,Across).GetSafeNormal();
    if (Out.IsNearlyZero()) Along.FindBestAxisVectors(Across,Out);
    Across=FVector::CrossProduct(Out,Along).GetSafeNormal();
    const int32 Base=Points.Num();
    const int32 Rows=int32(Bands.size());
    const auto* Rings=Bands.begin();
    for (int32 J=0;J<Rows;++J)
    {
        const auto& Current=Rings[J];
        const auto& Prev=Rings[FMath::Max(0,J-1)];
        const auto& Next=Rings[FMath::Min(Rows-1,J+1)];
        for (int32 K=0;K<Segments;++K)
        {
            const double Phase=K*UE_DOUBLE_TWO_PI/Segments;
            const double U=FMath::Cos(Phase),V=FMath::Sin(Phase);
            const FVector P=Start+Along*(Current.Distance*Length)+Across*(U*Current.Radius)+Out*(V*Current.Depth);
            const FVector Step=Along*((Next.Distance-Prev.Distance)*Length)+
                Across*(U*(Next.Radius-Prev.Radius))+Out*(V*(Next.Depth-Prev.Depth));
            const FVector Tangent=Out*(U*Current.Depth)-Across*(V*Current.Radius);
            Point(P,FVector::CrossProduct(Tangent,Step),Shade*Current.Light);
        }
        if (J) Link(Base+(J-1)*Segments,Base+J*Segments,Segments);
    }
}

void FVenueModel::Box(FVector Center,FVector Size,FLinearColor Color)
{
    for (int32 Axis=0;Axis<3;++Axis)
    for (int32 Sign : {-1,1})
    {
        FVector N=FVector::ZeroVector;
        N[Axis]=Sign;
        FVector U=FVector::ZeroVector;
        U[(Axis+1)%3]=1;
        FVector V=FVector::CrossProduct(N,U);
        int32 Corner=Points.Num();
        for (int32 J:{-1,1}) for (int32 I:{-1,1})
            Point(Center+Size*(N+U*I+V*J)*.5,N,Color);
        Triangles.Append({Corner,Corner+2,Corner+1,Corner+1,Corner+2,Corner+3});
    }
}

UInstancedStaticMeshComponent* FVenueModel::Place(USceneComponent* Parent,UMaterialInterface* Material,
                                                  const TArray<FTransform>& Transforms,bool Shadows) const
{
    if (Transforms.IsEmpty() || Triangles.IsEmpty() || !Material) return nullptr;
    FMeshDescription Description;
    FStaticMeshAttributes Attributes(Description);
    Attributes.Register();
    FMeshDescriptionBuilder Builder;
    Builder.SetMeshDescription(&Description);
    Builder.SetNumUVLayers(4);
    Description.ReserveNewVertices(Points.Num());
    Description.ReserveNewVertexInstances(Points.Num());
    Description.ReserveNewTriangles(Triangles.Num()/3);
    FPolygonGroupID Finish=Builder.AppendPolygonGroup(TEXT("Finish"));
    TArray<FVertexInstanceID> Ids;
    Ids.Reserve(Points.Num());
    for (const FVertex& V:Points)
    {
        FVertexInstanceID ID=Builder.AppendInstance(Builder.AppendVertex(V.Position));
        FVector S,T;
        V.Normal.FindBestAxisVectors(S,T);
        Builder.SetInstanceTangentSpace(ID,V.Normal,S,1.f);
        Builder.SetInstanceUV(ID,FVector2D(V.Action.X,V.Action.Y),0);
        Builder.SetInstanceUV(ID,FVector2D(V.Action.Z,V.Palm),1);
        Builder.SetInstanceUV(ID,V.Pivot,2);
        Builder.SetInstanceUV(ID,V.Detail,3);
        // Static mesh creation packs linear colors into an sRGB byte buffer.
        // The vertex-color node reads those bytes directly on the GPU.
        const FLinearColor C=FLinearColor::FromSRGBColor((V.Shade*.74f).ToFColor(false));
        Builder.SetInstanceColor(ID,FVector4f(C.R,C.G,C.B,V.Shade.A));
        Ids.Add(ID);
    }
    for (int32 J=0;J<Triangles.Num();J+=3)
        Builder.AppendTriangle(Ids[Triangles[J]],Ids[Triangles[J+1]],Ids[Triangles[J+2]],Finish);
    AActor* Owner=Parent->GetOwner();
    UStaticMesh* Mesh=NewObject<UStaticMesh>(Owner);
    Mesh->GetStaticMaterials().Emplace(Material,FName(TEXT("Finish")));
    UStaticMesh::FBuildMeshDescriptionsParams Options;
    Options.bBuildSimpleCollision=false;
    Options.bCommitMeshDescription=false;
    Options.bMarkPackageDirty=false;
    Options.bFastBuild=true;
    if (!Mesh->BuildFromMeshDescriptions({&Description},Options)) return nullptr;
    // Each seating group shares a character across all four stands.
    // Build its spatial hierarchy once so an entire side behind the
    // current camera can drop out without changing the animation.
    auto* Group=Transforms.Num()>=8 ? NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner) : nullptr;
    if (Group) Group->bAutoRebuildTreeOnInstanceChanges=false;
    UInstancedStaticMeshComponent* Batch=Group;
    if (!Batch) Batch=NewObject<UInstancedStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Batch);
    Batch->SetupAttachment(Parent);
    Batch->SetMobility(EComponentMobility::Movable);
    Batch->SetStaticMesh(Mesh);
    Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Batch->SetCanEverAffectNavigation(false);
    Batch->SetCastShadow(Shadows);
    Batch->NumCustomDataFloats=2;
    Batch->AddInstances(Transforms,false,false,false);
    for (int32 I=0;I<Transforms.Num();++I)
    {
        const FVector Direction=Transforms[I].GetUnitAxis(EAxis::X);
        Batch->SetCustomDataValue(I,0,float(Direction.X),false);
        Batch->SetCustomDataValue(I,1,float(Direction.Y),false);
    }
    if (Group) Group->BuildTreeIfOutdated(false,true);
    Batch->SetBoundsScale(1.08f);
    Batch->RegisterComponent();
    return Batch;
}
