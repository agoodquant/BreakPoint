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
    if (PortraitLight)
    {
        const FVector Lamp=Face+FVector(157.*Dir,-83.*Dir,70.);
        PortraitLight->SetWorldLocationAndRotation(Lamp,(Face-Lamp).Rotation());
        PortraitLight->SetIntensity(bNight ? 1.62f : 2.13f);
        PortraitLight->SetVisibility(true);
    }
}

void FMatchCanvas::Opening()
{
    const int Shot=Play.IntroShot();
    const float Elapsed=Play.Intro;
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
