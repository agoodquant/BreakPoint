#pragma once

// Record the racket velocity, independently of the impulse applied to
// the ball. A high spin rate alone cannot make a service motion a kick.
struct DeliveryCheck
{
    struct Cycle
    {
        float height=10.f,below=0,behind=0,lift=0,lead=0,forward=0,down=0;
        Vec prior{};
        int lowTick=0;
        void Observe(const Pose& pose,int tick)
        {
            if (tick<-28 || tick>34) return;
            const auto& j=pose.joint;
            const Vec centre=pose.StringCentre();
            const auto& frame=pose.bone[16];
            if (tick>-28)
                Check(prior.Dot(frame.front)>.85f,"serve strings roll smoothly through contact");
            prior=frame.front;
            if (tick<0 && centre.y<height)
            {
                lowTick=tick;
                height=centre.y;
                below=j[13].y-height;
                behind=j[13].z-centre.z;
                lift=j[14].y-j[13].y;
                lead=j[14].z-j[15].z;
                down=-frame.up.y;
            }
            if (tick>0) forward=std::max(forward,j[2].z-j[0].z);
        }
        void CheckPath(const StrokeStudio& lab) const
        {
            Check(lowTick>=-20 && lowTick<=-10 && below>.17f && behind>.26f && down>.72f,
                  "serve drops behind the back before acceleration");
            Check(lift>.04f && lead>.19f,"elbow leads the hand out of the drop");
            for (int i=lab.Impact+lowTick;i<lab.Impact;++i)
                Check(lab.Measure(i+1).Strings.y>=lab.Measure(i).Strings.y-.001f,
                      "serve rises continuously from low point into impact");
            Check(forward>.16f,"chest carries forward over the landing leg");
        }
    };

    Vec Flat{},Kick{},Slice{};
    void Sample(const StrokeStudio& lab,const Player& p,const Pose& pose)
    {
        if (lab.Shot().Wing!=0) return;
        Vec v=(lab.Measure(lab.Impact+1).Strings-lab.Measure(lab.Impact-1).Strings)*(.5f*lab.Hz);
        v.x*=p.Hand;
        Check(pose.bone[16].front.z>.965f && std::abs(pose.bone[16].front.y)<.18f,
              "serve meets a forward-facing string bed");
        Check(v.Length()>25 && v.Length()<40 && v.z>22,"serve strikes up the court");
        if (p.Swing==Stroke::Drive) Flat=v;
        else if (p.Swing==Stroke::Topspin) Kick=v;
        else if (p.Swing==Stroke::Slice) Slice=v;
        else if (p.Swing==Stroke::KickSlice)
        {
            Check(Flat.z>Slice.z && Slice.z>Kick.z && Flat.x+5<Slice.x && Slice.x+3<Kick.x,
                  "slice crosses the ball and kick trades forward for lateral velocity");
            Check(Flat.y<Slice.y && Slice.y+2<Kick.y && Kick.y>3.f,"kick brushes up through contact");
            Check(Slice.x<v.x && v.x<Kick.x && Slice.y+1<v.y && v.y<Kick.y,
                  "kick-slice has an intermediate path");
            Check(std::abs(Kick.Length()-Flat.Length())<3.f,
                  "kick uses comparable racket speed");
        }
    }
};
