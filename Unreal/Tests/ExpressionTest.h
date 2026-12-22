#pragma once
#include "ImpactReactionTest.h"

void CheckLipLight()
{
    MouthLight mouth{};
    const auto sample=[&](float halfGap)
    {
        for (int i=0;i<MouthLight::Columns;++i)
        {
            const float side=(i-MouthLight::Columns/2)*.25f;
            const float gap=halfGap*(1-.25f*side*side);
            mouth.Top[i]={10.75f,side,gap};
            mouth.Bottom[i]={10.62f,side,-gap};
        }
        return mouth.Exposure({10.28f,0.f,0.f});
    };
    const float closed=sample(0),rest=sample(.13f),drive=sample(.57f);
    Check(closed==0 && drive>.7f && drive<1 && rest<drive*.45f,"moving lips admit light");
    Check(mouth.Exposure({7.4f,0.f,0.f})<.22f*drive &&
          mouth.Exposure({10.28f,1.97f,0.f})<.14f*drive,"molars and corners in shadow");
    Check(mouth.Exposure({10.28f,.38f,.86f})<.3f*drive,"shadow above the lip margin");
    Check(sample(0)==closed && sample(.57f)==drive,"mouth light restores after a seek");
}

void CheckShoulderLight()
{
    Pose body{};
    body.joint[1]={0,-.49f,-.054f};
    for (int i:{10,13})
    {
        const float side=i==10 ? -1.f : 1.f;
        body.joint[i]={side*.197f,-.224f,0};
        body.joint[i+1]={side*.304f,-.48f,0};
        body.joint[i+2]={side*.257f,-.66f,.2f};
    }
    auto cheek=[](const Pose& pose,float side)
    {
        return FaceLight(pose).Cover({side*.057f,-.062f,.06f},{side*.60f,-.80f,0});
    };
    const float rest=cheek(body,1);
    Check(rest==cheek(body,-1),"even cover on both sides at rest");
    body.joint[13]={.145f,-.12f,.046f};
    body.joint[14]={.24f,-.087f,.281f};
    body.joint[15]={.096f,-.063f,.511f};
    const float turned=cheek(body,1);
    // The chest and the sky already give partial shade at rest. Test
    // the remaining light, including preservation of the far cheek.
    const float remaining=(1.f-turned)/(1.f-rest);
    Check(remaining>.38f && remaining<.66f && std::abs(cheek(body,-1)-rest)<.01f,
          "the near shoulder darkens the near jaw");
    const auto front=[](const Pose& pose)
    {
        return FaceLight(pose).Cover({0,-.063f,.10f},{0,0,1});
    };
    const float open=front(body);
    body.joint[14]={.091f,-.093f,.204f};
    body.joint[15]={-.146f,-.037f,.177f};
    Check(front(body)>open+.12f,"wrist crossing in front of the chin");
    Check(FaceLight(body).Cover({0,.038f,.10f},{0,-1,0})==0,"no false shadow on the scalp");
    const float frame=front(body);
    const auto turn=Frame::Torso(1.98f);
    for (auto& joint:body.joint) joint=turn.Apply(joint)+Vec{.24f,1.68f,-.72f};
    body.bone[1]=body.bone[3]=turn;
    Check(std::abs(front(body)-frame)<.00001f,"shadow follows an end change");
}

void CheckSkinMoisture()
{
    Check(SkinMoisture::At(-1,1,1,0,0).Radius==0,"no warmup trail on a lobby portrait");
    for (int side:{-1,1})
    {
        int visible=0;
        for (int tick=0;tick<2400;++tick)
        {
            const float time=tick/120.f;
            const auto hot=SkinMoisture::At(time,side,.92f,.2f,0);
            const auto cool=SkinMoisture::At(time,side,.188f,.2f,0);
            const auto next=SkinMoisture::At(time+Dt,side,.92f,.2f,0);
            Check(side*(hot.U-.5f)>.17f && hot.V>.28f && hot.V<.48f && hot.Radius>=cool.Radius &&
                  hot.Radius<.0035f && hot.Trail<=.032f,"beads stay on the temples and cheeks");
            if (hot.Radius>.0001f && next.Radius>.0001f)
            {
                Check(next.V>=hot.V-.000001f && next.V-hot.V<.001f,"runoff moves without a wrap on screen");
                ++visible;
            }
        }
        Check(visible>900 && visible<2200,"separate collection and release");
    }
    PlayerFocus first,second;
    first.SurfaceTime=1.f;
    second.SurfaceTime=1.f+Dt;
    const auto paused=PlayerFocus::Blend(first,second,.25f);
    Check(std::abs(paused.SurfaceTime-(1.f+.25f*Dt))<.00001f,"replay samples sub-frame skin time");
}

