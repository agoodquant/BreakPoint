#include "HarbourGameMode.h"
#include "MatchCanvas.h"
#include "HarbourCourt.h"
#include "VenueDesign.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "ProceduralMeshComponent.h"

// Three short continuous moves, with cuts between the venue and each player.
// The ball and the simulation remain at the start of the service routine.
void AHarbourGameMode::OpeningCamera(FVector& Eye,FVector& Target,float& Fov)
{
    const float At=Tennis.Intro;
    const int32 Shot=Tennis.IntroShot();
    if (Shot==0)
    {
        const double U=At/Harbour::Session::VenueSeconds;
        if (Tennis.InFinal())
        {
            // From under the corner of the roof, keep the near player's
            // shoes and both baselines in view for the entire crane move.
            Eye=FVector(-2300.+25.*U,-1110.+118.*U,974.-80.*U);
            Target=FVector(-242.+22.*U,37.-9.*U,76.-6.*U);
            Fov=70.1f-5.1f*float(U);
            return;
        }
        Eye=FVector(-1600.-U*170.,-1000.+U*506.,918.-U*342.);
        Target=FVector(65.-183.*U,-15.+U*98.,450.-159.*U);
        Fov=90.f-8.f*float(U);
        return;
    }

    const int32 Who=Shot-1;
    const double Dir=Who ? -1. : 1.;
    const double T=At-Harbour::Session::VenueSeconds-Who*Harbour::Session::PlayerSeconds;
    const auto& P=Tennis.Game.Players[Who];
    const FVector Face=Heads[Who] ? Heads[Who]->GetComponentLocation() : FVector(P.Z*100,P.X*100,168.);
    // Keep the lens on the non-hitting side of the incoming racquet.
    const double Across=Who ? P.Hand*(198.-44.*T) : (-139.+55.*T);
    Eye=Face+FVector((Who?238.:274.)*Dir,Dir*Across,-24.+12.*T);
    Target=Face+FVector(-12.*Dir,-4.*Dir,-23.);
    Fov=39.f;
    if (Tennis.InFinal())
    {
        // Both cameras are on the same side of play. Keep the pan axis
        // still as the head dips to the ball and the knees take the load.
        const FVector Mark(P.Z*100.,P.X*100.,0.);
        if (Who==0)
        {
            Eye=Mark+FVector(558.,192.-33.*T,122.+13.*T);
            Target=FMath::Lerp(Face,Mark+FVector(0.,0.,169.),.47)+FVector(8.,-5.,-15.+1.7*T);
            Fov=15.02f-1.73f*float(T);
        }
        else
        {
            Eye=Mark+FVector(-506.-17.*T,428.-57.*T,144.);
            Target=FMath::Lerp(Face,Mark+FVector(0.,0.,152.),.37)+FVector(-12.,5.,-9.);
            Fov=11.37f-1.01f*float(T);
        }
    }
    if (PortraitLight)
    {
        const FVector Lamp=Face+FVector(157.*Dir,-83.*Dir,70.);
        PortraitLight->SetWorldLocationAndRotation(Lamp,(Face-Lamp).Rotation());
        // Sunlit skin already has a key. Keep just enough fill to read
        // the eyes under the cap and the far cheek of the receiver.
        PortraitLight->SetIntensity(bNight ? 1.62f : Tennis.InFinal() ? (Who ? .95f : .82f) : 2.13f);
        PortraitLight->SetVisibility(true);
    }
}

namespace
{
// The two cuts share the typographic scale and serve marks of the
// live score. A cut starts with the names out of the way.
void SolanaTitles(FMatchCanvas& Screen,int Cut,float Time)
{
    const auto& Match=Screen.G;
    const float Begin=Cut ? Harbour::Session::VenueSeconds+(Cut-1)*Harbour::Session::PlayerSeconds : 0;
    const float Length=Cut ? Harbour::Session::PlayerSeconds : Harbour::Session::VenueSeconds;
    const float Enter=Harbour::Ease(.015f,.235f,Time-Begin);
    const float Leave=Harbour::Ease(Length-.147f,Length-.011f,Time-Begin);
    const float Alpha=Enter*(1-Leave);
    const float Left=Screen.W*.046f;
    const float Y=Screen.H-(Cut ? 151.f : 189.f)+13*(1-Enter);
    const float Width=Cut ? 349.f : 375.f;
    const FLinearColor Green(.003f,.041f,.039f,.966f*Alpha);
    const FLinearColor Jade(.004f,.093f,.072f,.964f*Alpha);
    const FLinearColor Gold(.98f,.74f,.28f,Alpha);
    const FLinearColor Ivory(.939f,.95f,.882f,Alpha);
    Screen.Rect(Left,Y,Width,31,Jade);
    for (int I=0;I<3;++I) Screen.Rule(Left+16+I*6,Y+21,Left+21+I*6,Y+10,3,Gold);
    Screen.Type(Cut ? TEXT("SOLANA     /     FINAL") : TEXT("SOLANA     /     SINGLES FINAL"),
                Left+48,Y+6,12,Ivory);
    if (!Cut)
    {
        for (int I:{0,1})
        {
            const auto& Bio=Match.Players[I].Description();
            const float Top=Y+31+I*48;
            Screen.Rect(Left,Top,Width,48,Green);
            Screen.Type(UTF8_TO_TCHAR(Bio.Nation),Left+17,Top+14,12,Gold);
            Screen.Type(FString(UTF8_TO_TCHAR(Bio.Name)),Left+75,Top+5,22,Ivory);
        }
        Screen.Rect(Left+16,Y+79,Width-32,1,FLinearColor(.24f,.39f,.326f,.39f*Alpha));
    }
    else
    {
        const auto& Bio=Match.Players[Cut-1].Description();
        Screen.Rect(Left,Y+31,Width,64,Green);
        Screen.Type(UTF8_TO_TCHAR(Bio.Nation),Left+17,Y+53,12,Gold);
        Screen.Type(FString(UTF8_TO_TCHAR(Bio.Name)),Left+75,Y+29,23,Ivory);
        Screen.Type(Bio.Backhand ? TEXT("Two-handed backhand") : TEXT("One-handed backhand"),
                    Left+76,Y+68,12,Ivory,false,false,true);
    }
}
}

