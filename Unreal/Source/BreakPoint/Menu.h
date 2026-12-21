#pragma once
#include "Session.h"

namespace Harbour
{
// Only the frontmost panel registers buttons. Coordinates are in the same
// logical units for the canvas and the viewport pointer, including ultrawide.
enum class MenuAction
{
    None, Options, Accept, Back, Help, Lighting, Fullscreen, Audio, Pause, Replay,
    Camera, NextHit, Stats, Restart, Quit, Rate, Bounce, Timeline, FrameBack, FrameForward,
    ResetView, Configure, PreferencesList, Defaults, Draw, ResumeCup, ShotMap, PrevFilter,
    NextFilter, Chart, Roster, PickHome, PickVisitor, Gallery, Studio, PriorShot, FollowingShot,
    Trace, Panels, Compare, CompareShot, Watch, Broadcast, Solana, Preset30, ImpactCam, PlayerCam, Framing, HandCam, Count
};

struct MenuRect
{
    float X{}, Y{}, W{}, H{};
    bool Contains(float x,float y) const { return x>=X && x<X+W && y>=Y && y<Y+H; }
};

struct MenuTarget
{
    MenuAction Action{};
    int Row{}, Direction{};
    float Cursor{};

    void Apply(Controls& keys,const Settings& setup,bool clicked,bool rightClick=false,int wheel=0) const
    {
        if (Action==MenuAction::Gallery)
        {
            if (clicked) keys.Tile=Row;
            else if (wheel) keys.Adjust=wheel;
            else if (rightClick) keys.Back=true;
            return;
        }
        if (Action==MenuAction::PreferencesList && (clicked || rightClick || wheel))
        {
            keys.OptionIndex=Row;
            keys.Adjust=rightClick ? -1 : clicked ? Direction : wheel;
            return;
        }
        if (Action==MenuAction::Options && (clicked || rightClick || wheel))
        {
            if (clicked && Direction==0)
            {
                keys.Roster=true;
                keys.Slot=Row;
                return;
            }
            keys.Row=Row-setup.Cursor;
            keys.Adjust=rightClick ? -1 : clicked ? Direction : wheel;
            return;
        }
        if (Action==MenuAction::Chart && wheel) { keys.Adjust=wheel; return; }
        if (!clicked) return;
        switch (Action)
        {
        case MenuAction::Studio: keys.Studio=true; break;
        case MenuAction::Watch: keys.Watch=true; break;
        case MenuAction::Broadcast: keys.Broadcast=true; break;
        case MenuAction::Solana: keys.Solana=true; break;
        case MenuAction::Trace: keys.Trace=true; break;
        case MenuAction::ImpactCam: keys.ImpactCam=true; break;
        case MenuAction::PlayerCam: keys.PlayerCam=true; break;
        case MenuAction::Framing: keys.Framing=true; break;
        case MenuAction::HandCam: keys.HandCam=true; break;
        case MenuAction::Compare: keys.SwitchPlayer=true; break;
        case MenuAction::CompareShot: keys.CompareShot=true; break;
        case MenuAction::Panels: keys.Panels=true; break;
        case MenuAction::PriorShot: keys.Row=-1; break;
        case MenuAction::FollowingShot: keys.Row=1; break;
        case MenuAction::Roster: keys.Roster=true; break;
        case MenuAction::PickHome: keys.Slot=0; break;
        case MenuAction::PickVisitor: keys.Slot=1; break;
        case MenuAction::ShotMap:    keys.ShotMap=true; break;
        case MenuAction::PrevFilter: keys.Adjust=-1; break;
        case MenuAction::NextFilter: keys.Adjust=1; break;
        case MenuAction::Draw:       keys.Draw=true; break;
        case MenuAction::ResumeCup:  keys.ResumeCup=true; break;
        case MenuAction::Configure:  keys.Configure=true; break;
        case MenuAction::Defaults:   keys.Defaults=true; break;
        case MenuAction::Preset30:   keys.Preset30=true; break;
        case MenuAction::Rate:       keys.PlaybackRate=true; break;
        case MenuAction::Bounce:     keys.NextBounce=true; break;
        case MenuAction::Timeline:   keys.Scrub=Cursor; break;
        case MenuAction::FrameBack:  keys.FrameStep=-1; break;
        case MenuAction::FrameForward: keys.FrameStep=1; break;
        case MenuAction::ResetView:  keys.ResetLens=true; break;
        case MenuAction::Quit:       keys.Quit=true; break;
        case MenuAction::Stats:      keys.Stats=true; break;
        case MenuAction::Restart:    keys.Restart=true; break;
        case MenuAction::Accept:     keys.Accept=true; break;
        case MenuAction::Back:       keys.Back=true; break;
        case MenuAction::Help:       keys.Help=true; break;
        case MenuAction::Lighting:   keys.Lighting=true; break;
        case MenuAction::Fullscreen: keys.Fullscreen=true; break;
        case MenuAction::Audio:      keys.Sound=true; break;
        case MenuAction::Pause:      keys.Pause=true; break;
        case MenuAction::Replay:     keys.Review=true; break;
        case MenuAction::Camera:     keys.Camera=true; break;
        case MenuAction::NextHit:    keys.NextHit=true; break;
        default: break;
        }
    }
};

class MenuLayout
{
    using Action=MenuAction;
    std::array<MenuRect,int(Action::Count)> buttons{};
public:
    const MenuRect& operator[](Action id) const { return buttons[int(id)]; }
    static constexpr float PreferenceHeight=47;
    static constexpr float SettingsHeight=220+PreferenceHeight*int(Preferences::Count);
    static constexpr float RowHeight=53, PreviousLeft=139, PreviousRight=193;
    const float Scale, W, H;
    bool LocalMatch=false;
    static constexpr float Column=172,Strip=160,Gap=10;
    MenuRect Card(int id) const
    {
        const auto& area=(*this)[Action::Gallery];
        return {area.X+id%PlayerSelection::Columns*Column,area.Y+id/PlayerSelection::Columns*Strip,
                Column-Gap,Strip-Gap};
    }

