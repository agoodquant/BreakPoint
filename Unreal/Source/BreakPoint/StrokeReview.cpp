#include "MatchCanvas.h"
#include "Engine/Canvas.h"

// Stroke view and replay use the same world projection. Both paths are
// measured on the animated racket and respect the eye position and zoom.
void FMatchCanvas::SwingPath(const Harbour::RacketTrack& Feed,int32 Now,const Harbour::BallMotion& Ball,Harbour::Vec Offset)
{
    const FLinearColor Ink(.0021f,.0053f,.011f,.91f);
    const FLinearColor Amber(1.f,.42f,.08f);
    const auto Project=[this,Offset](Harbour::Vec Pos)
    {
        Pos=Pos+Offset;
        return Canvas.Project(FVector(Pos.z,Pos.x,Pos.y)*100.)/double(S);
    };
    const Harbour::Vec Centre{Ball.X,Ball.Y,Ball.Z};
    const auto Mark=Project(Centre);
    const auto Edge=Project(Centre+Harbour::Vec{0,Harbour::BallMotion::Radius,0});
    const double KeepClear=Mark.Z>0 ? (Edge-Mark).Size2D()*1.09+3. : 0.;
    const double Radius2=KeepClear*KeepClear;
    constexpr int32 Window=23;
    const int32 StartAt=FMath::Max(0,Now-Window);
    for (bool Strings : {false,true})
    {
        FVector Path[Window+1];
        for (int32 I=StartAt;I<=Now;++I)
        {
            const auto& P=Feed.Measure(I);
            Path[I-StartAt]=Project(Strings?P.Strings:P.Handle);
        }
        // Finish the entire dark outline before laying down the
        // coloured stroke, so neighbouring edges meet cleanly.
        for (bool Outline : {true,false})
        for (int32 I=StartAt+1;I<=Now;++I)
        {
            const auto& Last=Path[I-StartAt-1];
            const auto& Point=Path[I-StartAt];
            if (Last.Z<=0 || Point.Z<=0 || Point.Y<=0 || Point.Y>=H-112 ||
                Last.Y>=H-112 || Point.X<=0 || Point.X>=W || Last.X<=0 || Last.X>=W) continue;
            const float Strength=1.f-float(Now-I)/Window;
            const float Weight=(Strings?2.85f:2.02f)*(.52f+.48f*Strength);
            const float Alpha=.097f+.87f*Strength;
            const auto Color=Outline ? Ink.CopyWithNewOpacity(.57f*Alpha) :
                (Strings?Amber:Teal).CopyWithNewOpacity(Alpha);
            const FVector2D A(Last.X,Last.Y),B(Point.X,Point.Y),BallXY(Mark.X,Mark.Y);
            const FVector2D Dir=B-A;
            const double D2=Dir.SizeSquared();
            if (D2<.001) continue;
            const auto Segment=[&](double Begin,double End)
            {
                if (End<=Begin) return;
                const auto P=A+Dir*Begin,Q=A+Dir*End;
                Rule(P.X,P.Y,Q.X,Q.Y,Weight+(Outline?1.65f:0.f),Color);
            };
            // Split the line on the visible edge of the ball. This
            // works for flat contacts, reversals and tight zooms.
            const double CentreT=FVector2D::DotProduct(BallXY-A,Dir)/D2;
            const double Gap=Radius2-(A+Dir*CentreT-BallXY).SizeSquared();
            if (Gap>0)
            {
                const double Spread=FMath::Sqrt(Gap/D2);
                Segment(0.,FMath::Min(1.,CentreT-Spread));
                Segment(FMath::Max(0.,CentreT+Spread),1.);
            }
            else Segment(0.,1.);
            if (!Outline && !(I%5) && I<Now-1 && (B-BallXY).SizeSquared()>Radius2)
                Rect(Point.X-1.96f,Point.Y-1.96f,3.92f,3.92f,Color);
        }
    }
}

namespace
{
const TCHAR* ReplayStrokeName(const Harbour::Player& P)
{
    using Stroke=Harbour::Stroke;
    if (P.Motion==0)
    {
        if (P.Swing==Stroke::KickSlice) return TEXT("KICK + SLICE SERVE");
        if (P.Swing==Stroke::Slice) return TEXT("SLICE SERVE");
        if (P.Swing==Stroke::Topspin) return TEXT("KICK SERVE");
        return TEXT("FLAT SERVE");
    }
    if (P.Overhead) return TEXT("OVERHEAD");
    if (P.Volley)
    {
        if (P.Swing==Stroke::Drop) return TEXT("DROP VOLLEY");
        if (P.Swing==Stroke::Slice) return TEXT("SLICE VOLLEY");
        return P.Motion==1 ? TEXT("FOREHAND VOLLEY") : TEXT("BACKHAND VOLLEY");
    }
    if (P.Swing==Stroke::Drop) return TEXT("DROP SHOT");
    if (P.Swing==Stroke::Lob) return TEXT("LOB");
    if (P.Swing==Stroke::Slice) return P.Motion==1 ? TEXT("FOREHAND SLICE") : TEXT("BACKHAND SLICE");
    if (P.Motion==2) return P.Backhand ? TEXT("TWO-HANDED BACKHAND") : TEXT("ONE-HANDED BACKHAND");
    return P.Swing==Stroke::Topspin ? TEXT("TOPSPIN FOREHAND") : TEXT("FLAT FOREHAND");
}
}

