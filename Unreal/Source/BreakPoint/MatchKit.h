#pragma once
#include "StrokePose.h"
#include "ShirtDrape.h"
#include <array>
#include <vector>

// Dynamic garment. All positions are in the tennis rig's local metres. The
// sleeves share their first ring of vertices with the torso at each armhole.
namespace Harbour
{
struct KitPalette
{
    Vec Base,Insert,Edge,Shorts;
    static Vec Linear(uint32_t code)
    {
        auto channel=[](uint32_t k)
        {
            const float c=float(k&255)/255.f;
            return c<.04045f ? c/12.92f : std::pow((c+.055f)/1.055f,2.4f);
        };
        return {channel(code>>16),channel(code>>8),channel(code)};
    }
    static KitPalette Of(int id)
    {
        const auto& v=Profile(id);
        return {Linear(v.Shirt),Linear(v.Panel),Linear(v.Trim),Linear(v.Shorts)};
    }
};

template<bool Close> struct PlayerKit
{
    struct Vertex { Vec Position,Normal,Color; float U,V; };
    Vec Collar;
    std::vector<Vertex> Vertices;
    std::vector<int> Triangles;

    static constexpr int Around=Close?96:36, Arc=Close?11:4, Underarm=Close?35:14, Shoulder=Close?55:23;
    static constexpr int Loop=4*Arc+2*(Shoulder-Underarm);
    static constexpr int Rows=Shoulder+13;
    static constexpr int SleeveRows=Close?23:9;
    static constexpr int ShirtCount=Rows*Around+2*Loop*SleeveRows;
    static constexpr int LegLoop=Close?64:28, LegRows=Close?27:11;
    static constexpr int PanelCount=ShirtCount+2*LegLoop*(LegRows+1);
    static int Torso(int i,int j) {return j*Around+(i+Around)%Around;}

    static int Opening(int side,int k)
    {
        // Walk the cutout clockwise from the high point over the shoulder.
        const int start=side>0 ? 0 : Around/2;
        const auto at=[&](int i,int j){return Torso(start+side*i,j);};
        constexpr int span=Shoulder-Underarm;
        if (k<Arc) return at(k,Shoulder);
        k-=Arc;
        if (k<span) return at(Arc,Shoulder-k);
        k-=span;
        if (k<2*Arc) return at(Arc-k,Underarm);
        k-=2*Arc;
        if (k<span) return at(-Arc,Underarm+k);
        return at(k-span-Arc,Shoulder);
    }
    void Quad(int a,int b,int c,int d,bool flip=false)
    {
        if (flip) std::swap(b,c);
        Triangles.insert(Triangles.end(),{a,b,c,c,b,d});
    }

    PlayerKit()
    {
        Vertices.resize(PanelCount);
        Triangles.reserve(6*PanelCount);
        for (int j=0;j<Rows-1;++j)
        for (int i=0;i<Around;++i)
        {
            const int d=i%(Around/2);
            if (j>=Underarm && j<Shoulder && (d<Arc || d>=Around/2-Arc)) continue;
            Quad(Torso(i,j),Torso(i+1,j),Torso(i,j+1),Torso(i+1,j+1));
        }
        for (int side:{-1,1})
        {
            auto index=[&](int ring,int i)
            {
                if (!ring) return Opening(side,i%Loop);
                return Sleeve(side,ring-1,i%Loop);
            };
            for (int j=0;j<SleeveRows;++j)
            for (int i=0;i<Loop;++i)
                Quad(index(j,i),index(j,i+1),index(j+1,i),index(j+1,i+1),side>0);
        }
        for (int side:{-1,1})
        for (int j=0;j<LegRows;++j)
        for (int i=0;i<LegLoop;++i)
            Quad(ShortLeg(side,j,i),ShortLeg(side,j,i+1),
                 ShortLeg(side,j+1,i),ShortLeg(side,j+1,i+1),side>0);
    }

    // The inner edges of the two panels share one continuous inseam. The
    // waistband follows the pelvis and each hem turns with its own thigh.
    static int ShortLeg(int side,int row,int i)
    {
        i%=LegLoop;
        if (!row && (i==0 || i>=LegLoop/2)) side=-1;
        return ShirtCount+((side>0 ? LegRows+1 : 0)+row)*LegLoop+i;
    }

    // Constrain only the upper shorts panel in the pelvis frame. A raised
    // thigh can otherwise bring a pocket through the shirt. Release the
    // lower panel before the cuff so that it can follow the knee freely.
    static Vec Waistband(Vec point,const Vec& pelvis,const Frame& hips,float row)
    {
        if (row>.56f) return point;
        const Vec relative=point-pelvis;
        const float y=relative.Dot(hips.up);
        if (y<-.105f) return point;
        const float x=relative.Dot(hips.right),z=relative.Dot(hips.front);
        const float r=x*x/(.184f*.184f)+z*z/(.125f*.125f);
        if (r<=1.f) return point;
        const float fit=Ease(-.105f,-.042f,y)*(1-Ease(.34f,.56f,row));
        return point-(hips.right*x+hips.front*z)*((1-1/std::sqrt(r))*fit);
    }

    void FitShorts(const Pose& pose,const KitPalette& colors)
    {
        const Vec cloth=colors.Shorts;
        const Vec stripe=cloth.Dot(cloth)>.67f ? colors.Insert : colors.Edge;
        const auto& hip=pose.bone[0];
        for (int side:{-1,1})
        {
            const int leg=side<0?4:7;
            const auto& segment=pose.bone[leg];
            const Frame thigh{segment.right,segment.up.Unit(),segment.front};
            const float flex=thigh.up.Dot(hip.front);
            for (int i=0;i<LegLoop;++i)
            {
                const float q=2*Pi*i/LegLoop;
                const float x=std::sin(q),z=-std::cos(q);
                const float lateral=std::max(x,0.f),inner=std::max(-x,0.f);
                const float seamHeight=.031f-.169f*inner;
                const Vec seam{side*.185f*lateral,seamHeight,.120f*z};
                const float depth=.309f-.008f*lateral*lateral+.009f*z;
                for (int j=0;j<=LegRows;++j)
                {
                    const float t=float(j)/LegRows;
                    const float fold=.0027f*std::sin(8*q-3*t)+.0016f*std::sin(13*q+6*t)
                        +.005f*std::sin(24*t+4*x-2*z)*std::abs(flex);
                    const float trim=(j==LegRows-1?.0012f:0.f);
                    const float drape=std::sin(t*Pi)*(.0108f+.006f*lateral-.0045f*inner)+t*(fold+trim);
                    const Vec rim{side*x*(.100f-.010f*inner),-depth,.003f+.098f*z};
                    Vec local=Mix(seam,rim+Vec{side*.095f,0,0},t);
                    local.x+=side*x*drape;
                    local.z+=z*drape;
                    const Vec seated=pose.joint[0]+hip.Apply(local);
                    const Vec raised=pose.joint[leg]+thigh.Apply(local-Vec{side*.095f,0,0});
                    const float flexWeight=Ease(.051f,.188f,-local.y)*Ease(0,.35f,t);
                    const Vec position=Waistband(Mix(seated,raised,flexWeight),pose.joint[0],hip,t);
                    Vec color=cloth;
                    if (j==LegRows-2 || (i==LegLoop/4 && j<LegRows-2)) color=stripe;
                    if (j==LegRows) color=cloth*.53f;
                    color=color*((.595f+.31f*Ease(.141f,.412f,t))*(1-.17f*inner));
                    Vertices[ShortLeg(side,j,i)]={position,{},color,8.f+3.f*i/LegLoop,1.36f*t};
                }
            }
        }
    }

    static int Sleeve(int side,int ring,int i)
    {
        return Around*Rows+((side<0 ? 0 : SleeveRows)+ring)*Loop+i;
    }

    // Parallel transport prevents the cuff from spinning around the biceps
    // as the arm goes from a low ready stance to full overhead extension.
    static Vec Transport(Vec start,Vec end,Vec v)
    {
        const float align=1+start.Dot(end);
        if (align<.001f) return (v-end*end.Dot(v)).Unit();
        return (v-(start+end)*(v.Dot(end)/align)).Unit();
    }

    void Fit(const Pose& pose,bool away,float time,float effort,int id=-1)
    {
        if (id<0) id=away?1:0;
        const auto colors=KitPalette::Of(id);
        const Vec base=colors.Base,insert=colors.Insert,edge=colors.Edge;
        const auto& spine=pose.bone[1];
        const auto& hips=pose.bone[0];
        const float breath=std::sin(time*(2.54f+effort*.8f)+.75f*int(away));
        const float twist=spine.front.Dot(hips.right);
        const ShirtDrape cloth{breath,twist,effort,(id+id/3)%3};
        const Vec neck=pose.joint[3]+Vec{0,-.160f,-.037f};
        const Vec neckBase=pose.joint[1]+spine.up*.331f+spine.front*.026f;
        // The neck opening follows the trapezius as the shoulders
        // tilt. It stays on the jersey when the eyes track a high toss.
        const float toss=Ease(.11f,.63f,pose.bone[3].front.y);
        const Vec offset=Mix(neck-neckBase,spine.up*.012f,toss);
        Vec shift=offset*std::min(1.f,.059f/std::max(offset.Length(),.001f));
        // A player looks forward independently of the breastbone. Limit
        // the slip of the opening along the chest while keeping its tilt.
        const float collarDepth=shift.Dot(spine.front);
        shift=shift+spine.front*(std::clamp(collarDepth,-.030f,.015f)-collarDepth);
        const Vec collar=neckBase+shift;
        Collar=collar;
        // Interpolate a moving coordinate frame for each horizontal
        // section. Blending the fully rotated vertices collapses the waist
        // when hips and shoulders point in different directions.
        std::array<Frame,Shoulder+1> frame{};
        std::array<Vec,Shoulder+1> center{};
        std::array<float,Shoulder+1> heights{};
        for (int j=0;j<=Shoulder;++j)
        {
            const float h=j<Underarm ? -.039f+.378f*j/Underarm :
                .339f+.196f*(j-Underarm)/(Shoulder-Underarm);
            heights[j]=h;
            const float s=Ease(.003f,.366f,h);
            Vec up=Mix(hips.up,spine.up,s).Unit();
            Vec side=Mix(hips.right,spine.right,s).Unit();
            Vec forward=side.Cross(up).Unit();
            frame[j]={up.Cross(forward),up,forward};
            center[j]=Mix(pose.joint[0]+hips.up*h,pose.joint[1]+spine.up*(h-.22f),s);
        }
        std::array<float,2> pulls{},folds{};
        for (int side:{-1,1})
        {
            const int arm=side<0 ? 10 : 13;
            const int leg=side<0 ? 4 : 7;
            folds[int(side>0)]=Ease(.08f,.844f,-pose.bone[leg].up.Unit().Dot(hips.front));
            pulls[int(side>0)]=Ease(-.78f,.85f,(pose.joint[arm+1]-pose.joint[arm]).Unit().Dot(spine.up));
        }
        for (int i=0;i<Around;++i)
        {
            const float q=2*Pi*i/Around;
            const float x=std::cos(q),z=std::sin(q);
            const float pull=pulls[int(x>0)]*x*x;
            const float d=std::abs(x);
            for (int j=0;j<Rows;++j)
            {
                const int band=std::min(j,Shoulder);
                const float h=heights[band];
                const float rib=Ease(.09f,.383f,h);
                // Diagonal folds radiate from the loaded shoulder. Wrinkles
                // bunch above the hem and relax when the player extends.
                const float wave=103*h-7*q+twist*7*x+3*std::sin(q*3+h*11);
                const float rumple=.0027f*std::sin(9*q-7*h+twist*x)+.0012f*std::sin(17*q+21*h);
                const float tension=(.0026f+.0021f*effort)*std::sin(93*h+5*x-7*z+twist*(4.f+3*z));
                const float tuck=(.0026f*std::sin(wave)+.0012f*std::sin(142*h+8*q))*(1-Ease(.051f,.21f,h));
                const float crease=(rumple+.55f*tension*(1.f-rib*.8f)+tuck)*(1.f-pull*.66f)
                    +.0036f*std::sin(85*h+14*d-5*twist*z)*pull;
                Vec local=cloth.Section(h,x,z,q,pull,crease);
                if (h<.096f)
                {
                    const float hem=1-Ease(-.018f,.096f,h);
                    const float knee=folds[int(x>0)]*Ease(.04f,.87f,z)*hem;
                    local.y+=knee*(.007f+.019f*d);
                    local.x+=x*(.004f*hem+.002f*knee);
                    local.z+=z*(.002f*hem+.009f*knee);
                }
                Vec p=center[band]+frame[band].Apply(local-Vec{0,h,0});
                Vec color=Mix(base,insert,Ease(.75f,.935f,d)*(1-Ease(.38f,.50f,h)));
                const float slash=h+.087f*x+.026f*x*x;
                if (id%4==1) color=Mix(color,insert,.77f*(1-Ease(.04f,.29f,h)));
                else if (id%4==2) color=Mix(color,insert,Ease(.323f,.362f,h));
                else if (id%4==3) color=Mix(color,insert,.78f*Ease(.141f,.20f,slash)*(1-Ease(.247f,.311f,slash)));
                else color=Mix(color,insert,.39f*Ease(.224f,.286f,slash)*(1-Ease(.329f,.394f,slash)));
                // The high-frequency embroidery is filtered by the knit shader.
                if (j==1) color=base*.50f;
                if (j>Shoulder)
                {
                    const int k=j-Shoulder;
                    const float t=std::min(1.f,k/8.f);
                    const float rim=std::max(0,k-8)*.25f;
                    const Vec target=collar+spine.Apply(cloth.Binding(x,z,rim));
                    const Vec shoulder=Vertices[Torso(i,Shoulder)].Position;
                    p=Mix(shoulder,target,t)+spine.up*(std::sin(t*Pi)*(.0029f+.003f*d));
                    color=k<8 ? base : k==8 ? base*.39f : k==11 ? edge : k==12 ? insert*.6f : insert;
                }
                const float v=5.f*(h+.031f)+std::max(0,j-Shoulder)*.071f;
                Vertices[Torso(i,j)]={p,{},color,6.f*i/Around,v};
            }
        }
        for (int side:{-1,1})
        {
            const int arm=side<0 ? 10 : 13;
            const Vec outward=spine.right*float(side);
            const Vec axis=(pose.joint[arm+1]-pose.joint[arm]).Unit();
            const Vec peak=Transport(outward,axis,spine.up);
            const Vec front=Transport(outward,axis,spine.front);
            const Vec cuff=pose.joint[arm]+axis*.171f;
            for (int i=0;i<Loop;++i)
            {
                const float angle=2*Pi*i/Loop;
                const float co=std::cos(angle),si=std::sin(angle);
                const Vec radial=peak*co+front*si;
                const Vec start=Vertices[Opening(side,i)].Position;
                const float rim=.069f+.0024f*std::sin(angle*5);
                const Vec end=cuff+radial*rim;
                for (int j=0;j<SleeveRows;++j)
                {
                    const float t=(j+1.f)/SleeveRows;
                    const Vec p=cloth.Deltoid(start,end,axis,outward,spine.up,radial,t,co,angle,j==SleeveRows-2);
                    const float u=2.f*i/Loop;
                    Vec color=Mix(base,insert,Ease(.59f,.71f,t)*.74f);
                    const int cuffBand=(id%3==0 ? 3 : 4);
                if (j==SleeveRows-cuffBand) color=Mix(insert,edge,id%3==1?.88f:.52f);
                    if (j>=SleeveRows-2) color=base*.70f;
                    if (i==Loop/4 || i==Loop*3/4) color=color*.89f;
                    Vertices[Sleeve(side,j,i)]={p,{},color,12.f+u,t*1.4f};
                }
            }
        }
        FitShorts(pose,colors);
        // Rebuild shared normals after deforming the garment. This avoids a
        // lighting seam down the sleeve when the shoulder rolls forwards.
        for (size_t i=0;i<Triangles.size();i+=3)
        {
            auto& a=Vertices[Triangles[i]];
            auto& b=Vertices[Triangles[i+1]];
            auto& c=Vertices[Triangles[i+2]];
            const Vec n=(c.Position-a.Position).Cross(b.Position-a.Position);
            a.Normal=a.Normal+n;
            b.Normal=b.Normal+n;
            c.Normal=c.Normal+n;
        }
        for (auto& v:Vertices) v.Normal=v.Normal.Unit();
    }
};
using MatchKit=PlayerKit<true>;
using BroadcastKit=PlayerKit<false>;
}
