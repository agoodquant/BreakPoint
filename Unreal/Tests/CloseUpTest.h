#pragma once
#include "HandLensTest.h"

// Cast a ray from the eyes towards the selected seat, checking both
// halves of the tossing arm independently of the camera cost function.
bool TossHidden(const Rig& rig,const Player& p,const PlayerFocus& eyes,const CourtsideLens& view)
{
    Pose pose;
    pose.Sample(rig,p);
    pose.bone[3]=eyes.Orientation();
    PlayerFocus::SeatHead(pose,eyes.Brace);
    auto camera=(view.Eye-Vec{p.X,0.f,p.Z})*(1.f/p.Scale());
    camera.x*=p.Hand;
    const auto start=pose.joint[3]+pose.bone[3].front*.096f;
    const auto ray=(camera-start).Unit();
    for (int j:{10,11})
    for (int step=0;step<=14;++step)
    {
        const Vec d=Mix(pose.joint[j],pose.joint[j+1],step/14.f)-start;
        const float along=d.Dot(ray);
        if (along>0 && (d-ray*along).Length()<(j==10?.083f:.057f)) return true;
    }
    return false;
}

// Check the recorded motion used by the close-up, including the release
// of the upper hand after contact. The studio exercise can miss the switch
// from a running backhand preparation to an overhead in this point.
void CheckPlayerClearance(const Rig& rig,const Player& p,const PlayerFocus& gaze)
{
    if (p.Motion<=0 || p.Feeding) return;
    Pose pose;
    pose.Sample(rig,p);
    const float spacing=(pose.joint[12]-pose.joint[15]).Length();
    if (p.TwoHands())
    {
        Check(spacing>.066f,"upper hand stays above the lower grip through release");
        // The grip locator alone cannot detect a palm pulled back across
        // the wrist. Check the skinning basis after the hand leaves the tape.
        const BodyPose body(pose,p);
        const auto& hand=body.Parts[12];
        const Vec forearm=(hand.Origin-body.Parts[11].Origin).Unit();
        Check(hand.Normal.right.Dot(forearm)>std::cos(88.f*Pi/180.f),
              "upper hand unfolds with the forearm through a two-handed finish");
    }
    else if (p.Motion==1 && !p.Volley && !p.Overhead)
        Check(spacing>.139f,"free hand clears the driving wrist through a narrow forehand");
    if (!p.Overhead) return;
    pose.bone[3]=gaze.Orientation();
    PlayerFocus::SeatHead(pose,gaze.Brace);
    for (int joint:{13,14})
    {
        const Vec arm=pose.joint[joint+1]-pose.joint[joint];
        const Vec head=pose.joint[3]-pose.joint[joint];
        const float along=std::clamp(head.Dot(arm)/arm.Dot(arm),0.f,1.f);
        Check((head-arm*along).Length()>.167f,"raised arm clears the head during the smash");
    }
    const Vec palm=pose.joint[15];
    Check(HandPathTest::Clearance(pose,palm,p.Description().Width)>.99f,
          "the high grip stays outside the shirt during a change of wing");
}

// The arm bones can miss the face while the raised seam still cuts
// through it. Fit the actual shirt and check inside the lower lip and
// chin in the player's moving head frame, including between film frames.
void CheckJawClearance(const Rig& rig,const ReviewBuffer& tape,const CloseUpLens& lens,int impact,int side)
{
    MatchKit kit;
    Vec previous{};
    const int first=std::max(0,impact-36);
    for (int tick=first;tick<=std::min(tape.Count()-1,impact+46);++tick)
    {
        const auto& p=tape.Recorded(tick).Players[side];
        const auto gaze=lens.Performance(float(tick));
        Pose pose;
        pose.Sample(rig,p);
        const Frame head=gaze.Orientation();
        pose.bone[3]=head;
        PlayerFocus::SeatHead(pose,gaze.Brace);
        const auto& chest=pose.bone[1];
        const Vec base=pose.joint[1]+chest.up*.331f+chest.front*.026f;
        const Vec pivot=pose.joint[3]-PlayerFocus::Socket(head)-base;
        const Vec local{pivot.Dot(head.right),pivot.Dot(head.up),pivot.Dot(head.front)};
        Check(pivot.Length()<.1071f && pivot.y>.048f,"stay supported by the neck during the drive");
        if (tick>first)
            Check((local-previous).Length()<.010f,"the jaw settles without popping as the shoulder rolls through");
        previous=local;

        const auto load=MuscleLoad::From(pose,p);
        kit.Fit(pose,side!=0,tick/120.f,std::max(p.Run,p.Effort),p.Identity,p.Cloth,gaze.Perspiration,load);
        const Vec lip=pose.joint[3]+head.front*.0983f-head.up*.0763f;
        const Vec chin=pose.joint[3]+head.front*.091f-head.up*.1045f;
        float upper=1.f,lower=1.f;
        for (int i=MatchKit::Underarm*MatchKit::Around;i<MatchKit::ShirtCount;++i)
        {
            const auto& point=kit.Vertices[i].Position;
            upper=std::min(upper,(point-lip).Length());
            lower=std::min(lower,(point-chin).Length());
        }
        Check(upper>.021f && lower>.0125f,"mouth and chin stay outside the collar and sleeves");
    }
}

