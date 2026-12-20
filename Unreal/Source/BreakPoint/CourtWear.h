#pragma once
#include "CourtBody.h"
#include "ShoeRoll.h"
#include "WristFit.h"
#include <array>

namespace Harbour
{
// Shoe panels are made once in bind space. The socks and sweat bands use
// separate attachment frames so they follow the calf and wrist respectively.
struct CourtWear
{
    struct Vertex
    {
        Vec Point,Normal,Tint;
        float U,V;
        int Joint;
        int Stitch=-1;
    };
    std::vector<Vertex> Vertices;
    std::vector<int32_t> Indices;
    Vec Foam{.665f,.692f,.673f},Mesh{.491f,.526f,.517f},Rubber{.022f,.03f,.04f};
    Vec Mark,Accent;
    int Joint=6;
    static constexpr float Floor=ShoeRoll::Sole;

    void Triangle(int a,int b,int c)
    {
        Indices.insert(Indices.end(),{a,c,b});
        Vec n=(Vertices[b].Point-Vertices[a].Point).Cross(Vertices[c].Point-Vertices[a].Point);
        n=n*(1.f/std::max(1.e-10f,n.Length()));
        for (int k:{a,b,c}) Vertices[k].Normal=Vertices[k].Normal+n;
    }
    template<typename Shape>
    void Panel(int around,int rows,Shape make,bool loop=true,bool reverse=false)
    {
        int start=int(Vertices.size());
        for (int j=0;j<=rows;++j)
        for (int i=0;i<(loop ? around : around+1);++i)
        {
            Vertex v=make(float(i)/around,float(j)/rows,i,j);
            v.Joint=Joint;
            Vertices.push_back(v);
        }
        int span=loop ? around : around+1;
        for (int j=0;j<rows;++j)
        for (int i=0;i<around;++i)
        {
            int a=start+j*span+i,b=start+j*span+(i+1)%span;
            if (reverse) std::swap(a,b);
            Triangle(a,b,a+span);
            Triangle(a+span,b,b+span);
        }
    }
    static Vertex Make(Vec p,Vec tint,float u=0,float v=0)
    {
        return {p,{},tint,u,v,0};
    }
    // Longitudinal cross-sections, from the heel counter to the toe guard.
    // Each strip has its own thickness and material instead of a scaled ball.
    static float Width(float z)
    {
        float heel=std::clamp((z+.088f)/.044f,0.f,1.f);
        float toe=std::clamp((.212f-z)/.062f,0.f,1.f);
        return (.049f+.012f*Ease(.024f,.105f,z))*
               std::sqrt(std::max(.0001f,heel*(2-heel)*toe*(2-toe)));
    }
    static float Arch(float z)
    {
        return ShoeRoll::Arch(z);
    }
    static float Height(float z)
    {
        return .089f-.06f*Ease(.003f,.15f,z)+.014f*(1-Ease(-.08f,-.014f,z));
    }
    static float Bias(float z,float side) { return -side*.011f*Ease(.12f,.205f,z); }