void CheckLidMotion()
{
    using Key=FaceAction;
    StrokeExpression pose{};
    pose[Key::Clench]=.48f;
    for (float pitch : {-.28f,0.f,.17f,.326f})
    for (float squint : {0.f,.14f,.46f})
    for (int i=0;i<=120;++i)
    {
        const float blink=i/120.f;
        pose.Lids(blink,squint,pitch);
        const float half=pose[Key::HalfBlink],full=pose[Key::CloseEyes];
        const float up=pose[Key::LookUp],down=pose[Key::LookDown];
        const float shut=squint+blink*(1-squint);
        Check(half>=0 && full>=0 && half+full<=1.00001f && std::abs(.5f*half+full-shut)<.00001f,
              "the lid follows the sampled arc through half closure");
        Check(std::min(up,down)==0 && up+down<=(1.f-shut)*.48f+.00001f,
              "a blink releases the look-up and look-down controls");
        Check(pose[Key::Clench]==.48f,"eyelid pose leaves exertion intact");
    }
    pose.Lids(.5f,0.f,.17f);
    Check(pose[Key::HalfBlink]==1.f && pose[Key::CloseEyes]==0.f && pose[Key::LookUp]>.1f,
          "the mid-blink surface supports an upward gaze");
    pose.Lids(0.f,0.f,-.28f);
    Check(pose[Key::LookDown]>.22f && pose[Key::LookUp]==0.f,"both margins follow a downward glance");
}

void CheckLidPursuit()
{
    for (int id : {0,7})
    {
        auto player=Player::Select(id);
        player.Motion=2;
        float lid=-.28f;
        for (int i=0;i<=12;++i)
        {
            // Move the line of sight from the strings up to the departing ball.
            const float pitch=.30f-.05f*i;
            const auto aim=ContactGaze::Aperture(player,.14f,pitch,.085f+i*Dt,true);
            const float previous=lid;
            lid+=(aim.Follow-lid)*(1.f-std::exp(-aim.Speed*Dt));
            Check(lid>previous && lid-previous<.155f && aim.Relax>.60f && aim.Relax<.84f,
                  "the upper lid opens progressively without losing the cheek brace");
            Check(lid+pitch>-.039f && lid+pitch<.17f,"the upper lid follows a fast rising gaze");
        }
        Check(lid>.279f,"the lid clears the iris on the high exit");
        const auto high=ContactGaze::Aperture(player,.14f,-.31f,.152f,true);
        const auto level=ContactGaze::Aperture(player,.14f,0.f,.152f,true);
        Check(high.Squint(.21f)<.68f*level.Squint(.21f) && high.Rate(0)>3.f*level.Rate(0) &&
              high.Squint(.21f)>.08f,"the rising gaze releases some effort squint without staring");
        const auto rest=ContactGaze::Aperture(player,.14f,-.31f,.5f,true);
        const auto off=ContactGaze::Aperture(player,.14f,-.31f,.1f,false);
        player.Feeding=true;
        const auto feed=ContactGaze::Aperture(player,.14f,-.31f,.1f,true);
        for (const auto& state:{rest,off,feed})
            Check(state.Follow==.17f && state.Relax==1.f && state.Speed==19.f,
                  "a feed, a portrait and a completed stroke retain their resting response");
        player.Feeding=false;
        player.Motion=0;
        const auto serve=ContactGaze::Aperture(player,.10f,.21f,-.062f,true);
        Check(serve.Follow==ContactGaze::TossLids(-.21f,-.062f) && serve.Relax==1.f,
              "keep the calibrated opening on a high toss before contact");
        const auto crest=ContactGaze::Aperture(player,.36f,-.187f,.05f,true);
        Check(crest.Follow<=.17001f,"keep the toss opening while the high gaze reverses");
        const auto drop=ContactGaze::Aperture(player,.09f,.191f,.103f,true);
        Check(drop.Follow<-.172f && drop.Follow>-.264f && drop.Rise==0,
              "the lower margin descends on the first downward glance after serving");
    }
}