void CheckNeckMuscle()
{
    // Numerical slopes in bind space should agree with both components
    // of the shading gradient, even where the two bands meet.
    constexpr double h=.0001;
    for (double depth:{5.9,8.31,11.95,13.67,15.85,17.86})
    for (double turn:{-1.13,-.31,0.,.66,1.21})
    for (int i=-94;i<=94;++i)
    {
        const double angle=i*.033;
        const auto read=[&](double x,double d){return NeckMuscle(x,d).Sample(turn,.51,.79,.16);};
        const auto v=read(angle,depth);
        const auto flip=NeckMuscle(-angle,depth).Sample(-turn,.51,.16,.79);
        const double across=(read(angle+h,depth).Height-read(angle-h,depth).Height)/(2*h);
        const double up=(read(angle,depth-h).Height-read(angle,depth+h).Height)/(2*h);
        Check(std::abs(v.Across-across)<.00002 && std::abs(v.Up-up)<.00002,
              "moving neck relief and both shading slopes agree");
        Check(std::abs(v.Height-flip.Height)<1.e-5 && std::abs(v.Across+flip.Across)<1.e-5 &&
              std::abs(v.Up-flip.Up)<1.e-5 && std::abs(v.Recess-flip.Recess)<1.e-5,
              "neck load mirrors smoothly through a shoulder change");
        Check(v.Height>-.21 && v.Height<.69 && v.Recess>=0. && v.Recess<1.,
              "skin thickness and shadows remain bounded through the turn");
    }
    const NeckMuscle upper(-1.732,5.9),low(-.616,15.2);
    const auto held=upper.Sample(.89,.1,1.,0.);
    Check(held.Height==upper.Sample(-.89,.1,1.,0.).Height &&
          held.Height>upper.Sample(.89,.1,0.,1.).Height+.3,
          "the muscle braces against the same point behind the ear");
    Check(low.Sample(0.,.1,1.,0.).Height>low.Sample(.89,.1,1.,0.).Height+.3,
          "the lower attachment slides with the collarbone");
}

void CheckNeckExtension()
{
    for (int k=0;k<=120;++k)
    {
        const double w=k/120.;
        const auto profile=NeckExtension::Relaxation(10.,w,-1.);
        Check(profile>=0. && profile<=.72 && NeckExtension::Relaxation(10.,w,1.)<=profile &&
              NeckExtension::Relaxation(8.,0.,w)==0. && NeckExtension::Relaxation(16.5,w,-1.)==0.,
              "pin the jaw and collar and retain the larynx profile");
        const double d=18.*w;
        const double rise=NeckExtension::Swallow(d,0.);
        Check(rise>=0. && rise<.68 && NeckExtension::Swallow(d,1.)==0. &&
              NeckExtension::Swallow(d,-.35)==NeckExtension::Swallow(d,.35) &&
              std::abs(rise-NeckExtension::Swallow(d+.03,0.))<.013,
              "local throat rise is symmetric with bounded strain");
        if (d<=9.34 || d>=16.37) Check(rise==0.,"swallow avoids jaw and collar");
    }
    const Frame reaching=Frame::Torso(0,-.81f);
    Check(NeckExtension::Tension(reaching,reaching)==0. &&
          NeckExtension::Tension(Frame{},Frame::Torso(0,.53f))==0.,
          "a whole-body lean and a lowered chin leave the throat at rest");
    Check(NeckExtension::Travel(4.,0.)==0. && NeckExtension::Travel(2.,1.)==0. &&
          NeckExtension::Travel(-5.,.5)==0.,"preserve the mandible, nape and collar");

    const Frame lowered=Frame::Torso(0,.82f);
    Check(NeckExtension::Tuck(Frame{},reaching,8.)==0. &&
          NeckExtension::Tuck(lowered,lowered,8.)==0. &&
          NeckExtension::Tuck(Frame{},lowered,0.)==0. &&
          NeckExtension::Tuck(Frame{},lowered,8.)>2. &&
          NeckExtension::Throat(-4.)==0. && NeckExtension::Throat(3.)==1.,
          "only a tucked chin above an advancing collar draws down the throat");

    // The skin can turn independently of the binding. Check both
    // sides, including the undersized rings on the inside of a turn.
    for (double w:{0.,.42,.76,1.})
    for (double z:{-4.,-2.,0.,2.,6.})
    for (double angle:{0.,.73,2.2,3.14})
    {
        double prior=-1.;
        for (int i=0;i<=200;++i)
        {
            const double r=i*.05,x=r*std::cos(angle),y=r*std::sin(angle);
            const double push=NeckExtension::CollarSupport(x,y,z,w);
            const double radius=r*(1.+push);
            Check(radius>prior && radius>=r && radius<r+1.5 &&
                  std::abs(push-NeckExtension::CollarSupport(x,-y,z,w))<1.e-12,
                  "the binding fills in without reversing the radial order");
            const double h=NeckExtension::AboveBinding(x,z);
            if (r<=.7 || r>=6.9 || w==0. || h<=-4. || h>=5.8)
                Check(push==0.,"collar support stays local");
            prior=radius;
        }
    }
    Check(5.*(1.+NeckExtension::CollarSupport(0.,5.,0.,1.))>5.68,
          "skin meets the shirt on the compressed side");

    // In the low serve view these samples run from the jaw towards
    // the shirt. An unconstrained joint blend swells midway down.
    struct Ring {double Front,Weight,Radius;};
    const Ring profile[]={{4.56,.04,8.31},{4.07,.16,8.46},{3.62,.31,8.51},
                          {3.35,.41,8.45},{3.02,.54,8.16},{2.62,.71,7.56},{2.33,.88,6.71}};
    const double reach=NeckExtension::Tension(Frame{},reaching);
    double last=9.;
    for (const auto& ring:profile)
    {
        const double travel=reach*NeckExtension::Travel(ring.Front,ring.Weight);
        const double radius=ring.Radius*(1.-NeckExtension::RadialFraction(ring.Radius,travel));
        Check(radius>5.68 && radius<last,"smooth taper from raised chin down to the opening");
        last=radius;
    }
    // With maximum draw, adjacent rings still keep their radial order.
    double prior=-1.;
    for (int i=0;i<=160;++i)
    {
        const double radius=i*.0625;
        const double moved=radius*(1.-NeckExtension::RadialFraction(radius,NeckExtension::Travel(4.,.5)));
        Check(moved>prior && moved<=radius && moved>=std::min(radius,5.68),
              "skin never inverts or retreats inside the opening");
        prior=moved;
    }
}

