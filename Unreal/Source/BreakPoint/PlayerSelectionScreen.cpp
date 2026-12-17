#include "MatchCanvas.h"
#include "HarbourFace.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"

// One small transient texture. These are locally rendered portraits of
// the same characters that appear on court, ordered as in the tour.
UTexture2D* AHarbourHUD::PlayerCards()
{
    if (!bReadCards)
    {
        bReadCards=true;
        const FString Path=HarbourFace::PlayerDirectory()/TEXT("Tour.portraits");
        TArray<uint8> Data;
        if (FFileHelper::LoadFileToArray(Data,*Path))
            Portraits=FImageUtils::ImportBufferAsTexture2D(Data);
    }
    return Portraits.Get();
}

void FMatchCanvas::Players()
{
    using Grid=Harbour::PlayerSelection;
    const auto& Pick=Play.Selection;
    const float X=Layout[Action::PickHome].X,Y=Layout[Action::PickHome].Y-88;
    const FLinearColor Dark(.0027f,.0073f,.015f,.98f);
    Gradient(0,Y+270,W,296,Dark);
    Rect(0,Y+566,W,H-Y-566,Dark);
    Rect(0,0,X+671,H,Dark);
    Gradient(X+671,0,166,H,Dark,true);

    Emblem(X,Y+3,16,Mint);
    Type(TEXT("BREAK POINT     /     SINGLES"),X+42,Y+2,11,Cool);
    Type(TEXT("CHOOSE PLAYERS"),X-2,Y+23,30,White,false,true);
    Type(TEXT("TAB     Switch player"),X+526,Y+43,11,Cool);
    for (int32 Slot=0;Slot<2;++Slot)
    {
        const auto Id=Slot ? Action::PickVisitor : Action::PickHome;
        const auto& Box=Layout[Id];
        const auto& P=Harbour::Profile(Pick.Pair[Slot]);
        const bool Active=Slot==Pick.Slot;
        const auto Colour=Slot ? Teal : Mint;
        Rect(Box.X,Box.Y,Box.W,Box.H,Active ? Colour : Tile);
        Rect(Box.X,Box.Y,4,Box.H,Hot(Id)?White:Colour);
        const TCHAR* Who=Slot ? (G.Local ? TEXT("PLAYER 2") : TEXT("OPPONENT")) : TEXT("PLAYER 1");
        Type(Who,Box.X+16,Box.Y+17,11,Active ? Navy : Colour);
        Type(UTF8_TO_TCHAR(P.Name),Box.X+119,Box.Y+12,16,Active?Navy:White);
        if (Hot(Id)) Chev(Box.X+Box.W-19,Box.Y+25,5,Active?Navy:White);
    }
    UTexture2D* Portraits=Hud.PlayerCards();
    for (int32 I=0;I<Harbour::TourSize;++I)
    {
        const auto Box=Layout.Card(I);
        const auto& P=Harbour::Profile(I);
        const bool Hovered=Hot(Action::Gallery) && Hover.Row==I;
        const bool Chosen=Pick.Current()==I;
        const int Slot=Pick.Pair[0]==I ? 0 : Pick.Pair[1]==I ? 1 : -1;
        const auto Colour=Slot==0?Mint:Teal;
        const auto Edge=Hovered?White:Slot>=0?Colour:Tile;
        const float Pad=Hovered || Chosen ? 3.f : 1.5f;
        Rect(Box.X,Box.Y,Box.W,Box.H,Edge);
        const float U=1.f/Grid::Columns,V=1.f/Grid::Rows;
        // Half-texel inset prevents adjacent portraits bleeding into
        // the card at fractional scales on non-native resolutions.
        if (Portraits)
        {
            const float DX=.55f/Portraits->GetSizeX(),DY=.55f/Portraits->GetSizeY();
            Hud.DrawTexture(Portraits,(Box.X+Pad)*S,(Box.Y+Pad)*S,(Box.W-2*Pad)*S,(Box.H-33-Pad)*S,
                I%Grid::Columns*U+DX,I/Grid::Columns*V+DY,U-2*DX,V-2*DY,
                Chosen || Hovered?FLinearColor::White:FLinearColor(.78f,.79f,.81f));
        }
        else
        {
            Rect(Box.X+Pad,Box.Y+Pad,Box.W-2*Pad,Box.H-32-Pad,Navy);
            Type(UTF8_TO_TCHAR(P.Nation),Box.X+Box.W/2,Box.Y+40,23,White,true,true);
        }
        if (Slot>=0)
        {
            Rect(Box.X,Box.Y,42,25,Colour);
            const auto Tag=Slot==0 ? TEXT("P1") : G.Local ? TEXT("P2") : TEXT("CPU");
            Type(Tag,Box.X+21,Box.Y+4,11,Navy,true);
        }
        const float Tail=Box.Y+Box.H-34;
        Rect(Box.X+Pad,Tail,Box.W-2*Pad,34-Pad,Chosen?Colour:Tile);
        Type(UTF8_TO_TCHAR(P.Family),Box.X+Box.W/2,Tail+5,14,Chosen?Navy:White,true);
    }
    Button(Action::Back,TEXT("ESC      BACK"),12);
    Button(Action::Studio,TEXT("F4     STROKES"),12);
    Button(Action::Accept,TEXT("ENTER     APPLY LINEUP"),14,true);

    const int32 I=Pick.Current();
    const auto& P=Harbour::Profile(I);
    const auto& Skill=Harbour::PlayingStyle::For(I);
    const float A=X+744,T=Y+380;
    const auto Accent=Pick.Slot ? Teal : Mint;
    Type(FString(UTF8_TO_TCHAR(P.Nation))+TEXT("       /       ")+FString(UTF8_TO_TCHAR(P.Style)).ToUpper(),A,T,13,Accent);
    Type(FString(UTF8_TO_TCHAR(P.Name)).ToUpper(),A-3,T+21,34,White,false,true);
    Type(FString::Printf(TEXT("%d cm    /    %s    /    %s"),FMath::RoundToInt(P.Height*100),
        P.Hand>0 ? TEXT("Right-handed") : TEXT("Left-handed"),
        P.Backhand ? TEXT("Two-handed backhand") : TEXT("One-handed backhand")),A,T+82,13,White,false,false,true);
    Rect(A,T+119,558,1,Line);
    const TCHAR* Labels[]={TEXT("RETURN"),TEXT("SPIN"),TEXT("TOUCH"),TEXT("FIRST STEP")};
    const int Values[]={Skill.Return,Skill.Spin,Skill.Touch,Skill.FirstStep};
    for (int J=0;J<4;++J)
    {
        const float Left=A+144*J;
        Type(Labels[J],Left,T+135,10,Cool);
        Type(FString::FromInt(Values[J]),Left,T+151,22,White,false,true);
        Rect(Left,T+196,120,4,Tile);
        Rect(Left,T+196,Values[J]*1.2f,4,Accent);
    }
    Type(TEXT("HOW TO PLAY"),A,T+221,10,Accent);
    Type(UTF8_TO_TCHAR(Skill.Strength),A,T+241,14,White,false,false,true);
    Type(TEXT("HOW TO COUNTER"),A,T+284,10,Accent);
    Type(UTF8_TO_TCHAR(Skill.Counter),A,T+304,14,White,false,false,true);
}
