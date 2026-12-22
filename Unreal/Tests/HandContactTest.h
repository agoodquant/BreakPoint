#pragma once
#include "FreeFingersTest.h"

// This check also runs on a checkout without the local MetaHuman data.
void CheckHandMotion()
{
    const Vec open{.16f,.02f,0},fist{.056f,.018f,.058f};
    const Vec outside{1,0,0},inside{-1,0,0};
    for (int step=0;step<=40;++step)
    {
        const FingerArc arc(step/40.f);
        Vec p,n;
        arc.Sample(open,fist,outside,inside,p,n);
        Check((p-arc.Point(open,fist)).Length()<1.e-6f,"cradle and skin agree through the curl");
        Check(n.Length()>.70f,"a fingertip retains its facing through half curl");
        if (step==0) Check(p==open && n==outside,"preserve the authored open palm");
        if (step==40) Check(p==fist && n==inside,"preserve the authored grip");
        if (step==20)
            Check((p-Mix(open,fist,.5f)).Length()>.026f,"the pad curls outside the chord");
    }
    // On release the middle of the thumb moves with the tip. Bending
    // just the pad can fold the skin even if both ends clear the tape.
    GripPose hand;
    hand.Curl=FingerArc(1);
    hand.Spread=1;
    const Vec knuckle{.045f,.051f,.047f},pad{.053f,.035f,.062f};
    Vec middle=knuckle,tip=pad,baseNormal=outside,tipNormal=outside;
    hand.Apply({.060f,.059f,.047f},middle,baseNormal);
    hand.Apply({.090f,.065f,.061f},tip,tipNormal);
    Check(middle.x<knuckle.x-.01f && tip.x<pad.x-.02f &&
          std::abs((middle-tip).Length()-(knuckle-pad).Length())<.00001f,
          "the thumb unhooks as a single link");
    Check(baseNormal.z>.5f && tipNormal.Dot(baseNormal)>.999f,
          "carry the pad highlights through release");
    WristMount mount;
    mount.Fitted=true;
    Vec prior{};
    for (int i=-25;i<=25;++i)
    {
        const auto turn=Frame::Torso(Pi+i*.005f);
        WristTurn wrist;
        wrist.Set(mount,Frame{},turn);
        Vec p{.031f,0,0},n{1,0,0};
        wrist.Roll(.5f,p,n);
        Check((p-turn.right*.031f).Length()<.00001f,"seat the heel on the turning palm");
        if (i>-25) Check((p-prior).Length()<.0002f,"no wrist flip across half a turn");
        prior=p;
    }
}

// Measure the outer surface at the actual ball position, independently
// of the target used to seat the wrist. Include both court orientations.
void CheckTossGrip(const Rig& rig)
{
    CheckHandMotion();
    CheckBalanceHand();
    int players=0,held=0,flight=0;
    float closest=1.f,farthest=0.f,change=0.f;
    for (int id=0;id<TourSize;++id)
    {
        const Player athlete=Player::Select(id);
        const std::string path=std::string("Saved/Players/")+athlete.Description().Slot+".skin";
        std::ifstream stream(LocalFile(path.c_str()),std::ios::binary);
        if (!stream) continue;
        std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(stream),{});
        BodyMesh skin;
        Check(skin.Load({bytes.data(),bytes.size()},athlete.Scale()) && skin.Toss.Fitted,
              "fit the hand to the regulation ball");
        ++players;
        CheckFingerBinding(skin,bytes);
        std::vector<BodyVertex> fingers;
        for (const auto& v:skin.Vertices)
        {
            if (v.Segment!=11 && v.Segment!=14) continue;
            const auto& mount=skin.Mount[v.Segment==14];
            Check(mount.Fitted && (mount.Palm.Apply(v.NormalA)-v.NormalB).Length()<.001f,
                  "match the athlete's own wrist axes on both sides");
            if (v.Segment==11 && v.Weight>0.f) fingers.push_back(v);
        }
        PalmLight light;
        light.Bind(fingers);
        std::vector<Vec> surface(fingers.size());
        for (int end:{0,1})
        {
            Rally game;
            game.Local=true;
            game.FirstServer=end;
            game.Players[end]=athlete;
            game.ResetPoint();
            game.SettleServe();
            Vec previous{},step{};
            for (int i=0;i<200 && (game.State==Phase::Ready || game.Toss()<.33f);++i)
            {
                auto& p=game.Players[end];
                BodyPose::Record(rig,p);
                Pose pose;
                pose.Sample(rig,p);
                BodyPose body(pose,p);
                skin.SettleFingertips(pose,p,body);
                const Vec wrist=body.Parts[12].Origin;
                if (i>1 && p.Routine.Active()) change=std::max(change,(wrist-previous-step).Length());
                step=wrist-previous;
                previous=wrist;
                const auto& b=game.ball;
                const float side=end ? -1.f : 1.f;
                const Vec centre{(b.X-p.X)*side*p.Hand,b.Y,(b.Z-p.Z)*side};
                float gap=2.f;
                Vec pad{},facing{};
                for (int k=0;k<int(fingers.size());++k)
                {
                    Vec normal;
                    auto& point=surface[k];
                    fingers[k].Sample(body,point,normal);
                    const float distance=(point*p.Scale()-centre).Length()-BallMotion::Radius;
                    if (distance<gap) { gap=distance; pad=point; facing=normal; }
                }
                light.Measure(centre*(1.f/p.Scale()),p.Scale(),[&](int k){return surface[k];});
                if (gap>.065f)
                    Check(!light.Active && light.Shade(.18f,pad,facing)==.18f,
                          "restore the hand and felt lighting on release");
                closest=std::min(closest,gap);
                if (p.Routine.Flying() || (game.State==Phase::Toss && game.Toss()>ServePath::Release))
                    ++flight;
                else
                {
                    int near=0;
                    for (Vec site:light.Pads)
                    {
                        const float radius=site.Length()*p.Scale();
                        Check(radius==0.f || (radius>.040f && radius<.096f),
                              "each fitted light sample stays outside the ball");
                        if (radius>.04f && radius<.065f) ++near;
                    }
                    Check(light.Active && near>=3 && light.Shade(.1f,pad,facing)>.26f,
                          "the held ball and the fingers cast shadows on one another");
                    farthest=std::max(farthest,gap);
                    ++held;
                }
                game.SecondPressed=true;
                game.Step(Dt,0,0,true,Stroke::Drive);
            }
        }
    }
    if (!players) return;
    std::printf("Toss grip %d athletes, %d held, %d free, air gap %.3f to %.3f mm, bounce change %.2f mm\n",
                players,held,flight,1000*closest,1000*farthest,1000*change);
    Check(held>100*players && flight>100*players,"measure push, rebound, catch, lift and release");
    Check(closest>-.0005f && farthest<.001f,"the fitted fingers meet the ball without passing through it");
    Check(change<.013f,"smooth change of direction as the wrist turns over");
}
