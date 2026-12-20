// Verify serve landings, plant order, wrist angle and follow-through continuity
// at the actual 120 Hz simulation rate, including poses between the authored keys.
#include "StrokeTrace.h"
#include "CameraTrace.h"
#include "../Source/BreakPoint/SolanaLens.h"
#include "../Source/BreakPoint/CloseUpLens.h"
#include "../Source/BreakPoint/SolanaScore.h"
#include "../Source/BreakPoint/MatchPilot.h"
#include <fstream>
#include <cstdio>
#include <string_view>

using namespace Harbour;
constexpr float Delta=1.f/120;

namespace
{
struct Peak
{
    float value{},time{};
    int actor{},failures{};
    HarbourTest::Distribution range;
    void add(float now,float t,int who,float limit)
    {
        range.Put(now);
        if (now>limit) ++failures;
        if (now<=value) return;
        value=now; time=t; actor=who;
    }
    void report(const char* name)
    {
        std::printf("%s p99 %4.1f max %5.1f at %+.3f %02d (%d) ",
            name,range.P(.99f),value,time,actor,failures);
    }
};
float arc(Vec from,Vec to)
{
    return std::acos(std::clamp(from.Unit().Dot(to.Unit()),-1.f,1.f))*180.f/Pi;
}

// Broader coverage than the frame-by-frame art checks. Run every
// baseline camera against exactly the same shots and changes of direction.
int CameraAudit()
{
    struct Result
    {
        HarbourTest::PanTrace trace;
        HarbourTest::Distribution changes;
        int feet{},lost{},outside{};
    };
    constexpr int clay=BaselineLens::Count;
    Result views[clay+1];
    constexpr float step=Session::Step;
    int points=0,longest=0,scoreFeet=0,scoreBall=0;
    const SolanaScore score(true,true);
    for (int surface=0;surface<3;++surface)
    for (int variation=0;variation<100;++variation)
    {
        Session game;
        game.Openings=false;
        MatchPilot::Select(game,surface,variation);
        Controls start;
        start.Accept=true;
        game.Update(start,0);
        BaselineRig rig[BaselineLens::Count];
        SolanaLens stand;
        // Include the end of long defensive exchanges. The guard prevents
        // a stuck driver from turning the audit into an infinite loop.
        constexpr int twoMinutes=120*120;
        for (int tick=0;tick<twoMinutes;++tick)
        {
            const auto events=game.Update(MatchPilot::Play(game.Game,variation),step);
            const auto& p=game.Game.Players[0];
            const auto& b=game.Game.ball;
            const Vec ball{b.X,b.Y,b.Z};
            if (tick%2==0)
            for (int i=0;i<BaselineLens::Count;++i)
            {
                const bool upper=surface==1 && i==0;
                auto& v=views[upper ? clay : i];
                const auto lens=upper ? stand.Update(p,ball,step*2,tick==0) :
                    i==BaselineLens::Tracking ? rig[i].Update(p,ball,step*2,tick==0) :
                    rig[i].Broadcast(i,p,ball,step*2,tick==0);
                const HarbourTest::CourtProjection screen(lens);
                const float change=v.trace.Measure(screen,tick);
                if (tick>=4) v.changes.Put(change);
                // Include room behind the player for the recovery step.
                const Vec foot=screen({p.X,0,p.Z-.43f});
                if (foot.z<=(upper ? SolanaLens::NearPlane : 0.f) || foot.x<100.f/1920 || foot.x>1820.f/1920 || foot.y>1054.f/1080)
                    ++v.feet;
                if (upper)
                {
                    const auto left=screen({p.X-.71f,0,p.Z-.34f});
                    if (left.x*1440<score.X+score.Width && (1-left.y)*810<score.YFromBottom+score.Strap)
                        ++scoreFeet;
                }
                if (ball.z<p.Z-.3f) continue;
                const Vec spot=screen(ball);
                if (upper && spot.x*1440<score.X+score.Width+6 &&
                    (1-spot.y)*810<score.YFromBottom+score.Strap+6) ++scoreBall;
                if (spot.z>0 && spot.x>=10.f/1920 && spot.x<=1910.f/1920 &&
                    spot.y>=10.f/1080 && spot.y<=1070.f/1080) continue;
                // Do not ask the lens to whip into the crowd for a ball
                // that has gone well outside the doubles alley.
                if (std::abs(ball.x)<=5.49f) ++v.lost;
                else ++v.outside;
            }
            if (events.Point)
            {
                longest=std::max(longest,game.Game.Hits);
                ++points;
                break;
            }
        }
    }

    std::printf("Clay score clearance: %d approaches, %d balls\n",scoreFeet,scoreBall);
    bool pass=points==300 && !scoreFeet && !scoreBall &&
              score.Opacity(117,112)==0 && score.Opacity(212,168)==1 && score.Opacity(326,82)==1 &&
              score.Opacity(290,82)==1 && score.Opacity(275,82)>.39f && score.Opacity(275,82)<.58f;
    constexpr const char* names[]={"Main","Low","High","Track","Clay"};
    constexpr float steady[]={.4f,.55f,.31f,1.7f,.4f};
    constexpr float peak[]={1.f,1.3f,.86f,4.2f,1.f};
    static_assert(std::size(names)==std::size(views) && std::size(steady)==std::size(names) &&
                  std::size(peak)==std::size(names));
    for (int i=0;i<=clay;++i)
    {
        auto& v=views[i];
        const float p99=v.changes.P(.99f);
        std::printf("%5s %zu samples at 1080p60, pan change p99 %.3f max %.3f px/frame, "
                    "lost feet %d, lost ball %d, outside alley %d\n",
                    names[i],v.changes.values.size(),p99,v.trace.Peak,v.feet,v.lost,v.outside);
        pass=pass && v.changes.values.size()>(i==clay ? 33000u : i==0 ? 66000u : 100000u) && p99<steady[i] &&
            v.trace.Peak<peak[i] && !v.feet && !v.lost;
    }
    std::printf("%d complete points, longest %d shots: %s\n",points,longest,pass?"PASS":"FAILED");
    return pass?0:1;
}

// Audit the inserted shot separately from the high court camera.
// Track the exact hitter and insist on one sound at the recorded impact.
struct CloseUpAudit
{
    CloseUpLens close;
    int inserts[2]{},heard[2]{},cues=0,portraits=0;
    CourtsideLens previous{};

