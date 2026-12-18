#pragma once
#include "SwingArc.h"

namespace Harbour
{
// A volley and a last-second defensive block start with the racket in
// front. The loaded leg pushes through contact, the outside hand balances
// the shoulders and the hitting arm returns directly to the ready stance.
struct CompactStroke
{
    float Net{},Block{},Weight{},Side{},Open{},Finish{},Press{},Turn{};
    float StepIn{},Stride{},Rear{},Dip{},Closing{};
    float Brace{},Gather{},Release{},Travel{},Approach{};
    explicit CompactStroke(const Player& p,float phase)
    {
        if (p.Motion<=0) return;
        Side=p.Motion==1?1.f:-1.f;
        Net=p.VolleyPose;
        Block=(1-Ease(.27f,.71f,p.Preparation))*(1-p.HighPose);
        Weight=std::max(Net,Block);
        if (Weight<=0) return;
        const bool roll=p.Swing==Stroke::Topspin;
        const float recover=1-Ease(.39f,1,phase);
        Open=Ease(-1.f,-.35f,phase)*recover;
        Finish=Ease(-.34f,.29f,phase)*recover;
        Press=Ease(-.79f,-.05f,phase)*(1-Ease(.24f,.92f,phase));
        const float rotation=(roll?.96f:.727f)*Net+.36f*Block*(1-Net);
        Turn=Side*rotation*(Open-.82f*Finish);
        if (Net<=0) return;
        const float t=SwingArc::Seconds(p);
        // The foot opposite the racket is still travelling at contact.
        // Let the heel of the supporting leg come up as the toes arrive.
        // Start the stride before the punch. The moving foot is still
        // swinging when the strings meet the ball, on either wing.
        const float reach=Ease(-.157f,.076f,t);
        Stride=reach*(1-Ease(.097f,.338f,t))*Open;
        StepIn=4*reach*(1-reach)*Open;
        Rear=Ease(-.051f,.109f,t)*(1-Ease(.128f,.343f,t))*Open;
        Dip=(1-Ease(.36f,1.14f,p.HitHeight))*Open;
        Closing=p.Steps.Forward;
        const float plant=Ease(-.972f,-.427f,phase);
        const float returnStep=Ease(.431f,.964f,phase);
        Brace=4*plant*(1-plant);
        Gather=4*returnStep*(1-returnStep);
        Release=Ease(-.139f,-.021f,t);
        // Put the back foot in front of the moving body. Its location
        // relative to the hip retreats as the player comes over it.
        const float pace=(p.Z>0?-1.f:1.f)*p.VelocityZ/p.Scale();
        Travel=Ease(1.1f,3.16f,pace);
        Approach=Travel*std::min(.277f,std::max(0.f,-t-.015f)*pace*.85f)*Ease(-.295f,-.155f,t);
    }

    void Step(Vec (&j)[18],float& hips,float& chest) const
    {
        if (Weight<=0) return;
        hips+=Weight*(Turn*.38f-hips);
        chest+=Weight*(Turn-chest);
        const int lead=Side>0?6:9;
        const int trail=15-lead;
        const float strength=Press*Weight;
        const float step=(.353f+.052f*Closing)*Stride*Net+.095f*(1-Net)*strength;
        const float carry=Net*Open;
        // Remove the ready pose's forehand bias before stepping across.
        j[lead].z+=step+(.018f-j[lead].z)*carry*Release;
        j[lead].y+=(.087f+.081f*StepIn-j[lead].y)*carry+.053f*strength*(1-Press)*(1-Net);
        j[lead].y+=.065f*Gather*Net;
        j[trail].z+=(-.086f+Approach-j[trail].z)*carry-step*.33f;
        j[trail].y+=(.087f+(.069f+.088f*Closing)*Rear-j[trail].y)*carry;
        j[trail].y+=.048f*Brace*Net;
        j[lead].x-=j[lead].x*.27f*strength*(1-Net+Net*Release);
        const Vec shift{Side*(.062f*strength+.043f*carry),
                        -.046f*strength-.063f*Dip*Net,step*.39f+.048f*carry};
        for (const int k:{0,1,2,3,10,12,13,15,16}) j[k]=j[k]+shift;
    }

    void Hands(Vec (&j)[18],Vec& axis,float engaged) const
    {
        if (Weight<=0) return;
        float angle=Open-.65f*Finish;
        Vec palm=j[1]+Vec{.133f+Side*.239f*angle,.015f+.071f*Open,.351f+.120f*Finish};
        Vec shaft=Vec{Side*(.174f+.38f*angle),.73f-.165f*Finish,.21f+.07f*Finish}.Unit();
        float blend=Weight*engaged;
        j[15]=Mix(j[15],palm,blend);
        axis=SwingArc::Between(axis,shaft,blend);
        Vec stay=Side<0 ? Vec{-.397f,.096f,.014f-.176f*Finish} :
                          Vec{-.22f,.061f,.269f-.13f*Finish};
        Vec help=Mix(palm+shaft*.21f,j[10]+stay,Open);
        j[12]=Mix(j[12],help,blend);
    }
};
}
