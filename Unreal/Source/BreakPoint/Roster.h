#pragma once
#include <algorithm>
#include <array>
#include "ArmGuide.h"
#include "FootworkState.h"
#include "TorsoGuide.h"
#include "ClothMotion.h"
#include "MuscleMotion.h"
#include "ContactLoad.h"
#include "ServeBounce.h"
#include <cstdint>

namespace Harbour
{
enum class Tactic { AllCourt, Counter, Serve, Spin, Net, Attack };
enum class Celebration { Nod, LowPull, Turn, Lift };
enum class Haircut { Cap, Band, Curl, Sweep, Crop };

// Original players. Keeping identity and ratings separate from the live state
// ensures a replay cannot mutate the roster or reset a player's handedness.
struct PlayerProfile
{
    const char *Slot,*Name,*Family,*Nation,*Style;
    int Serve,Power,Speed,Control,Net;
    int Hand,Delivery,Footwork,Forehand,Backhand;
    Tactic Approach;
    Haircut Hair;
    Celebration Finish;
    uint32_t Shirt,Panel,Trim,Shorts,HairColor;
    float Height,Width;
};

inline constexpr std::array<PlayerProfile,12> Tour={{
    {"Home","Nico Vale","VALE","POR","All-court artist",
     96,96,94,99,99, 1,1,0,0,0,Tactic::AllCourt,Haircut::Cap,Celebration::Nod,
     0x193662,0x137684,0x64e8ce,0xe7e9ec,0x231b15,1.86f,1.f},
    {"Visitor","Malik Dossou","DOSSOU","FRA","Return specialist",
     89,98,99,98,90, 1,2,1,1,1,Tactic::Counter,Haircut::Band,Celebration::Turn,
     0xc4311f,0x771629,0xffc565,0xf2ece3,0x1b1513,1.83f,1.01f},
    {"Tour02","Jonas Kern","KERN","GER","Power server",
     99,99,89,90,95, 1,0,2,2,1,Tactic::Serve,Haircut::Sweep,Celebration::Nod,
     0xe8eeec,0x95bfd0,0x254572,0x1b2b40,0x6d4c34,1.96f,1.05f},
    {"Tour03","Luca Berni","BERNI","ITA","Heavy lefty spin",
     92,97,98,93,87, -1,2,1,1,1,Tactic::Spin,Haircut::Curl,Celebration::Lift,
     0x3167b3,0x124194,0xd8f55e,0x141d3b,0x392219,1.84f,1.03f},
    {"Tour04","Teo Costa","COSTA","BRA","Serve and volley",
     98,90,94,96,99, 1,1,0,0,0,Tactic::Net,Haircut::Crop,Celebration::LowPull,
     0x15796d,0x0b403e,0xf6dd69,0xf1eddf,0x150e0c,1.89f,1.f},
    {"Tour05","Ivo Salas","SALAS","ARG","Early ball striker",
     91,99,94,95,90, 1,2,2,2,1,Tactic::Attack,Haircut::Band,Celebration::Turn,
     0x913358,0x611f4e,0xfea9be,0xe5dfe2,0x2d1d15,1.90f,1.06f},
    {"Tour06","Ren Aoki","AOKI","JPN","Early returner",
     89,93,99,99,91, 1,0,1,0,1,Tactic::Counter,Haircut::Cap,Celebration::LowPull,
     0xd7e8eb,0x7cd5c9,0x144566,0x203549,0x15161a,1.78f,.96f},
    {"Tour07","Pau Rios","RIOS","ESP","Clay specialist",
     93,98,96,97,88, 1,1,1,1,1,Tactic::Spin,Haircut::Sweep,Celebration::Lift,
     0xf08729,0xb63524,0xffe89c,0x21334b,0x241917,1.87f,1.02f},
    {"Tour08","Andre Ellis","ELLIS","USA","Flat hitter",
     97,98,91,93,94, -1,0,2,2,1,Tactic::Attack,Haircut::Crop,Celebration::LowPull,
     0x303a58,0x1b2237,0xff7251,0xd6d6d4,0x161011,1.93f,1.045f},
    {"Tour09","Marc Noel","NOEL","CAN","Net finisher",
     96,94,95,96,98, -1,2,0,0,0,Tactic::Net,Haircut::Curl,Celebration::LowPull,
     0xaa2237,0x671334,0xf4ebeb,0x242a3b,0x271b16,1.88f,1.f},
    {"Tour10","Felix Lind","LIND","SWE","First strike",
     99,98,87,94,95, 1,0,2,0,1,Tactic::Serve,Haircut::Cap,Celebration::Turn,
     0x29589a,0x132842,0xf6bb38,0xecebd7,0x584330,1.98f,1.07f},
    {"Tour11","Aron Reid","REID","GBR","Touch attacker",
     93,97,98,96,97, 1,1,0,2,1,Tactic::AllCourt,Haircut::Band,Celebration::Lift,
     0x482a7f,0x211e54,0x5adfc0,0xf1f0eb,0x211713,1.86f,1.f}
}};
constexpr int TourSize=int(Tour.size());
constexpr bool HasFinalistRig(int id) {return id==0 || id==7;}
inline const PlayerProfile& Profile(int id) { return Tour[std::clamp(id,0,TourSize-1)]; }

struct Player
{
    int Serve=96, Power=96, Speed=94, Control=99, Net=99;
    int Hand=1, Delivery=1, Footwork=0, Forehand=0, Backhand=0, Motion=-1;
    int Repeats=0, StrokeSide=0;
    float X{}, Z{}, VelocityX{}, VelocityZ{}, HeldTime{}, Stride{}, Run{}, Fatigue{};
    float MotionTime{}, LastAim{}, Preparation=1, HitDepth=.46f, HitHeight=1.05f, HitWidth=.8f;
    bool Slice{}, Overhead{}, ServingStance{}, CrossedHip{}, Volley{}, Feeding{};
    int Identity{};
    // Physical time from impact is separate from the athlete's wind-up.
    // An untracked demonstration clip uses its authored phase instead.
    float SwingTime=-10;
    float Shortfall{}; // visible space between hoop and a missed wide ball
    float FollowPace=1; // retained swing speed after the ball leaves
    float ServeBias{}; // signed release error shared by the grip and the ball
    float RestTime{},Reaction{},Effort{};
    float WalkYaw{},WalkHeading{},Gather{};
    bool ToServe{},Walking{};
    float HighPose{},VolleyPose{};
    float Alert{},SplitClock=.5f,SplitAge=.5f,Pivot{},ReturnLoad{};
    Stroke Swing=Stroke::Drive;
    ArmGuide Arms[2]{};
    BlockStart BlockGrip{};
    Vec Sole[2]{};
    FootworkState Steps{};
    TorsoGuide Trunk{};
    ClothMotion Cloth{};
    MuscleMotion Tissue{};
    ContactLoad Impact{};
    ServeBounce Routine{};
    static Player Select(int id)
    {
        const auto& v=Profile(id);
        Player p{v.Serve,v.Power,v.Speed,v.Control,v.Net,v.Hand,v.Delivery,v.Footwork,v.Forehand,v.Backhand};
        p.Identity=std::clamp(id,0,TourSize-1);
        return p;
    }
    // A last-second change of target or spin cannot move the other hand
    // half a metre. A late lob from a slice uses the existing open grip.
    void PrepareGrip(Stroke requested)
    {
        if (HeldTime<=0 || SwingTime<-.142f)
            Slice=requested==Stroke::Slice || requested==Stroke::Drop;
        Swing=requested;
    }
    bool SingleDrive() const {return Motion==2 && !Backhand && !Slice && !Overhead && !Volley;}
    bool TwoHands() const {return Motion==2 && Backhand && !Slice && !Overhead && !Volley;}
    float FollowTime() const {return Volley ? .378f : SingleDrive() ? .72f : .53f;}
    const PlayerProfile& Description() const {return Profile(Identity);}
    float StrideLength(float pace) const
    {
        // The server takes quick side steps with the chest still turned
        // toward the service box. A running stride here would spread the
        // feet enough to yank the hips down just before the toss.
        if (ServingStance) return 2*(.347f+.093f*std::min(2.8f,pace))*Scale();
        if (Walking) return 2*(.485f+.111f*std::min(3.f,pace))*Scale();
        const float step=.53f+.149f*std::min(8.8f,pace);
        return 2*step*Scale()*(Footwork==1?.934f:Footwork==2?1.025f:1.f);
    }
    float Scale() const {return Description().Height/1.86f;}
    // From rest, mirror the first stride for a chase to the other wing.
    // A direction change in motion keeps the current support leg.
    void StartStride(float vx,float vz)
    {
        if (Run>.001f || std::abs(vx)<=std::abs(vz) || (Motion>=0 && SwingTime>=0)) return;
        Stride=(Z>0?-1.f:1.f)*Hand*vx<0.f?.5f:0.f;
    }
};
}
