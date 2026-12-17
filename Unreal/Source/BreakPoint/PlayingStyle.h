#pragma once
#include "Roster.h"
#include "TennisRig.h"

namespace Harbour
{
// Broad team tactics are shared. These individual strengths govern how the
// same player executes a shot whether controlled from the keyboard or by AI.
enum class Pattern
{
    OpenCourt, Redirect, BigServe, HeavySpin, FirstVolley, EarlyDrive,
    EarlyReturn, Endurance, FlatAttack, ShortAngle, ServePlusOne, ChangePace
};

struct PlayingStyle
{
    Pattern Plan;
    int Return,Spin,Touch,FirstStep;
    // Signed seconds relative to a neutral contact after the bounce.
    float Timing;
    const char* Strength;
    const char* Counter;

    static const PlayingStyle& For(int id);
    static const PlayingStyle& Of(const Player& p) {return For(p.Identity);}

    // Resolve a fractional benefit only when the player has prepared for
    // it. An emergency block still retains the underlying loss of control.
    float FrontFoot(const Player& p,float loss) const
    {
        return Ease(.48f,.91f,p.Preparation)*(1-loss)*Ease(.01f,.41f,p.HitDepth);
    }

    float GroundWindow(const Player& p) const
    {
        if (Plan==Pattern::EarlyDrive) return .283f;
        if (Plan==Pattern::Redirect && p.Motion==2) return .288f;
        if (Plan==Pattern::HeavySpin && p.Motion==1) return .346f;
        if (Plan==Pattern::ChangePace && p.Slice) return .294f;
        return .32f;
    }
    float TakeBack(const Player& p) const
    {
        if (p.Motion<=0 || p.Overhead || p.Volley) return 1;
        if (Plan==Pattern::EarlyDrive) return .85f;
        if (Plan==Pattern::Redirect && p.Motion==2) return .89f;
        if (Plan==Pattern::HeavySpin && p.Motion==1 && !p.Slice) return 1.074f;
        return 1;
    }
    float Brush(const Player& p) const
    {
        if (p.Slice || p.Motion<=0 || p.Overhead || p.Volley || p.Swing==Stroke::Lob) return 0;
        const bool drive=p.Swing==Stroke::Drive;
        if (Plan==Pattern::HeavySpin && p.Motion==1) return drive?.112f:.182f;
        if (Plan==Pattern::EarlyDrive) return drive?-.069f:-.107f;
        if (Plan==Pattern::ChangePace && p.Motion==1) return .079f;
        if (Plan==Pattern::Endurance && !drive) return .086f;
        return 0;
    }
};

// These values are design ratings for original characters. The last two
// strings also serve as the in-game scouting notes for the matchup.
inline constexpr PlayingStyle Styles[]={
    {Pattern::OpenCourt,92,89,97,93,-.009f,
        "Open the court with a low slice. Finish at net.",
        "Push the one-handed backhand above shoulder height."},
    {Pattern::Redirect,99,92,87,96,.002f,
        "Block fast serves deep and redirect the next ball.",
        "Draw him forward before changing direction."},
    {Pattern::BigServe,78,82,85,76,.011f,
        "Hit flat down the middle and close in behind it.",
        "Get the serve back low. Make him change direction."},
    {Pattern::HeavySpin,91,99,85,94,.029f,
        "Load the lefty forehand for a high, heavy bounce.",
        "Take the ball early and slide a slice under his swing."},
    {Pattern::FirstVolley,85,86,96,90,-.019f,
        "Serve wide, move in and cut off the first volley.",
        "Return at his feet or lob before he can set."},
    {Pattern::EarlyDrive,95,87,81,89,-.043f,
        "Step in and drive off both wings on the rise.",
        "Vary the height and force a retreat with deep spin."},
    {Pattern::EarlyReturn,97,91,90,98,-.029f,
        "Stand in close and take time away on the return.",
        "Serve into the body to jam his first step."},
    {Pattern::Endurance,93,97,80,92,.034f,
        "Use deep topspin and recover behind the baseline.",
        "Bring him inside the court with a short angle."},
    {Pattern::FlatAttack,83,78,89,83,-.014f,
        "Drive the lefty forehand through the open lane.",
        "Change the height with topspin and a low slice."},
    {Pattern::ShortAngle,86,90,98,95,-.022f,
        "Close the net and take the pace off the volley.",
        "Keep the first pass low. Lob if he holds his ground."},
    {Pattern::ServePlusOne,80,88,84,78,.009f,
        "Set up a forehand with a big serve out wide.",
        "Block deep into his body to crowd the next swing."},
    {Pattern::ChangePace,91,94,99,99,-.019f,
        "Show a drive, then drop short and sprint forward.",
        "Stay near the baseline and cover the short ball."}
};
static_assert(int(sizeof(Styles)/sizeof(Styles[0]))==TourSize);

inline const PlayingStyle& PlayingStyle::For(int id)
{
    return Styles[std::clamp(id,0,TourSize-1)];
}
}
