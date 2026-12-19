#pragma once
#include "DeliveryCheck.h"
void CheckRacketClearance(const Rig& rig,StrokeStudio& lab)
{
    using FrameSize=RacketGeometry;
    constexpr float width=FrameSize::HalfWidth,height=FrameSize::HalfLength;
    float margin=1.f;
    DeliveryCheck::Cycle serve;
    for (int i=0;i<=lab.End();++i)
    {
        lab.Clock=float(i);
        const auto focus=lab.Performance();
        Pose pose;
        pose.Sample(rig,lab.Picture().Players[0]);
        if (lab.Shot().Wing==0) serve.Observe(pose,i-lab.Impact);
        pose.bone[3]=Frame::Torso(focus.Yaw,focus.Pitch);
        PlayerFocus::SeatHead(pose);
        const auto& racket=pose.bone[16];
        const Vec head=pose.joint[3]+pose.bone[3].up*.023f;
        const Vec grip=pose.joint[15];
        const Vec delta=head-grip;
        // Test the oval perimeter and strings in racket coordinates.
        // Chords every 11.25 degrees approximate the rim to within 1 mm.
        const float x=delta.Dot(racket.right),y=delta.Dot(racket.up)-FrameSize::Centre;
        float hoop=1.f;
        if (x*x/(width*width)+y*y/(height*height)<=1.f)
            hoop=std::abs(delta.Dot(racket.front));
        else
        {
            const Vec centre=pose.StringCentre();
            Vec a=centre+racket.right*width;
            for (int k=1;k<=32;++k)
            {
                const float phase=k*Pi/16.f;
                const Vec b=centre+racket.right*(width*std::cos(phase))+racket.up*(height*std::sin(phase));
                const Vec edge=b-a;
                const Vec nearest=a+edge*std::clamp((head-a).Dot(edge)/edge.Dot(edge),0.f,1.f);
                hoop=std::min(hoop,(head-nearest).Length());
                a=b;
            }
        }
        // Both struts of the yoke carry up from the top of the handle.
        for (int side : {-1,1})
        {
            const Vec a=grip+racket.up*.115f;
            const Vec edge=racket.up*.217f+racket.right*(side*.093f);
            const Vec nearPoint=a+edge*std::clamp((head-a).Dot(edge)/edge.Dot(edge),0.f,1.f);
            margin=std::min(margin,(head-nearPoint).Length()-FrameSize::Rim);
        }
        const Vec handle=grip+racket.up*std::clamp(delta.Dot(racket.up),FrameSize::Butt,.135f);
        margin=std::min({margin,hoop-FrameSize::Rim-.001f,(head-handle).Length()-FrameSize::Radius,
                         (head-grip).Length()-.054f});
    }
    if (lab.Shot().Wing==0) serve.CheckPath(lab);
    Check(margin>.129f,"racket, grip and hand clear the skull across the entire stroke");
}

