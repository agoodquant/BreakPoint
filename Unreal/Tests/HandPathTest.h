#pragma once

// An independent check against the body inside the kit. Include the
// approach to contact, when the forearm passes close to the shirt and
// a perfect reading of the final racket position alone can miss a clip.
struct HandPathTest
{
    static float Clearance(const Pose& pose,Vec hand,float width)
    {
        const auto& hip=pose.bone[0];
        const auto& torso=pose.bone[1];
        float minimum=10.f;
        for (int ring=0;ring<10;++ring)
        {
            const float h=ring*.058f;
            const float s=Ease(.003f,.366f,h);
            const Vec up=Mix(hip.up,torso.up,s).Unit();
            const Vec side=Mix(hip.right,torso.right,s).Unit();
            const Vec front=side.Cross(up).Unit();
            const Vec center=Mix(pose.joint[0]+hip.up*h,pose.joint[1]+torso.up*(h-.22f),s);
            const Vec d=hand-center-front*.004f;
            const float waist=1-Ease(.005f,.15f,h),ribs=Ease(.102f,.399f,h),neck=Ease(.415f,.562f,h);
            const float x=d.Dot(up.Cross(front))/(width*(.172f+.033f*ribs+.031f*waist-.032f*neck)+.043f);
            const float y=d.Dot(up)/.12f;
            const float z=d.Dot(front)/(.16f+.026f*ribs+.029f*waist-.044f*neck);
            minimum=std::min(minimum,x*x+y*y+z*z);
        }
        return std::sqrt(minimum);
    }
    static void Run(const Rig& rig)
    {
        int samples=0,close=0;
        float lowest=10,attack=10;
        for (int surface=0;surface<3;++surface)
        for (int variation:{2,7,12,14,18,19,20,21,24,33,34,36,47,77,82,84,130,231,407})
        {
            Session play;
            play.MotionRig=&rig;
            play.Openings=false;
            MatchPilot::Select(play,surface,variation);
            Controls start;
            start.Accept=true;
            play.Update(start,0);
            for (int i=0;i<2600;++i)
            {
                const auto cue=play.Update(MatchPilot::Play(play.Game,variation),Session::Step);
                for (const auto& p:play.Game.Players)
                {
                    if (p.Motion<=0 || p.SwingTime<-.166f || p.SwingTime>.152f ||
                        p.Overhead || p.Volley || p.Slice || p.SingleDrive()) continue;
                    Pose pose;
                    pose.Sample(rig,p);
                    BodyPose body(pose,p);
                    for (int slot:{15,12})
                    {
                        if (slot==12 && !p.TwoHands()) continue;
                        const Vec hand=Mix(body.Parts[slot].Origin,pose.joint[slot],.682f);
                        const float gap=Clearance(pose,hand,p.Description().Width);
                        ++samples;
                        close+=gap<.78f;
                        lowest=std::min(lowest,gap);
                        if (!surface && variation==82 && p.Motion==2 && std::abs(p.Z)<9.f)
                            attack=std::min(attack,gap);
                    }
                }
                if (cue.Point) break;
            }
        }
        std::printf("Grasp %d samples, %d deep overlaps, closest %.2f, approach drive %.2f\n",
                    samples,close,lowest,attack);
        Check(samples>15000 && close*4000<samples && lowest>.70f && attack>1.f && attack<5.f,
              "keep the hands in front through the short ball and clear of the waist on rushed swings");
    }
};