// Reconstruct the central viewing direction in court space. Aiming
// tests must account for the moving cervical joint, both baselines,
// and the left-hander's mirrored coordinate frame.
float SightError(const Rig& rig,const Player& p,int side,Vec ball,const PlayerFocus& look)
{
    Pose pose;
    pose.Sample(rig,p);
    pose.bone[3]=look.Orientation();
    PlayerFocus::SeatHead(pose,look.Brace);
    const auto world=[&](Vec d)
    {
        const float sign=side?-1.f:1.f;
        const float c=std::cos(p.WalkYaw),s=std::sin(p.WalkYaw);
        return Vec{sign*(c*d.x*p.Hand+s*d.z),d.y,sign*(c*d.z-s*d.x*p.Hand)};
    };
    const Vec origin=Vec{p.X,0,p.Z}+world(pose.joint[3])*p.Scale();
    const Vec axis=world(pose.bone[3].Apply(Frame::Torso(look.EyesX,look.EyesY).front));
    return std::acos(std::clamp(axis.Dot((ball-origin).Unit()),-1.f,1.f))*180.f/Pi;
}

// Measure the two sightlines independently. These eye centres and
// cutoffs were sampled from Vale's fitted corneas and the stitched edge
// of the cap, in the local frame of the skull. A clear camera angle
// alone does not mean the server can see the toss.
void CheckBillClearance(const Rig& rig,const ReviewBuffer& tape,const CloseUpLens& lens,int hit,int side)
{
    const auto& player=tape.Recorded(hit).Players[side];
    if (player.Identity!=0) return;
    const int lead=player.Motion==0 ? 108 : player.Overhead ? 48 : 12;
    for (int i=std::max(0,hit-lead);i<=std::min(hit+12,tape.Count()-1);++i)
    {
        const auto& frame=tape.Recorded(i);
        const auto& p=frame.Players[side];
        const auto gaze=lens.Performance(float(i));
        Pose pose;
        pose.Sample(rig,p);
        const auto head=gaze.Orientation();
        pose.bone[3]=head;
        PlayerFocus::SeatHead(pose,gaze.Brace);
        const auto clear=[&](Vec point)
        {
            const float sign=side ? -1.f : 1.f;
            const float c=std::cos(p.WalkYaw),s=std::sin(p.WalkYaw);
            const Vec v=(point-Vec{p.X,0,p.Z})*(1.f/p.Scale());
            const Vec target{sign*p.Hand*(c*v.x-s*v.z),v.y,sign*(s*v.x+c*v.z)};
            for (float eye:{-1.f,1.f})
            {
                const Vec start=pose.joint[3]+head.front*.0953f+head.right*(eye*.0314f)+
                                head.up*(.0048f-.0005f*eye);
                const Vec ray=(target-start).Unit();
                const float x=ray.Dot(head.front),y=ray.Dot(head.right);
                const float lateral=y/std::max(.01f,std::hypot(x,y));
                const float rim=.391f+.005f*eye+.0645f*eye*lateral-.125f*lateral*lateral;
                if (ray.Dot(head.up)>=rim) return false;
            }
            return true;
        };
        if (i<=hit && frame.Visible)
            Check(clear({frame.Ball.X,frame.Ball.Y,frame.Ball.Z}),"both eyes see the ball below the visor");
        if (i>=hit-12)
            Check(clear(lens.Compose(float(i),p.Scale(),false,1.84f).Eye),"camera sees below the bill through contact");
    }
}

