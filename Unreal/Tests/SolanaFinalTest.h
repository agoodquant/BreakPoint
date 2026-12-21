#pragma once
#include "SwingRoomTest.h"

// Run the same opening exchanges through ordinary Match TV. A slide
// into a corner is welcome. Once a player pushes back, the outside
// shoe must take the load before the recovery stride leaves the clay.
void CheckClayAnchor(const Rig& rig)
{
    SwingRoomTest::CheckPath();
    int arcs=0,wrists=0,grips=0,hoops=0;
    Session match;
    match.KeepReplay=false;
    match.MotionRig=&rig;
    match.Setup.Options={0,7,1,3,2,int(Event::Exhibition)};
    match.Load(5253);
    Controls start;
    start.Broadcast=true;
    match.Update(start,0);
    Vec prior[2][2]{};
    int points=0,total=0,held=0,skate=0,strikes=0,planted=0;
    for (int tick=1;tick<36000 && points<8;++tick)
    {
        const auto cue=match.Update({},Session::Step);
        const auto& game=match.Game;
        if (cue.Point) ++points;
        for (int i:{0,1})
        {
            const auto& p=game.Players[i];
            const RunningStroke run(p);
            if (p.Motion>0 && !p.Feeding && std::abs(SwingArc::Seconds(p))<.18f)
            {
                Pose pose;
                pose.Sample(rig,p);
                const SwingRoomTest room(pose,p);
                ++arcs;
                wrists+=room.Wrist<-.005f;
                grips+=room.Grip<-.005f;
                hoops+=room.Hoop<-.005f;
            }
            float pace[2]{};
            for (int k:{0,1})
            {
                const auto pad=Footfall::Point(p,k);
                pace[k]=(pad-prior[i][k]).Length()/Session::Step;
                prior[i][k]=pad;
            }
            const float back=(i?1.f:-1.f)*p.Hand*run.Side*p.VelocityX;
            if (game.State!=Phase::InPlay || p.Steps.Load<=.63f || back<=1.55f ||
                run.Time<=-.103f || run.Time>=.042f || p.HighPose || p.VolleyPose) continue;
            ++total;
            const int k=run.Side>0;
            const auto& shoes=p.Steps.Shoe;
            const bool bearing=shoes[k].Gap<.012f && pace[k]<1.65f;
            if (bearing) ++held;
            if (shoes[0].Gap<.035f && shoes[1].Gap<.035f && pace[0]>2.25f && pace[1]>2.25f) ++skate;
            if (cue.Contact && game.Receiver!=i)
            {
                ++strikes;
                if (bearing) ++planted;
            }
        }
    }
    std::printf("Clay reversals: %d/%d outside plants at impact, %d/%d support ticks, %d drift ticks\n",
                planted,strikes,held,total,skate);
    std::printf("Swing space over %d ticks, close wrists %d, grips %d, rims %d\n",
                arcs,wrists,grips,hoops);
    Check(arcs>800 && grips<.025f*arcs && wrists<.025f*arcs && hoops<.025f*arcs,
          "leave room to hit on the run in Match TV");
    Check(points==8 && strikes>=8 && planted>.58f*strikes && total>=100 &&
          held>total*.48f && skate<total*.15f,"push off the outside pad before a running recovery");
}