    const char* Sample(const Session& show,const Rig& rig,bool impact)
    {
        if (!show.AtPlayer())
        {
            if (close.Active() && cues!=1) return "Missed replay impact";
            close.Clear();
            return nullptr;
        }
        const auto& tape=show.History;
        const int k=show.PlayerContact(),side=show.CameraPlayer();
        if (side<0 || side>1 || k<0 || k>=tape.Count() || tape.Recorded(k).Note.Hitter!=side)
            return "Wrong close-up subject";
        const bool fresh=close.Changed(k,side);
        if (fresh)
        {
            if (close.Active()) return "Player changed during an insert";
            close.Prepare(tape,k,side,rig);
            ++inserts[side];
            cues=0;
        }
        if (impact)
        {
            if (++cues!=1 || show.Highlight.Seconds()!=0 || tape.Tick()!=k)
                return "Mistimed replay sound";
            ++heard[side];
        }
        const float at=tape.Position()*MatchClock::Rate;
        const auto view=close.Compose(at,tape.Recorded(k).Players[side].Scale(),true);
        const float distance=(view.Eye-view.Focus).Length();
        const float height=distance*std::tan(view.Fov*Pi/360.f)*9.f/8.f;
        if (!(close.Performance(at).Initialized && height>.39f && height<.68f &&
              distance>4.9f && view.Eye.y>=.52f && view.Eye.y<=2.74f))
            return "Invalid player framing";
        if (!fresh && (view.Eye.y!=previous.Eye.y || (view.Focus-previous.Focus).Length()>=.055f))
            return "Unstable close-up";
        ++portraits;
        previous=view;
        return nullptr;
    }