// The left card follows the current tick. The right card describes the
// actual strike, including the turn lead captured before the game clears it.
void FMatchCanvas::StrokeReview()
{
    const auto& Trace=Play.Analysis;
    const auto& Tape=Play.History;
    const auto& Hit=Tape.Recorded(Trace.Contact);
    const auto& P=Hit.Players[Trace.Hitter];
    const auto& Note=Hit.Note;
    const bool Serve=P.Motion==0;
    const FLinearColor Ink(.0021f,.0053f,.011f,.93f);
    const FLinearColor Amber(1.f,.42f,.08f);
    const bool OnBall=Trace.Now==Trace.Impact();
    constexpr float X=36,Y=92,Width=302;
    const float Right=W-X-Width;

    if (Trace.InRange()) SwingPath(Trace,Trace.Now,Tape.Read(G).Ball);
    const auto Card=[&](float Left,float Height,FLinearColor Accent)
    {
        Rect(Left,Y,Width,Height,Ink);
        Rect(Left,Y,4,Height,Accent);
    };
    const auto Row=[&](float Left,float Top,const TCHAR* Key,const FString& Value)
    {
        Type(Key,Left+18,Top,12,Cool,false,false,true);
        Type(Value,Left+178,Top,12,White);
    };
    if (Trace.InRange())
    {
        Card(X,216,OnBall?Mint:Teal);
        Type(OnBall?TEXT("CONTACT"):Trace.Seconds()<0?TEXT("BEFORE HIT"):TEXT("AFTER HIT"),
             X+18,Y+12,11,OnBall?Mint:Teal);
        Type(OnBall ? FString(TEXT("0 ms")) :
            FString::Printf(TEXT("%+d ms"),FMath::RoundToInt(Trace.Seconds()*1000)),X+178,Y+12,11,White);
        Type(FString(UTF8_TO_TCHAR(P.Description().Name)).ToUpper(),X+17,Y+39,20,White,false,true);
        const float Pace=Trace.RacketSpeed(Trace.Now);
        Row(X,Y+79,TEXT("Racket speed"),FString::Printf(TEXT("%d km/h"),FMath::RoundToInt(Pace)));
        Row(X,Y+108,TEXT("Path angle"),Pace<1.f?FString(TEXT("--")):
            FString::Printf(TEXT("%+d deg"),FMath::RoundToInt(Trace.PathAngle(Trace.Now))));
        Row(X,Y+137,TEXT("Shoulder / hip"),
            FString::Printf(TEXT("%d deg"),FMath::RoundToInt(Trace.Measure(Trace.Now).Separation())));
        Rule(X+18,Y+168,X+Width-16,Y+168,1,Line);
        Rule(X+19,Y+191,X+44,Y+191,3,Amber);
        Type(TEXT("STRINGS"),X+52,Y+182,11,White);
        Rule(X+178,Y+191,X+203,Y+191,3,Teal);
        Type(TEXT("HAND"),X+212,Y+182,11,White);
    }
    const FLinearColor Accent=Note.Blocked?Warning:Mint;
    Card(Right,216,Accent);
    Type(FString::Printf(TEXT("SHOT %02d     /     AT IMPACT"),Hit.Hits),Right+18,Y+12,11,Accent);
    Type(ReplayStrokeName(P),Right+17,Y+42,14,White,false,true);
    Row(Right,Y+79,TEXT("Ball speed"),FString::Printf(TEXT("%d km/h"),FMath::RoundToInt(Trace.Speed)));
    Row(Right,Y+108,TEXT("Spin"),FString::Printf(TEXT("%d rpm"),FMath::RoundToInt(Trace.Spin)));
    const TCHAR* Hint=TEXT("Full preparation");
    if (Serve)
    {
        using Timing=Harbour::ServeTiming::Result;
        const bool Manual=Note.Release!=Timing::Waiting;
        const bool Held=Note.Release==Timing::Held;
        const int Delay=FMath::RoundToInt(Note.ReleaseOffset*1000);
        if (Manual)
        {
            Row(Right,Y+137,TEXT("Release"),Held ? FString(TEXT("Held")) :
                FString::Printf(TEXT("%+d ms"),Delay));
            Hint=Held ? TEXT("Let go in the green zone") : Note.Release==Timing::Clean ?
                TEXT("Released in the zone") : Delay<0 ? TEXT("Release a little later") : TEXT("Release a little earlier");
        }
        else
        {
            Row(Right,Y+137,TEXT("Toss to impact"),FString::Printf(TEXT("%d ms"),FMath::RoundToInt(Note.Lead*1000)));
            Hint=TEXT("Computer serve");
        }
    }
    else
    {
        const int Lead=FMath::RoundToInt(Note.Lead*1000);
        const int Target=FMath::RoundToInt(Trace.TurnTarget*1000);
        Row(Right,Y+137,TEXT("Turn lead / goal"),FString::Printf(TEXT("%d / %d ms"),Lead,Target));
        if (Note.OnRise) Hint=TEXT("Taken on the rise");
        else if (Note.Blocked && P.CrossedHip) Hint=TEXT("Leave room beside the hip");
        else if (Note.Blocked && P.HitWidth>1.28f) Hint=TEXT("Move closer before turning");
        else if (Lead+12<Target) Hint=Note.Blocked ? TEXT("Late block. Start turning earlier") : TEXT("Start turning a little earlier");
        else if (Note.Blocked && P.HitDepth<.05f) Hint=TEXT("Meet the ball farther forward");
        else if (Note.Blocked) Hint=TEXT("Defensive block");
    }
    Rule(Right+18,Y+168,Right+Width-16,Y+168,1,Line);
    Type(Hint,Right+18,Y+181,11,Accent);
}