// Check menu isolation and scrubbing using the live motion rig. The two
// slots deliberately pick different handedness and service rhythms.
void CheckStrokeViewer(const Rig& rig)
{
    Session live;
    live.MotionRig=&rig;
    live.Setup.Options={3,0,1,2,0,0};
    live.Load(901);
    const auto before=live.Setup.Options;
    const auto speed=live.Game.ball.Vz;
    auto click=[&](MenuAction action)
    {
        MenuLayout layout(live,1280,720);
        const auto& box=layout[action];
        auto target=layout.HitTest((box.X+.5f*box.W)*layout.Scale,(box.Y+.5f*box.H)*layout.Scale);
        Check(target.Action==action && box.W>0,"viewer mouse target");
        Controls keys;
        target.Apply(keys,live.Setup,true);
        live.Update(keys,Session::Step);
    };
    auto& lab=live.Studio;
    click(MenuAction::Studio);
    Check(lab.Active() && lab.Identity()==3 && live.Lobby,"open selected athlete");
    click(MenuAction::NextHit);
    Check(lab.Seconds()==0 && lab.Paused && !live.DisplaySpeed(),"tap to freeze exact contact");
    click(MenuAction::ImpactCam);
    Check(lab.Director.Enabled && lab.Paused && lab.Seconds()==0,"inspect the paused impact by mouse");
    click(MenuAction::FrameBack);
    Check(lab.Seconds()<0 && lab.Seconds()>-.0001f,"slow motion can step inside the contact");
    click(MenuAction::FrameForward);
    Check(std::abs(lab.Seconds())<.000002f,"backwards and forwards reach the same instant");
    click(MenuAction::Camera);
    Check(lab.Director.WholeSwing && lab.Camera==0,"continuous shot leaves the standard camera untouched");
    click(MenuAction::ImpactCam);
    click(MenuAction::NextHit);
    Check(!lab.Director.Enabled && lab.Paused,"return to the regular studio at the same strike");
    click(MenuAction::Trace);
    Check(lab.Trace && lab.Measured() && lab.Seconds()==0 && lab.Paused,"mouse toggles swing paths without seeking");
    click(MenuAction::Trace);
    Check(!lab.Trace,"mouse hides swing paths");
    click(MenuAction::CompareShot);
    const auto& other=live.Partner;
    Check(live.Mode()==Session::Comparison::Shots && lab.Paused && other.Seconds()==0 &&
          lab.Identity()==other.Identity() && other.Index==1 && other.Rotation>lab.Rotation &&
          other.Speed<lab.Speed,"compare the same athlete's flat and topspin forehands");
    click(MenuAction::Compare);
    Check(live.Comparing() && other.Identity()==0 && lab.Identity()==3 &&
          lab.Seconds()==0 && other.Seconds()==0 && lab.Paused,
          "both players enter comparison at the current contact");
    for (int shot=0;shot<StrokeStudio::Count;++shot)
    {
        Check(live.Comparing() && lab.Index==shot && other.Index==shot &&
              lab.End()==other.End() && lab.Impact==other.Impact,
              "shared clock covers the two complete stroke cycles");
        const Vec a=lab.Lane(0),b=lab.Lane(1);
        Check((a+b).Length()<.001f && (a-b).Length()>3.f,
              "player lanes stay separate in each view");
        click(MenuAction::NextHit);
        for (const auto* track:{&live.Studio,&live.Partner})
        {
            auto freeze=track->Picture();
            const Vec lane=lab.Lane(track==&live.Studio ? 0 : 1);
            Pose initialPose,placed;
            initialPose.Sample(rig,freeze.Players[0]);
            StrokeStudio::Translate(freeze,lane);
            placed.Sample(rig,freeze.Players[0]);
            for (int joint:{3,6,9,12,15}) Check((initialPose.joint[joint]-placed.joint[joint]).Length()<.00005f,
                "placement leaves head, feet and hands on their solved marks");
            const auto& staged=freeze.Players[0];
            const Vec centre=track->Measure(track->Impact).Strings+lane;
            const Vec pivot=placed.StringCentre()*staged.Scale();
            Check((centre-Vec{staged.X+pivot.x*staged.Hand,pivot.y,staged.Z+pivot.z}).Length()<.002f,
                  "lane offset preserves the projected racket path");
            const auto& ball=freeze.Ball;
            Check(track->Seconds()==0 && (centre-Vec{ball.X,ball.Y,ball.Z}).Length()<.002f,
                  "both balls land on the strings in the same frame");
        }
        click(MenuAction::FrameBack);
        Check(other.Seconds()==-Session::Step && other.Seconds()==lab.Seconds(),"jog both strokes together");
        Controls slide;
        slide.Scrub=.733f;
        slide.Orbit=.112f;
        live.Update(slide,Session::Step);
        Check(other.Seconds()==lab.Seconds() && lab.Paused,"both players hold a fractional seek");
        click(MenuAction::Camera);
        click(MenuAction::FollowingShot);
        for (int step=0;step<3;++step) live.Update({},.016f);
        Check(lab.Clock==live.Partner.Clock && lab.Clock>0,"two feeds run on a shared clock");
    }
    click(MenuAction::NextHit);
    click(MenuAction::FrameBack);
    click(MenuAction::Compare);
    Check(!live.Comparing() && !other.Active() && lab.Paused && lab.Seconds()==-Session::Step,
          "leaving comparison preserves the selected time and player");
    for (int i=0;i<4 && lab.Camera;++i) click(MenuAction::Camera);
    click(MenuAction::NextHit);
    click(MenuAction::Panels);
    live.PointerBar=false;
    Check(lab.Hidden && MenuLayout(live,1280,720)[MenuAction::Timeline].W==0,
          "hidden viewer has no invisible click targets");
    live.PointerBar=true;
    click(MenuAction::Panels);
    Check(!lab.Hidden && lab.Paused && lab.Seconds()==0,"mouse returns to the same viewer frame");
    click(MenuAction::Panels);
    Controls show;
    show.Back=true;
    live.Update(show,0);
    Check(!lab.Hidden && lab.Active(),"escape restores the controls first");
    click(MenuAction::FrameBack);
    Check(lab.Seconds()==-Session::Step,"single step back");
    click(MenuAction::FrameForward);
    Check(lab.Seconds()==0,"single step forward");
    click(MenuAction::Camera);
    click(MenuAction::Rate);
    Check(lab.Camera==1 && lab.Rate()==.5f,"audition a side view at half speed");
    click(MenuAction::FollowingShot);
    Check(lab.Index==1 && !lab.Paused && lab.Seconds()<0,"next stroke");
    click(MenuAction::PriorShot);
    Controls drag;
    drag.Orbit=.4f;
    drag.Zoom=1.f;
    drag.Scrub=.29f;
    live.Update(drag,.016f);
    Check(lab.Paused && lab.Lens.Zoom>1 && lab.Lens.Orbit>.39f &&
          std::abs(lab.Fraction()-.29f)<.0001f,"scrub and orbit without advancing");
    click(MenuAction::ResetView);
    Check(lab.Lens.Orbit==0 && lab.Lens.Zoom==1,"restore viewpoint");
    click(MenuAction::Back);
    Check(!lab.Active() && !live.Selection.Open(),"viewer closes on lobby");
    click(MenuAction::Roster);
    click(MenuAction::PickVisitor);
    click(MenuAction::Studio);
    Check(lab.Active() && lab.Identity()==0,"open from the visiting side");
    click(MenuAction::Compare);
    Check(live.Comparing() && other.Identity()==3 && lab.Identity()==0,"compare the visiting player first");
    click(MenuAction::Back);
    Check(!other.Active() && live.Selection.Slot==1,"viewer preserves draft pairing");
    click(MenuAction::Back);
    Check(live.Setup.Options==before && live.Game.Hits==0 && live.Game.ball.Vz==speed,"no simulation side effects");

    DeliveryCheck serve;
    float maxError=0;
    for (int id=0;id<TourSize;++id)
    for (int court=0;court<3;++court)
    for (int i=0;i<StrokeStudio::Count;++i)
    {
        lab.Prepare(id,(id+1)%TourSize,court,i,&rig);
        const auto& swing=lab.Shot();
        if (court==0) CheckRacketClearance(rig,lab);
        Check(lab.End()>lab.Impact && lab.Speed>21 && lab.Speed<269 && lab.Rotation>0,"live ball impulse in stroke viewer");
        if (swing.Wing==1 || swing.Wing==2)
            Check(lab.Bounce>0 && lab.Bounce<lab.Impact,"groundstroke feed lands before swing");
        else Check(lab.Bounce<0,"unbounced serve, volley or overhead");
        lab.Contact();
        const auto snap=lab.Picture();
        const auto& p=snap.Players[0];
        Pose pose;
        pose.Sample(rig,p);
        Vec string=(pose.joint[16]+pose.bone[16].up*.46f)*p.Scale();
        Vec ball{(snap.Ball.X-p.X)*p.Hand,snap.Ball.Y,snap.Ball.Z-p.Z};
        maxError=std::max(maxError,(ball-string).Length());
        Check(lab.Measured() && lab.RacketSpeed(lab.Impact)>1 && lab.RacketSpeed(lab.Impact)<193,
            "tracked racket has physical impact speed");
        serve.Sample(lab,p,pose);
        const auto& m=lab.Measure(lab.Impact);
        const auto projected=Vec{snap.Ball.X,snap.Ball.Y,snap.Ball.Z};
        Check((m.Strings-projected).Length()<.002f && m.Separation()>=0 && m.Separation()<=180,
            "measured strings meet the ball on both wings and both hands");
        const auto look=lab.Performance();
        lab.Clock=lab.Impact+.5f;
        const auto halfway=lab.Performance();
        const auto next=lab.Measure(lab.Impact+1).Look;
        Check(look.Initialized && std::abs(halfway.Pitch-(look.Pitch+next.Pitch)*.5f)<.00001f,
              "sub-frame gaze is interpolated");
        lab.StepBy(12);
        lab.Angle();
        lab.Contact();
        const auto recalled=lab.Performance();
        Check(look.Yaw==recalled.Yaw && look.Pitch==recalled.Pitch && look.EyesX==recalled.EyesX &&
              look.Blink==recalled.Blink,"seek and orbit restore the original head and eyes");
        lab.StepBy(-4);
        const auto wind=lab.Picture();
        lab.StepBy(8);
        const auto release=lab.Picture();
        Check(wind.Players[0].SwingTime<0 && release.Players[0].SwingTime>0 &&
              release.Ball.Z>snap.Ball.Z,"frame step crosses physical contact");
        lab.StepBy(900);
        lab.Paused=false;
        Check(lab.Advance(.115f)==false && lab.Clock>=lab.End(),"hold the final snapshot");
        lab.Advance(.122f);lab.Advance(.12f);
        Check(lab.Clock<1,"restart stroke on the first frame");
    }
    Check(maxError<.002f,"all study strokes hit the centre of the strings");

    // Verify the whole approach as well as the strike. The two subjects
    // must stay on their respective sides without sliding their lanes.
    for (int id:{0,3})
    for (int target:{0,3,-1})
    for (int index=13;index<StrokeStudio::Count;++index)
    {
        const int alternate=target<0 ? StrokeStudio::Alternative(index) : index;
        const int opponent=target<0 ? id : target;
        StrokeStudio left,right;
        left.Prepare(id,opponent,1,index,nullptr,alternate);
        right.Prepare(opponent,id,1,alternate,nullptr,index);
        left.Align(right);
        for (int camera=0;camera<4;++camera)
        {
            left.Camera=camera;
            const auto first=left.Lane(0),second=left.Lane(1);
            const float angle=left.Direction();
            for (int tick=0;tick<=left.End();++tick)
            {
                left.Clock=right.Clock=float(tick);
                const auto a=left.Picture().Players[0],b=right.Picture().Players[0];
                const float x=b.X+second.x-a.X-first.x,z=b.Z+second.z-a.Z-first.z;
                const float space=-std::cos(angle)*x+std::sin(angle)*z;
                Check(space>=2.16f && left.PairScale()>=1.f && left.PairScale()<1.6f &&
                      (left.Lane(0)-first).Length()<.0001f && (left.Lane(1)-second).Length()<.0001f,
                      "separate moving players with fixed court offsets in all four views");
            }
        }
    }
    for (int player=0;player<TourSize;++player)
    for (int index=0;index<StrokeStudio::Count;++index)
    {
        const int second=StrokeStudio::Alternative(index);
        StrokeStudio pairs[2];
        pairs[0].Prepare(player,(player+1)%TourSize,player%3,index,&rig,second);
        pairs[1].Prepare(player,(player+1)%TourSize,player%3,second,&rig,index);
        Check(pairs[0].Impact==pairs[1].Impact && pairs[0].End()==pairs[1].End() && index!=second,
              "all shot comparisons align at impact and include recovery");
        if (index==0)
        {
            const int time=pairs[0].Impact;
            const float drive=pairs[0].PathAngle(time);
            Check(drive>4 && pairs[1].PathAngle(time)>drive+12 &&
                  pairs[0].Speed>pairs[1].Speed && pairs[0].Rotation<pairs[1].Rotation,
                  "topspin rises more steeply and trades pace for spin on each forehand");
        }
        for (auto& feed:pairs)
        {
            feed.Contact();
            const auto& ball=feed.Picture().Ball;
            const auto& measured=feed.Measure(feed.Impact);
            Check((measured.Strings-Vec{ball.X,ball.Y,ball.Z}).Length()<.002f,
                  "different stroke durations preserve the contact point");
        }
        Check(std::abs(pairs[0].Picture().Players[0].Z-pairs[1].Picture().Players[0].Z)<.001f,
              "viewing lanes stay level across the two feeds");
    }
}