void CheckFinalPlans()
{
    auto first=Player::Select(0),second=Player::Select(7);
    first.Z=-13.42f;
    second.Z=13.f;
    Situation ball{second,first,{Stroke::Slice,.31f},3,1,1,false,false,false,false,false,
                   .3f,1.04f,14.1f,true};
    MatchRandom random(261);
    int force=0,shape=0,touch=0;
    for (int i=0;i<256;++i)
    {
        ball.IncomingZ=14.1f;
        const auto deep=Controller(true).Choose(ball,random);
        Check(deep.Shot!=Stroke::Drop,"no speculative drop on a deep reply");
        force+=deep.Shot==Stroke::Drive;
        shape+=deep.Shot==Stroke::Topspin;
        ball.IncomingZ=11.4f;
        touch+=Controller(true).Choose(ball,random).Shot==Stroke::Drop;
    }
    Check(force>0 && shape>0 && touch>0,"clay baseline player varies pace and steps into touch");
    const auto human=Controller(false).Choose(ball,random);
    Check(human.Shot==Stroke::Slice && human.Direction==.31f,"TV handover keeps human shot selection");
    // Mix all three shapes above the knee on the one-handed wing.
    Situation wing{first,second,{},3,1,1,false,false,false,false,false,-3.14f,1.15f,-12.44f,true};
    force=shape=0;
    int skid=0;
    for (int i=0;i<96;++i)
    {
        wing.IncomingY=.44f;
        Check(Controller(true).Choose(wing,random).Shot==Stroke::Slice,"the low skid gets a defensive slice");
        wing.IncomingY=1.15f;
        const auto reply=Controller(true).Choose(wing,random);
        force+=reply.Shot==Stroke::Drive;
        shape+=reply.Shot==Stroke::Topspin;
        skid+=reply.Shot==Stroke::Slice;
    }
    Check(force>0 && shape>0 && skid>0,"a high ball gives the backhand choices");
    first.X=-1.82f;
    second.Z=11.7f;
    second.HitHeight=1.12f;
    second.VelocityZ=-1.4f;
    second.Swing=Stroke::Topspin;
    Check(NetPosition::FollowDrive(second,first,-1,3.1f,-9.9f) &&
          !NetPosition::FollowDrive(second,first,-1,-3.1f,-9.9f),"close behind a deep drive to open space");
    second.VelocityZ=2.f;
    Check(!NetPosition::FollowDrive(second,first,-1,3.1f,-9.9f),"stop retreating before closing the net");
}

void CheckAfternoon()
{
    Session play;
    play.Openings=false;
    Controls open;
    open.Solana=true;
    play.Update(open,0);
    for (int i=0;i<MatchClock::Rate;++i) play.Update({},Session::Step);
    auto& sun=play.Game.Afternoon;
    Check(sun.Second()==1,"the sun travels on the match clock");
    Controls pause;
    pause.Pause=true;
    play.Update(pause,0);
    play.Update({},.125f);
    Check(sun.Ticks==MatchClock::Rate,"a pause holds the shadow");
    Moment serve(play.Game);
    sun.Ticks=SolanaSun::Limit-1;
    sun.Advance();
    sun.Advance();
    Moment finish(play.Game);
    const auto replay=Moment::Blend(serve,finish,.2f);
    Check(sun.Ticks==SolanaSun::Limit && replay.Afternoon.Second()==1 &&
          sun.Altitude()<serve.Afternoon.Altitude()-3 && sun.Heading()>serve.Afternoon.Heading()+4 &&
          sun.Intensity()<serve.Afternoon.Intensity(),"late daylight is bounded and replay retains the strike light");
    Controls restart;
    restart.Restart=true;
    play.Update(restart,0);
    Check(play.Game.ClayFinal && play.Game.Afternoon.Ticks==0,"restart begins in the original light");
}

void CheckSolanaWarmup(const Rig& rig)
{
    Session play;
    play.MotionRig=&rig;
    play.Openings=true;
    Controls open;
    open.Solana=true;
    play.Update(open,0);
    const auto initial=play.Picture();
    for (int who:{0,1})
    {
        const auto& p=initial.Players[who];
        Pose idle;
        idle.Sample(rig,p);
        float high=0,low=5,peak=0,blink=0,reach=0;
        Vec last=idle.joint[15];
        for (int k=-144;k<171;++k)
        {
            auto pose=idle;
            const SolanaWarmup shot(who==0,k*Session::Step);
            shot.Prepare(pose,p);
            PlayerFocus look;
            shot.Look(look,pose);
            PlayerFocus::SeatHead(pose);
            blink=std::max(blink,look.Blink);
            for (int foot:{6,9}) Check((pose.joint[foot]-idle.joint[foot]).Length()<.0001f,"feet hold during introduction");
            for (int arm:{10,13}) reach=std::max(reach,(pose.joint[arm]-pose.joint[arm+2]).Length());
            if (k>-144) peak=std::max(peak,(pose.joint[15]-last).Length());
            last=pose.joint[15];
            const float h=who ? pose.StringCentre().y : pose.joint[12].y;
            high=std::max(h,high);
            low=std::min(low,h);
            if (!who)
            {
                const auto rest=ServePath::At(p.Delivery,0);
                const Vec ball=Vec{rest.x,rest.y,rest.z}+shot.Palm();
                const auto held=pose.joint[12]+Vec{0,.049f,0};
                Check((held-ball).Length()<.0001f,"held ball follows the palm");
                Check(RacketClearance(pose,ball)*p.Scale()>BallMotion::Radius+.012f,"rim and throat clear the ball through the grip check");
            }
        }
        Check(reach<.65f && peak<.009f && high-low>.12f && blink>.93f,"players settle without stretching the arm or popping at the wrist");
    }
}

