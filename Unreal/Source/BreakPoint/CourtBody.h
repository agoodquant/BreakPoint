#pragma once
#include "ClubAssets.h"
#include "BodyPose.h"
#include "MuscleShape.h"
#include <algorithm>

namespace Harbour
{
// The original two-bone record is shared by BPS2 and BPS3.
struct BodyPoint
{
    Vec PositionA,NormalA,PositionB,NormalB,Fist,FistNormal;
    float U,V,Weight,Segment;
    bool Valid() const
    {
        if (!(Segment==4 || Segment==7 || Segment==10 || Segment==11 || Segment==13 || Segment==14)) return false;
        if (!(Weight>=0 && Weight<=1 && U>=-1 && U<=2 && V>=-1 && V<=2)) return false;
        for (Vec v:{PositionA,NormalA,PositionB,NormalB,Fist,FistNormal})
            if (!(v.Dot(v)<16)) return false;
        return true;
    }
};

struct BodyVertex : BodyPoint
{
    FingerWeights Extension{};
    void Sample(const BodyPose& pose,Vec& point,Vec& normal) const
    {
        const int j=int(Segment);
        const bool hand=j==14 || j==11;
        if (Weight<1.f)
        {
            const auto& a=pose.Parts[j];
            Vec local=PositionA,facing=NormalA;
            if (hand && Weight>0.f) pose.Wrists[j==14].Roll(Weight,local,facing);
            point=a.Point(local);
            normal=a.Normal.Apply(facing);
            if (Weight<=0.f) return;
        }
        const auto& b=pose.Parts[j+1];
        Vec local=PositionB,facing=NormalB;
        if (hand)
        {
            const auto& grip=pose.Fingers[j==14];
            grip.Curl.Sample(PositionB,Fist,NormalB,FistNormal,local,facing);
            if (j==11) pose.Guide.Apply(Extension,local,facing);
            grip.Apply(PositionB,local,facing);
        }
        Vec endpoint=b.Point(local),face=b.Normal.Apply(facing);
        if (Weight>=1.f) { point=endpoint; normal=face; }
        else
        {
            point=Mix(point,endpoint,Weight);
            normal=Mix(normal,face,Weight);
            if (hand) pose.Wrists[j==14].Flex(Weight,b.Origin,point,normal);
        }
    }
};

struct BodyMesh
{
    std::vector<BodyVertex> Vertices;
    std::vector<int32_t> Indices;
    std::vector<MuscleShape> Shapes;
    ArmSections Arms;
    TossGrip Toss;
    WristMount Mount[2];
    struct Edge {int From,To;};
    std::vector<Edge> Cuff[2];
    std::vector<int> Wrist[2];

    void BindMuscles()
    {
        Shapes.clear();
        Shapes.reserve(Vertices.size()/3);
        for (auto& wrist:Wrist) wrist.clear();
        for (int index=0;index<int(Vertices.size());++index)
        {
            MuscleShape shape;
            const auto& v=Vertices[index];
            if (shape.Bind(index,v,Arms)) Shapes.push_back(shape);
            // The forearm straddles two bind segments. Keep both sides of
            // the blend and stop at the palm before the fingers articulate.
            const int j=int(v.Segment);
            if (((j==10 || j==13) && v.Weight>0 && v.PositionB.y<-.39f) ||
                ((j==11 || j==14) && v.PositionA.y> -1.034f))
                Wrist[j>=13].push_back(index);
        }
        // Cache just the edges which can meet the moving cuff. The
        // far mesh can have two entire rings on either side of the
        // opening with no vertices close to the cuff plane.
        for (auto& band:Cuff) band.clear();
        for (size_t k=0;k<Indices.size();++k)
        {
            const int from=Indices[k],to=Indices[k%3==2 ? k-2 : k+1];
            const auto& a=Vertices[from];
            if (a.Segment!=10 && a.Segment!=13) continue;
            const auto& b=Vertices[to];
            if (b.Segment!=a.Segment || a.PositionA.y<=b.PositionA.y) continue;
            if (a.PositionA.y>=-.56f && b.PositionA.y<=-.42f)
                Cuff[a.Segment==13].push_back({from,to});
        }
    }

    // The authoring vertex format stays unchanged. Each level of detail
    // owns a sparse list of corrections in the same order as its vertices.
    template<class Sink>
    void Skin(const BodyPose& body,const MuscleLoad& load,Sink&& write) const
    {
        SkinRange(body,load,0,int(Vertices.size()),write);
    }