    MenuLayout(const Session& play,float width,float height)
        : Scale(std::min(width/1440.f,height/810.f)),
          W(Scale>0 ? width/Scale : 0), H(Scale>0 ? height/Scale : 0)
    {
        if (Scale<=0) return;
        LocalMatch=play.Game.Local;
        auto put=[this](Action id,MenuRect area){ buttons[int(id)]=area; };
        if (play.Viewing.Active() && !play.Studio.Active())
        {
            const float left=(W-1360)*.5f,y=H-65;
            if (play.Viewing.Hidden)
            {
                if (play.PointerBar) put(Action::Panels,{W-218,y,182,47});
                return;
            }
            const auto& view=play.Viewing;
            if (view.Trying())
            {
                if (view.Live() && !play.PointerBar) return;
                const float start=W*.5f-495;
                const bool result=view.Stage==PointView::Finish::Result;
                const bool next=result || view.Stage==PointView::Finish::Pause;
                if (result && view.CanCompare) put(Action::CompareShot,{34,289,321,47});
                put(Action::Back,{start,y,154,47});
                if (!result) put(Action::Restart,{start+162,y,133,47});
                put(view.Live() ? Action::Pause : Action::Accept,{start+(result?162.f:303.f),y,result?294.f:153.f,47});
                if (next) put(Action::NextHit,{start+464,y,142,47});
                put(Action::Camera,{start+614,y,142,47});
                put(Action::Audio,{start+764,y,101,47});
                put(Action::Panels,{start+873,y,117,47});
                return;
            }
            if (!play.PointerBar && !view.Paused) return;
            put(Action::Accept,{34,146,239,43});
            if (!view.Contacts.empty()) put(Action::Replay,{34,196,239,43});
            if (play.MotionRig && !view.Contacts.empty()) put(Action::ImpactCam,{34,246,239,43});
            put(Action::Timeline,{left,y-35,1360,31});
            put(Action::Back,{left,y,123,47});
            put(Action::PriorShot,{left+131,y,119,47});
            put(Action::FollowingShot,{left+258,y,116,47});
            put(Action::FrameBack,{left+397,y,54,47});
            put(Action::Pause,{left+459,y,127,47});
            put(Action::FrameForward,{left+594,y,54,47});
            put(Action::Rate,{left+656,y,105,47});
            put(Action::NextHit,{left+769,y,154,47});
            put(Action::Camera,{left+945,y,181,47});
            put(Action::Audio,{left+1134,y,101,47});
            put(Action::Panels,{left+1243,y,117,47});
            return;
        }
        if (play.ConfirmExit)
        {
            put(Action::Back,{W/2-225,H/2+21,214,56});
            put(Action::Accept,{W/2+11,H/2+21,214,56});
            return;
        }
        if (play.Studio.Active())
        {
            const float left=(W-1340)*.5f,base=H-88;
            if (play.Studio.Hidden)
            {
                if (play.PointerBar) put(Action::Panels,{left+1147,38,193,49});
                return;
            }
            put(Action::Panels,{left+1032,38,149,49});
            put(Action::Back,{left,38,143,49});
            put(Action::Trace,{left+151,38,172,49});
            if (!play.Comparing())
            {
                if (play.Studio.Measured()) put(Action::PlayerCam,{left+706,38,147,49});
                put(Action::ImpactCam,{left+861,38,163,49});
            }
            if (play.Inspection.Active())
            {
                put(Action::Audio,{left+331,38,191,49});
                put(Action::PriorShot,{left,base,59,53});
                put(Action::FollowingShot,{left+324,base,59,53});
            }
            else if (play.Viewing.Active())
            {
                put(Action::Restart,{left+331,38,191,49});
                put(Action::Audio,{left+530,38,168,49});
            }
            else
            {
                put(Action::Compare,{left+331,38,191,49});
                put(Action::CompareShot,{left+530,38,168,49});
                put(Action::PriorShot,{left,base,59,53});
                put(Action::FollowingShot,{left+324,base,59,53});
            }
            put(Action::ResetView,{left+1189,38,151,49});
            put(Action::Timeline,{left,base-45,1340,36});
            put(Action::FrameBack,{left+424,base,63,53});
            put(Action::Pause,{left+495,base,144,53});
            put(Action::FrameForward,{left+647,base,63,53});
            put(Action::Rate,{left+718,base,114,53});
            if (play.Studio.PlayerCam)
            {
                put(Action::NextHit,{left+840,base,119,53});
                put(Action::Framing,{left+967,base,112,53});
                put(Action::HandCam,{left+1087,base,104,53});
                put(Action::Camera,{left+1199,base,141,53});
            }
            else
            {
                put(Action::NextHit,{left+865,base,209,53});
                put(Action::Camera,{left+1082,base,258,53});
            }
            return;
        }
        if (play.ShowingDraw())
        {
            put(Action::Accept,{W/2+251,H/2+257,284,60});
            put(Action::Back,{W/2-535,H/2+257,186,60});
            return;
        }
        if (play.Options.Shown)
        {
            const float x=(W-878)*.5f,y=(H-SettingsHeight)*.5f,footer=y+SettingsHeight-78;
            put(Action::Audio,{x+683,y+25,158,48});
            put(Action::Preset30,{x+455,y+25,218,48});
            put(Action::PreferencesList,{x+37,y+119,804,PreferenceHeight*int(Preferences::Count)});
            put(Action::Back,{x+613,footer,228,49});
            put(Action::Defaults,{x+37,footer,238,49});
            put(Action::Fullscreen,{x+292,footer,218,49});
            return;
        }
        if (play.Stats && play.Mapping)
        {
            const float x=W/2-525,y=H/2-364;
            put(Action::Back,{x+857,y+29,153,51});
            put(Action::ShotMap,{x+659,y+29,187,51});
            put(Action::PrevFilter,{x+312,y+29,45,51});
            put(Action::NextFilter,{x+579,y+29,45,51});
            put(Action::Chart,{x+40,y+93,970,526});
            return;
        }
        if (play.Stats || play.Help)
        {
            put(Action::Back,{W/2+267,H/2-273,155,51});
            if (play.Stats) put(Action::ShotMap,{W/2+66,H/2-273,190,51});
            return;
        }
        if (play.Lobby)
        {
            const float x=64,y=(H-710)/2;
            if (play.Selection.Open())
            {
                const float left=(W-1330)*.5f,top=(H-724)*.5f;
                put(Action::PickHome,{left,top+88,334,51});
                put(Action::PickVisitor,{left+344,top+88,334,51});
                put(Action::Gallery,{left,top+154,Column*PlayerSelection::Columns,Strip*PlayerSelection::Rows});
                put(Action::Back,{left,top+657,162,62});
                put(Action::Studio,{left+172,top+657,162,62});
                put(Action::Accept,{left+344,top+657,334,62});
                return;
            }
            put(Action::Roster,{W-787,41,180,51});
            put(Action::Studio,{W-787,101,180,51});
            put(Action::Watch,{W-787,161,180,51});
            if (play.CanBroadcast()) put(Action::Broadcast,{W-787,221,180,51});
            put(Action::Solana,{W-787,281,180,51});
            put(Action::Configure,{W-232,41,176,51});
            if (play.HasSavedCup()) put(Action::ResumeCup,{W-588,106,532,56});
            put(Action::Lighting,{x,y+133,492,43});
            put(Action::Options,{x,y+193,492,RowHeight*int(Settings::OptionCount)});
            put(Action::Help,{x+318,y+526,174,42});
            put(Action::Accept,{x,y+586,492,71});
            put(Action::Audio,{x,y+674,145,42});
            put(Action::Fullscreen,{x+154,y+674,182,42});
            put(Action::Quit,{x+345,y+674,147,42});
            return;
        }
        if (play.QuietFinal() && (play.Introducing() || play.Highlight.Active())) return;
        if (play.Introducing())
        {
            put(Action::Accept,{W-251,H-100,197,53});
            return;
        }
        if (play.Highlight.Active())
        {
            // Leave the centre of the court clear for the landing foot.
            if (play.MotionRig) put(Action::ImpactCam,{W-195,32,157,49});
            if (play.TV.CanSwitch(play.Game)) put(Action::Broadcast,{W-(play.MotionRig?415.f:250.f),32,212,49});
            if (play.HasCourtside && !play.History.LineView())
                put(Action::PlayerCam,{W-620,H-95,186,49});
            put(Action::Replay,{W-427,H-95,187,49});
            put(Action::Accept,{W-232,H-95,194,49});
            return;
        }
        if (play.History.Active())
        {
            put(Action::Replay,{36,32,186,49});
            if (play.HasCourtside)
            {
                put(Action::Camera,{230,32,143,49});
                put(Action::Rate,{381,32,103,49});
                if (play.Courtside || play.History.LineView())
                    put(Action::ResetView,{492,32,140,49});
                if (play.MotionRig && play.History.NearestStroke()>=0)
                {
                    if (!play.History.LineView()) put(Action::Trace,{640,32,107,49});
                    put(Action::ImpactCam,{755,32,133,49});
                }
                if (!play.History.LineView() && play.History.NearestStroke()>=0)
                    put(Action::PlayerCam,{W-426,H-130,149,42});
                if (play.AtPlayer())
                {
                    put(Action::Framing,{W-583,H-130,149,42});
                    put(Action::HandCam,{W-740,H-130,149,42});
                }
                put(Action::Pause,{W-543,32,153,49});
                if (play.History.HasContact()) put(Action::NextHit,{W-382,32,165,49});
                if (play.History.HasCall()) put(Action::Bounce,{W-209,32,173,49});
                put(Action::FrameBack,{36,H-78,63,44});
                put(Action::FrameForward,{W-99,H-78,63,44});
                put(Action::Timeline,{112,H-78,W-224,44});
            }
            return;
        }
        if (play.Paused || play.Game.State==Phase::Finished)
        {
            const float x=W/2-236,y=H/2-121;
            if (play.Setup.IsCup()) put(Action::Draw,{x,y-63,472,47});
            put(play.Paused ? Action::Pause : Action::Accept,{x,y,472,60});
            put(Action::Stats,{x,y+72,230,51});
            put(Action::Help,{x+242,y+72,230,51});
            put(Action::Lighting,{x,y+134,230,51});
            put(Action::Audio,{x+242,y+134,230,51});
            put(Action::Fullscreen,{x,y+196,play.History.Available()?230.f:472.f,51});
            if (play.History.Available()) put(Action::Replay,{x+242,y+196,230,51});
            if (play.Paused) put(Action::Restart,{x,y+258,230,51});
            put(Action::Quit,{play.Paused?x+242:x,y+258,play.Paused?230.f:472.f,51});
            put(Action::Configure,{x,y+320,230,51});
            put(Action::Back,{x+242,y+320,230,51});
            return;
        }
        if (play.Unobstructed()) return;
        if (play.Game.State==Phase::Ready && !play.Game.FromPartner() &&
            !play.Game.Computer(play.Game.Server) && !play.Game.Players[play.Game.Server].Routine.Active())
            put(Action::Bounce,{252,H-126,144,32});
        if (play.PlayBar() || play.PointerBar)
        {
            float y=play.Options[Preferences::Counter] ? 145.f : 115.f;
            if (play.TV.CanSwitch(play.Game))
            {
                put(Action::Broadcast,{W-243,y,209,43});
                y+=51;
            }
            // Leave room for serve feedback on an ace or a double fault.
            if (play.Walking()) put(Action::Accept,{W-243,std::max(145.f,y),209,43});
        }
        if (!play.PlayBar()) return;
        const float x=W-463,y=H-72;
        put(Action::Stats,{x-(play.History.Available()?212:106),y,104,42});
        put(Action::Camera,{x,y,104,42});
        put(Action::Lighting,{x+106,y,106,42});
        put(Action::Help,{x+214,y,112,42});
        put(Action::Pause,{x+328,y,101,42});
        if (play.History.Available()) put(Action::Replay,{x-106,y,104,42});
    }