// Check motion relative to a moving handle, independently of the
// fitted player assets. Both hands should still travel with the racket.
void CheckGuideApproach()
{
    ArmGuide upper{},lower{};
    upper.Reach=lower.Reach={1,0,0};
    lower.Index={0,1,0};
    upper.Grip={.12f,.08f,0};
    const Vec moving{0,.08f,.06f};
    Vec hand=ArmPath::CatchGrip(upper,lower,moving,moving,0);
    Check(std::abs(hand.x-.091f)<.0001f && hand.z==moving.z,
          "closing speed is relative to the moving handle");
    const Vec away=moving+Vec{.18f,0,0};
    Check((ArmPath::CatchGrip(upper,lower,moving,away,0)-away).Length()<.0001f,
          "no drag when swinging the arm away");
    Player p{};
    p.Motion=-1;
    p.Backhand=1;
    p.Run=1.f;
    Pose pose{};
    pose.joint[12]=pose.bone[16].up*.08f;
    Check(GripPose::Pair(pose,p).Seat>.99f,"a sprint alone cannot unseat the off hand");
    pose.joint[12].x+=.27f;
    Check(GripPose::Pair(pose,p).Reach<.001f,"the open hand stays free on a sprint");
    p.Run=0;
    Check(GripPose::Pair(pose,p).Reach>.99f,"the hand can return as the player settles");
}

// A player running forward can change from a ground stroke to a
// volley in one prediction tick. The arm gets the whole pose transition.
void CheckVolleyRelease()
{
    Player p{};
    p.Motion=2;
    p.Backhand=1;
    p.MotionTime=-.64f;
    p.Preparation=1.f;
    p.Arms[0].Travel={.08f,0,0};
    Pose pose{};
    pose.joint[12]={-.078f,.093f,.018f};
    const Frame hand=Frame::Torso(.52f);
    auto shift=[&]{return GripPose::Pair(pose,p).Shift(pose.bone[16].up,false,hand);};
    Vec last=shift();
    Check(last.Length()>.04f,"upper hand is guiding the drive");
    p.Volley=true;
    Check((shift()-last).Length()<.0001f,"a new volley prediction leaves both hands in place");
    for (int frame=1;frame<=15;++frame)
    {
        p.VolleyPose=frame/15.f;
        const Vec next=shift();
        Check((next-last).Length()<.014f,"the upper hand separates over the volley transition");
        last=next;
    }
    Check(last.Length()<.0001f,"the free hand is off the handle before the volley");
}

// Checking just the wrist joint misses a thumb crossing the tape.
void CheckUpperGrip(const Rig& rig,const ReviewBuffer& tape)
{
    std::ifstream file(LocalFile("Saved/Players/Tour07.skin"),std::ios::binary);
    if (!file) return;
    std::vector<uint8_t> data(std::istreambuf_iterator<char>(file),{});
    BodyMesh mesh;
    Check(mesh.Load({data.data(),data.size()}),"load the receiver's hand");
    std::vector<BodyVertex> fingers;
    for (const auto& v:mesh.Vertices)
        if (v.Segment==11 && v.Weight>.95f) fingers.push_back(v);
    Check(fingers.size()>500,"upper hand has a fitted surface");

    int samples=0;
    Vec prior{},step{},lastElbow{},elbowStep{};
    float deepest=0,largest=0,change=0,elbowChange=0;
    for (int i=0;i<tape.Count();++i)
    {
        const auto& p=tape.Recorded(i).Players[1];
        Pose pose;
        pose.Sample(rig,p);
        BodyPose body(pose,p);
        mesh.SettleFingertips(pose,p,body);
        const Vec wrist=body.Parts[12].Origin;
        if (i>0) largest=std::max(largest,(wrist-prior).Length());
        const Vec elbow=body.Parts[11].Origin;
        if (i>1)
        {
            change=std::max(change,(wrist-prior-step).Length());
            elbowChange=std::max(elbowChange,(elbow-lastElbow-elbowStep).Length());
        }
        elbowStep=elbow-lastElbow;
        lastElbow=elbow;
        step=wrist-prior;
        prior=wrist;
        // Follow the guide through the transition to a run as well as
        // the two-handed strokes. A late thumb can still hit the tape.
        if (p.TwoHands()) ++samples;
        const Vec shaft=pose.bone[16].up;
        for (const auto& v:fingers)
        {
            Vec point,normal;
            v.Sample(body,point,normal);
            const Vec r=point-pose.joint[16];
            const float height=shaft.Dot(r);
            if (height<RacketGeometry::Butt || height>RacketGeometry::TrimTop) continue;
            const float depth=RacketGeometry::HandleRadius(height)-(r-shaft*height).Length();
            deepest=std::max(deepest,depth);
        }
    }
    std::printf("Upper grip %d poses, intrusion %.2f mm, peak wrist step %.2f mm, change %.2f mm, elbow change %.2f mm\n",
                samples,1000*deepest,1000*largest,1000*change,1000*elbowChange);
    Check(samples>300 && deepest<.001f,"the upper hand clears the wrap on approach and release");
    Check(largest<.095f && change<.069f,"no wrist snap on handover to a run");
    Check(elbowChange<.08f,"no kick in the elbow when the guiding hand releases");
}