    bool Passed() const
    {
        std::printf("Close-ups: %d Vale, %d Rios, %d samples, %d impact cues\n",
                    inserts[0],inserts[1],portraits,heard[0]+heard[1]);
        return inserts[0] && inserts[1] && inserts[0]==heard[0] && inserts[1]==heard[1];
    }
};

// Use the same shortcut and the same rig as the playable final. These
// counts cover the live match, including late-game fatigue. Replays and
// introductions use their own cameras and do not belong to the main shot.
int FinalAudit(const Rig& rig)
{
    Session show;
    show.Openings=true;
    show.MotionRig=&rig;
    show.HasCourtside=true;
    show.AutoReplays=true;
    show.Options.Values[Preferences::Highlights]=3;
    Controls open;
    open.Solana=true;
    show.Update(open,0);
    const auto& game=show.Game;
    if (!show.InFinal() || !game.ClayFinal) return 1;

    SolanaLens lens;
    bool cut=true;
    int points=0,contacts=0,strokes=0,crowded=0;
    CloseUpAudit closeUps;
    int samples=0,lostFeet=0,lostBall=0,replay=0,sun=0;
    constexpr int limit=90*60*MatchClock::Rate;
    for (int tick=0;tick<limit && game.State!=Phase::Finished;++tick)
    {
        const auto event=show.Update({},Session::Step);
        if (event.Point) ++points;
        if (event.Contact)
        {
            ++contacts;
            const int who=1-game.Receiver;
            const Player& p=game.Players[who];
            if (p.Motion>0 && !p.Overhead)
            {
                ++strokes;
                const float across=(game.ball.X-p.X)*(who?-1:1)*p.Hand;
                if ((p.Motion==1?across:-across)<.31f) ++crowded;
            }
        }
        if (game.Afternoon.Ticks<sun || game.Afternoon.Ticks>sun+1)
        {
            std::printf("Afternoon clock jumped at step %d\n",tick);
            return 1;
        }
        sun=game.Afternoon.Ticks;
        if (show.History.Active()) ++replay;
        if (const char* problem=closeUps.Sample(show,rig,event.ReplayHit))
        {
            std::printf("%s at step %d\n",problem,tick);
            return 1;
        }
        if (show.Introducing() || !show.MainFeed())
        {
            cut=true;
            continue;
        }
        const auto& p=game.Players[0];
        const auto& b=game.ball;
        const Vec ball{b.X,b.Y,b.Z};
        const HarbourTest::CourtProjection frame(lens.Update(p,ball,Session::Step,cut));
        cut=false;
        if (game.State!=Phase::InPlay) continue;
        ++samples;
        const Vec spot=frame(ball);
        if (b.Z>=p.Z-.3f && std::abs(b.X)<=5.49f &&
            (spot.x<.005f || spot.x>.995f || spot.y<.009f || spot.y>.991f)) ++lostBall;
        for (const auto& runner:game.Players)
        for (int shoe:{0,1})
        {
            const Vec foot=frame(Footfall::Point(runner,shoe));
            if (foot.z<=SolanaLens::NearPlane || foot.x<.025f || foot.x>.975f ||
                foot.y<.02f || foot.y>.98f) ++lostFeet;
        }
    }
    const bool pass=game.State==Phase::Finished && points>=24 && replay && sun && samples &&
                    !lostFeet && !lostBall && strokes && crowded*10<strokes &&
                    closeUps.Passed();
    std::printf("Solana Final: %d points, %d contacts, %d/%d crowded strokes\n"
                "At 120 Hz: %d live, %d replay, %d feet lost, %d balls lost: %s\n",
                points,contacts,crowded,strokes,samples,replay,lostFeet,lostBall,pass?"PASS":"FAILED");
    return pass?0:1;
}
}

