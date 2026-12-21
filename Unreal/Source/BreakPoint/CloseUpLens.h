#pragma once
#include "CourtsideLens.h"
#include "Review.h"
#include "PlayerFocus.h"

namespace Harbour
{
// A long lens on a stationary support. Choose a sightline once, using the
// recorded sweep of both arms and the hoop, then keep that side of play.
// All positions are in metres. No camera state is integrated on a seek.
class CloseUpLens
{
    struct Sample
    {
        PlayerFocus Gaze;
        Vec Face,Aim;
    };
    std::vector<Sample> Frames;
    Vec Axis{},Station{};
    int Contact=-1,Subject=-1,Start{};
    unsigned Edition=0;
    static constexpr float Throw=5.86f;

    static Vec Direction(const Player& p,int end,Vec d)
    {
        const float c=std::cos(p.WalkYaw),s=std::sin(p.WalkYaw);
        const float sign=end?-1.f:1.f;
        return {sign*(c*d.x*p.Hand+s*d.z),d.y,sign*(c*d.z-s*d.x*p.Hand)};
    }
    // Minimise obstruction at the eyes and mouth, not just at the
    // centre of the skull. Ignore a segment behind the sight plane.
    static float Cover(Vec a,Vec b,Vec axis,float radius)
    {
        const float from=a.Dot(axis),to=b.Dot(axis);
        if (std::max(from,to)<-.02f) return 0;
        const Vec u=a-axis*from;
        const Vec v=b-axis*to-u;
        const float t=std::clamp(-u.Dot(v)/std::max(1.e-6f,v.Dot(v)),0.f,1.f);
        const float gap=(u+v*t).Length();
        return Ease(-.03f,.043f,from+(to-from)*t)*(1-Ease(radius,radius+.118f,gap));
    }

    static Vec Mount(Vec mark,Vec axis)
    {
        Vec seat=mark+axis*Throw;
        const bool across=mark.z*seat.z<0;
        seat.y=std::clamp(seat.y,across ? 1.39f : .52f,2.74f);
        return seat;
    }

    static float Cost(const Player& p,const Pose& pose,int who,Vec axis)
    {
        const auto& head=pose.bone[3];
        const auto front=Direction(p,who,head.front);
        const Vec eye=pose.joint[3]+head.front*.096f;
        const auto d=[&](Vec q){return Direction(p,who,q-eye);};
        const Vec mouth=Direction(p,who,head.up*.06f);
        const auto block=[&](Vec a,Vec b,float r)
        {
            return Cover(a,b,axis,r)+.75f*Cover(a+mouth,b+mouth,axis,r);
        };
        const float facing=front.Dot(axis);
        // A brim hides the eyes when viewed from above the player's
        // brow line. Judge that angle in the moving skull frame, not
        // against the horizon. An uncovered face has more room to tilt.
        const bool visor=p.Description().Hair==Haircut::Cap;
        const float slope=Direction(p,who,head.up).Dot(axis);
        const float pitch=std::atan2(slope,std::max(.18f,facing));
        float covered=visor ? 1.92f*Ease(.254f,.453f,pitch) : .38f*Ease(.235f,.682f,pitch);
        if (visor && p.Motion!=0 && !p.Overhead)
        {
            // The bill curves down at the sides. Protect the eye
            // nearest the lower edge as well as the bridge of the nose.
            const float side=Direction(p,who,head.right).Dot(axis);
            const float lateral=std::abs(side)/std::max(.15f,std::hypot(side,facing));
            covered=3.4f*Ease(.291f,.431f,slope+lateral*(.065f+.125f*lateral));
        }
        float score=covered+4.93f*std::max(0.f,.724f-facing)+std::abs(.939f-facing);
        for (int i:{10,13})
        {
            const auto& j=pose.joint;
            score+=.95f*block(d(j[i]),d(j[i+1]),.083f);
            score+=block(d(j[i+1]),d(j[i+2]),.057f);
        }
        const Vec centre=d(pose.StringCentre());
        score+=1.17f*block(d(pose.joint[15]),centre,.046f)+1.47f*block(centre,centre,.138f);
        return score;
    }