    // Rubber perimeter, heel insert, stitched upper and crossed lace runs.
    void Trainer(float side)
    {
        constexpr int edges=44;
        struct Level {float width,height;Vec color;};
        const Level sole[]={{.07f,.0003f,Rubber},{.85f,0,Rubber},{.983f,.003f,Rubber},
            {1,.008f,Rubber},{.993f,.009f,Foam*.71f},{1,.012f,Foam},
            {1,.021f,Foam},{.953f,.027f,Foam},{.95f,.032f,Mesh},{.89f,.034f,Foam*.5f}};
        Panel(edges*2,9,[&](float,float,int i,int k)
        {
            const Level& level=sole[k];
            float sign=i<edges ? 1.f : -1.f;
            float z=.062f-.150f*std::cos(Pi*float(i)/edges);
            float arch=Ease(-.012f,.032f,z)*(1-Ease(.04f,.092f,z));
            float raised=k<4 ? .007f*arch : .001f*arch;
            float notch=k==6 && i%3==1 ? .001f : 0.f;
            float width=Width(z)*(level.width-.041f*arch)-notch;
            float y=Floor+Arch(z)+raised+level.height;
            Vec tint=level.color;
            if (k==2 && z>.11f) tint=Mark*.72f;
            if (k>=5 && k<8 && z<-.034f) tint=k==6 ? Accent : Mark;
            if (k>=5 && k<8 && z>.174f) tint=Foam*.70f;
            return Make({sign*width+Bias(z,side),y,z},tint,z*5.f,y*6.f);
        },true,true);
        // A mesh upper with a padded opening, dark heel counter, and
        // reinforced edges either side of the tongue.
        auto upper=[side](float angle,float z)
        {
            float y=std::sin(angle),x=std::cos(angle);
            float rounding=std::clamp(Width(z)*54.f,0.f,1.f);
            float foot=Floor+Arch(z)+.027f;
            float height=Height(z)*rounding;
            return Vec{Width(z)*.936f*x+Bias(z,side),foot+height*std::pow(std::max(y,0.f),.73f),z};
        };
        Panel(28,39,[&](float u,float v,int i,int)
        {
            float z=.062f-.150f*std::cos(Pi*v);
            float q=u*Pi;
            Vec p=upper(q,z);
            float edge=std::abs(u-.5f);
            Vec color=Mesh;
            if (z<-.028f+.024f*std::cos(2*q)) color=Mark;
            if (edge<.14f && z<.146f && z>.038f) color=Mesh*.54f;
            if (edge<.19f && z<.049f && z>-.05f) color=Rubber;
            if (z>.154f+.032f*std::sin(q)) color=Foam;
            if (i<=1 || i>=27) color=Foam*.76f;
            if (z<-.049f && edge>.25f) color=Accent;
            return Make(p,color,u,z*6.f);
        },false);
        for (float dir:{-1.f,1.f})
        {
            // TPU side reinforcements sweep down from the eyestay.
            for (int stripe=0;stripe<3;++stripe)
            {
                Panel(2,9,[&](float u,float t,int,int)
                {
                    float z=.039f+.019f*stripe+.05f*t+.010f*(u-.5f);
                    float angle=.134f+t*(.97f-stripe*.155f);
                    Vec p=upper(dir>0 ? angle : Pi-angle,z);
                    p.x+=dir*.0017f;
                    return Make(p,stripe==2 ? Accent : Mark,u,t);
                },false,dir>0);
            }
            for (int knot=0;knot<5;++knot)
            {
                float start=.039f+.0158f*knot;
                float lift=(dir>0 ? .002f : .0003f);
                Panel(3,7,[&](float width,float t,int,int)
                {
                    float q=Pi*(.5f+dir*(t-.5f)*.328f);
                    float z=start+.015f*t+.0055f*(width-.5f);
                    Vec p=upper(q,z);
                    p.y+=.0027f+lift+.001f*std::sin(t*Pi);
                    return Make(p,Foam,width,t);
                },false,dir>0);
            }
        }
        // A rolled foam collar with a dipped heel, padded rim and dark
        // lining. The last ring meets the sock inside the opening.
        struct Lip { float radius,y; Vec color; };
        const Lip edge[]={
            {.95f,.003f,Mesh*.62f},{1.f,.016f,Mesh},{1.066f,.033f,Foam},
            {1.056f,.042f,Foam},{1.049f,.044f,Mark},{1.021f,.048f,Mark},
            {.977f,.050f,Mark*.86f},{.93f,.049f,Mark*.69f},{.877f,.046f,Rubber},
            {.78f,.039f,Rubber},{.68f,.015f,Rubber}
        };
        Panel(38,10,[&](float u,float v,int,int j)
        {
            const float a=2*Pi*u,c=std::cos(a),s=std::sin(a);
            const Lip& ring=edge[j];
            const float notch=.014f*s*s+.006f*Ease(-.61f,-1.f,c)-.009f*Ease(.56f,.96f,c);
            return Make({.046f*s*ring.radius,ring.y-notch,.056f*c*ring.radius-.004f},
                ring.color,u*2,v);
        });
        Panel(9,6,[&](float u,float t,int,int j)
        {
            float x=(u-.5f)*.055f;
            return Make({x,.029f+.031f*t-8.f*x*x,.067f-.021f*t},
                        j==4 ? Accent : Mesh,u,t);
        },false);
    }

