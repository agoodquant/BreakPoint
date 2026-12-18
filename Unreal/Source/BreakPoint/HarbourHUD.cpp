#include "MatchCanvas.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Font.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

AHarbourHUD::AHarbourHUD()
{
    static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
    Typeface=Roboto.Object;
}

FMatchCanvas::FMatchCanvas(AHarbourHUD& Owner,UCanvas& Screen,UFont* Font,const AHarbourGameMode& Mode)
    : Hud(Owner),Canvas(Screen),Typeface(Font),Play(Mode.GetTennis()),G(Play.Game),
      Layout(Play,Screen.SizeX,Screen.SizeY),Hover(Mode.GetHover()),
      S(Layout.Scale),W(Layout.W),H(Layout.H),Night(Mode.IsNight()) {}

void FMatchCanvas::Rect(float X,float Y,float Width,float Height,FLinearColor Ink)
{
    Hud.DrawRect(Ink,X*S,Y*S,Width*S,Height*S);
}

void FMatchCanvas::Rule(float X,float Y,float X2,float Y2,float Thickness,FLinearColor Ink)
{
    Hud.DrawLine(X*S,Y*S,X2*S,Y2*S,Ink,Thickness*S);
}

void FMatchCanvas::Type(const FString& Text,float X,float Y,float Pt,FLinearColor Ink,
                        bool Centre,bool Italic,bool Regular)
{
    if (!Typeface || Typeface->FontCacheType!=EFontCacheType::Runtime)
    {
        Hud.DrawText(Text,Ink,X*S,Y*S,GEngine->GetMediumFont(),S*Pt/10.7f,false);
        return;
    }
    FSlateFontInfo Font(Typeface,FMath::Max(8.f,S*Pt),Regular ? TEXT("Regular") : TEXT("Bold"));
    if (Italic) Font.SkewAmount=.16f;
    FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(X*S),FMath::RoundToFloat(Y*S)),FText::FromString(Text),Font,Ink);
    Item.bCentreX=Centre;
    Canvas.DrawItem(Item);
}

void FMatchCanvas::Button(Action Id,const FString& Caption,float Pt,bool Primary)
{
    const auto& Box=Layout[Id];
    if (!Box.W) return;
    const bool Lit=Hot(Id);
    Rect(Box.X,Box.Y,Box.W,Box.H,Primary ? (Lit?White:Mint) : Lit ? Mint : Tile);
    Type(Caption,Box.X+Box.W/2,Box.Y+Box.H/2-Pt*.82f,Pt,Lit || Primary ? Navy : White,true);
}

void FMatchCanvas::Banner(const FString& Text)
{
    float Width=FMath::Clamp(Text.Len()*11.f+78,283.f,W-88);
    Rect((W-Width)*.5f,119,Width,48,Navy);
    Rect((W-Width)*.5f,119,4,48,Mint);
    Type(Text,W*.5f,131,14,White,true);
}

void FMatchCanvas::Gradient(float X,float Y,float Width,float Height,FLinearColor Ink,bool Horizontal)
{
    constexpr int Steps=96;
    float A=Ink.A;
    for (int I=0;I<Steps;++I)
    {
        const float T=float(I)/Steps;
        Ink.A=A*T*T*(3-2*T);
        const float U=float(I+1)/Steps;
        const float A0=Horizontal ? X+(1-U)*Width : Y+T*Height;
        const float A1=Horizontal ? X+(1-T)*Width : Y+U*Height;
        const float From=FMath::RoundToFloat(A0*S)/S;
        const float To=FMath::RoundToFloat(A1*S)/S;
        if (Horizontal) Rect(From,Y,To-From,Height,Ink);
        else Rect(X,From,Width,To-From,Ink);
    }
}

void FMatchCanvas::Chev(float X,float Y,float Size,FLinearColor Ink,bool Left)
{
    float D=Size*(Left?-1:1);
    Rule(X-D*.4f,Y-Size,X+D*.54f,Y,2.1f,Ink);
    Rule(X+D*.54f,Y,X-D*.4f,Y+Size,2.1f,Ink);
}

void FMatchCanvas::Emblem(float X,float Y,float Size,FLinearColor Ink)
{
    for (int I=0;I<3;++I)
    {
        float U=X+Size*.51f*I;
        Rule(U,Y+Size,U+Size*.6f,Y,Size*.259f,Ink);
    }
}

void AHarbourHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* Mode=GetWorld()->GetAuthGameMode<AHarbourGameMode>();
    if (!Canvas || !Mode || !GEngine || Mode->CleanFrame()) return;
    FMatchCanvas Screen(*this,*Canvas,Typeface,*Mode);
    if (Screen.S<=0) return;
    if (!Mode->HasCourt()) { Screen.Banner(TEXT("Check the installation of the court and players.")); return; }
    const auto& Play=Screen.Play;
    if (Play.Viewing.Active()) Screen.Spectate();
    else if (Play.ConfirmExit) Screen.Exit();
    else if (Play.ShowingDraw()) Screen.CupDraw();
    else if (Play.Options.Shown) Screen.Configure();
    else if (Play.Stats) Screen.Stats();
    else if (Play.Help) Screen.Help();
    else if (Play.Studio.Active()) Screen.Strokes();
    else if (Play.Selection.Open()) Screen.Players();
    else if (Play.Lobby) Screen.Lobby();
    else if (Play.Introducing()) Screen.Opening();
    else if (Play.History.Active()) Screen.Replay();
    else Screen.Match();
    if (Play.SaveError) Screen.Banner(TEXT("Cup save failed. Keep the game open and check disk space."));
    if (Play.Options[Harbour::Preferences::Counter] && !Play.Lobby && !Play.Viewing.Active() &&
        !Play.Options.Shown && !Play.ShowingDraw() && !Play.Introducing() && !Play.History.Active() && !Play.Help && !Play.Stats)
        Screen.Type(FString::Printf(TEXT("%.0f fps"),Mode->FrameRate()),Screen.W-89,111,11,Screen.White);
}