    float Cursor(float tick) const
    {
        return std::clamp(tick-Start,0.f,float(Frames.size()-1));
    }
public:
    bool Active() const {return Contact>=0;}
    void Clear() {Contact=Subject=-1;}
    bool Changed(int tick,int who,unsigned edition=0) const
    {
        return tick!=Contact || who!=Subject || edition!=Edition;
    }
    void Prepare(const ReviewBuffer& tape,int tick,int who,const Rig& rig)
    {
        // Cut halfway to the neighbouring contacts. Give the gaze
        // time to settle before the first visible picture.
        int first=0,end=tape.Count()-1;
        for (int i=tick-1;i>=0;--i)
            if (tape.Recorded(i).Note.Hitter>=0) {first=(i+tick)/2;break;}
        for (int i=tick+1;i<tape.Count();++i)
            if (tape.Recorded(i).Note.Hitter>=0) {end=(i+tick+1)/2;break;}
        Record(tick,who,rig,first,end,0,[&](int i)->const Moment&{return tape.Recorded(i);});
    }
    template<class Studio>
    void Study(const Studio& view,const Rig& rig)
    {
        Record(view.Impact,view.Subject,rig,0,view.End(),view.Edition,
               [&](int i)->const Moment&{return view.Snapshot(i);});
    }
private:
    template<class Read>
    void Record(int tick,int who,const Rig& rig,int first,int end,unsigned edition,Read read)
    {
        Contact=tick;
        Subject=who;
        Start=first;
        Edition=edition;
        Frames.clear();
        Frames.reserve(end-Start+1);
        // Allow a low courtside mount below a visor and a raised seat
        // looking across the follow-through. Pick one for the entire hit.
        constexpr int lateral=19;
        constexpr float pitches[]={-.216f,-.151f,-.087f,-.031f,.042f,.117f,.192f};
        constexpr int count=lateral*int(std::size(pitches));
        float scores[count]{};
        Vec axes[count];
        const auto& strike=read(tick).Players[who];
        const bool high=strike.Motion==0 || strike.Overhead;
        const bool cap=strike.Description().Hair==Haircut::Cap;
        // A fast wrap across the face is best seen over the upper
        // arm. A two-handed strike leaves space below the brow.
        const bool wrap=!cap && strike.Motion==1 && !strike.Volley && !strike.Slice;
        const float ideal=high ? .083f : cap ? -.116f : wrap ? .062f : -.074f;
        for (int j=0;j<count;++j)
        {
            const float yaw=(j%lateral-lateral/2)*.123f;
            const float height=pitches[j/lateral];
            axes[j]=Direction(strike,who,{std::sin(yaw),height,std::cos(yaw)}).Unit();
            scores[j]=1.17f*std::abs(std::abs(yaw)-.51f)+
                (high ? 16.f : wrap ? 27.f : 9.f)*std::abs(height-ideal);
        }

        PlayerFocus gaze;
        for (int i=std::max(0,Start-47);i<=end;++i)
        {
            const auto& frame=read(i);
            const auto& p=frame.Players[who];
            const auto& ball=frame.Ball;
            Pose pose;
            pose.Sample(rig,p);
            gaze.Track(p,pose,{ball.X,ball.Y,ball.Z},frame.Visible,who==1,false,i/120.f,1.f/120.f);
            if (i<Start) continue;
            PlayerFocus::SeatHead(pose,gaze.Brace);
            const Vec face=pose.joint[3]+pose.bone[3].front*.076f;
            const Vec world=Vec{p.X,0,p.Z}+Direction(p,who,face)*p.Scale();
            Frames.push_back({gaze,world,{}});
            const bool serve=strike.Motion==0;
            const int relative=i-tick;
            if (relative>=(serve ? -117 : -24) && relative<=(serve ? 45 : 31) && relative%3==0)
            {
                // The non-hitting arm can mask the eyes for the entire
                // toss. Judge the raised arm and the landing from the
                // same seat as contact, keeping the strike most important.
                const float weight=relative< -81 ? .217f : relative< -24 ? .395f :
                    relative>31 ? .215f : 1.f-.65f*Ease(8,33,float(std::abs(relative)));
                for (int j=0;j<count;++j)
                {
                    // A low mount can reach the court before reaching
                    // the requested angle. Score the available sightline.
                    const Vec axis=cap && !high ? (Mount(world,axes[j])-world).Unit() : axes[j];
                    scores[j]+=weight*Cost(p,pose,who,axis);
                }
            }
        }
        Axis=axes[std::min_element(scores,scores+count)-scores];
        const auto mark=Frames[tick-Start].Face;
        Station=Mount(mark,Axis);
        // A symmetrical filter in court time lets a nod, a step and the
        // instant of impact move inside the frame without a chasing pan.
        for (int i=0;i<int(Frames.size());++i)
        {
            Vec sum{};
            for (int k=-9;k<=9;++k)
                sum=sum+Frames[std::clamp(i+k,0,int(Frames.size()-1))].Face*float(10-std::abs(k));
            Vec offset=sum*.01f-Frames[i].Face;
            Frames[i].Aim=Frames[i].Face+offset*std::min(1.f,.033f/std::max(.001f,offset.Length()));
        }
        FitContact(read(tick),rig);
    }

