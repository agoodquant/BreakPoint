#include "MatchCanvas.h"
#include "Engine/Canvas.h"

namespace
{
// Short cues change at the ball event, so scrubbing never shows a
// previous contact or a label from the following stroke.
struct StrokeCue
{
    const TCHAR* Phase;
    const TCHAR* Action;
};

StrokeCue Coach(const Harbour::StrokeStudio& Lab)
{
    const auto& Shot=Lab.Shot();
    const float Time=Lab.Seconds();
    const bool Volley=Shot.Wing==3 || Shot.Wing==4;
    const bool Slice=Shot.Kind==Harbour::Stroke::Slice;
    const bool OneHand=Shot.Wing==2 && !Harbour::Profile(Lab.Identity()).Backhand;
    if (Shot.Path==Harbour::Route::Receive && Time<-.26f)
    {
        if (Time<-.379f) return {TEXT("SPLIT STEP"),TEXT("Get light as the server hits.")};
        return {TEXT("FIRST STEP"),TEXT("Open toward the ball.")};
    }
    if (Shot.Path==Harbour::Route::Receive && Time<-.028f)
        return {TEXT("BLOCK"),TEXT("Keep the take-back compact.")};
    if (Shot.Path==Harbour::Route::Close && FMath::Abs(Time)<.028f)
        return {TEXT("CONTACT"),TEXT("Meet the ball mid-stride.")};
    if (FMath::Abs(Time)<.028f)
        return {TEXT("CONTACT"),Shot.Wing==0 || Shot.Wing==5 ?
            TEXT("Reach up through the ball.") : Volley ?
            TEXT("Keep the racket in front.") : TEXT("Keep the head steady.")};
    if (Shot.Path==Harbour::Route::Wide)
    {
        if (Time<-.242f) return {TEXT("CHASE"),TEXT("Turn on the run.")};
        if (Time<0) return {TEXT("BRAKE"),TEXT("Load the outside leg.")};
        if (Time<.14f) return {TEXT("PUSH"),TEXT("Drive off the outside foot.")};
        return {TEXT("RECOVER"),TEXT("Push back toward centre.")};
    }
    if (Shot.Path==Harbour::Route::Close && Time<0)
        return {TEXT("CLOSE IN"),TEXT("Get low with the knees.")};
    if (Time>.37f) return {TEXT("RECOVER"),TEXT("Regain a balanced base.")};
    if (Time>0)
    {
        if (Shot.Wing==5) return {TEXT("LAND"),TEXT("Switch feet and find balance.")};
        if (Shot.Wing==0) return {TEXT("FOLLOW THROUGH"),TEXT("Let the racket come across.")};
        if (Volley) return {TEXT("FINISH"),TEXT("Keep the finish short.")};
        if (Slice) return {TEXT("EXTEND"),TEXT("Carry the strings forward.")};
        if (Shot.Kind==Harbour::Stroke::Drop) return {TEXT("SOFT HANDS"),TEXT("Take the pace off the ball.")};
        if (OneHand) return {TEXT("EXTEND"),TEXT("Open the arms for balance.")};
        if (Shot.Wing==2) return {TEXT("FOLLOW THROUGH"),TEXT("Turn through with both arms.")};
        return {TEXT("FOLLOW THROUGH"),TEXT("Let the elbow come through.")};
    }
    if (Shot.Wing==0)
    {
        if (Time<-.51f) return {TEXT("TOSS"),TEXT("Lift with the tossing arm.")};
        if (Time<-.17f) return {TEXT("LOAD"),TEXT("Bend the knees and coil.")};
        return {TEXT("LEG DRIVE"),TEXT("Drive up as the racket drops.")};
    }
    if (Volley)
        return {TEXT("PREPARE"),TEXT("Turn with a short take-back.")};
    if (Shot.Wing==5)
    {
        if (Time<-.207f) return {TEXT("SET UP"),TEXT("Point up with the free arm.")};
        return {TEXT("PUSH OFF"),TEXT("Drive the back shoulder up.")};
    }
    if (Time<-.172f)
    {
        if (Shot.Wing==1) return {TEXT("UNIT TURN"),TEXT("Load the outside leg.")};
        if (OneHand) return {TEXT("STEP IN"),TEXT("Plant the racket-side foot.")};
        return {TEXT("UNIT TURN"),TEXT("Turn the shoulders together.")};
    }
    if (Slice || Shot.Kind==Harbour::Stroke::Drop) return {TEXT("CARVE"),TEXT("Approach from above the ball.")};
    if (Shot.Path!=Harbour::Route::Receive)
    {
        if (OneHand) return {TEXT("UNCOIL"),TEXT("Lead with the front shoulder.")};
        if (Time<-.074f) return {TEXT("UNCOIL"),TEXT("Let the hips lead the turn.")};
    }
    if (Shot.Kind==Harbour::Stroke::Topspin) return {TEXT("BRUSH UP"),TEXT("Swing from low to high.")};
    return {TEXT("DRIVE"),TEXT("Lead the racket with the hand.")};
}
}