    template<class Sink>
    void SkinRange(const BodyPose& body,const MuscleLoad& load,int begin,int end,Sink&& write) const
    {
        auto next=begin==0 ? Shapes.begin() : std::lower_bound(Shapes.begin(),Shapes.end(),begin,
            [](const MuscleShape& shape,int vertex){return shape.Vertex<vertex;});
        for (int i=begin;i<end;++i)
        {
            Vec point,normal;
            Vertices[i].Sample(body,point,normal);
            if (next!=Shapes.end() && next->Vertex==i)
            {
                next->Apply(body,load,point,normal);
                ++next;
            }
            write(i,point,normal);
        }
    }

    // The wrist is the control point. At a string check the fingertips
    // are what should meet the racket, and hands differ between players.
    // Measure travel along the normal, allowing for the curved rim.
    float FingerGap(const Pose& pose,const BodyPose& body) const
    {
        using Hoop=RacketGeometry;
        const auto& frame=pose.bone[16];
        const Vec centre=pose.StringCentre();
        float gap=1.f;
        for (const auto& v:Vertices)
        {
            if (v.Segment!=11 || v.Weight<.99f) continue;
            Vec point,normal;
            v.Sample(body,point,normal);
            point=point-centre;
            const float x=point.Dot(frame.right)/Hoop::HalfWidth;
            const float y=point.Dot(frame.up)/Hoop::HalfLength;
            const float edge=Hoop::HalfWidth*(std::sqrt(x*x+y*y)-1);
            if (edge>Hoop::Rim) continue;
            const float rim=std::sqrt(std::max(0.f,Hoop::Rim*Hoop::Rim-edge*edge));
            gap=std::min(gap,-point.Dot(frame.front)-rim);
        }
        return gap;
    }

    void SettleFingertips(const Pose& pose,const Player& player,BodyPose& body) const
    {
        SeatHand(pose,player,body);
        // Share the full-resolution wrist frame with every camera.
        for (int side:{0,1})
        {
            const int j=11+3*side;
            body.Wrists[side].Set(Mount[side],body.Parts[j].Normal,body.Parts[j+1].Normal);
        }
    }

    void SeatHand(const Pose& pose,const Player& player,BodyPose& body) const
    {
        if (Toss.Fitted && player.ServingStance && !player.Feeding)
        {
            const float wind=player.Motion<0 ? 0.f : player.MotionTime+1.f;
            const float seat=1-Ease(ServePath::Release,ServePath::Release+.128f,wind);
            if (seat<=0.f) return;
            const Vec offset=player.Routine.Active() ? player.Routine.PalmOffset() : Vec{0,-ServePath::PalmDepth,0};
            const Vec ball=pose.joint[12]-offset;
            const Vec cup=body.Parts[12].Point(Toss.Centre(body.Fingers[0].Curl.Amount));
            ShiftWrist(pose,body,(ball-cup)*seat);
            return;
        }
        if (player.RestTime<=1 || player.Reaction>=0) return;
        const float touch=RecoveryPose(player).Touch;
        if (touch<=.39f) return;
        const float gap=FingerGap(pose,body);
        // Stop on contact throughout the approach. At full reach,
        // close the remaining gap without pulling on a passing hand.
        const float reach=gap<.001f ? 1.f : Ease(.77f,.988f,touch)*(1-Ease(.042f,.08f,gap));
        const Vec shift=pose.bone[16].front*(std::clamp(gap-.001f,-.032f,.024f)*reach);
        ShiftWrist(pose,body,shift);
    }

    static void ShiftWrist(const Pose& pose,BodyPose& body,Vec shift)
    {
        auto& wrist=body.Parts[12];
        wrist.Origin=wrist.Origin+shift;
        body.Parts[11].Segment(body.Parts[11].Origin,wrist.Origin,pose.ElbowAxis[0]);
        body.Elbows[0].Set(body.Parts[10].Normal,body.Parts[11].Normal);
    }