    void CrewSock()
    {
        Panel(44,29,[&](float u,float t,int i,int j)
        {
            float angle=2*Pi*u;
            const float s=std::sin(angle),a=std::cos(angle);
            const float v=std::min(t*29.f/26.f,1.f);
            // A tapered ankle, bunched weave above the shoe and compression
            // at the calf keep the opening from reading as a pipe.
            const float ripples=.00235f*std::sin(v*48.f+1.8f*a+.43f*s)
                *Ease(.18f,.31f,v)*(1-Ease(.42f,.77f,v));
            const float rib=.00062f*(i%2)+ripples;
            float y=-.013f+.229f*v;
            float radius=.0337f+.0037f*Ease(.11f,.284f,v)+.0129f*Ease(.39f,.92f,v)+rib;
            radius+=.0017f*Ease(.77f,.84f,v);
            if (j==27) {y+=.004f;radius-=.002f;}
            if (j==28) {y+=.004f;radius-=.010f;}
            if (j==29) {y-=.017f;radius-=.022f;}
            const Vec c=j==25 || j==22 ? Mark : j==24 ? Accent : j>=28 ? Foam*.48f : Foam;
            const float shade=.50f+.47f*Ease(.105f,.346f,v)+.035f*std::sin(397.f*y+s);
            const float z=a*radius*1.095f-.0034f-.003f*Ease(.49f,.87f,v);
            return Make({s*radius,y,z},c*shade,u*1.8f,t*1.51f);
        });
    }
    void Wrist()
    {
        constexpr int rows=WristFit::Rows;
        Panel(WristFit::Around,rows,[&](float u,float t,int i,int j)
        {
            float r=.041f+.004f*t+.0009f*(i%2);
            if (!j || j==rows) r-=.011f;
            if (j==1 || j==rows-1) r+=.0007f;
            float angle=2*Pi*u;
            float height=WristFit::Height(j);
            Vec color=j==1 || j==rows-1 ? Mark : j==7 || j==8 ? Accent : Foam;
            const float shade=j==0 || j==rows ? .37f : .81f+.046f*(i%2);
            color=color*shade;
            auto vertex=Make({std::sin(angle)*r,height,std::cos(angle)*r*.91f},color,1.6f*u,t*.56f);
            vertex.Stitch=WristFit::Stitch(i,j);
            return vertex;
        });
    }

    void Build(Vec mark,Vec accent)
    {
        Vertices.clear(); Indices.clear();
        Vertices.reserve(10500);
        Indices.reserve(60000);
        Mark=mark; Accent=accent;
        for (int side:{-1,1})
        {
            Joint=side<0 ? 6 : 9;
            Trainer(float(side));
            --Joint;
            CrewSock();
            Joint=side<0 ? 11 : 14;
            Wrist();
        }
        for (auto& v:Vertices)
        {
            v.Normal=v.Normal.Unit();
            if (v.Normal.Dot(v.Normal)<.5f) v.Normal={0,1,0};
        }
    }

    struct Attachment
    {
        Vec Origin;
        Frame Rotation;
        ShoeRoll Roll{};
    };
    // The sock passes through the shoe opening. Blend the axis over a few
    // centimetres above it and rotate each ring intact instead of collapsing
    // the circumference between two independently rotating attachment frames.
    static void Mount(const Vertex& v,const std::array<Attachment,15>& set,
                      Vec& point,Vec& normal,
                      const WristFit* wrists=nullptr)
    {
        const auto& base=set[v.Joint];
        Frame r=base.Rotation;
        if ((v.Joint==5 || v.Joint==8) && v.Point.y<.119f)
        {
            const Vec foot=set[v.Joint+1].Rotation.up;
            const Vec direction=Mix(foot,r.up,Ease(.027f,.119f,v.Point.y)).Unit();
            const Vec x=SwingArc::Transport(r.up,direction,r.right);
            r={x,direction,x.Cross(direction)};
        }
        point=v.Point;
        normal=v.Normal;
        if (v.Stitch>=0 && wrists) wrists->Bands[v.Joint==14].Sample(v.Stitch,point,normal);
        else base.Roll.Flex(point,normal);
        point=base.Origin+r.Apply(point);
        normal=r.Apply(normal);
    }
    static std::array<Attachment,15> Fit(const Pose& pose,const BodyPose& body)
    {
        std::array<Attachment,15> set{};
        for (int j:{6,9})
        {
            set[j]={pose.joint[j],pose.bone[j],ShoeRoll(ShoeRoll::Pitch(pose.bone[j]))};
            set[j-1]={pose.joint[j],body.Parts[j-1].Normal};
        }
        for (int j:{11,14})
            set[j]={body.Parts[j+1].Origin,body.Parts[j].Normal};
        return set;
    }
};
}
