#pragma once

void CheckExpressions(const Rig& rig)
{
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
        if (swing==1)
        {
            opening[id==7]=drive.Actions[A::Open];
            p.Swing=Stroke::Drop;
            Check(look(.065f).Actions[A::Open]<.53f*drive.Actions[A::Open],"quiet hands and quiet mouth on a drop");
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