    MenuTarget HitTest(float pixelX,float pixelY) const
    {
        if (Scale<=0) return {};
        const float x=pixelX/Scale,y=pixelY/Scale;
        for (int i=1;i<int(Action::Count);++i)
        {
            const auto& area=buttons[i];
            if (!area.Contains(x,y)) continue;
            if (Action(i)==Action::Gallery)
            {
                const int cell=int((x-area.X)/Column)+PlayerSelection::Columns*int((y-area.Y)/Strip);
                if (cell<TourSize && Card(cell).Contains(x,y)) return {Action::Gallery,cell};
                return {};
            }
            if (Action(i)==Action::PreferencesList)
            {
                int row=std::min(int((y-area.Y)/PreferenceHeight),int(Preferences::Count)-1);
                return {Action(i),row,x-area.X<504 && x-area.X>398 ? -1 : 1};
            }
            if (Action(i)==Action::Chart) return {Action(i),int(x),int(y)};
            if (Action(i)==Action::Timeline) return {Action(i),0,0,(x-area.X)/area.W};
            if (Action(i)!=Action::Options) return {Action(i)};
            const float local=x-area.X;
            const int row=int((y-area.Y)/RowHeight);
            if (row==Settings::Level && LocalMatch) return {};
            if (row<=Settings::Rival && local>=PreviousRight && local<409.f)
                return {Action::Options,row,0};
            return {Action::Options,row,local>=PreviousLeft && local<PreviousRight ? -1 : 1};
        }
        return {};
    }
};
}
