#include "HarbourCourt.h"
#include "HarbourGameMode.h"
#include "ProceduralMeshComponent.h"

namespace
{
void Panel(FClubGeometry& Batch,FVector A,FVector B,FVector C,FVector D)
{
    int32 I=Batch.Points.Num();
    Batch.Points.Append({A,B,C,D});
    Batch.Faces.Append({I,I+2,I+1,I,I+3,I+2,I,I+1,I+2,I,I+2,I+3});
    for (int32 J=0;J<4;++J) Batch.Normals.Add(FVector::UpVector);
}
}

// At full-court distance, the actual 3 mm strings are narrower than one
// pixel. Filter their area with a mipmapped thread mask on a sagging surface.
void FClubGeometry::BuildNet(UProceduralMeshComponent* Club,int32 Part,UMaterialInterface* Cord)
{
    constexpr int32 Spans=104,Rows=12;
    for (int32 I=0;I<=Spans;++I)
    {
        double U=double(I)/Spans;
        double Across=U*2.-1.;
        double Height=91.4+15.5*Across*Across;
        for (int32 J=0;J<=Rows;++J)
        {
            double T=double(J)/Rows;
            int32 Corner=Points.Emplace(0.,Across*635.,FMath::Lerp(2.6,Height-5.9,T));
            UV.Emplace(U*188.,13.*T);
            Normals.Add(FVector(-1,0,0));
            if (I && J)
            {
                int32 B=Corner-Rows-1;
                Faces.Append({B-1,B,Corner-1,Corner-1,B,Corner});
            }
        }
    }
    Build(Club,Part,Cord,FLinearColor(.002f,.005f,.012f));
}

// Stadium geometry is exported in paint batches. Split seat motion from the
// fixed structure. All parts of one spectator share phase and a seated pivot.
void FClubGeometry::ShadeStands()
{
    Colors.Init(FColor(255,0,0,255),Points.Num());
    for (int32 I=0;I<Points.Num();++I)
    {
        const FVector& P=Points[I];
        bool End=FMath::Abs(P.X)>1960.;
        double R=End ? FMath::Abs(P.X)-1885. : FMath::Abs(P.Y)-1185.;
        if (R<40. || P.Z<212.) continue;
        int32 Row=FMath::Clamp(FMath::RoundToInt((R-120.)/85.),0,9);
        double Height=P.Z-(224.+41.*Row);
        double Falloff=1.-.049*Row;
        Colors[I].R=uint8(121.*Falloff);
        // The Blender venue uses five 7-vertex oval rings for heads, hats,
        // upper bodies and arms. Avoid moving stairs, chair backs and railings.
        if (I+34>=Points.Num() || Height<22. || Height>116.) continue;
        const FVector& Q=Points[I+28];
        if (Q.Z-P.Z<6. || Q.Z-P.Z>64. || !FMath::IsNearlyEqual(P.X,Q.X,.01)
            || !FMath::IsNearlyEqual(P.Y,Q.Y,.01) || !FMath::IsNearlyEqual(P.Z,Points[I+6].Z,.01)
            || !FMath::IsNearlyEqual(Q.Z,Points[I+34].Z,.01)) continue;
        const FVector Pivot=(P+Points[I+3]+Q+Points[I+31])*.25;
        int32 Seat=FMath::RoundToInt((End ? Pivot.Y : Pivot.X)/60.);
        uint32 Seed=uint32(Seat+128)*2654435761u+uint32(Row)*2246822519u;
        Seed^=Seed>>16;
        double Strength=.36+.64*double(Seed&255)/255.;
        uint8 Phase=uint8(Seed>>9);
        for (int32 J=0;J<35;++J)
        {
            double Lift=FMath::Clamp((Points[I+J].Z-260.-41.*Row)/67.,0.,1.);
            uint8 Shade=uint8((71.+145.*Lift)*Falloff*(.72+.28*Strength));
            Colors[I+J]=FColor(Shade,uint8(255.*Lift*Strength),Phase,255);
        }
        I+=34;
    }
}