// Project the actual hoop and hand independently of the bounding
// spheres used to set up the lens. Both orientations of the court
// and both finalists must fit at the wide end of the zoom.
void CheckContactView(const CloseUpLens& lens,const Rig& rig,const Moment& m,int side,int tick)
{
    const auto& p=m.Players[side];
    const auto frame=lens.Compose(float(tick),p.Scale(),false,ReplayLens::MinZoom);
    const auto axis=(frame.Focus-frame.Eye).Unit();
    const auto across=Vec{0,1,0}.Cross(axis).Unit();
    const auto up=axis.Cross(across);
    const float halfX=std::tan(frame.Fov/ReplayLens::MinZoom*Pi/360.f);
    const float halfY=halfX*9.f/16.f;
    const auto panel=lens.Compose(float(tick),p.Scale(),false,ReplayLens::MinZoom,true);
    const float safe=std::tan(panel.Fov/ReplayLens::MinZoom*Pi/360.f)*9.f/16.f;
    Check((frame.Focus-panel.Focus).Length()<.00001f && safe>1.33f*halfY,
          "the replay controls leave room around contact");
    const auto visible=[&](Vec v){
        const auto r=v-frame.Eye;
        const float depth=r.Dot(axis);
        return depth>0 && std::abs(r.Dot(up))<.681f*depth*safe &&
                          std::abs(r.Dot(across))<.965f*depth*halfX &&
                          std::abs(r.Dot(up))<.965f*depth*halfY;
    };
    const auto world=[&](Vec d){
        const float sign=side?-1.f:1.f;
        const float c=std::cos(p.WalkYaw),s=std::sin(p.WalkYaw);
        return Vec{p.X,0,p.Z}+Vec{sign*(c*d.x*p.Hand+s*d.z),d.y,sign*(c*d.z-s*d.x*p.Hand)}*p.Scale();
    };
    Pose pose;
    pose.Sample(rig,p);
    const auto gaze=lens.Performance(float(tick));
    pose.bone[3]=gaze.Orientation();
    PlayerFocus::SeatHead(pose,gaze.Brace);
    Check(visible(world(pose.joint[3]+pose.bone[3].up*.16f)) &&
          visible(world(pose.joint[3]+pose.bone[3].front*.11f)),"wide contact keeps the head in frame");
    for (int i=13;i<=15;++i)
        Check(visible(world(pose.joint[i])),"wide contact includes the hitting arm");
    const Vec centre=pose.StringCentre();
    for (int i=0;i<16;++i)
    {
        const float angle=Pi*i/8.f;
        const Vec rim=centre+pose.bone[16].up*(.189f*std::cos(angle))+
                             pose.bone[16].right*(.147f*std::sin(angle));
        Check(visible(world(rim)),"wide contact includes the full rim");
    }
    const Vec ball{m.Ball.X,m.Ball.Y,m.Ball.Z};
    if (m.Visible && (world(centre)-ball).Length()<.39f)
        Check(visible(ball+up*.034f) && visible(ball-up*.034f),"wide contact includes the ball");
    float previous=90.f;
    for (float z:{ReplayLens::MinZoom,.66f,.78f,.9f,1.f,1.48f,2.4f})
    {
        const auto view=lens.Compose(float(tick),p.Scale(),false,z);
        Check(view.Eye.y==frame.Eye.y && view.Fov/z<previous,"a continuous zoom from one camera height");
        previous=view.Fov/z;
    }
}