    // Fit an upper-body shot on the contact frame once. Following the
    // ball for the whole swing would pull the camera off the player on
    // the very next tick. Keep a fixed focal length relative to the face.
    Vec ContactPan{};
    float ContactFov{};
    void FitContact(const Moment& moment,const Rig& rig)
    {
        const auto& p=moment.Players[Subject];
        const float scale=p.Scale();
        const auto tight=Compose(float(Contact),scale,false);
        Pose pose;
        pose.Sample(rig,p);
        const auto world=[&](Vec v){return Vec{p.X,0,p.Z}+Direction(p,Subject,v)*scale;};
        const auto& j=pose.joint;
        const Vec strings=world(pose.StringCentre());
        const Vec ball{moment.Ball.X,moment.Ball.Y,moment.Ball.Z};
        const bool struck=moment.Visible && (ball-strings).Length()<.39f;
        struct Mark { Vec Centre; float Radius; };
        const Mark marks[]={
            {Frames[Contact-Start].Face,.194f*scale},
            {world(j[1]),.137f*scale},{world(j[10]),.108f*scale},
            {world(j[13]),.108f*scale},{world(j[14]),.084f*scale},
            {world(j[15]),.109f*scale},
            {strings,(RacketGeometry::HalfLength+RacketGeometry::Rim)*scale},
            {struck ? ball : strings,.044f}
        };
        Vec target=tight.Focus;
        for (int pass=0;pass<2;++pass)
        {
            const Vec axis=(target-tight.Eye).Unit();
            const Vec across=Vec{0,1,0}.Cross(axis).Unit();
            const Vec up=axis.Cross(across);
            float left=1,right=-1,bottom=1,top=-1;
            for (const auto& mark:marks)
            {
                const Vec v=mark.Centre-tight.Eye;
                const float depth=std::max(1.f,v.Dot(axis));
                const float x=v.Dot(across)/depth,y=v.Dot(up)/depth;
                const float r=mark.Radius/(depth-mark.Radius);
                left=std::min(left,x-r); right=std::max(right,x+r);
                bottom=std::min(bottom,y-r); top=std::max(top,y+r);
            }
            const float distance=(target-tight.Eye).Length();
            target=target+(across*(left+right)+up*(bottom+top))*(.5f*distance);
            const float width=std::max(right-left,(top-bottom)*(16.f/9.f));
            ContactFov=360.f/Pi*std::atan(.55f*width);
        }
        ContactPan=target-tight.Focus;
    }

public:
    PlayerFocus Performance(float tick) const
    {
        const float at=Cursor(tick);
        const int i=int(at);
        return PlayerFocus::Blend(Frames[i].Gaze,Frames[std::min(i+1,int(Frames.size()-1))].Gaze,at-i);
    }
    CourtsideLens Compose(float tick,float scale,bool automatic,float zoom=1.f,bool controls=false) const
    {
        const float at=Cursor(tick);
        const int i=int(at);
        Vec target=Mix(Frames[i].Aim,Frames[std::min(i+1,int(Frames.size()-1))].Aim,at-i);
        const float time=(tick-Contact)/120.f;
        const float settle=Ease(-.236f,.287f,time);
        const float pad=automatic ? 0.f : .047f;
        const float span=(.282f-.037f*settle+pad)*scale;
        // On a wider shot the shoulders and the arm need the lower
        // half of the frame. As the viewer zooms in, centre on the
        // eyes and mouth and leave space above the cap on the toss.
        const float tight=automatic ? 0.f : Ease(1.04f,2.19f,zoom);
        const Vec face=Mix(Frames[i].Face,Frames[std::min(i+1,int(Frames.size()-1))].Face,at-i);
        target=Mix(target,face,.43f*tight);
        target.y-=(.071f+.3f*pad-.057f*tight)*scale;
        const auto delta=Station-target;
        // On very wide runs, let the camera travel part of the way.
        const Vec ray=Mix(Axis,delta.Unit(),.68f).Unit();
        Vec eye=target+ray*std::clamp(delta.Length(),Throw-.77f,Throw+.77f);
        // Tilt to cover the knee bend. The tripod stays at its set
        // height through the reach and the drive up from a low ball.
        eye.y=Station.y;
        float fov=360.f/Pi*std::atan((16.f/9.f)*span/(eye-target).Length());
        // Keep the normal and tight settings head-led. The last turns
        // of the wheel open the shot to both the face and the string bed.
        if (!automatic && zoom<.96f)
        {
            const float wide=1-Ease(ReplayLens::MinZoom,.96f,zoom);
            const float high=Ease(.035f,.24f,ContactPan.y);
            const float hold=1-Ease(.108f-.064f*high,.48f-.20f*high,std::abs(time));
            const Vec centre{0,-.156f*scale,0};
            target=target+Mix(centre,ContactPan,hold)*wide;
            // With the timeline and button strips on, reserve the
            // outside sixth of the picture. F5 returns the full frame.
            const float fitted=std::max(fov,ContactFov*ReplayLens::MinZoom);
            fov+=wide*((controls ? 1.34f : 1.f)*fitted-fov);
        }
        return {eye,target,fov};
    }
};
}