void CheckSolanaFinal(const Rig& rig)
{
    CheckSolanaWarmup(rig);
    CheckAfternoon();
    CheckFinalPlans();
    CheckClayAnchor(rig);
    // A direct start also works from a practice or local preset. Keep
    // the user's original exhibition, camera and drills in the save.
    Session match;
    match.Openings=false;
    match.MotionRig=&rig;
    match.Camera=2;
    match.Setup.Options={4,1,2,1,3,int(Event::Practice)};
    match.Setup.Cursor=Settings::Court;
    match.Load(377);
    const auto previous=PlayerRecords::Encode(match,true);
    Controls open;
    for (const auto size:{std::array<int,2>{960,540},{1280,720},{2560,1080},{1440,1200}})
    {
        const MenuLayout menu(match,float(size[0]),float(size[1]));
        const auto rect=menu[MenuAction::Solana];
        const auto hit=menu.HitTest((rect.X+rect.W*.5f)*menu.Scale,(rect.Y+rect.H*.5f)*menu.Scale);
        Check(rect.W>0 && hit.Action==MenuAction::Solana,"Solana Final has a clickable lobby target");
        hit.Apply(open,match.Setup,true);
    }
    Check(open.Solana,"Solana shortcut shares the mouse action");
    match.Update(open,0);
    const auto& game=match.Game;
    Check(match.InFinal() && match.MainFeed() && game.Surface==1 && game.AutoNear &&
          game.StandardSet && game.ClayFinal && match.Camera==0 && game.Players[0].Identity==0 && game.Players[1].Identity==7,
          "one click starts a live Vale versus Rios set");
    Check(PlayerRecords::Encode(match,true)==previous,"featured set leaves saved setup intact");
    match.PointerBar=false;
    Check(!match.PlayBar(),"spectator controls clear the picture");
    match.PointerBar=true;
    Check(match.PlayBar(),"pointer restores spectator controls");
    bool queued=false;
    int strikes=0,marks=0;
    int ground[2]{},crowded[2]{};
    int sliding[2]{},grounded[2]{};
    int drive[2]{},support[2][2]{},drift[2]{};
    Vec prior[2][2]{};
    float span[2]{},longest=0,lowest[2]={1,1};
    for (int tick=0;tick<7000;++tick)
    {
        Controls input;
        if (game.Hits>=3 && !queued)
        {
            input.Broadcast=true;
            queued=true;
        }
        const auto cue=match.Update(input,Session::Step);
        if (cue.Contact)
        {
            ++strikes;
            const int hitter=1-game.Receiver;
            const auto& p=game.Players[hitter];
            if (p.Motion>0 && !p.Overhead && !p.VolleyPose)
            {
                const int wing=p.Motion==1 ? 1 : -1;
                const float room=(game.ball.X-p.X)*(hitter?-1:1)*p.Hand*wing;
                ++ground[hitter];
                if (room<.31f) ++crowded[hitter];
            }
        }
        if (match.TV.Playing()) break;
        Check(game.AutoNear,"entry never interrupts a live point");
        for (int i:{0,1})
        {
            const auto& p=game.Players[i];
            const ClaySlide slide(p);
            if (slide.Load>.70f)
            {
                ++sliding[i];
                Pose pose;
                pose.Sample(rig,p);
                lowest[i]=std::min(lowest[i],pose.joint[0].y);
                span[i]=std::max(span[i],pose.joint[9].x-pose.joint[6].x);
                if (p.Steps.Shoe[slide.Side>0].Gap<.008f) ++grounded[i];
            }
            const RunningStroke wide(p);
            const ClayRecovery push(p,wide);
            const bool moving=push.Energy>.66f && push.Time>.01f && push.Time<.38f;
            if (moving) ++drive[i];
            int slidingFeet=0;
            for (int k:{0,1})
            {
                const Vec pad=Footfall::Point(p,k);
                const float pace=(pad-prior[i][k]).Length()/Dt;
                prior[i][k]=pad;
                if (!moving) continue;
                const float gap=p.Steps.Shoe[k].Gap;
                if (gap<.012f && pace<1.65f) ++support[i][k==int(push.Side>0)];
                if (gap<.035f && pace>2.25f) ++slidingFeet;
            }
            if (slidingFeet==2) ++drift[i];
            const auto& mark=game.Response.Shoes[i];
            const float length=std::hypot(mark.TrailX,mark.TrailZ);
            longest=std::max(longest,length);
            Check(length<1.81f && mark.TravelTime<=mark.Age+.0001f,"skid follows a real shoe in time");
            if (cue.Slide[i] && game.State==Phase::InPlay) ++marks;
        }
    }
    std::printf("Solana Final %d contacts, %d scrapes up to %.2f m, outside sole %d/%d %d/%d, hips %.3f %.3f\n",
                strikes,marks,longest,grounded[0],sliding[0],grounded[1],sliding[1],lowest[0],lowest[1]);
    Check(match.TV.Playing() && game.State==Phase::Ready && !game.AutoNear && strikes>=3,
          "F7 hands over at the start of the next point");
    for (int i:{0,1})
        Check(sliding[i]>10 && grounded[i]>.68f*sliding[i] && span[i]>.79f && lowest[i]<.754f,
              "both athletes compress into a wide grounded clay slide");
    Check(longest>.14f && marks>1,"a slide extends the original mark");
    for (int i:{0,1})
    {
        std::printf("Recovery %d: %d ticks, inside support %d, outside support %d, both sliding %d\n",
                    i,drive[i],support[i][0],support[i][1],drift[i]);
        Check(ground[i]>2 && crowded[i]*10<ground[i],
              "the clay approach leaves room for the racket on both wings");
        Check(drive[i]>=30 && support[i][0]>=4 && support[i][1]>=4 && drift[i]<drive[i]*.14f,
              "the push back into court lands on each shoe in turn");
    }
    // Include clearance for the net post during overhead replays.
    for (float z:{-7.6f,-5.45f,-3.f,-.9f,.9f,3.f,5.45f,7.6f})
    for (int n=0;n<=60;++n)
    for (bool finish:{true,false})
    {
        const float yaw=ImpactLens::Sideline(z,n/60.f,finish);
        const float clearance=std::abs(z)-.34f-7.18f*std::cos(yaw);
        Check(clearance>.3f,"the sideline replay stays on the hitter's side of the net");
    }
    Controls pause;
    pause.Pause=true;
    match.Update(pause,0);
    Controls back;
    back.Back=true;
    match.Update(back,0);
    Check(match.Lobby && !match.InFinal() && !game.ClayFinal && match.Camera==2 && match.Setup.Cursor==Settings::Court &&
          match.Setup.IsTraining() && PlayerRecords::Encode(match,true)==previous,
          "leaving Solana restores the lobby and controls");

    // A slide cannot fire on hard or grass. Reverse direction at pace
    // on either wing, including when there is no shot in preparation.
    for (int surface:{0,1,2}) for (int direction:{-1,1})
    {
        auto p=Player::Select(7);
        p.Z=-12;
        float load=0;
        for (int tick=0;tick<84;++tick)
        {
            const float speed=std::max(-3.f,7.f-19.f*tick*Dt);
            p.VelocityX=direction*speed;
            p.Steps.Advance(p.VelocityX,0,0,false,surface,Dt);
            const ClaySlide pose(p);
            if (pose.Load>0) Check(pose.Side==direction,"carry the original braking foot through the turn");
            load=std::max(load,pose.Load);
        }
        Check((surface==1?load>.8f:load==0) && ClaySlide(p).Load==0,"clay-only plant releases into recovery");
    }
}