void FMatchCanvas::Opening()
{
    const int Shot=Play.IntroShot();
    const float Elapsed=Play.Intro;
    if (Play.InFinal())
    {
        SolanaTitles(*this,Shot,Elapsed);
        Button(Action::Accept,TEXT("ENTER     Skip intro"),12);
        return;
    }
    const float Progress=FMath::Clamp(Elapsed/Harbour::Session::IntroSeconds,0.f,1.f);
    FLinearColor Back(.002f,.006f,.014f,.97f);
    Gradient(0,H-329,W,329,Back);
    const FLinearColor Accent=G.Surface==2 ? FLinearColor(.839f,.72f,.451f) :
        G.Surface==1 ? FLinearColor(1.f,.471f,.188f) : Teal;

    const float X=W*.057f;
    const float Y=H-184;
    const float Clock=Shot ? Elapsed-Harbour::Session::VenueSeconds-(Shot-1)*Harbour::Session::PlayerSeconds : Elapsed;
    const float Ease=1.f-FMath::Square(1.f-FMath::Clamp(Clock/.29f,0.f,1.f));
    Rect(X,Y+4,5,128,Accent);
    const float Left=X+19+Ease*11;
    const auto& P=G.Players[Shot==2 ? 1 : 0].Description();
    if (Shot==0)
    {
        const TCHAR* Surfaces[]={TEXT("HARD"),TEXT("CLAY"),TEXT("GRASS")};
        const TCHAR* Round[]={TEXT("QUARTERFINAL"),TEXT("SEMIFINAL"),TEXT("FINAL")};
        const FString Session=Night?TEXT("NIGHT SESSION"):TEXT("DAY SESSION");
        const FString Stage=Play.Setup.IsCup()?FString(TEXT("HARBOUR CUP     /     "))+Round[FMath::Clamp(Play.Cup.Round,0,2)]:
            G.Local?TEXT("LOCAL SINGLES"):TEXT("EXHIBITION");
        Type(Stage+TEXT("     /     ")+Session+TEXT("     /     ")+Surfaces[G.Surface],Left,Y+3,12,Accent);
        Type(FString(FVenueDesign::Name(G.Surface)).ToUpper(),Left-3,Y+24,41,White,false,true);
        Type(Family(0)+TEXT("     v     ")+Family(1),Left,Y+102,16,White);
    }
    else
    {
        const FString Team=Shot==1 ? TEXT("PLAYER 1") : G.Local ? TEXT("PLAYER 2") : TEXT("OPPONENT");
        Type(Team+TEXT("     /     ")+UTF8_TO_TCHAR(P.Nation)+TEXT("     /     ")+
            FString(UTF8_TO_TCHAR(P.Style)).ToUpper(),Left,Y+3,12,Accent);
        Type(FString(UTF8_TO_TCHAR(P.Name)).ToUpper(),Left-3,Y+24,41,White,false,true);
        Type(FString::Printf(TEXT("%d CM      /      %s      /      %s"),
            FMath::RoundToInt(P.Height*100),P.Hand>0?TEXT("RIGHT-HANDED"):TEXT("LEFT-HANDED"),
            P.Backhand ? TEXT("TWO-HANDED BACKHAND"):TEXT("ONE-HANDED BACKHAND")),Left,Y+102,13,White);
    }
    Rect(0,H-4,W*Progress,4,Accent);
    Button(Action::Accept,TEXT("ENTER     Skip intro"),12);
}