int main(int argc,char** args)
{
    if (argc==2 && std::string_view(args[1])=="-camera") return CameraAudit();
    Rig rig{};
    std::ifstream data("Unreal/Content/Match/Player.bin",std::ios::binary);
    if(!data.seekg(4).read(reinterpret_cast<char*>(&rig),sizeof(rig))) return 2;
    if (argc==2 && std::string_view(args[1])=="-final") return FinalAudit(rig);
    bool valid=true;
    int count=0;
    const int log=argc>1 ? std::atoi(args[1]) : -1;
    const int actor=argc>2 ? std::atoi(args[2]) : -1;
    for (int shot=0;shot<=5;++shot)
    {
        if (log!=-1 && shot!=log) continue;
        Peak rotation,shaft,ankle,racket,chest,wrist;
        for (int who=0;who<TourSize;++who)
        {
            if (actor!=-1 && who!=actor) continue;
            Player p=Player::Select(who);
            p.Z=-12.21f;
            p.Motion=shot==0 ? 0 : shot==2 || shot==3 || shot==5 ? 2 : 1;
            p.Swing=shot==4 ? Stroke::Topspin : shot==5 ? Stroke::Slice : Stroke::Drive;
            p.Slice=shot==5;
            p.Backhand=shot==3 ? 1 : 0;
            p.Preparation=1;
            p.HitDepth=shot==2?.56f:.39f;
            p.HitHeight=shot==5?.61f:1.11f;
            p.HitWidth=shot==5?1.23f:.81f;
            float before=shot==0 ? ServePath::Duration(p.Delivery) : .56f;
            Pose prev;
            bool prior=false;
            for (int i=-int(before/Delta);i<=(shot==2?86:63);++i)
            {
                float t=Delta*i;
                p.MotionTime=t/(t<0 ? before : shot==2?.72f:.53f);
                p.SwingTime=t;
                p.ServingStance=shot==0 && t<0;
                Pose pose;
                pose.Sample(rig,p);
                ++count;
                const auto& z=pose.bone[16];
                if (shot==0)
                {
                    const auto& lead=pose.joint[6];
                    const auto& rear=pose.joint[9];
                    if (i==21 && (lead.y>.108f || rear.y<.28f || lead.z-rear.z<.48f)) valid=false;
                    if (i==-31 && (lead.y>.100f || lead.z<.07f)) valid=false;
                    if (i==0 && (lead.y<.17f || lead.y>.30f || rear.y<.135f)) valid=false;
                    for (int leg:{4,7})
                        if ((pose.joint[leg]-pose.joint[leg+2]).Length()>.919f) valid=false;
                }
                if (shot==2 && i==0 && pose.joint[9].z<pose.joint[6].z+.28f) valid=false;
                if (prior)
                {
                    const auto& last=prev.bone[16];
                    float angle=arc(z.front,last.front);
                    float tilt=arc(z.up,last.up);
                    const auto head=[](const Pose& v){return v.joint[16]+v.bone[16].up*.46f;};
                    const auto speed=[&](int k){return (pose.joint[k]-prev.joint[k]).Length()/Delta;};
                    rotation.add(angle,t,who,40);
                    shaft.add(tilt,t,who,40);
                    ankle.add(std::max(speed(6),speed(9)),t,who,11);
                    racket.add((head(pose)-head(prev)).Length()/Delta,t,who,50);
                    chest.add(speed(1),t,who,10);
                    wrist.add(speed(15),t,who,20);
                    if (actor>=0 && (argc>3 || angle>20 || tilt>20 || speed(6)>8 || speed(9)>8))
                        std::printf("%+.3f %4.0f /%4.0f    axis %+.2f %+.2f %+.2f   face %+.2f %+.2f %+.2f    feet %4.2f %4.2f    L %.2f %+.2f R %.2f %+.2f\n",
                             t,angle,tilt,z.up.x,z.up.y,z.up.z,z.front.x,z.front.y,z.front.z,
                             speed(6),speed(9),pose.joint[6].y,pose.joint[6].z,pose.joint[9].y,pose.joint[9].z);
                }
                prev=pose;
                prior=true;
            }
        }
        valid=valid && !rotation.failures && !shaft.failures && !ankle.failures &&
              !racket.failures && !chest.failures && !wrist.failures;
        std::printf("%d  ",shot);
        rotation.report("face");shaft.report("shaft");ankle.report("ankle");racket.report("head");wrist.report("hand");chest.report("chest");
        std::puts("");
    }
    std::printf("%d frames: %s\n",count,valid?"PASS":"FAILED");
    return valid?0:1;
}