void CheckPlayerLens(const Rig& rig)
{
    CheckNeckExtension();
    CheckNeckMuscle();
    CheckVolleyRelease();
    CheckGuideApproach();
    Session match;
    match.MotionRig=&rig;
    match.HasCourtside=match.AutoReplays=true;
    match.Openings=false;
    match.Options.Values[Preferences::Highlights]=3;
    Controls open;
    open.Solana=true;
    match.Update(open,0);
    for (int i=0;i<6000 && !match.Highlight.Active();++i) match.Update({},Session::Step);
    const int reply=match.PlayerContact(),who=match.CameraPlayer();
    auto& tape=match.History;
    const int winner=tape.FinalContact();
    CheckUpperGrip(rig,tape);
    Check(match.AtPlayer() && who==1 && reply>=24 && winner>=reply+61 && tape.Recorded(reply).Note.Hitter==who,
          "the first Solana exchange holds for the shot before the winner");
    const auto parked=match.Game.Clock;
    Check(parked>=.79f && parked<.81f && match.ReactionSide()<0,
          "the live winner stays on screen before the replay");
    // Verify the on-air insert and the peak of the next shot, including
    // their independent impact events. This is real match playback.
    auto air=match;
    int first=0,second=0;
    for (int i=0;i<1100 && air.Highlight.Active();++i)
    {
        const auto cue=air.Update({},Session::Step);
        Check(!cue.Contact && !cue.ImpactPulse && air.Game.Clock==parked,"no live time or rumble on the insert");
        if (!cue.ReplayHit) continue;
        if (air.AtPlayer())
        {
            Check(air.CameraPlayer()==who && air.Highlight.Seconds()==0,"clean reply contact on the face camera");
            ++first;
        }
        else
        {
            Check(air.CameraPlayer()!=who && air.Highlight.AtStrings(),"cut on to the winner at the strings");
            ++second;
        }
    }
    Check(first==1 && second==1 && !air.History.Active(),"return to play with each hit heard once");
    const auto winnerSide=air.Game.LastWinner;
    int reactionFrames=0;
    while (reactionFrames<300 && air.ReactionSide()==winnerSide)
    {
        ++reactionFrames;
        air.Update({},Session::Step);
    }
    Check(reactionFrames>=144 && reactionFrames<=162,
          "show the winner releasing tension for the remainder of the two-second restart");
    // Keep the bounce on screen for a tight line call. A clean
    // return winner deserves the same time on the winner's face as
    // the long rally, even though there is no lead-in stroke to cut to.
    for (int k=0;k<3200 && !air.Highlight.Active();++k) air.Update({},Session::Step);
    const auto& nextPoint=air.Game;
    Check(air.Highlight.Active() && nextPoint.Hits==2 && nextPoint.LastWinner!=winnerSide &&
          !air.AtPlayer() && nextPoint.Clock>=.79f && nextPoint.Clock<.81f,
          "go straight to the clean return winner after the second serve routine");
    int replySound=0;
    const auto live=nextPoint.Clock;
    for (int k=0;k<1000 && air.Highlight.Active();++k)
    {
        const auto cue=air.Update({},Session::Step);
        if (cue.ReplayHit) ++replySound;
        Check(nextPoint.Clock==live,"keep live timing parked on the return");
    }
    int otherFrames=0;
    while (otherFrames<300 && air.ReactionSide()==nextPoint.LastWinner)
    {
        ++otherFrames;
        air.Update({},Session::Step);
    }
    Check(replySound==1 && otherFrames==reactionFrames && nextPoint.Points[0]==1 && nextPoint.Points[1]==1,
          "equal reaction time, one return sound and the level score");
    const auto click=[&](MenuAction action)
    {
        MenuLayout view(match,1280,720);
        const auto area=view[action];
        const auto hit=view.HitTest((area.X+area.W*.5f)*view.Scale,(area.Y+area.H*.5f)*view.Scale);
        Check(area.W && area.H && hit.Action==action,"an unobstructed replay button");
        Controls input;
        hit.Apply(input,match.Setup,true);
        match.Update(input,0);
    };
    click(MenuAction::Replay);
    Check(match.AtPlayer() && !match.Highlight.Active() && tape.Frozen() && match.PlayerContact()==reply,
          "inspect the reply at the current time");
    const auto beforeView=tape.Position();
    CheckHandButtons(match);
    tape.Lens.Move(.47f,.19f,2.f);
    const auto prior=tape.Lens;
    click(MenuAction::HandCam);
    Check(tape.Lens.Hands && tape.Lens.Zoom==1 && !tape.Lens.Orbit && beforeView==tape.Position() &&
          tape.Frozen() && match.ReplaySeek,"cut to hands on the same paused frame");
    tape.Lens.Move(-.24f,.15f,3.f);
    const auto gripZoom=tape.Lens.Zoom;
    Controls hands;
    hands.HandCam=true;
    match.Update(hands,0);
    Check(!tape.Lens.Hands && tape.Lens.Zoom==prior.Zoom && tape.Lens.Orbit==prior.Orbit &&
          tape.Lens.Tilt==prior.Tilt && tape.Position()==beforeView,"restore the custom portrait orbit");
    click(MenuAction::HandCam);
    Check(tape.Lens.Hands && tape.Lens.Zoom==gripZoom && tape.Lens.Orbit<0,"keep a separate hand orbit");
    click(MenuAction::Framing);
    Check(!tape.Lens.Hands && tape.Lens.FramesRacket() && tape.Lens.Zoom==ReplayLens::MinZoom && tape.Frozen() &&
          beforeView==tape.Position() && match.AtPlayer(),"widen the paused replay without moving the ball");
    click(MenuAction::Framing);
    Check(!tape.Lens.FramesRacket() && tape.Lens.Zoom>1.f && beforeView==tape.Position(),
          "return to the face on the same frame");
    click(MenuAction::ImpactCam);
    Check(match.Inspection.Active() && match.Studio.Subject==who,"open the reply, not the later winner");
    click(MenuAction::PlayerCam);
    Check(match.Studio.PlayerCam && !match.Studio.Director.Enabled,"change from the strings to the player");
    Controls zoom;
    zoom.Zoom=1.f;
    for (int i=0;i<5;++i) match.Update(zoom,0);
    const float chosen=match.Studio.Lens.Zoom;
    Check(chosen>1.83f && chosen<1.86f,"five steps of portrait zoom");
    CheckHandButtons(match);
    click(MenuAction::HandCam);
    click(MenuAction::NextHit);
    match.Studio.StepBy(-6);
    match.Studio.Lens.Move(.32f,.18f,1);
    const auto handZoom=match.Studio.Lens.Zoom;
    click(MenuAction::Rate);
    const float rate=match.Studio.Rate();
    const auto edition=match.Studio.Edition;
    click(MenuAction::FollowingShot);
    Check(match.Studio.PlayerCam && match.Studio.Subject!=who && match.Studio.Edition!=edition &&
          match.Inspection.Number()==match.Inspection.Count(),"follow the finish in the selected angle");
    Check(match.Studio.Lens.Hands && match.Studio.Lens.Zoom==handZoom && !match.Studio.Lens.Orbit &&
          match.Studio.Paused && match.Studio.Rate()==rate && match.Studio.Position()==match.Studio.Impact-6,
          "hold the hands 50 ms before impact on the new hitter");
    match.Update(hands,0);
    Check(!match.Studio.Lens.Hands && match.Studio.Lens.Zoom==chosen,"maintain the framing when comparing hitters");
    Controls reset;
    reset.ResetLens=true;
    match.Update(reset,0);
    Check(match.Studio.Lens.Zoom==1.f,"home restores the wider view");
    match.Studio.Lens.Move(.39f,.31f,-2);
    const auto time=match.Studio.Position();
    click(MenuAction::Framing);
    const auto& optic=match.Studio.Lens;
    Check(optic.FramesRacket() && !optic.Orbit && !optic.Tilt && time==match.Studio.Position(),
          "the racket preset restores the fitted angle after an orbit");
    click(MenuAction::Framing);
    Check(optic.Zoom>1 && match.Studio.Position()==time,"toggle between the face and racket in the viewer");
    click(MenuAction::PriorShot);
    Check(match.Studio.PlayerCam && match.Studio.Subject==who,"return to the setup shot");
    Controls leave;
    leave.ImpactCam=true;
    match.Update(leave,0);
    Check(match.AtPlayer() && tape.Frozen(),"return from strings to the close-up");
    click(MenuAction::Camera);
    Check(!match.AtPlayer() && match.Courtside,"return to the shoulder camera");
    click(MenuAction::PlayerCam);
    Check(match.AtPlayer() && match.CameraPlayer()==who,"enter the player shot with a click");
    Check(tape.SeekFrame(reply),"find previous contact");
    click(MenuAction::NextHit);
    Check(match.AtPlayer() && match.CameraPlayer()!=who && match.PlayerContact()==winner,"follow the next hitter");

    CloseUpLens lens;
    int moments=0,grips=0,previous=-1;
    std::vector<float> atContact,afterContact;
    for (int k=0;k<tape.Count();++k)
    {
        const int side=tape.Recorded(k).Note.Hitter;
        if (side<0) continue;
        Check(tape.SeekFrame(k) && match.CameraPlayer()==side,"a seek chooses the recorded player");
        const float size=tape.Recorded(k).Players[side].Scale();
        lens.Prepare(tape,k,side,rig);
        CheckContactView(lens,rig,tape.Recorded(k),side,k);
        const int begin=previous<0 ? 0 : (previous+k)/2+1;
        int end=tape.Count()-1;
        for (int i=k+1;i<tape.Count();++i)
            if (tape.Recorded(i).Note.Hitter>=0) {end=(i+k)/2;break;}
        for (int tick=begin;tick<=end;++tick)
        {
            CheckHandView(lens,rig,tape.Recorded(tick),side,tick,k);
            ++grips;
        }
        previous=k;
        CheckBillClearance(rig,tape,lens,k,side);
        CheckJawClearance(rig,tape,lens,k,side);
        for (int tick=k;tick<std::min(k+33,tape.Count()-1);++tick)
        {
            const auto before=lens.Performance(float(tick));
            const auto after=lens.Performance(float(tick+1));
            Check(std::abs(after.LidFollow-before.LidFollow)<.095f,"no single frame jump in the upper eyelid");
            if (tick>=k+10 && before.Blink<.15f)
            {
                const float opening=before.LidFollow+before.EyesY;
                Check(opening>-.035f && opening<.19f && before.Squint<.18f,
                      "the moving upper rim keeps pace with the departing ball");
            }
            Check(before.Orientation().front.Dot(after.Orientation().front)>std::cos(6.35f/120.f),
                  "combined pitch and yaw ease out of fixation without a snap");
        }
        for (int tick:{k,k+21})
        {
            if (tick>=tape.Count()) continue;
            const auto gaze=lens.Performance(float(tick));
            const auto& strike=tape.Recorded(tick);
            const auto& b=strike.Ball;
            const float error=SightError(rig,strike.Players[side],side,{b.X,b.Y,b.Z},gaze);
            if (tick==k)
            {
                Check(gaze.Blink<.015f && gaze.Squint<.216f && error<11.5f,
                      "both eyes track contact through the grip and cheek brace");
                atContact.push_back(error);
            }
            else afterContact.push_back(error);
        }
        const auto key=lens.Performance(k+.25f);
        const auto shot=lens.Compose(k+.25f,size,false);
        const auto grip=lens.HandsAt(k+.25f,size);
        Check(lens.Active() && !lens.Changed(k,side) && key.Initialized,"pre-roll the eyes for each close-up");
        for (int a=std::max(0,k-36);a<=std::min(tape.Count()-1,k+46);++a)
            CheckPlayerClearance(rig,tape.Recorded(a).Players[side],lens.Performance(float(a)));
        for (int n=-21;n<=29;++n)
        {
            const auto now=lens.Compose(float(k+n),size,true);
            const auto next=lens.Compose(float(k+n)+.5f,size,true);
            const auto ray=now.Eye-now.Focus;
            const float height=ray.Length()*std::tan(now.Fov*Pi/360.f)*9.f/16.f*2.f;
            Check(now.Eye.y==next.Eye.y,"pan from a steady support");
            if (k==winner && n==0)
                Check(now.Eye.y>1.4f,"watch the winning high ball from the stands");
            Check(height>.39f && height<.68f && ray.Length()>4.9f && (now.Eye-next.Eye).Length()<.065f,
                  "smooth long lens and stable headroom across the drive");
            ++moments;
        }
        lens.Clear();
        Check(!lens.Active() && lens.Changed(k,side),"discard camera state on cut");
        lens.Prepare(tape,k,side,rig);
        const auto same=lens.Performance(k+.25f);
        Check((grip.Eye-lens.HandsAt(k+.25f,size).Eye).Length()<.00001f,"same grip angle on a fractional seek");
        Check((shot.Eye-lens.Compose(k+.25f,size,false).Eye).Length()<.00001f && same.Yaw==key.Yaw &&
              same.Actions.Weights==key.Actions.Weights && same.Blink==key.Blink,"repeatable after scrubbing");
    }
    click(MenuAction::PlayerCam);
    Check(!match.AtPlayer() && tape.Frozen(),"leave the facial shot without advancing time");
    Check(grips==tape.Count(),"check each replay frame exactly once");
    match.Update(hands,0);
    Check(!match.AtPlayer() && !tape.Lens.Hands,"H stays local to manual close-ups");
    click(MenuAction::Replay);
    Check(!tape.Active() && !match.AtPlayer() && match.Game.Clock==parked,"back to the parked score");
    for (int id:{0,7})
    {
        lens.Clear();
        Session desk;
        desk.MotionRig=&rig;
        desk.Game.Players[0]=Player::Select(id);
        desk.Game.Players[1]=Player::Select(id==0?7:0);
        desk.Setup.Cursor=0;
        Controls view;
        view.Studio=true;
        desk.Update(view,0);
        Controls tight;
        tight.PlayerCam=true;
        desk.Update(tight,0);
        desk.Update(hands,0);
        Check(desk.Studio.PlayerCam && desk.Studio.Lens.Hands,"open the hand camera in solo practice");
        desk.Studio.Contact();
        desk.Studio.StepBy(3);
        for (int n=0;n<StrokeStudio::Count;++n)
        {
            auto& shot=desk.Studio;
            Check(shot.Lens.Hands && shot.Paused && shot.Position()==shot.Impact+3,
                  "solo studies compare the same frame past contact");
            Check(shot.Measured() && shot.PlayerCam && shot.Index==n && shot.Identity()==id &&
                  lens.Changed(shot.Impact,shot.Subject,shot.Edition),"new face track for every study");
            lens.Study(shot,rig);
            CheckContactView(lens,rig,shot.Snapshot(shot.Impact),shot.Subject,shot.Impact);
            const int contact=shot.Impact;
            const auto before=shot.Measure(contact-1).Handle;
            const auto after=shot.Measure(contact+1).Handle;
            const float speed=(after-before).Length()*(.5f*RacketTrack::Hz*3.6f);
            Check(speed>0 && std::abs(speed-shot.HandleSpeed(contact))<.001f,
                  "hand speed is in court km/h, independent of playback rate");
            for (int i=0;i<=shot.End();++i)
            {
                CheckHandView(lens,rig,shot.Snapshot(i),shot.Subject,i,contact);
                ++grips;
            }
            const bool serve=shot.Reply().Players[shot.Subject].Motion==0;
            int toss=0,blocked=0;
            for (int tick=0;tick<=shot.End();tick+=3)
            {
                shot.Clock=float(tick);
                const auto eyes=lens.Performance(shot.Clock);
                const auto measured=shot.Performance();
                Check(std::abs(eyes.Yaw-measured.Yaw)<.0001f &&
                      std::abs(eyes.Blink-measured.Blink)<.0001f,"same eyes in the studio and tight lens");
                const float scale=shot.Reply().Players[shot.Subject].Scale();
                const auto frame=lens.Compose(shot.Clock,scale,false);
                const auto detail=lens.Compose(shot.Clock,scale,false,2.84f);
                const float lift=(detail.Focus.y-frame.Focus.y)/scale;
                Check(lift>.04f && lift<.075f && detail.Eye.y==frame.Eye.y,
                      "zoom towards the eyes without moving the tripod");
                Check(frame.Fov>5 && frame.Fov<17 && frame.Eye.y>=.52f && frame.Eye.y<=2.74f &&
                      frame.Eye.y==lens.Compose(float(shot.Impact),1.f,false).Eye.y,
                      "fixed lens height on toss and low volley");
                if (serve && tick>=shot.Impact-100 && tick<=shot.Impact-24)
                {
                    const auto& p=shot.Snapshot(tick).Players[shot.Subject];
                    if (TossHidden(rig,p,eyes,frame)) ++blocked;
                    ++toss;
                }
            }
            if (serve) Check(toss>=20 && blocked*4<toss,"clear line of sight through the serve toss");
            shot.Clock=shot.Impact+3.f;
            Controls next;
            next.Row=1;
            desk.Update(next,0);
        }
        Controls compare;
        compare.SwitchPlayer=true;
        desk.Update(compare,0);
        desk.Update(tight,0);
        Check(desk.Comparing() && !desk.Studio.PlayerCam,"paired pictures keep the shared camera");
    }
    std::printf("Hand camera passed at %d replay and studio frames\n",grips);
    const auto middle=[](std::vector<float>& values)
    {
        Check(!values.empty(),"measured player sight lines");
        std::sort(values.begin(),values.end());
        return values[values.size()/2];
    };
    const float hit=middle(atContact),flight=middle(afterContact);
    Check(hit<5.f && flight<5.f,"fixation and release track the ball on the opening point");
    std::printf("Gaze over %zu contacts: %.2f deg on the ball and %.2f deg after 175 ms\n",
                atContact.size(),hit,flight);
    std::printf("Player replay passed at %d times on the recorded point\n",moments);
}
