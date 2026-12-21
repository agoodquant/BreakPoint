#include "HarbourGameMode.h"
#include "MatchCanvas.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"

namespace
{
using Pref=Harbour::Preferences;
FString Selection(const Pref& P,int32 I)
{
    const TCHAR* Quality[]={TEXT("Performance"),TEXT("Balanced"),TEXT("Native")};
    const TCHAR* Smoothing[]={TEXT("FXAA"),TEXT("Temporal AA")};
    const TCHAR* Details[]={TEXT("Contextual"),TEXT("Always on"),TEXT("Hidden")};
    const TCHAR* Guides[]={TEXT("Off"),TEXT("Practice"),TEXT("All matches")};
    const TCHAR* Highlights[]={TEXT("Off"),TEXT("Best points"),TEXT("All winners"),TEXT("Impact Cam")};
    static_assert(UE_ARRAY_COUNT(Highlights)==Pref::Limits[Pref::Highlights]);
    const TCHAR* Vibration[]={TEXT("Off"),TEXT("Light"),TEXT("Full")};
    const int32 Value=P.Values[I];
    switch (I)
    {
        case Pref::Quality: return Quality[Value];
        case Pref::Smoothing: return Smoothing[Value];
        case Pref::FrameLimit: return P.MaxFPS() ? FString::Printf(TEXT("%d fps"),P.MaxFPS()) : TEXT("Unlimited");
        case Pref::Details: return Details[Value];
        case Pref::Guides: return Guides[Value];
        case Pref::Highlights: return Highlights[Value];
        case Pref::Pace: return Value?TEXT("Continuous"):TEXT("Quick");
        case Pref::Vibration: return Vibration[Value];
        case Pref::Effects:
        case Pref::Crowd: return FString::Printf(TEXT("%d%%"),Value*10);
        default: return Value?TEXT("On"):TEXT("Off");
    }
}
}

void FMatchCanvas::Configure()
{
    const auto& P=Play.Options;
    const auto& Rows=Layout[Action::PreferencesList];
    const float X=Rows.X-37,Y=Rows.Y-119;
    const TCHAR* Labels[]={TEXT("GRAPHICS"),TEXT("SMOOTHING"),TEXT("FRAME LIMIT"),TEXT("MATCH BUTTONS"),
        TEXT("BOUNCE GUIDE"),TEXT("MATCH INTRO"),TEXT("COURT SOUND"),TEXT("SPECTATORS"),TEXT("FRAME RATE"),TEXT("AUTO REPLAYS"),
        TEXT("MATCH PACE"),TEXT("CONTROLLER VIBRATION")};
    const TCHAR* Notes[]={
        TEXT("Render at up to 720p, 1080p or full display size."),
        TEXT("FXAA favours motion. Temporal AA smooths edges."),
        TEXT("Match limit. Menus run at up to 45 fps."),
        TEXT("Move the mouse to show contextual buttons."),
        TEXT("Show where an incoming shot will bounce."),
        TEXT("Show the venue and both players before the serve."),
        TEXT("Racket, ball, shoes and menu effects."),
        TEXT("Applause and ambient crowd noise."),
        TEXT("Show the frame rate in the corner of the court."),
        P[Pref::Highlights]==3 ? TEXT("See winning shots at the strings. Space skips the replay.") :
        TEXT("Replays and main camera reactions. Space skips replay."),
        Play.TV.Active() ? TEXT("Match TV always walks back. Space skips the walk.") :
        P[Pref::Pace] ? TEXT("Walk back between points. Space skips the walk.") :
        TEXT("Choose Continuous to walk back between points."),
        TEXT("Feel racket contact when using a gamepad.")};
    static_assert(UE_ARRAY_COUNT(Labels)==Pref::Count && UE_ARRAY_COUNT(Notes)==Pref::Count);
    Rect(0,0,W,H,FLinearColor(.001f,.003f,.009f,.56f));
    Rect(X,Y,878,Layout.SettingsHeight,Navy);
    Rect(X,Y,878,4,Mint);
    Emblem(X+40,Y+38,23,Mint);
    Type(TEXT("SETTINGS"),X+97,Y+26,28,White,false,true);
    Type(TEXT("W  S     Select      A  D     Change      /      Click arrows or scroll"),X+39,Y+82,11,Cool);
    Button(Action::Audio,Play.Muted ? TEXT("M    SOUND OFF") : TEXT("M    SOUND ON"),11);
    Button(Action::Preset30,P.CanUndoPreset() ? TEXT("F8    UNDO PRESET") : TEXT("F8    30 FPS PRESET"),11,P.CanUndoPreset());
    for (int32 I=0;I<Pref::Count;++I)
    {
        const bool Over=Hot(Action::PreferencesList) && Hover.Row==I;
        const bool Selected=I==P.Selection;
        const float Top=Rows.Y+I*Layout.PreferenceHeight;
        Rect(Rows.X,Top,Rows.W,1,Line);
        if (Selected || Over) Rect(Rows.X,Top+1,Rows.W,Layout.PreferenceHeight-1,Tile);
        if (Selected) Rect(Rows.X,Top+1,4,Layout.PreferenceHeight-1,Mint);
        const float L=Rows.X+454,R=Rows.X+775;
        if (Over) Rect((Hover.Direction<0?L:R)-19,Top+5,38,37,Mint);
        Chev(L,Top+23,6,Over && Hover.Direction<0?Navy:Mint,true);
        Chev(R,Top+23,6,Over && Hover.Direction>0?Navy:Mint);
        Type(Labels[I],Rows.X+20,Top+5,11,Selected||Over?Mint:White);
        Type(Notes[I],Rows.X+20,Top+24,10,Cool,false,false,true);
        const bool Volume=I==Pref::Effects || I==Pref::Crowd;
        Type(Selection(P,I),Rows.X+615,Top+(Volume?5:12),15,White,true);
        if (Volume)
        {
            for (int32 J=0;J<10;++J)
                Rect(Rows.X+529+J*17,Top+36,14,4,J<P.Values[I] ? (Play.Muted?Warning:Mint) : Line);
        }
    }
    Rect(Rows.X,Rows.Y+Rows.H,Rows.W,1,Line);
    Button(Action::Defaults,TEXT("Home    Restore defaults"),12);
    Button(Action::Fullscreen,TEXT("F11    Fullscreen"),12);
    Button(Action::Back,TEXT("Esc    Done"),12,true);
}