// From behind the player the net is always up. The bright end of
// each line marks the racket side. Sample the stored poses directly
// so scrubbing, pausing and switching ends cannot leave a stale trail.
void FMatchCanvas::TurnDiagram(const Harbour::StrokeStudio& Lab,int32 Now,float X,float Y)
{
    const auto& Pose=Lab.Measure(Now);
    const float Hand=Harbour::Profile(Lab.Identity()).Hand;
    const FLinearColor Blue(.096f,.55f,1.f);
    const float Mid=X+251,Axis=Y+74;
    auto Row=[&](float Offset,const TCHAR* Name,float Angle,FLinearColor Tint)
    {
        Rule(X+18,Y+Offset+9,X+31,Y+Offset+9,3,Tint);
        Type(Name,X+41,Y+Offset,12,White);
        const int32 Degrees=FMath::RoundToInt(Hand*Angle);
        const TCHAR* Side=Degrees>0 ? TEXT(" R") : Degrees<0 ? TEXT(" L") : TEXT("");
        Type(FString::Printf(TEXT("%d\u00B0%s"),FMath::Abs(Degrees),Side),X+134,Y+Offset,12,Tint);
    };
    Type(TEXT("BODY TURN"),X+18,Y+11,10,Cool);
    Row(35,TEXT("Shoulders"),Pose.Shoulder,Mint);
    Row(62,TEXT("Hips"),Pose.Hip,Blue);
    Type(TEXT("Gap"),X+41,Y+89,12,Cool);
    Type(FString::Printf(TEXT("%d\u00B0"),FMath::RoundToInt(Pose.Separation())),X+134,Y+89,12,White);
    Type(TEXT("NET"),Mid,Y+8,9,Cool,true);
    Rule(Mid-49,Axis,Mid+49,Axis,1,Line);
    Rule(Mid,Axis-43,Mid,Axis+43,1,Line);
    auto Draw=[&](float Angle,float Length,FLinearColor Tint,int32 Ago)
    {
        float Sine,Cosine;
        FMath::SinCos(&Sine,&Cosine,FMath::DegreesToRadians(Angle));
        const float Dx=Hand*Cosine*Length,Dy=Sine*Length;
        // Canvas lines are opaque. Fade their colour with age instead.
        const bool Current=Ago==0;
        if (!Current)
        {
            Tint=Tint*(.30f-.028f*Ago);
            Tint.A=1.f;
        }
        Rule(Mid-Dx,Axis-Dy,Mid+Dx,Axis+Dy,Current?3.f:1.5f,Tint);
        if (Current) Rect(Mid+Dx-3,Axis+Dy-3,6,6,Tint);
    };
    for (int32 Ago:{9,6,3,0})
    {
        if (Ago>Now) continue;
        const auto& Sample=Lab.Measure(Now-Ago);
        Draw(Sample.Shoulder,43,Mint,Ago);
        Draw(Sample.Hip,29,Blue,Ago);
    }
    Rect(Mid-2,Axis-2,4,4,White);
}

