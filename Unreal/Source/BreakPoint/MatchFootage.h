#pragma once
#include "MatchPilot.h"

namespace Harbour
{
// Edits are attached to the Nth strike instead of a wall clock time. If the
// movement or ball model changes, both the camera cut and the sound cue
// stay centred on actual contact. A missing strike fails the clip check.
struct MatchCut
{
    int Surface,Variation;
    bool Night;
    int Contact=0,Before=0,After=0,Slow=1,Camera=0;
    bool Line=false;
    struct Range
    {
        int Player=-1,FirstTick=0,LastTick=0;
        bool Overhead=false;
    };

    bool Locate(Range& out,bool routine=false) const
    {
        out={};
        if (!Contact) return true;
        Session preview;
        preview.Openings=false;
        preview.KeepReplay=false;
        MatchPilot::Select(preview,Surface,Variation);
        Controls input;
        input.Accept=true;
        preview.Update(input,0);
        if (routine) preview.Game.SettleServe();
        for (int t=1,n=0;t<=4800;++t)
        {
            input=MatchPilot::Play(preview.Game,Variation);
            const auto event=preview.Update(input,Session::Step);
            if (event.Contact && ++n==Contact)
            {
                int first=std::max(t-Before,0);
                // The recorder exposes a frame after each pair of 120 Hz
                // ticks. Preserve the actual contact pose on a complete
                // frame even at one-third speed. Shift only the lead-in.
                if ((t-first)*Slow%2 && (first>0 || t>1)) first+=first>0 ? -1 : 1;
                out={1-preview.Game.Receiver,first,t+After,preview.Game.LastSmash};
                return true;
            }
            if (event.Point) break;
        }
        return false;
    }
};

// Two consecutive points in one live exhibition. Join through the
// ordinary F7 action as soon as the first return leaves the strings.
struct TVExample
{
    inline static constexpr MatchCut Cut{0,7,false};
    static void Select(Session& session)
    {
        session.Lobby=true;
        session.Openings=false;
        session.AutoReplays=false;
        session.PointerBar=true;
        session.Setup.Options={0,7,Cut.Surface,2,0,0};
        session.Load(9927);
    }
    static bool CanJoin(const Session& session)
    {
        const auto& g=session.Game;
        return !g.Points[0] && !g.Points[1] && g.State==Phase::InPlay && g.Hits>=2 && !session.TV.Queued();
    }
    static Controls Input(const Session& session)
    {
        if (session.TV.Playing()) return MatchPilot::Play(session.Game,Cut.Variation);
        Controls keys;
        keys.Broadcast=CanJoin(session);
        return keys;
    }
};

constexpr MatchCut FilmCuts[]={
    {0,184,true},                     // Costa v Noel under lights
    {1,36,false},                     // Vale v Rios on clay
    {2,122,false},                    // Kern v Ellis on grass
    {0,184,true,1,136,61,2},          // Serve
    {1,36,false,3,76,74,3},           // One-handed backhand
    {0,184,true,6,81,55,3},           // Net interception
    {2,159,false,3,76,69,3},          // Left-handed topspin forehand
    {2,122,false,3,66,54,3},          // Two-handed backhand
    {0,184,true,8,88,76,2},           // Overhead
    {1,67,false,0,0,0,1,0,true},      // Last line call
    {1,67,false},                     // Rios v Costa, the point leading to it
    {2,122,false,6,87,63,3},          // Step into a short ball
    {2,158,false,0,0,0,1,1},          // Kern v Reid, low end camera
    {2,158,false,7,192,68,2},         // Run down a lob
    {0,83,true,0,0,0,1,2},            // Reid v Aoki, high end camera
    {0,83,true,4,102,74,2}            // Attack inside the baseline
};

// Each of these cuts opens the interactive stroke viewer. Keep this
// separate from live seed selection, which only applies to match footage.
struct TechniqueCut
{
    int Athlete,Surface,Stroke,Camera,Rate;
    bool Night,Trace;
    int Opponent=-1;
    bool CompareShots=false;
};
constexpr TechniqueCut StudyCuts[]={
    {0,0,0,1,1,false,false}, // Vale, hand leads into a flat forehand
    {3,1,1,0,1,false,true},  // Berni, left-handed topspin
    {0,2,2,0,1,false,false}, // Vale, one-handed backhand
    {1,0,2,0,1,true,true},   // Dossou, two-handed backhand
    {2,2,8,1,1,false,false}, // Kern, first serve
    {4,1,3,1,1,false,true},  // Costa, sliced backhand
    {9,0,7,0,1,true,false},  // Noel, backhand volley
    {6,2,12,1,1,false,true}, // Aoki, overhead
    {0,0,0,1,1,false,true,-1,true}, // Vale, flatter drive and topspin
    {0,2,2,0,1,false,true,1},       // One-handed and two-handed backhands
    {2,1,8,2,1,false,true,-1,true}, // Flat and kick serves
    {0,0,2,3,1,true,true,-1,true},  // Drive and slice
    {3,0,13,0,1,true,true,-1,true},  // Running and planted topspin
    {0,1,14,0,1,false,true,-1,true}, // Wide and stepping backhand
    {9,2,15,1,1,false,true,-1,true}, // Low and high volley
    {1,0,16,0,1,true,true,-1,true}   // Return and full drive
};

// Live points with close views from the same input sequence. Keep the
// earlier film and study numbers stable for existing capture scripts.
constexpr MatchCut PressureCuts[]={
    {0,82,true},                      // Lind and Salas, under lights
    {0,82,true,7,94,79,3},            // Braking on the backhand
    {0,82,true,9,93,66,3},            // Late pickup
    {0,82,true,10,115,93,2},          // Step inside for the rising ball
    {1,231,false,0,0,0,1,1},          // Berni and Costa on clay
    {1,231,false,4,91,74,3},          // Sliding forehand slice
    {1,231,false,5,71,64,3},          // Moving volley
    {2,407,false},                    // Reid and Aoki at Westmere
    {2,407,false,7,74,81,3},          // Intercept the attacking drive
    {2,130,false,4,100,91,3},         // One-handed backhand
    {1,36,false,23,101,78,3},         // Late forehand at the end of the clay rally
    {1,36,false,24,117,88,2}          // Attack the short block on the rise
};

// After Match TV. Camera 0 follows the automatic edit, 1 holds the
// entire stroke. Rate is the speed of the completed edit.
constexpr TechniqueCut ImpactCuts[]={
    {0,0,0,0,1,false,false}, // 45  Forehand, down to contact
    {3,1,13,0,1,true,false}, // 46  Left-handed running topspin
    {0,2,2,1,1,false,false}, // 47  Single hand, continuous view
    {1,0,2,0,1,true,false},  // 48  Two-handed backhand under the lights
    {2,2,8,0,1,false,false}, // 49  First serve
    {0,0,0,1,1,false,false}, // 50  Forehand, continuous view
    {9,2,15,0,1,true,false}, // 51  Low volley
    {4,1,1,0,1,false,true}   // 52  Viewer, path and contact measurement
};

// Exercise the public F6 and G controls on a genuine recording. These
// hit numbers are one-based, matching the numbers shown in the viewer.
struct ReplayCut
{
    int Point,Number;
    bool Whole,Controls;
};
constexpr ReplayCut PointCuts[]={
    {0,10,false,false}, // 53  Attack the rising ball
    {0,7,false,true},   // 54  Braking backhand, with controls
    {0,10,true,false},  // 55  Attack from the feet to the finish
    {1,7,false,false}   // 56  Volley on grass
};
}