void CheckFaceSample()
{
    FaceSample last;
    Pose pose{};
    PlayerFocus gaze;
    Vec collar{};
    const auto reuse=[&](bool close=true,bool night=false){return last.Reuse(pose,collar,gaze,close,night);};
    Check(!reuse() && reuse(),"reuse a held face");
    gaze.EyesX=.00001f;
    Check(!reuse() && reuse(),"small gaze change refreshes corneas");
    gaze.Actions[FaceAction::TightenL]=.394f;
    Check(!reuse(),"cheek action updates a steady head");
    gaze.CheekLag.y=.001f;
    Check(!reuse(),"tissue carry updates a steady head");
    gaze.SurfaceTime=1.69f;
    Check(!reuse(),"moving sweat changes the sample");
    pose.joint[14].z=.06f;
    Check(!reuse(),"an elbow crosses the light");
    pose.bone[1]=Frame::Torso(.45f);
    Check(!reuse(),"turning chest changes the neck");
    collar.x=.006f;
    Check(!reuse() && reuse(),"collar follows shirt detail");
    Check(!reuse(true,true) && !reuse(true,false),"lighting changes the pupils");
    Check(!reuse(false) && !reuse() && reuse(),"a new close-up always restores all skin sections");
    FaceSample other;
    Check(!other.Reuse(pose,collar,gaze,true,false),"each equipped head starts fresh");
}

void CheckCoolingDown(const Rig& rig)
{
    using A=FaceAction;
    for (int id:{0,7})
    {
        Player p=Player::Select(id);
        p.Reaction=.91f;
        p.Effort=.96f;
        p.Fatigue=.36f;
        const auto sample=[&](float seconds)
        {
            p.RestTime=seconds;
            Pose pose;
            pose.Sample(rig,p);
            PlayerFocus face;
            face.Track(p,pose,{},false,false,false,seconds,Dt);
            return std::make_pair(face.Actions,MuscleLoad::From(pose,p));
        };
        const auto call=sample(.88f);
        const auto hold=sample(id==7 ? 1.29f : 1.19f);
        const auto draw=sample(id==7 ? 1.649f : 1.55f);
        const auto out=sample(id==7 ? 2.002f : 1.931f);
        Check(call.first[A::Open]>.53f && call.second.Expansion<-.39f &&
              call.second.Limb[11].Grip>.37f,"a full call contracts the chest and clenches the free hand");
        Check(hold.first[A::Open]<.09f && hold.first[A::Seal]>.23f &&
              hold.first[A::Swallow]>.28f,"the jaw closes during the catch in the throat");
        Check(draw.second.Expansion>.63f && draw.first[A::Flare]>hold.first[A::Flare] &&
              draw.first[A::Open]>hold.first[A::Open]+.194f,"the nose and chest open together");
        Check(out.second.Expansion<-.23f && out.first[A::Blow]>.137f &&
              out.second.Limb[11].Grip<.17f,"a smaller breath as the arm relaxes");
        const auto seek=sample(.88f);
        Check(call.first.Weights==seek.first.Weights && call.second.Expansion==seek.second.Expansion,
              "rewinding restores the same expression and shirt");
        p.Effort=.15f;
        p.Fatigue=0;
        p.Reaction=.48f;
        const auto calm=sample(.88f);
        Check(calm.first[A::Open]<.52f*call.first[A::Open] && calm.second.Limb[11].Grip<.09f,
              "a short routine point needs no big exclamation");
    }
}

