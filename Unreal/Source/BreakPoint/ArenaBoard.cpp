#include "HarbourGameMode.h"
#include "HarbourCourt.h"
#include "PointLabel.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace
{
// The display wall uses a small block alphabet cut into strips. Lit spans
// within each scan line become one quad, updated only when a score changes.
using FCells = uint8[7];
const FCells* Letter(TCHAR Code)
{
    static constexpr FCells Letters[]={
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
        {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,17,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4},{17,17,17,17,21,27,17},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},{31,1,2,4,4,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
    };
    if (Code>='A' && Code<='Z') return &Letters[Code-'A'];
    if (Code>='0' && Code<='9') return &Letters[26+Code-'0'];
    return nullptr;
}

struct FBoard
{
    FVector Center,Side,In;
    FVector At(double X,double Y,double Lift) const
    {
        return Center+Side*X-FVector(0,0,Y)+In*Lift;
    }
    void Rect(FClubGeometry& Batch,double X,double Y,double W,double H,double Lift=1.) const
    {
        const int32 A=Batch.Points.Num();
        Batch.Points.Append({At(X,Y,Lift),At(X+W,Y,Lift),At(X,Y+H,Lift),At(X+W,Y+H,Lift)});
        Batch.Faces.Append({A,A+1,A+2,A+1,A+3,A+2,A,A+2,A+1,A+1,A+2,A+3});
        for (int32 I=0;I<4;++I) Batch.Normals.Add(In);
    }
    void Draw(FClubGeometry& Batch,const FString& Word,double X,double Y,double Scale) const
    {
        for (int32 Index=0;Index<Word.Len();++Index)
        {
            const auto* C=Letter(Word[Index]);
            if (!C) continue;
            for (int32 Y0=0;Y0<7;++Y0)
            {
                int32 First=-1;
                for (int32 I=0;I<=5;++I)
                {
                    if (I<5 && ((*C)[Y0] & (16>>I)))
                    {
                        if (First==-1) First=I;
                    }
                    else if (First>=0)
                    {
                        Rect(Batch,X+(Index*6+First)*Scale,Y+Y0*Scale,(I-First+.044)*Scale,1.018*Scale,2.34);
                        First=-1;
                    }
                }
            }
        }
    }
};
}

// Identity and score make up the entire change key, independent of camera.
void AHarbourGameMode::PostScore()
{
    if (!Diodes || !Display || Display->GetNumSections()<2) return;
    const auto& G=Tennis.Game;
    const int32 Fields[]={G.Players[0].Identity,G.Players[1].Identity,G.Server,G.Score[0],G.Score[1],
        G.Games[0],G.Games[1],G.Sets[0],G.Sets[1],G.SetPlay(),G.Breaker(),G.Goals,G.CompletedFeeds,int32(G.Practice)};
    if (LastBoard.Num()==UE_ARRAY_COUNT(Fields) &&
        FMemory::Memcmp(LastBoard.GetData(),Fields,sizeof(Fields))==0) return;
    LastBoard.Reset();
    LastBoard.Append(Fields,UE_ARRAY_COUNT(Fields));
    FClubGeometry Frame,LCD,Names,Numbers,Trim;
    for (double End:{-1.,1.})
    for (double D:{-1.,1.})
    {
        FBoard Board{{2343.5*End,1903.7*D,857.},{-.8660254*D,.5*End,0},{-.50*End,-.8660254*D,0}};
        Board.Rect(Frame,-338,-122,676,244,-3.);
        Board.Rect(LCD,-328,-114,656,228,0.);
        Board.Rect(Trim,-326,-111,652,3.4);
        Board.Rect(Trim,-301,-62,603,2.8);
        Board.Rect(Trim,-301,19,603,2.8);
        Board.Draw(Trim,G.InPractice()?TEXT("TRAINING"):G.Breaker()?TEXT("TIEBREAK"):TEXT("BREAK POINT"),-294,-106,5.64);
        if (G.SetPlay())
        {
            Board.Draw(Trim,TEXT("S"),44,-106,5.64);
            Board.Draw(Trim,TEXT("G"),116,-106,5.64);
        }
        Board.Draw(Trim,TEXT("PTS"),205,-106,5.64);
        for (int32 I=0;I<2;++I)
        {
            const double Y=I*80.-47.;
            Board.Draw(Names,FString(UTF8_TO_TCHAR(G.Players[I].Description().Family)),-255,Y,7.48);
            if (G.Server==I) Board.Rect(Numbers,-297,Y+17,19,19);
            if (G.SetPlay())
            {
                Board.Draw(Names,FString::FromInt(G.Sets[I]),37,Y,7.17);
                Board.Draw(Names,FString::FromInt(G.Games[I]),109,Y,7.17);
            }
            const FString Score=G.InPractice() ? FString::FromInt(I==0 ? G.Goals : G.CompletedFeeds-G.Goals) :
                Harbour::PointLabel(G,I);
            Board.Draw(Numbers,Score,261.-(Score.Len()-1)*44.,Y,7.44);
        }
    }
    if (Display->GetNumSections()<4)
    {
        Frame.Build(Display,2,Paint,FLinearColor(.057f,.078f,.105f));
        LCD.Build(Display,3,Paint,FLinearColor(.0004f,.002f,.005f));
    }
    Names.Build(Display,4,Diodes,FLinearColor(.59f,.73f,.84f));
    Numbers.Build(Display,5,Diodes,FLinearColor(.84f,.65f,.138f));
    Trim.Build(Display,6,Diodes,FLinearColor(.077f,.65f,.62f));
}