void AHarbourGameMode::ConfigureGraphics(int32 Width,int32 Height,double Elapsed)
{
    if (Width<=0 || Height<=0) return;
    const auto& P=Tennis.Options;
    const int32 Quality=P[Pref::Quality],Smooth=P[Pref::Smoothing];
    const int32 Key=Quality*2+Smooth;
    const bool Menu=Tennis.Lobby || Tennis.Options.Shown || Tennis.Paused || Tennis.Help ||
                    Tennis.Stats || Tennis.ConfirmExit || Tennis.ShowingDraw();
    const int32 Limit=bDiagnosticMode ? DiagnosticLimit : P.DisplayLimit(FApp::HasFocus(),Menu);
    auto Set=[](const TCHAR* Id,float Value)
    {
        if (auto* V=IConsoleManager::Get().FindConsoleVariable(Id))
        {
            if (V->IsVariableInt()) V->Set(FMath::RoundToInt(Value),ECVF_SetByCode);
            else V->Set(Value,ECVF_SetByCode);
        }
    };
    // Window focus affects the frame cap independently of quality.
    if (Limit!=AppliedLimit)
    {
        Set(TEXT("t.MaxFPS"),float(Limit));
        AppliedLimit=Limit;
    }
    // A ball can cross dozens of pixels in one frame. Retain less of
    // the old image during play, while still stabilising fine hair and
    // the string grid in the player picker and paused studio.
    const int32 Action=int32((!Tennis.Lobby || Tennis.Studio.Active()) && Tennis.DisplaySpeed()>0.f);
    if (Action!=TemporalAction)
    {
        Set(TEXT("r.TemporalAACurrentFrameWeight"),Action ? .571f : .378f);
        TemporalAction=Action;
    }
    const bool Changed=ViewportSize!=FIntPoint(Width,Height) || PreviousQuality!=Key;
    if (Changed) Resolution={};
    // The timing tool feeds the measured duration of a presented frame.
    // A fixed-step film or still has no presentation time to respond to.
    const bool Moving=Action && !Menu && (bDiagnosticMode || FApp::HasFocus());
    const int32 Stage=Key==0 ? Resolution.Observe(Moving ? Elapsed : 0.,FApp::GetIdleTime()) : 0;
    if (!Changed && Stage==AppliedStep) return;
    AppliedStep=Stage;
    const float Base=P.Resolution(Width,Height);
    const float Percent=Harbour::RallyResolution::Percent(Stage,Width,Height,Base);
    RallyScale=Percent/Base;
    Set(TEXT("r.ScreenPercentage"),Percent);
    Set(TEXT("r.Tonemapper.Sharpen"),Smooth ? .63f : .24f+1.25f*(1.f-RallyScale));
    if (!Changed) return;
    PreviousQuality=Key;
    ViewportSize=FIntPoint(Width,Height);
    Set(TEXT("r.AntiAliasingMethod"),Smooth?2.f:1.f);
    Set(TEXT("r.TemporalAASamples"),8.f);
    Set(TEXT("r.Shadow.MaxCSMResolution"),Quality==0 ? 1024.f : Quality==1 ? 2048.f : 4096.f);
    Set(TEXT("r.Shadow.CSM.MaxCascades"),Quality==0 ? 2.f : Quality==1 ? 3.f : 4.f);
    Set(TEXT("r.ShadowQuality"),Quality==0 ? 3.f : 5.f);
    Set(TEXT("r.AmbientOcclusionLevels"),Quality==0 ? 0.f : Quality==1 ? 1.f : 2.f);
    Set(TEXT("r.MaxAnisotropy"),Quality==0 ? 4.f : 16.f);
    Set(TEXT("r.DepthOfFieldQuality"),Quality==0 ? 1.f : 2.f);
    Set(TEXT("r.MotionBlurQuality"),Quality==0 ? 0.f : 3.f);
    UE_LOG(LogTemp,Display,TEXT("BREAKPOINT_DISPLAY %d x %d at %.1f%% | preset %d smoothing %d"),
        Width,Height,P.Resolution(Width,Height),Quality,Smooth);
}
