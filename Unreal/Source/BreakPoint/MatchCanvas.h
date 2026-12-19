#pragma once
#include "HarbourGameMode.h"

// All canvas geometry is expressed in the same logical units as MenuLayout.
// A layer can draw only the buttons that are visible to the hit tester.
struct FMatchCanvas
{
    using Action=Harbour::MenuAction;
    using Option=Harbour::Settings;
    using Phase=Harbour::Phase;
    AHarbourHUD& Hud;
    UCanvas& Canvas;
    UFont* Typeface;
    const Harbour::Session& Play;
    const Harbour::Rally& G;
    Harbour::MenuLayout Layout;
    Harbour::MenuTarget Hover;
    float S,W,H;
    bool Night;
    const FLinearColor Navy{.004f,.011f,.026f,.96f},Mint{.71f,1.f,.076f},White{.95f,.974f,1.f};
    const FLinearColor Tile{.026f,.057f,.091f,.95f},Cool{.54f,.67f,.76f};
    const FLinearColor Line{.168f,.253f,.34f,.58f}, Teal{.091f,.814f,.787f},Warning{1.f,.442f,.11f};
    FMatchCanvas(AHarbourHUD& Owner,UCanvas& Screen,UFont* Font,const AHarbourGameMode& Mode);

    bool Hot(Action Id) const {return Hover.Action==Id;}
    void Rect(float X,float Y,float Width,float Height,FLinearColor Ink);
    void Rule(float X,float Y,float X2,float Y2,float Thickness,FLinearColor Ink);
    void Type(const FString& Text,float X,float Y,float Pt,FLinearColor Ink,
              bool Centre=false,bool Italic=false,bool Regular=false);
    void Button(Action Id,const FString& Caption,float Pt=12,bool Primary=false);
    void Banner(const FString& Text);
    void Gradient(float X,float Y,float Width,float Height,FLinearColor Ink,bool Horizontal=false);
    void Chev(float X,float Y,float Size,FLinearColor Ink,bool Left=false);
    void Emblem(float X,float Y,float Size,FLinearColor Ink);
    FString Family(int Slot) const {return FString(UTF8_TO_TCHAR(G.Players[Slot].Description().Family));}
    void Lobby();
    void Players();
    void Strokes();
    void TurnDiagram(const Harbour::StrokeStudio& Lab,int32 Now,float X,float Y);
    void SwingPath(const Harbour::RacketTrack& Feed,int32 Now,const Harbour::BallMotion& Ball,Harbour::Vec Offset={});
    void StrokeReview();
    void Spotlight();
    void Opening();
    void CupDraw();
    void Configure();
    void BounceGuide();
    void Match();
    void Spectate();
    void PlayFinish();
    void Score();
    void TVScore();
    void JoinPoint();
    void PlayControls();
    void Replay();
    void LineDecision();
    void Footprint(const Harbour::CourtContact& Stamp);
    void PracticeTarget();
    void TrainingCue();
    void Pause();
    void Help();
    void Stats();
    void ShotMap();
    void Exit();
};