void CheckExpressions(const Rig& rig)
{
    CheckLidMotion();
    CheckLidPursuit();
    CheckFaceSample();
    CheckCoolingDown(rig);
    CheckImpactReaction(rig);
    CheckLipLight();
    CheckSkinMoisture();
    CheckShoulderLight();
    using A=FaceAction;
    float opening[2]{};
    int samples=0;
    for (int id:{0,7})
    for (int swing:{0,1,2})
    {
        auto p=Player::Select(id);
        p.Motion=swing;
        p.Cloth.Warm=true;
        p.Cloth.Clock=3.43f;
        auto look=[&](float t,float elapsed=0.f)
        {
            p.SwingTime=t;
            p.MotionTime=t/(t<0 ? (swing ? .56f : ServePath::Duration(p.Delivery)) : p.FollowTime());
            PlayerFocus eyes;
            Pose pose;
            pose.Sample(rig,p);
            eyes.Track(p,pose,{.18f,1.33f,.87f},true,false,false,elapsed,Dt);
            return eyes;
        };
        StrokeExpression last{};
        for (int i=-61;i<=61;++i)
        {
            const auto now=look(i/120.f).Actions;
            for (int j=0;j<int(A::Count);++j)
            {
                const float w=now.Weights[j];
                Check(std::isfinite(w) && std::abs(w)<=1,"bounded facial action");
                if (i!=-61 && j!=int(A::BraceL) && j!=int(A::BraceR))
                    Check(std::abs(w-last.Weights[j])<.13f,"smooth face through acceleration");
            }
            ++samples;
            last=now;
        }
        const auto set=look(-.121f),drive=look(.065f),finish=look(.354f);
        const auto cut=look(.065f,55.62f);
        Check(set.Actions[A::Clench]>.5f && drive.Actions[A::Clench]<.28f &&
              drive.Actions[A::Open]>set.Actions[A::Open]+.41f &&
              drive.Actions[A::Open]>finish.Actions[A::Open]+.31f,"brace before the exhale and release after");
        Check(drive.Actions.Weights==cut.Actions.Weights && drive.Blink==cut.Blink,
              "the tape owns the facial and breathing phase");
        const auto mid=PlayerFocus::Blend(set,drive,.5f);
        for (int j=0;j<int(A::Count);++j)
            Check(std::abs(mid.Actions.Weights[j]-.5f*(set.Actions.Weights[j]+drive.Actions.Weights[j]))<.00001f,
                  "sub-frame expression sampling");
        const auto narrow=[](const PlayerFocus& face)
        {
            return .5f*(face.Actions[A::TightenL]+face.Actions[A::TightenR]);
        };
        Check(narrow(drive)>narrow(set)+.04f && narrow(drive)>narrow(finish)+.085f,
              "lower lids tighten through impact then release");
        if (swing==1)
        {
            // Run the same shot with a fresh and a fatigued athlete.
            // Match the recorded phase to isolate depth and endurance.
            p.HitHeight=1.31f;
            const auto fresh=look(.209f);
            p.HitHeight=.56f;
            p.Fatigue=.81f;
            const auto low=look(.209f);
            Check(low.Actions[A::Open]>fresh.Actions[A::Open]+.076f,
                  "a low running shot releases air longer late in the point");
            p.HitHeight=1.05f;
            p.Fatigue=0.f;
            opening[id==7]=drive.Actions[A::Open];
            p.Swing=Stroke::Drop;
            const auto touch=look(.065f);
            Check(touch.Actions[A::Open]<.53f*drive.Actions[A::Open] &&
                  narrow(touch)<.6f*narrow(drive),"quiet hands, cheeks and mouth on a drop");
            Pose tucked{};
            tucked.bone[3]=Frame::Torso(0);
            tucked.joint[10]={-.096f,-.14f,.04f};
            tucked.joint[13]={.317f,-.27f,.08f};
            StrokeExpression cheeks{};
            cheeks.Cheeks(tucked,.55f,0);
            Check(cheeks[A::TightenL]>cheeks[A::TightenR]+.25f,"pressure follows the high shoulder");
            tucked.joint[10].x*=-1.f;
            tucked.joint[13].x*=-1.f;
            std::swap(tucked.joint[10],tucked.joint[13]);
            cheeks.Cheeks(tucked,.55f,0);
            Check(cheeks[A::TightenR]>cheeks[A::TightenL]+.25f,"pressure follows the opposite finish");
            p.Preparation=.17f;
            p.Swing=Stroke::Drive;
            Check(look(.065f).Actions[A::Open]<.6f*drive.Actions[A::Open],"shortened breath for a late block");
        }
        p.Motion=-1;
        p.RestTime=1.f;
        p.Reaction=1.f;
        const auto win=look(1.f);
        p.Reaction=-1.f;
        const auto loss=look(1.f);
        Check(win.Actions[A::Delight]>.18f && win.Actions[A::Dismay]==0 &&
              loss.Actions[A::Dismay]>.35f && loss.Actions[A::Delight]==0 &&
              loss.Actions[A::Seal]>win.Actions[A::Seal],"distinct responses to point outcomes");
    }
    Check(opening[1]>opening[0]+.19f,"individual breath patterns on the same forehand");
    std::printf("Facial performance passed for %d samples across both finalists\n",samples);
}