void FMatchCanvas::Strokes()
{
    const auto& Lab=Play.Studio;
    if (Lab.Hidden)
    {
        if (Play.PointerBar) Button(Action::Panels,TEXT("F5    SHOW CONTROLS"),11);
        return;
    }
    Button(Action::Panels,TEXT("F5    HIDE"),11);
    const auto& Player=Harbour::Profile(Lab.Identity());
    const auto& Shot=Lab.Shot();
    const auto& Track=Layout[Action::Timeline];
    const float Left=Track.X,Right=Track.X+Track.W;
    const float Top=Layout[Action::Back].Y;
    const auto Cue=Coach(Lab);
    const bool AtBall=FMath::Abs(Lab.Seconds())<.028f;
    const auto Accent=AtBall ? Mint : Teal;
    const FLinearColor Ink(.0021f,.0053f,.011f,.91f);

    const bool Paired=Play.Comparing();
    const bool Inspecting=Play.Inspection.Active();
    const bool Replies=Play.Viewing.Active() && !Inspecting;
    const int32 Now=FMath::RoundToInt(Lab.Position());
    const FLinearColor Amber(1.f,.42f,.08f);
    if (Lab.Trace && Lab.Measured())
    {
        SwingPath(Lab,Now,Lab.Picture().Ball,Paired ? Lab.Lane(0) : Harbour::Vec{});
        if (Paired && Play.Partner.Measured())
            SwingPath(Play.Partner,Now,Play.Partner.Picture().Ball,Lab.Lane(1));
    }
    if (!Paired && Lab.Trace && Lab.Measured())
    {
        constexpr float Width=323;
        const float Bar=Top+181;
        Rect(Left,Bar,Width,198,Ink);
        Rule(Left+19,Bar+21,Left+42,Bar+21,3,Amber);
        Rule(Left+128,Bar+21,Left+151,Bar+21,3,Teal);
        Type(TEXT("STRINGS"),Left+51,Bar+13,10,White);
        Type(TEXT("HAND"),Left+160,Bar+13,10,White);
        Type(TEXT("Racket speed"),Left+18,Bar+40,12,Cool);
        Type(FString::Printf(TEXT("%d km/h"),FMath::RoundToInt(Lab.RacketSpeed(Now))),Left+134,Bar+40,12,White);
        Rule(Left+18,Bar+66,Left+Width-18,Bar+66,1,Line);
        TurnDiagram(Lab,Now,Left,Bar+67);
    }
    Button(Action::Trace,Lab.Trace?TEXT("T    PATHS ON"):TEXT("T    PATHS OFF"),11,Lab.Trace);
    const auto& Director=Lab.Director;
    if (!Paired && Lab.Measured())
        Button(Action::PlayerCam,Lab.PlayerCam ? TEXT("Q   PULL BACK") : TEXT("Q   CLOSE-UP"),11,Lab.PlayerCam);
    if (Inspecting)
        Button(Action::ImpactCam,TEXT("G   TO POINT"),11,true);
    else if (!Paired)
        Button(Action::ImpactCam,TEXT("G   IMPACT CAM"),11,Director.Enabled);
    Button(Action::Back,TEXT("ESC    BACK"),11);
    Button(Action::ResetView,TEXT("HOME   RESET"),11);
    const bool Variants=Play.Mode()==Harbour::Session::Comparison::Shots;
    if (Inspecting)
    {
        Button(Action::Audio,Play.Muted ? TEXT("M    SOUND OFF") : TEXT("M    SOUND ON"),11);
        Rect(Left+530,Top,168,49,Ink);
        Type(TEXT("W   S    CHANGE HIT"),Left+614,Top+15,11,Mint,true);
    }
    else if (Replies)
    {
        Button(Action::Restart,TEXT("R    TRY AGAIN"),11);
        Button(Action::Audio,Play.Muted ? TEXT("M    SOUND OFF") : TEXT("M    SOUND ON"),11);
    }
    else
    {
        Button(Action::Compare,TEXT("TAB    TWO PLAYERS"),11,Paired && !Variants);
        Button(Action::CompareShot,TEXT("B    TWO SHOTS"),11,Variants);
    }
    if (!Paired)
    {
        Rect(Left,Top+69,323,103,Ink);
        Rect(Left,Top+69,4,103,Mint);
        const FString Title=Inspecting ?
            FString::Printf(TEXT("POINT REPLAY    /    HIT  %02d   OF   %02d"),Play.Inspection.Number(),Play.Inspection.Count()) :
            FString::Printf(TEXT("STROKE VIEW     /     %02d   OF   %02d"),Lab.Index+1,Lab.Count);
        Type(Title,Left+20,Top+82,11,Mint);
        Type(FString(UTF8_TO_TCHAR(Player.Name)).ToUpper(),Left+18,Top+104,21,White,false,true);
        Type(FString(UTF8_TO_TCHAR(Shot.Name)).ToUpper(),Left+20,Top+143,11,Cool);

        constexpr float Pad=308;
        const float Info=Right-Pad;
        Rect(Info,Top+69,Pad,103,Ink);
        const bool Detail=Director.Enabled && FMath::Abs(Lab.Seconds())<.021f;
        const auto Timer=Detail ? FString::Printf(TEXT("%+.2f ms"),Lab.Seconds()*1000.f) :
                                  FString::Printf(TEXT("%+.3f s"),Lab.Seconds());
        const float Pressure=Detail ? Lab.Picture().Response.Strings.Pressure() : 0.f;
        const auto Phase=Detail ? (Pressure>0 ? TEXT("ON THE STRINGS") :
            Lab.Seconds()<0 ? TEXT("APPROACH") : TEXT("RELEASE")) : Cue.Phase;
        Type(Phase,Info+17,Top+81,12,Accent);
        Type(Timer,Info+205,Top+81,11,White);
        if (Detail)
        {
            const auto& Hit=Lab.Reply().Response.Strings;
            const auto Metric=Pressure>0 ?
                FString::Printf(TEXT("String deflection   %.1f mm"),Hit.Depth()*Pressure*1000.f) :
                FString::Printf(TEXT("Ball speed   %d km/h"),FMath::RoundToInt(Lab.Speed));
            Type(Metric,Info+17,Top+109,13,White,false,false,true);
        }
        else if (Lab.PlayerCam && Lab.Lens.Hands)
        {
            const auto Speeds=FString::Printf(TEXT("Grip  %d    /    Strings  %d km/h"),
                FMath::RoundToInt(Lab.HandleSpeed(Now)),FMath::RoundToInt(Lab.RacketSpeed(Now)));
            Type(Speeds,Info+17,Top+109,12,White,false,false,true);
        }
        else Type(Cue.Action,Info+17,Top+109,13,White,false,false,true);
        Type(TEXT("DRAG   Orbit      /      WHEEL   Zoom"),Info+17,Top+144,10,Cool);
    }
    else
    {
        // Both feeds use the primary player's time relative to contact.
        const float Status=Left+706;
        Rect(Status,Top,318,49,Ink);
        const auto* Phase=AtBall ? TEXT("CONTACT") : Lab.Seconds()<0 ? TEXT("BEFORE CONTACT") : TEXT("FOLLOW-THROUGH");
        Type(Phase,Status+17,Top+15,11,Accent);
        Type(FString::Printf(TEXT("%+.3f s"),Lab.Seconds()),Status+207,Top+14,12,White);
        if (Lab.Trace)
        {
            const float Key=W*.5f-119;
            Rect(Key,Top+57,238,39,Ink);
            Rule(Key+16,Top+76,Key+37,Top+76,3,Amber);
            Type(TEXT("STRINGS"),Key+46,Top+68,10,White);
            Rule(Key+137,Top+76,Key+158,Top+76,3,Teal);
            Type(TEXT("HAND"),Key+166,Top+68,10,White);
        }
        auto Label=[&](const Harbour::StrokeStudio& Feed,float X,FLinearColor Color)
        {
            const auto& Profile=Harbour::Profile(Feed.Identity());
            constexpr const TCHAR* Stance[]={TEXT("PINPOINT"),TEXT("PLATFORM"),TEXT("HYBRID")};
            const bool Backhand=Shot.Wing==2 && Shot.Kind==Harbour::Stroke::Drive;
            const TCHAR* Detail=Shot.Wing==0 ? Stance[Profile.Delivery] :
                Backhand ? (Profile.Backhand ? TEXT("TWO HANDS") : TEXT("ONE HAND")) :
                (Profile.Hand<0 ? TEXT("LEFT-HANDED") : TEXT("RIGHT-HANDED"));
            const bool Data=Lab.Trace && Feed.Measured();
            const bool Hit=Lab.Seconds()>=-.001f;
            const float Base=Top+57;
            const float BoxHeight=73.f+(Data?83.f:0.f)+(Hit?28.f:0.f)+(Replies?28.f:0.f);
            Rect(X,Base,249,BoxHeight,Ink);
            Rect(X,Base,4,BoxHeight,Color);
            const FString Person=FString(UTF8_TO_TCHAR(Profile.Name)).ToUpper();
            const FString Stroke=FString(UTF8_TO_TCHAR(Feed.Shot().Name)).ToUpper();
            const FString Title=Replies ? FString(&Feed==&Lab ? TEXT("YOUR SHOT") : TEXT("ORIGINAL")) :
                Variants ? Stroke : Person;
            Type(Title,X+16,Base+10,Variants?15:17,White,false,true);
            if (Replies)
            {
                const auto& Mark=Feed.Reply();
                const auto& P=Mark.Players[0];
                const FString Wing=P.Overhead ? TEXT("") : P.Motion==2 ? TEXT("BACKHAND   /   ") : TEXT("FOREHAND   /   ");
                Type(Wing+Stroke,X+17,Base+42,11,Color);
                Type(FString::Printf(TEXT("Turn    %d ms     /     %d ms goal"),
                     FMath::RoundToInt(Mark.Note.Lead*1000),FMath::RoundToInt(Harbour::NetGame::TakeTime(P)*1000)),
                     X+17,Base+67+(Data?83:0)+(Hit?28:0),11,Cool);
            }
            else Type(Variants ? Person : FString(Detail),X+17,Base+42,11,Color);
            if (Data)
            {
                Type(TEXT("Racket"),X+17,Base+68,11,Cool);
                Type(FString::Printf(TEXT("%d km/h"),FMath::RoundToInt(Feed.RacketSpeed(Now))),X+144,Base+68,11,White);
                Type(TEXT("Path angle"),X+17,Base+95,11,Cool);
                const auto Angle=FMath::RoundToInt(Feed.PathAngle(Now));
                Type(Feed.RacketSpeed(Now)<1.f?FString(TEXT("--")):FString::Printf(TEXT("%+d deg"),Angle),X+144,Base+95,11,White);
                Type(TEXT("Shoulder / hip"),X+17,Base+122,11,Cool);
                Type(FString::Printf(TEXT("%d deg"),FMath::RoundToInt(Feed.Measure(Now).Separation())),X+144,Base+122,11,White);
            }
            if (Hit) Type(FString::Printf(TEXT("Ball     %d km/h     %d rpm"),FMath::RoundToInt(Feed.Speed),
                          FMath::RoundToInt(Feed.Rotation)),X+17,Base+(Data?150:67),11,White);
        };
        const bool Reversed=FMath::Cos(Lab.Lens.Orbit)<0;
        Label(Lab,Reversed?Right-249:Left,Mint);
        Label(Play.Partner,Reversed?Left:Right-249,Teal);
    }

    Gradient(0,H-195,W,93,Ink);
    Rect(0,H-102,W,102,Ink);
    const float Y=Track.Y+17,Start=Track.X;
    const float Touch=Start+Lab.Mark()*Track.W,When=Start+Lab.Fraction()*Track.W;
    const float Thickness=Hot(Action::Timeline)?6.f:4.f;
    Rect(Start,Y,Track.W,Thickness,FLinearColor(.119f,.152f,.216f,.99f));
    Rect(Start,Y,When-Start,Thickness,Teal);
    if (Lab.Bounce>=0)
        Rect(Start+Lab.Progress(float(Lab.Bounce))*Track.W-2,Y-6,4,17,White);
    Rect(Touch-2,Y-7,4,20,Mint);
    Rect(When-5,Y-8,10,22,Hot(Action::Timeline)?White:Mint);

    if (Replies)
    {
        const auto& First=Layout[Action::FrameBack];
        Rect(Left,First.Y,383,First.H,Navy);
        Type(FString(UTF8_TO_TCHAR(Play.Viewing.Name)).ToUpper(),Left+191,First.Y+7,13,White,true);
        Type(TEXT("FIRST SHOT    /    ALIGNED AT CONTACT"),Left+191,First.Y+30,10,Cool,true);
    }
    else
    {
        Button(Action::PriorShot,TEXT("<"),19);
        Button(Action::FollowingShot,TEXT(">"),19);
        const auto& First=Layout[Action::PriorShot];
        Rect(First.X+63,First.Y,257,First.H,Navy);
        Type(FString(UTF8_TO_TCHAR(Shot.Name)).ToUpper(),First.X+191,First.Y+8,13,White,true);
        const bool After=Lab.Seconds()>=-.001f;
        const auto Values=Paired ? FString(TEXT("W    S       CHANGE STROKE")) : After ?
            FString::Printf(TEXT("%d km/h      /      %d rpm"),FMath::RoundToInt(Lab.Speed),FMath::RoundToInt(Lab.Rotation)) :
            FString(Inspecting ? TEXT("W    S       CHANGE HIT") : TEXT("W    S       CHANGE STROKE"));
        Type(Values,First.X+191,First.Y+30,10,After && !Paired ? Mint : Cool,true);
    }
    Button(Action::FrameBack,TEXT("-1"),13);
    Button(Action::FrameForward,TEXT("+1"),13);
    Button(Action::Pause,Lab.Paused ? TEXT("PLAY") : TEXT("PAUSE"),13,true);
    constexpr const TCHAR* Rates[]={TEXT("1/8 x"),TEXT("1/4 x"),TEXT("1/2 x"),TEXT("1 x")};
    constexpr const TCHAR* EditRates[]={TEXT("1/2 x"),TEXT("1 x"),TEXT("2 x"),TEXT("4 x")};
    Button(Action::Rate,FString(TEXT("V     "))+(Director.Enabled ? EditRates[Director.Speed] : Rates[Lab.SpeedIndex]),12);
    Button(Action::NextHit,TEXT("N   CONTACT"),Lab.PlayerCam ? 11 : 12);
    if (Lab.PlayerCam)
    {
        Button(Action::Framing,Lab.Lens.FramesRacket() ? TEXT("F   FACE") : TEXT("F   RACKET"),11);
        Button(Action::HandCam,Lab.Lens.Hands ? TEXT("H   BACK") : TEXT("H   HANDS"),11,Lab.Lens.Hands);
    }
    constexpr const TCHAR* Angles[]={TEXT("THREE-QUARTER"),TEXT("SIDE"),TEXT("REAR"),TEXT("FRONT")};
    const auto Cam=Director.WholeSwing ? TEXT("FULL SWING") : TEXT("AUTO CUT");
    if (Lab.PlayerCam) Button(Action::Camera,TEXT("C   FULL SWING"),11);
    else Button(Action::Camera,FString(TEXT("C      "))+(Director.Enabled ? Cam : Angles[Lab.Camera]),12);
}