void FHarbourView::AddLights(UProceduralMeshComponent* Club,UMaterialInterface* Light)
{
    // Keep fittings batched. No per-lamp actors, shadow maps or ticking.
    FClubGeometry Lenses,Trim,Steps;
    FRandomStream Random(872);
    for (double Dir : {-1.,1.})
    for (bool End : {false,true})
    {
        auto Wall=[=](double Depth,double Along,double Z)
        {
            return End ? FVector(Dir*(1885.+Depth),Along,Z) : FVector(Along,Dir*(1185.+Depth),Z);
        };
        auto Plaque=[&](FClubGeometry& Batch,double Depth,double Across,double Z,double W,double H)
        {
            Panel(Batch,Wall(Depth,Across-W,Z),Wall(Depth,Across+W,Z),
                Wall(Depth,Across+W,Z+H),Wall(Depth,Across-W,Z+H));
        };
        int32 Limit=End?11:18;
        for (int32 I=-Limit;I<=Limit;++I)
        {
            Plaque(Trim,-5.,100.*I,248.,49.4,1.55);
            Plaque(Trim,-4.,100.*I,15.,49.4,1.1);
            if (I%4==0) Plaque(Steps,-5.,100.*I,250.,9.,1.6);
        }
        for (int32 Row=0;Row<10;++Row)
        {
            for (int32 Aisle=-2;Aisle<=2;++Aisle)
            {
                if (FMath::Abs(Aisle*840.)>100.*Limit+(End?85.*Row:0.)) continue;
                for (double Side : {-1.,1.})
                    Plaque(Steps,75.+Row*85.,Aisle*840.+30.+Side*47.,212.+41.*Row,6.,2.3);
            }
            for (int32 Flash=0;Flash<7;++Flash)
            {
                double Pos=Random.FRandRange(-100.f*Limit,100.f*Limit);
                Plaque(Lenses,91.+Row*85.,Pos,Random.FRandRange(267.f,312.f)+41.*Row,1.75,2.1);
            }
        }
        for (int32 Bank=-3; Bank<=3; ++Bank)
        {
            for (int32 X=0;X<12;++X)
            for (int32 Y=0;Y<2;++Y)
                Plaque(Lenses,377.,Bank*490.+(X-5.5)*24.,988.+Y*25.,9.6,19.);
        }
    }
    Lenses.Build(Club,Club->GetNumSections(),Light,FLinearColor(3.8f,4.4f,5.2f));
    Trim.Build(Club,Club->GetNumSections(),Light,FLinearColor(.008f,.21f,.65f));
    Steps.Build(Club,Club->GetNumSections(),Light,FLinearColor(1.35f,.55f,.14f));
}

// A pair of segmented speed boards on the real end walls, so the displayed
// reading remains attached to the stadium in replays and all three cameras.
void AHarbourGameMode::PostSpeed(int32 Kmh)
{
    if (!Display || !Diodes || Kmh==LastDisplay) return;
    LastDisplay=Kmh;
    FClubGeometry Lights,Frame;
    static constexpr uint8 Digits[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    for (double End : {-1.,1.})
    {
        auto Bar=[&](FClubGeometry& Part,double Y,double Z,double W,double H,double Depth)
        {
            auto Vertex=[&](double X,double Height)
            {
                return FVector(Depth*End,(-785.+X)*End,Height);
            };
            Panel(Part,Vertex(Y-W,Z-H),Vertex(Y+W,Z-H),Vertex(Y+W,Z+H),Vertex(Y-W,Z+H));
        };
        if (!Display->GetNumSections())
        {
            Bar(Frame,0.,132.,157.,77.,1874.9);
            Bar(Frame,0.,132.,162.,72.,1874.8);
        }
        for (int32 I=0,Unit=100;I<3;++I,Unit/=10)
        {
            uint8 Bits=Kmh>0 ? (Kmh<Unit ? 0 : Digits[(Kmh/Unit)%10]) : 0x40;
            const double Y=-76.+I*49.;
            for (int32 J=0;J<7;++J)
            {
                if (!(Bits&(1<<J))) continue;
                constexpr int8 U[]={0,1,1,0,-1,-1,0},V[]={2,1,-1,-2,-1,1,0};
                bool Vertical=U[J]!=0;
                Bar(Lights,Y+U[J]*16.,150.+V[J]*16.,Vertical?3.7:14.,Vertical?13.8:3.85,1871.4);
            }
        }
    }
    if (!Display->GetNumSections()) Frame.Build(Display,0,Paint,FLinearColor(.002f,.004f,.009f));
    Lights.Build(Display,1,Diodes,Kmh ? FLinearColor(.89f,.59f,.161f) : FLinearColor(.075f,.26f,.36f));
}