    void FitSleeve(int arm)
    {
        // The reference skeleton can sit several cm away from the
        // centre of a biceps. Measure each arm at the cuff and align the
        // tissue to the new shoulder/elbow axis in bind space, once.
        Vec minimum{4,0,4},maximum{-4,0,-4};
        auto inside=[arm](const BodyVertex& v)
        {
            return v.Segment==arm && v.PositionA.y<-.43f && v.PositionA.y>-.61f;
        };
        for (const auto& v:Vertices)
        {
            if (!inside(v)) continue;
            minimum.x=std::min(minimum.x,v.PositionA.x);
            minimum.z=std::min(minimum.z,v.PositionA.z);
            maximum.x=std::max(maximum.x,v.PositionA.x);
            maximum.z=std::max(maximum.z,v.PositionA.z);
        }
        if (minimum.x>=maximum.x) return;
        const Vec midpoint=(minimum+maximum)*.5f;
        float radius=.060f;
        auto radial=[&](const BodyVertex& v)
        {
            return Vec{v.PositionA.x,0,v.PositionA.z}-midpoint;
        };
        for (const auto& v:Vertices)
            if (inside(v)) radius=std::max(radius,radial(v).Length());
        for (auto& v:Vertices)
        {
            if (v.Segment!=arm) continue;
            const float u=-v.PositionA.y;
            const float strength=1-Ease(.604f,.968f,u);
            const float taper=.66f+.34f*Ease(.32f,.512f,u);
            Vec ring=radial(v)*(.060f/radius*taper);
            // Ease the taper under the fitted cuff. Preserve individual
            // arm proportions and the original elbow blend, leaving the
            // remaining space for the animated biceps and triceps.
            const float r=ring.Length();
            const float cuff=Ease(.312f,.492f,u)*(1-Ease(.63f,.831f,u));
            const float fill=std::max(0.f,.060f-r)*Ease(.022f,.043f,r);
            ring=ring+ring.Unit()*(.51f*fill*cuff);
            v.PositionA=Mix(v.PositionA,{ring.x,v.PositionA.y,ring.z},strength);
        }
    }

    // The thigh and calf have independent proportions across the cast.
    // Measure them in bind space before either LOD is created. Blend the
    // same scale over both joint weights to avoid a seam at the knee.
    void FitLeg(int leg)
    {
        constexpr float hem=.077f;
        float widest=hem,calfLeft=1.f,calfRight=-1.f;
        for (const auto& v:Vertices)
        {
            if (v.Segment!=leg) continue;
            if (-v.PositionA.y<=.834f)
                widest=std::max(widest,Vec{v.PositionA.x,0,v.PositionA.z}.Length());
            if (-v.PositionB.y>.06f && -v.PositionB.y<.48f)
            {
                calfLeft=std::min(calfLeft,v.PositionB.x);
                calfRight=std::max(calfRight,v.PositionB.x);
            }
        }
        const float thigh=hem/widest;
        const float calf=.117f/std::max(.117f,calfRight-calfLeft);
        for (auto& v:Vertices)
        {
            if (v.Segment!=leg) continue;
            const float knee=thigh+(calf-thigh)*Ease(.834f,1.04f,-v.PositionA.y);
            const float fit=knee+(1-knee)*Ease(.427f,.618f,-v.PositionB.y);
            v.PositionA.x*=fit;
            v.PositionA.z*=fit;
            v.PositionB.x*=fit;
            v.PositionB.z*=fit;
        }
    }

    bool Load(Reader data,float scale=1.f)
    {
        static_assert(sizeof(BodyPoint)==88 && sizeof(FingerWeights)==4);
        char tag[4];
        if (!data.Take(tag)) return false;
        const bool digits=!std::memcmp(tag,"BPS3",4);
        if (!digits && std::memcmp(tag,"BPS2",4)) return false;
        int32_t n,m;
        if (!data.Take(n) || !data.Take(m) || n<3 || n>125000 || m<3 || m%3 || m>750000) return false;
        const size_t base=n*sizeof(BodyPoint)+m*sizeof(int32_t);
        if (data.remaining<base || data.remaining>base+(digits ? n*sizeof(FingerWeights) : 0)) return false;
        BodyMesh body;
        body.Vertices.resize(n);
        body.Indices.resize(m);
        for (auto& v:body.Vertices)
            if (!data.Take(static_cast<BodyPoint&>(v)) || !v.Valid()) return false;
        for (auto& i:body.Indices) if (!data.Take(i) || i<0 || i>=n) return false;
        // Only the guide hand has independent finger controls. Keep
        // them on the vertex so mesh reduction preserves the binding.
        if (digits) for (auto& v:body.Vertices)
            if (v.Segment==11 && (!data.Take(v.Extension) || v.Extension.Total()>255)) return false;
        if (data.remaining) return false;
        for (int arm:{10,13}) body.FitSleeve(arm);
        for (int leg:{4,7}) body.FitLeg(leg);
        body.Toss.Fit(body.Vertices,scale);
        for (int side:{0,1}) body.Mount[side].Fit(body.Vertices,side);
        body.Arms.Fit(body.Vertices);
        body.BindMuscles();
        *this=std::move(body);
        return true;
    }
};
}
