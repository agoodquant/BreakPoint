#pragma once
#include "StrokePose.h"
#include "JawClearance.h"
#include "MuscleLoad.h"
#include "ShirtDrape.h"
#include "ShirtOcclusion.h"
#include "ShoulderDrape.h"
#include "ShirtTension.h"
#include "RibFolds.h"
#include "ShortHem.h"
#include "SleeveFit.h"
#include "SleeveSeam.h"
#include "SleeveCap.h"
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

enum class KitDetail { Broadcast, Tracking, CloseUp };
template<KitDetail Detail> struct PlayerKit
{
    struct Vertex { Vec Position,Normal,Color; float U,V; };
    Vec Collar;
    std::vector<Vertex> Vertices;
    std::vector<ShirtTension> Tension;
    std::vector<int> Triangles;
    SleeveSeam Seams;

    // The tracking view resolves the folds across the shoulder blades,
    // but a close-up shirt would have more vertices than visible pixels.
    static constexpr bool Close=Detail==KitDetail::CloseUp,Track=Detail==KitDetail::Tracking;
    static constexpr int Around=Close?96:Track?56:36, Arc=Close?11:Track?6:4;
    static constexpr int Underarm=Close?35:Track?21:14, Shoulder=Close?55:Track?34:23;
    static constexpr int Loop=4*Arc+2*(Shoulder-Underarm);
    static constexpr int NeckEdge=Shoulder+12;
    static constexpr int Rows=NeckEdge+1+(Close || Track ? 2 : 0);
    static constexpr int SleeveRows=Close?23:Track?13:9;
    static constexpr int ShirtCount=Rows*Around+2*Loop*SleeveRows;
    static constexpr int LegLoop=Close?64:Track?40:28, LegRows=Close?27:Track?16:11;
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
        Seams.Bind(*this);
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

    void FitShorts(const Pose& pose,const KitPalette& colors,const ClothMotion& motion,int id)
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
            const Vec trail=motion.Offset(ClothMotion::LeftShort+int(side>0));
            const float width=Profile(id).Width-1.f;
            for (int i=0;i<LegLoop;++i)
            {
                const float q=2*Pi*i/LegLoop;
                const float x=std::sin(q),z=-std::cos(q);
                const float lateral=std::max(x,0.f),inner=std::max(-x,0.f);
                const float seamHeight=.031f-.169f*inner;
                const Vec seam{side*.185f*lateral,seamHeight,.120f*z};
                const float vent=Ease(.871f,1.f,x);
                const float depth=ShortHem::Depth(x,z,id);
                const Vec normal=thigh.right*(side*x)+thigh.front*z;
                const float free=normal.Dot(trail);
                const float play=std::max(-.004f,free*.71f);
                const float flutter=trail.Dot(thigh.up)*(ShortHem::Slide-ShortHem::Drift);
                for (int j=0;j<=LegRows;++j)
                {
                    const float t=float(j)/LegRows;
                    const float line=25*t+3*x-3*z+75.f*free;
                    const float crease=std::sin(line)*std::abs(flex)*(.0021f+.0028f*lateral);
                    const float fold=.0026f*std::sin(8*q-3*t+43.f*free)+.0018f*std::sin(13*q+6*t)+crease;
                    const float trim=(j==LegRows-1?.00145f:0.f);
                    const float drape=std::sin(t*Pi)*(.0091f+.006f*lateral-.0045f*inner)+t*(fold+trim);
                    const Vec rim{side*x*(.096f-.006f*inner+.046f*width),-depth,ShortHem::Front+(.095f+.042f*width)*z};
                    Vec local=Mix(seam,rim+Vec{side*.095f,0,0},t);
                    local.x+=side*x*drape;
                    local.z+=z*drape;
                    const Vec seated=pose.joint[0]+hip.Apply(local);
                    const Vec raised=pose.joint[leg]+thigh.Apply(local-Vec{side*.095f,0,0});
                    // Transfer motion along the panel, including at the long
                    // inside seam. Using height alone pulls adjacent columns
                    // apart when the thigh comes up on the first step.
                    const float depthAlongLeg=.68f*(t*.327f-.018f)-.32f*local.y;
                    const float flexWeight=Ease(.001f,.231f,depthAlongLeg)*Ease(0,.22f,t);
                    const float loosen=Ease(.33f,.961f,t);
                    const Vec swing=(normal*play+(trail-normal*free)*ShortHem::Drift+thigh.up*flutter)*loosen;
                    const Vec position=Waistband(Mix(seated,raised,flexWeight)+swing,pose.joint[0],hip,t);
                    Vec color=cloth;
                    if (j==LegRows-2 || (i==LegLoop/4 && j<LegRows-2)) color=stripe;
                    if (j==LegRows) color=cloth*.53f;
                    const float occlusion=1-.31f*inner-.105f*vent*(1-Ease(.167f,.492f,t));
                    color=color*((.51f+.377f*Ease(.151f,.448f,t)+fold*17.f)*occlusion);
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

    struct SerialPanels
    {
        template<class Work>
        void operator()(int count,const Work& fit) const
        {
            for (int i=0;i<count;++i) fit(i);
        }
    };

    template<class Panels=SerialPanels>
    void Fit(const Pose& pose,bool away,float time,float effort,int id=-1,
             const ClothMotion& motion={},float sweat=0.f,const MuscleLoad& load={},const SleeveFit* fitted=nullptr,
             const Panels& panels={})
    {
        if (id<0) id=away?1:0;
        const auto colors=KitPalette::Of(id);
        const Vec base=colors.Base,insert=colors.Insert,edge=colors.Edge;
        const auto& spine=pose.bone[1];
        const auto& hips=pose.bone[0];
        const float clock=motion.Warm ? motion.Clock : time;
        // The recorded stroke takes over from quiet breathing. Do not
        // advance a separate respiration clock while the tape is held.
        const float breath=std::sin(clock*2.54f+.37f*id)*(1-.84f*load.Flow);
        const float twist=spine.front.Dot(hips.right);
        const ShirtDrape cloth{breath,twist,effort,(id+id/3)%3,Profile(id).Width};
        const Vec neck=pose.joint[3]+Vec{0,-.160f,-.037f};
        const Vec neckBase=JawClearance::Base(pose);
        // The neck opening follows the trapezius as the shoulders
        // tilt. It stays on the jersey when the eyes track a high toss.
        const float toss=Ease(.11f,.63f,pose.bone[3].front.y);
        const Vec offset=Mix(neck-neckBase,spine.up*.012f,toss);
        Vec shift=offset*std::min(1.f,.059f/std::max(offset.Length(),.001f));
        // A player looks forward independently of the breastbone. Limit
        // the slip of the opening along the chest while keeping its tilt.
        const float collarDepth=shift.Dot(spine.front);
        shift=shift+spine.front*(std::clamp(collarDepth,-.030f,.015f)-collarDepth);
        const float sink=shift.Dot(spine.up);
        shift=shift+spine.up*std::max(0.f,-.008f-sink);
        const bool fittedNeck=StrokeBreath::Fitted(id);
        Vec collar=neckBase+shift+spine.up*(.0041f*load.Expansion+.0028f*load.Brace);
        if (fittedNeck) collar=collar-spine.up*JawClearance::Compression(pose,collar);
        Collar=collar;
        // Approximate the part of the sky occluded by the chin. A lowered
        // head shadows the collar on the side the player is looking at.
        if constexpr (Close) Tension.resize(fittedNeck ? ShirtCount : 0);
        const Vec jaw=pose.joint[3]+pose.bone[3].front*.067f-pose.bone[3].up*.084f;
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
        std::array<Vec,2> blades{};
        std::array<Vec,2> upper{};
        std::array<ShoulderDrape,2> shoulders{};
        for (int side:{-1,1})
        {
            const int arm=side<0 ? 10 : 13;
            const int leg=side<0 ? 4 : 7;
            folds[int(side>0)]=Ease(.08f,.844f,-pose.bone[leg].up.Unit().Dot(hips.front));
            // The elbow follows the hand as it leaves the racket. Cut the
            // cuff perpendicular to the fitted arm and pull the yoke along it.
            const int index=int(side>0);
            upper[index]=fitted ? fitted->Band[index].Axis : (pose.joint[arm+1]-pose.joint[arm]).Unit();
            shoulders[index]=ShoulderDrape::Fit(pose,load,index,upper[index]);
            pulls[index]=Ease(-.78f,.85f,upper[index].Dot(spine.up));
            blades[int(side>0)]=pose.joint[arm]-pose.joint[1]-spine.Apply({side*.205f,.25f,0});
        }
        // The collar reads the shoulder in its own column. Finish every
        // column before mounting either sleeve at the armholes.
        panels(Around,[&](int i)
        {
            const float q=2*Pi*i/Around;
            const float x=std::cos(q),z=std::sin(q);
            const float pull=pulls[int(x>0)]*x*x;
            const float d=std::abs(x);
            const auto& shoulderPanel=shoulders[int(x>0)];
            const float tighten=load.Shoulder[int(x>0)]*d;
            const Vec lag=Mix(motion.Offset(ClothMotion::LeftHem),motion.Offset(ClothMotion::RightHem),.5f+.5f*x);
            const float slack=lag.y+.52f*lag.Dot(hips.front)*z+.43f*lag.Dot(hips.right)*x;
            const auto tensionLine=ShirtTension::Chest(shoulderPanel,x,z,twist,slack);
            for (int j=0;j<=NeckEdge;++j)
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
                    +.0036f*std::sin(85*h+14*d-5*twist*z)*pull+cloth.Crease(h,x,z,slack);
                Vec local=cloth.Section(h,x,z,q,pull,crease);
                if (load.Expansion!=0 || load.Brace!=0)
                    local=local+ShirtDrape::Inflate(h,x,z,load.Expansion,load.Brace);
                if (h<.096f)
                {
                    const float hem=1-Ease(-.018f,.096f,h);
                    const float knee=folds[int(x>0)]*Ease(.04f,.87f,z)*hem;
                    local.y+=knee*(.007f+.019f*d);
                    local.x+=x*(.004f*hem+.002f*knee);
                    local.z+=z*(.002f*hem+.009f*knee);
                }
                Vec p=center[band]+frame[band].Apply(local-Vec{0,h,0});
                // The shoulder seam follows the scapula. A reaching
                // arm takes slack out of the chest panel and pulls a
                // diagonal fold across the back toward the sleeve.
                const float yoke=Ease(.227f,.49f,h)*x*x;
                const auto panel=shoulderPanel.Panel(h,x,z);
                const float press=.008f*tighten*yoke;
                p=p+blades[int(x>0)]*(.76f*yoke)+frame[band].Apply(Vec{x*press,0,z*press}+panel.Offset);
                if (j<=Shoulder)
                    p=ShirtDrape::FreePanel(h,x,z,lag,motion.Offset(ClothMotion::Back),p,frame[band]);
                Vec color=Mix(base,insert,Ease(.75f,.935f,d)*(1-Ease(.38f,.50f,h)));
                const float slash=h+.087f*x+.026f*x*x;
                if (id%4==1) color=Mix(color,insert,.77f*(1-Ease(.04f,.29f,h)));
                else if (id%4==2) color=Mix(color,insert,Ease(.323f,.362f,h));
                else if (id%4==3) color=Mix(color,insert,.78f*Ease(.141f,.20f,slash)*(1-Ease(.247f,.311f,slash)));
                else color=Mix(color,insert,.39f*Ease(.224f,.286f,slash)*(1-Ease(.329f,.394f,slash)));
                // The high-frequency embroidery is filtered by the knit shader.
                if (j==1) color=base*.50f;
                color=color*(panel.Shade*ShirtDrape::Shade(h,x,z,crease,sweat,pull));
                if (j>Shoulder)
                {
                    const int k=j-Shoulder;
                    const float t=std::min(1.f,k/8.f);
                    const float rim=std::max(0,k-8)*.25f;
                    const Vec target=collar+spine.Apply(cloth.Binding(x,z,rim));
                    const Vec shoulder=Vertices[Torso(i,Shoulder)].Position;
                    p=Mix(shoulder,target,t)+spine.Apply(cloth.Yoke(x,z,pull,t));
                    // Let the trapezius fill out on the loaded side
                    // without moving the sleeve or collar seams.
                    if (fittedNeck) p=p+spine.Apply(ShirtTension::Yoke(shoulderPanel,x,z,t));
                    else p=p+spine.up*((.012f*tighten*(1-.48f*z)+shoulderPanel.Yoke(x,z))*4.f*t*(1-t));
                    const float occlusion=1-.16f*t-.087f*(1-d);
                    if (k<8) color=Mix(color,base*occlusion,t);
                    else if (k==8) color=base*.48f;
                    else if (k==12) color=base*.316f;
                    else color=Mix(insert,edge,k==10 ? .84f : .22f)*occlusion;
                    if (fittedNeck)
                    {
                        const float close=1-Ease(.04f,.178f,(p-jaw).Length());
                        const float shade=.29f*close+.17f*Ease(.48f,1.f,t)+.141f*rim;
                        color=color*(1-shade);
                    }
                }
                const float v=5.f*(h+.031f)+std::max(0,j-Shoulder)*.071f;
                Vertices[Torso(i,j)]={p,{},color,6.f*i/Around,v};
                if constexpr (Close) if (fittedNeck) Tension[Torso(i,j)]=tensionLine;
            }
            if constexpr (Close || Track)
            {
                // Turn the binding down and under the collar. During a
                // high toss the camera can see inside the back of the shirt.
                const auto& lip=Vertices[Torso(i,NeckEdge)];
                const Vec radial=spine.right*x+spine.front*z;
                auto facing=[&](int row,float drop,float inset,float light)
                {
                    const int index=Torso(i,NeckEdge+row);
                    const Vec p=lip.Position-spine.up*drop-radial*inset;
                    Vertices[index]={p,{},base*light,lip.U,lip.V+.056f*row};
                    if constexpr (Close) if (fittedNeck) Tension[index]=tensionLine;
                };
                facing(1,.0065f,.0017f,.084f);
                facing(2,.0165f,.0135f,.038f);
                if (fittedNeck)
                {
                    // Both anchors are in this column. Adjacent strips
                    // can be fitted concurrently without reading a fold
                    // another worker has already moved.
                    const Vec seam=Vertices[Torso(i,Underarm)].Position-Vertices[Torso(i,Close?3:2)].Position;
                    const RibFolds foldsAtWaist(seam,hips.front*x-hips.right*z,x,z,twist,pull);
                    for (int j=1;j<Underarm;++j)
                    {
                        auto& v=Vertices[Torso(i,j)];
                        const float lift=foldsAtWaist.Lift(heights[j]);
                        v.Position=v.Position+(frame[j].right*x+frame[j].front*z)*lift;
                        v.Color=v.Color*(1+lift*(lift<0 ? 24.f : 5.f));
                    }
                }
            }
            if (fittedNeck)
                ShirtTension::RoundYoke<Close>(z,Shoulder,[&](int j)->Vec&{return Vertices[Torso(i,j)].Position;});
        });
        // The two legs share inseam vertices. Keep them in a single
        // pass, independent of the left and right sleeves.
        panels(3,[&](int panel)
        {
            if (panel==2)
            {
                FitShorts(pose,colors,motion,id);
                return;
            }
            const int side=panel==0 ? -1 : 1;
            const int arm=side<0 ? 10 : 13;
            const Vec outward=spine.right*float(side);
            const Vec axis=upper[int(side>0)];
            const Vec peak=Transport(outward,axis,spine.up);
            const Vec front=Transport(outward,axis,spine.front);
            const auto* band=fitted ? &fitted->Band[int(side>0)] : nullptr;
            const Vec cuff=band ? band->Centre : pose.joint[arm]+axis*.171f;
            const float force=load.Shoulder[int(side>0)];
            const auto& shoulder=shoulders[int(side>0)];
            const Vec lag=motion.Offset(ClothMotion::LeftSleeve+int(side>0));
            for (int i=0;i<Loop;++i)
            {
                const float angle=2*Pi*i/Loop;
                const float co=std::cos(angle),si=std::sin(angle);
                const Vec radial=peak*co+front*si;
                const Vec start=Vertices[Opening(side,i)].Position;
                const float press=radial.Dot(lag);
                // Ribbed binding follows the upper arm more closely
                // than the cloth above it. Keep a little ease at rest.
                const float rim=band ? band->Radius(radial,press,force) :
                    .0669f+.00104f*std::sin(angle*5)+.00153f*force+std::clamp(press*.17f,-.00061f,.00126f);
                const Vec end=cuff+radial*rim;
                ShoulderDrape::SleeveStrip strip;
                SleeveCap cap;
                if constexpr (Close || Track)
                    if (fittedNeck)
                    {
                        const float span=(end-start).Length();
                        strip=shoulder.Strip(span,co,si);
                        cap=SleeveCap::Fit(*this,side,i,start,span);
                    }
                for (int j=0;j<SleeveRows;++j)
                {
                    const float t=(j+1.f)/SleeveRows;
                    const float bunch=4*t*(1-t);
                    const float ridge=.21f*press*std::sin(18*t+angle*3.f);
                    const auto fold=strip.Gather(t);
                    const float flex=.0041f*force*(.8f+.2f*co)+shoulder.Sleeve(t,co,si)+fold.Height;
                    const Vec arch=cloth.Deltoid(start,end,axis,outward,spine.up,radial,t,co,angle,j==SleeveRows-2);
                    const Vec p=cap.Shape(start,end,arch,(lag*.32f+radial*(ridge+flex))*bunch,t);
                    const float u=2.f*i/Loop;
                    Vec color=Mix(base,insert,Ease(.59f,.71f,t)*.74f);
                    const int cuffBand=(id%3==0 ? 3 : 4);
                    if (j==SleeveRows-cuffBand) color=Mix(insert,edge,id%3==1?.88f:.52f);
                    if (j>=SleeveRows-2) color=base*.70f;
                    color=color*((1.f-.27f*std::max(0.f,-co)*(1-t)+ridge*17.f)*fold.Shade);
                    if (i==Loop/4 || i==Loop*3/4) color=color*.89f;
                    Vertices[Sleeve(side,j,i)]={p,{},color,12.f+u,t*1.4f};
                    if constexpr (Close) if (fittedNeck)
                        Tension[Sleeve(side,j,i)]=ShirtTension::Sleeve(strip);
                }
            }
            if constexpr (Close || Track) if (fittedNeck) SleeveCap::Smooth(*this,side);
        });
        if constexpr (Close || Track) Seams.Relax(Vertices,Close?4:2);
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
        if constexpr (Close || Track)
        {
            if (!fittedNeck) return;
            const ShirtOcclusion ambient(pose);
            panels(4,[&](int section)
            {
                for (int i=section*ShirtCount/4;i<(section+1)*ShirtCount/4;++i)
                {
                    auto& v=Vertices[i];
                    v.Color=v.Color*ambient.Light(v.Position,v.Normal);
                }
            });
        }
    }
};
using MatchKit=PlayerKit<KitDetail::CloseUp>;
using TrackingKit=PlayerKit<KitDetail::Tracking>;
using BroadcastKit=PlayerKit<KitDetail::Broadcast>;
}
