#pragma once

// Check the final pose independently of the swing solver. Use a
// tapered volume for the shorts and sample all the way around the
// frame, including the part of the hoop nearest the handle.
struct SwingRoomTest
{
    float Wrist=1,Grip=1,Hoop=1;

    SwingRoomTest(const Pose& pose,const Player& p)
    {
        const BodyPose body(pose,p);
        const auto& head=pose.bone[16];
        const auto& base=pose.joint[15];
        for (int leg:{4,7})
        {
            const Vec hip=pose.joint[leg];
            const Vec axis=pose.joint[leg+1]-hip;
            const auto gap=[&](Vec point,float r)
            {
                const Vec d=point-hip;
                const float at=std::clamp(d.Dot(axis)/axis.Dot(axis),-.035f,1.f);
                const float cloth=.106f-.042f*Ease(.218f,.314f,at*.44f);
                return (d-axis*at).Length()-cloth-r;
            };
            Wrist=std::min(Wrist,gap(body.Parts[15].Origin,.046f));
            if (p.TwoHands()) Wrist=std::min(Wrist,gap(body.Parts[12].Origin,.045f));
            Grip=std::min(Grip,gap(base,.051f));
            for (float h:{RacketGeometry::Butt,.038f,.088f,.139f,.196f,.256f,.314f})
                Grip=std::min(Grip,gap(base+head.up*h,.021f));
            if ((base-hip).Length()>1.4f) continue;
            for (int j=0;j<32;++j)
            {
                const float a=j*(2*Pi/32);
                const Vec rim=pose.StringCentre()+head.up*(RacketGeometry::HalfLength*std::cos(a))
                    +head.right*(RacketGeometry::HalfWidth*std::sin(a));
                Hoop=std::min(Hoop,gap(rim,RacketGeometry::Rim));
            }
        }
    }

    static void CheckPath()
    {
        for (float side:{-1.f,1.f})
        {
            const Vec hip{.095f*side,.89f,0},leg{.17f*side,-.35f,.2f};
            const Vec hand=hip+leg*.29f+Vec{.088f*side,0,0};
            const Vec shaft{0,-1,0};
            const LegClearance zone(hip,hip+leg,side);
            const Vec shift=zone.Racket(hand,shaft,-.08f,1.f);
            Check(shift.x*side>.05f && shift.y>0 &&
                  std::abs(shift.Dot(leg))<.00001f,"draw around the loaded leg");
            Check(zone.Racket(hand,shaft,0,1.f)==Vec{} && zone.Racket(hand,shaft,.5f,1.f)==Vec{},
                  "preserve the exact contact and the recovered ready position");
            Check(zone.FreeHand(hand,hand+shaft*.08f)==Vec{},"never split a locked two-hander");
            // Use a nearly vertical racket beside a bent knee. At 120 Hz
            // a late block must unwind the detour over the whole approach.
            Vec prior=zone.Racket(hand,shaft,-.1f,.23f);
            Check(prior.Length()>.9f*shift.Length(),"make space before the block");
            for (int tick=-11;tick<=0;++tick)
            {
                const Vec at=zone.Racket(hand,shaft,tick/120.f,.23f);
                Check((at-prior).Length()<.032f && at.Length()<=prior.Length(),
                      "return the hand gradually to a jammed contact");
                prior=at;
            }
            Check(prior==Vec{},"late block keeps exact contact");
        }
    }
};
