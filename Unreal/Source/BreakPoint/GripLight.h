#pragma once
#include "GripPose.h"

namespace Harbour
{
// Transfer the shadows of the moving hand meshes to the tape. Project
// only the near skin onto a small cylinder in the racquet's own frame.
// Distances in metres. No shadow map, render target or previous frame.
class GripLight
{
    static constexpr int Around=16,Rows=33;
    static constexpr float Begin=RacketGeometry::Butt-.003f,End=.133f;
    static constexpr float Scale=(Rows-1)/(End-Begin);
    float Field[Rows][Around]{};

    static int Wrap(int i) {return i&(Around-1);}

    struct Tap
    {
        int H,A;
        float Y,U;
        explicit Tap(Vec p)
        {
            const float h=std::clamp((p.y-Begin)*Scale,0.f,float(Rows-1));
            const float a=Around+std::atan2(p.z,p.x)*(Around/(2.f*Pi));
            H=std::min(Rows-2,int(h));
            A=Wrap(int(a));
            Y=h-H;
            U=a-int(a);
        }
    };

public:
    struct Sample
    {
        int Index;
        Tap UV;
        Sample(int index,Vec p):Index(index),UV(p) {}
    };
    template<class Vertex>
    static bool Finger(const Vertex& v)
    {
        if ((v.Segment!=11 && v.Segment!=14) || v.Weight<.937f) return false;
        const Vec d=v.Fist-GripPose::Handle;
        return d.x*d.x+d.z*d.z<.0325f*.0325f;
    }
    template<class Read,class Sites>
    void Measure(const Pose& pose,const Sites& sites,const Read& point)
    {
        float print[Rows][Around]{};
        const auto& axis=pose.bone[16];
        for (int i:sites)
        {
            const Vec delta=point(i)-pose.joint[16];
            const float y=delta.Dot(axis.up);
            if (y<Begin || y>End) continue;
            const Vec local{delta.Dot(axis.right),y,delta.Dot(axis.front)};
            const float d2=local.x*local.x+local.z*local.z;
            if (d2>.037f*.037f) continue;
            const float cover=1-Ease(.0175f,.037f,std::sqrt(d2));
            const Tap t(local);
            // Continuous footprints give a stable roll through contact.
            for (int j=0;j<2;++j)
            {
                const float f=cover*(1-.42f*std::abs(t.Y-j));
                auto& row=print[t.H+j];
                row[t.A]=std::max(row[t.A],f*(1-.4f*t.U));
                const int b=Wrap(t.A+1);
                row[b]=std::max(row[b],f*(.6f+.4f*t.U));
            }
        }
        for (int i=0;i<Rows;++i)
        for (int j=0;j<Around;++j)
        {
            const float sides=print[i][Wrap(j-1)]+print[i][Wrap(j+1)];
            const float ends=print[std::max(0,i-1)][j]+print[std::min(Rows-1,i+1)][j];
            Field[i][j]=.42f*print[i][j]+.145f*(sides+ends);
        }
    }

    float Shadow(Vec p) const {return Shadow(Tap(p));}
    float Shadow(const Sample& s) const {return Shadow(s.UV);}
private:
    float Shadow(const Tap& t) const
    {
        const int b=Wrap(t.A+1);
        const auto row=[&](int i)
        {
            return Field[i][t.A]*(1-t.U)+Field[i][b]*t.U;
        };
        return row(t.H)*(1-t.Y)+row(t.H+1)*t.Y;
    }
};
}
