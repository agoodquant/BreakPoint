#pragma once
// Shared implementation for the editor automation tests and standalone runner.
#include "../Source/BreakPoint/Apparel.h"
#include "../Source/BreakPoint/RallyResolution.h"
#include "../Source/BreakPoint/Menu.h"
#include "../Source/BreakPoint/SoundBank.h"
#include "../Source/BreakPoint/MatchKit.h"
#include "../Source/BreakPoint/PlayerFocus.h"
#include "../Source/BreakPoint/NeckExtension.h"
#include "../Source/BreakPoint/NeckMuscle.h"
#include "../Source/BreakPoint/MouthLight.h"
#include "../Source/BreakPoint/FaceLight.h"
#include "../Source/BreakPoint/FaceSample.h"
#include "../Source/BreakPoint/ArmSurface.h"
#include "../Source/BreakPoint/LegSurface.h"
#include "../Source/BreakPoint/GripLight.h"
#include "../Source/BreakPoint/PalmLight.h"
#include "../Source/BreakPoint/CourtGroom.h"
#include "../Source/BreakPoint/SkinMoisture.h"
#include "../Source/BreakPoint/PlayerLayers.h"
#include "../Source/BreakPoint/CourtDetail.h"
#include "../Source/BreakPoint/PlayerRecords.h"
#include "../Source/BreakPoint/RacketFeedback.h"
#include "../Source/BreakPoint/RacketCap.h"
#include "../Source/BreakPoint/FeltLift.h"
#include <map>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

#include <filesystem>
#include "../Source/BreakPoint/MatchSamples.h"
#include "../Source/BreakPoint/AudioTrack.h"
#include "../Source/BreakPoint/BallCover.h"
#include "../Source/BreakPoint/RacketFlex.h"
#include "../Source/BreakPoint/ImpactLens.h"
#include "../Source/BreakPoint/MatchFootage.h"
#include "../Source/BreakPoint/ShotPlayback.h"
#include "../Source/BreakPoint/WatchPoints.h"
#include "../Source/BreakPoint/FinishControls.h"
#include "../Source/BreakPoint/MatchPilot.h"
#include "../Source/BreakPoint/CourtsideLens.h"
#include "../Source/BreakPoint/CloseUpLens.h"
#include "../Source/BreakPoint/SurfaceDirection.h"
#include "../Source/BreakPoint/ReactionLens.h"
#include "../Source/BreakPoint/BaselineLens.h"
#include "../Source/BreakPoint/NetGame.h"
#include "../Source/BreakPoint/SolanaLens.h"
#include "../Source/BreakPoint/SolanaWarmup.h"
#include "CameraTrace.h"

namespace HarbourChecks
{
using namespace Harbour;
struct Failure { const char* Reason; };
inline std::filesystem::path Root{"Unreal"};
std::filesystem::path LocalFile(const char* relative)
{
    return Root / relative;
}

constexpr float Dt = 1.f / 120.f;
void Check(bool passed, const char* condition)
{
    if (!passed) throw Failure{condition};
}

void Serve(Rally& g, Stroke shot, float aim)
{
    g.Step(Dt, 0, 0, true, shot);
    for (int i=0; i<300 && !g.Hits; ++i)
        g.Step(Dt, aim, 0, g.Toss()<g.IdealRelease(), shot);
    Check(g.Hits==1, "serve contact");
}

void LateBlock(int surface)
{
    Rally g;
    g.Surface=surface;
    Serve(g,Stroke::Drive,0);
    const float speedAtServe=g.LastSpeed;
    float peak=0, landing=0, block=0;
    const Player& human=g.Players[0];
    for (int i=0; i<900 && g.State==Phase::InPlay && g.Hits<4; ++i)
    {
        bool press=g.Hits==2 && g.ball.Z-human.Z<1.5f;
        float dx=g.TargetX-Sign(g.TargetX)*.5f-human.X;
        float step=g.Hits==2 && !press && std::abs(dx)>.12f ? float(Sign(dx)) : 0.f;
        float vy=g.ball.Vy;
        g.Step(Dt,step,0,press,Stroke::Drive);
        if (g.Hits==3)
        {
            Check(g.LateReturn,"late contact");
            peak=std::max(peak,g.ball.Y);
            if (g.bounces==1) landing=g.LandingZ;
            block=g.LastSpeed;
        }
        if (g.Hits==4)
            Check(vy>0 && g.RisingDrive && g.Players[1].Z<9 && g.LastSpeed>block*1.65f,"attack on the rise");
    }
    std::printf("Surface %d, hits %d, block %.1f km/h, peak %.2f m, landing %.2f m, attack %.1f km/h\n",
                surface,g.Hits,block,peak,landing,g.LastSpeed);
    Check(g.ServeSpeed==speedAtServe && g.ServeSpeed!=g.LastSpeed,"speed board retains the delivery");
    Check(g.Hits==4 && peak>2.65f && landing>4 && landing<7 && block<70,"short, high reply");
}

void CheckRibFolds()
{
    const Vec tangent{0,0,1};
    float previous=2.f;
    for (int n=0;n<=180;++n)
    {
        const float span=.266f+.001f*n;
        const RibFolds strip({0,span,0},tangent,1,0,0,0);
        Check(strip.Lift(0)==0 && strip.Lift(.339f)==0,"the belt and armhole stay pinned");
        float height=0;
        for (int y=0;y<=339;++y)
        {
            const float lift=strip.Lift(.001f*y);
            Check(lift>-.009f && lift<.016f,"shirt stays close to the ribs");
            height=std::max(height,lift);
        }
        Check(height<=previous+.00001f,"the flank smooths out as it lengthens");
        previous=height;
    }
    const RibFolds loaded({0,.286f,0},tangent,1,0,0,0);
    const RibFolds swept({0,.286f,.085f},tangent,1,0,0,0);
    Check(previous<.0025f && loaded.Lift(.211f)>.009f,"compression lifts the fold off the body");
    Check(loaded.Lift(.064f)>swept.Lift(.064f),"the hem pulls the fold sideways");
}

void CheckShirtLight()
{
    // A forearm moves over a point on the shirt and lifts away.
    const Vec surface{},out{0,0,1};
    const auto cast=[&](float x,float z,Vec normal)
    {
        ShirtOcclusion::Capsule limb({x,-.22f,z},{x,.22f,z},.05f);
        return limb.Cover(surface,normal);
    };
    float prior=cast(0,.058f,out);
    Check(prior>.62f && prior<=1.f && cast(0,-.058f,out)==0.f,"cloth shadows face the limb");
    Check(cast(0,.058f,{0,0,-1})==0.f,"cloth back remains clear");
    Check(cast(0,.096f,out)<prior,"moving the elbow away restores light");
    for (int step=1;step<=250;++step)
    {
        const float shade=cast(.001f*step,.058f,out);
        Check(shade>=0 && shade<=prior && prior-shade<.032f,"soft moving arm shadow");
        prior=shade;
    }
    Check(prior==0,"distant arm clears the shirt");

    ShoulderDrape drape;
    drape.Chest=.81f;
    drape.Blade=.53f;
    drape.Raise=.7f;
    drape.Leading=.82f;
    for (int i=0;i<40;++i)
    {
        const float angle=2*Pi*i/40.f;
        const auto slack=drape.Strip(.06f,std::cos(angle),std::sin(angle));
        const auto taut=drape.Strip(.31f,std::cos(angle),std::sin(angle));
        float gathered=0,extended=0;
        for (int step=0;step<=100;++step)
        {
            const float t=step*.01f;
            const auto pleat=slack.Gather(t);
            Check(std::abs(pleat.Height)<.009f && pleat.Shade>.35f && pleat.Shade<1.24f,"bounded sleeve folds");
            if (step==0 || step>92) Check(pleat.Height==0 && pleat.Shade==1,"fold clears both bindings");
            gathered+=std::abs(pleat.Height);
            extended+=std::abs(taut.Gather(t).Height);
        }
        Check(gathered>1.6f*extended && extended>.002f,"sleeve releases with reach");
    }
}

template<class Fabric> void CheckKit(const Rig& rig)
{
    Fabric kit;
    // Shared edges have opposite winding. Only cuffs, neckline and hem are open.
    std::map<std::pair<int,int>,int> counts,orientation;
    for (size_t i=0;i<kit.Triangles.size();i+=3)
    for (int j=0;j<3;++j)
    {
        int a=kit.Triangles[i+j],b=kit.Triangles[i+(j+1)%3];
        Check(a>=0 && a<Fabric::PanelCount && a!=b,"shirt indices");
        auto edge=std::make_pair(std::min(a,b),std::max(a,b));
        ++counts[edge];
        orientation[edge]+=a>b ? 1 : -1;
    }
    int open=0;
    for (const auto& [edge,count]:counts)
    {
        if (count==1) ++open;
        else Check(count==2 && orientation[edge]==0,"continuous seam and orientation");
    }
    Check(open==2*(Fabric::Around+Fabric::Loop)+3*Fabric::LegLoop,"open edges only on collars, hems and cuffs");

    float largest=0;
    for (int shot:{-1,0,1,2})
    for (int step=0;step<41;++step)
    {
        Player player;
        player.Motion=shot;
        player.MotionTime=step/20.f-1;
        player.Run=shot==-1?.9f:.16f;
        player.Stride=step/41.f;
        Pose pose;
        pose.Sample(rig,player);
        const auto load=MuscleLoad::From(pose,player);
        kit.Fit(pose,step%2==0,step*.1f,player.Run,-1,player.Cloth,0.f,load);
        if (step%10==0)
        {
            // Reverse both work lists. A cuff reading an unfinished column
            // or a shared seam written by two tasks changes the result.
            Fabric reversed;
            reversed.Fit(pose,step%2==0,step*.1f,player.Run,-1,player.Cloth,0.f,load,nullptr,
                [](int count,const auto& panel){while (count) panel(--count);});
            for (int index:kit.Triangles)
            {
                const auto& a=kit.Vertices[index];
                const auto& b=reversed.Vertices[index];
                Check((a.Position-b.Position).Length()<1.e-6f && (a.Normal-b.Normal).Length()<1.e-5f &&
                      (a.Color-b.Color).Length()<1.e-6f && a.U==b.U && a.V==b.V,
                      "panel scheduling preserves seams, normals and colour");
            }
        }
        for (size_t i=0;i<kit.Triangles.size();i+=3)
        for (int j=0;j<3;++j)
        {
            const auto& a=kit.Vertices[kit.Triangles[i+j]];
            const auto& b=kit.Vertices[kit.Triangles[i+(j+1)%3]];
            float length=(a.Position-b.Position).Length();
            Check(std::isfinite(length) && std::isfinite(a.Normal.Length()),"finite animated fabric");
            largest=std::max(largest,length);
        }
        if constexpr (Fabric::Close || Fabric::Track)
        {
            const auto& spine=pose.bone[1];
            for (int i=0;i<Fabric::Around;++i)
            {
                const float q=2*Pi*i/Fabric::Around;
                const Vec outward=spine.right*std::cos(q)+spine.front*std::sin(q);
                const auto& lip=kit.Vertices[Fabric::Torso(i,Fabric::NeckEdge)];
                const auto& fold=kit.Vertices[Fabric::Torso(i,Fabric::NeckEdge+1)];
                const auto& inside=kit.Vertices[Fabric::Torso(i,Fabric::Rows-1)];
                Check((lip.Position-fold.Position).Dot(spine.up)>.006f &&
                      (fold.Position-inside.Position).Dot(spine.up)>.009f &&
                      (lip.Position-inside.Position).Dot(outward)>.012f &&
                      fold.Normal.Dot(outward)<-.45f && inside.Normal.Dot(outward)<-.32f &&
                      inside.Color.Length()<lip.Color.Length(),
                      "lining faces into the neck opening and darkens below the rim");
            }
        }
        for (int side:{-1,1})
        {
            const int leg=side<0?4:7;
            for (int k=0;k<Fabric::LegLoop;++k)
            {
                for (int j=0;j<=Fabric::LegRows/3;++j)
                {
                    const Vec q=kit.Vertices[Fabric::ShortLeg(side,j,k)].Position-pose.joint[0];
                    if (q.Dot(pose.bone[0].up)<-.041f) continue;
                    const float x=q.Dot(pose.bone[0].right)/.184f;
                    const float z=q.Dot(pose.bone[0].front)/.125f;
                    Check(x*x+z*z<1.001f,"waistband under the shirt");
                }
                const auto& v=kit.Vertices[Fabric::ShortLeg(side,Fabric::LegRows,k)];
                const auto& thigh=pose.bone[leg];
                const Vec radial=v.Position-pose.joint[leg];
                const float length=radial.Dot(thigh.up.Unit());
                Check(length<-.24f && length>-.34f && v.Normal.Dot(radial-thigh.up.Unit()*length)>0,
                    "each hem stays on the correct thigh and faces outward");
            }
            const int arm=side<0?10:13;
            Vec axis=(pose.joint[arm+1]-pose.joint[arm]).Unit();
            for (int k=0;k<Fabric::Loop;++k)
            {
                const auto& v=kit.Vertices[Fabric::Sleeve(side,Fabric::SleeveRows-1,k)];
                const Vec radial=v.Position-pose.joint[arm]-axis*.171f;
                Check(std::abs(radial.Dot(axis))<.0001f && radial.Length()>.065f &&
                      radial.Length()<.077f && radial.Dot(v.Normal)>0,"cuff follows arm, faces out");
            }
        }
    }
    std::printf("164 shirt and shorts poses with %d vertices, largest edge %.2f cm\n",Fabric::PanelCount,largest*100);
    Check(largest<.09f,"no stretched garment edges");
}

void CheckLayers(const Athlete& athlete)
{
    for (bool away : {false,true})
    for (int style=0;style<=2;++style)
    {
        const PlayerLayers layers{away,style>=1,style==2};
        size_t original=0,visible=0;
        std::vector<int32_t> vertices,indices;
        for (int part=0;part<int(athlete.parts.size());++part)
        {
            const auto& src=athlete.parts[part];
            layers.Bind(part,src,vertices,indices);
            original+=src.vertices.size();
            visible+=vertices.size();
            Check(indices.size()%3==0 && indices.size()<=src.indices.size(),"visible triangles");
            if (!layers.Head) Check(indices.size()==src.indices.size(),"classic mesh intact");
            if (layers.Head && part>=1 && part<=3) Check(indices.empty(),"no duplicate eyes");
            std::vector<int> usage(vertices.size());
            size_t out=0;
            for (size_t i=0;i<src.indices.size();i+=3)
            {
                bool keep=true;
                for (int j=0;j<3;++j) keep&=layers.Visible(part,src.vertices[src.indices[i+j]]);
                if (!keep) continue;
                for (int j:{1,0,2})
                {
                    Check(out<indices.size() && size_t(indices[out])<vertices.size(),"valid draw index");
                    int index=indices[out++];
                    ++usage[index];
                    Check(vertices[index]==src.indices[i+j],"original triangle and winding preserved");
                }
            }
            Check(out==indices.size(),"no extra triangles");
            for (int used:usage) Check(used>0,"every animated vertex is rendered");
        }
        if (layers.Kit)
        {
            Check(visible<original,"removed hidden vertex work");
            std::printf("Player %d transforms %zu of %zu original vertices\n",int(away),visible,original);
        }
    }
}

void CheckGaze(const Rig& rig)
{
    Check(PlayerFocus::BlinkAt(1.65f)>.99f && PlayerFocus::BlinkAt(2.f)==0,"eyelids close and reopen");
    for (bool away:{false,true})
    {
        const float side=away?-1.f:1.f;
        Player player;
        player.Z=-side*11.f;
        Pose pose;
        pose.Sample(rig,player);
        const Vec torso=pose.bone[1].front;
        PlayerFocus focus;
        focus.Track(player,pose,{3.2f,1.f,player.Z+side*2.8f},true,away,false,0.f,Dt);
        Check(focus.Yaw*side>.24f && focus.EyesX*side>.03f,"gaze in local court space");
        const float previous=focus.Yaw;
        focus.Track(player,pose,{-4.f,1.f,player.Z+side*2.f},true,away,false,0.f,Dt);
        Check(std::abs(previous-focus.Yaw)<.16f,"no instantaneous change of head direction");
        player.Motion=0;
        player.MotionTime=0;
        for (int i=0;i<48;++i)
            focus.Track(player,pose,{0,3.3f,player.Z+side*.37f},true,away,false,1.65f,Dt);
        Check(focus.Pitch<-.5f && focus.EyesY<0,"track a high toss");
        Check(focus.Exertion>.9f && focus.Blink==0,"eyes stay open through contact");
        Check((torso-pose.bone[1].front).Length()<.00001f,"gaze independent of unit turn");
        Check(focus.LidFollow>0,"upper eyelid follows a high gaze");
        const float far=focus.Vergence;
        for (int i=0;i<52;++i)
            focus.Track(player,pose,{0,1.67f,player.Z+side*.46f},true,away,false,2.f,Dt);
        Check(focus.Vergence>far*1.5f && focus.Vergence<=3.126f,"eyes converge on a closer ball");
        player.Motion=-1;
        player.RestTime=1.f;
        player.Reaction=1;
        for (int i=0;i<80;++i)
            focus.Track(player,pose,{},false,away,false,2.5f,Dt);
        Check(focus.Reaction>.75f && focus.Vergence<.14f,"release gaze after winning a point");
        player.Reaction=-1;
        for (int i=0;i<80;++i)
            focus.Track(player,pose,{},false,away,false,3.f,Dt);
        Check(focus.Reaction<-.75f,"reaction to a lost point");
    }
    std::puts("Gaze, blink and impact checks passed");
}

#include "DriveTest.h"
#include "ArmSurfaceTest.h"
#include "LegSurfaceTest.h"
#include "GroomTest.h"

void CheckBody(const Rig& rig)
{
    int tested=0;
    CourtWear kit;
    kit.Build({.3f,.6f,.8f},{.8f,.4f,.45f});
    CourtWear small;
    AtCourtDistance(kit,small);
    CourtWear tracked;
    AtCourtDistance(kit,tracked,1.44f);
    Check(tracked.Vertices.size()>small.Vertices.size() && tracked.Vertices.size()<kit.Vertices.size()*.73f,
          "preserve the tread at tracking distance");
    Check(small.Vertices.size()<kit.Vertices.size()*.62f,"fewer footwear vertices at distance");
    for (const auto* detail:{&kit,&tracked,&small})
    {
        int stitches=0;
        for (const auto& v:detail->Vertices) stitches+=int(v.Stitch>=0);
        Check(stitches==2*WristFit::Around*(WristFit::Rows+1),"preserve both edges of the elastic");
    }
    for (int j=0;j<=WristFit::Rows;++j)
    for (int i=0;i<WristFit::Around;++i)
    {
        const auto here=WristFit::Thread(WristFit::Stitch(i,j));
        const auto next=WristFit::Thread(WristFit::Stitch((i+1)%WristFit::Around,j));
        Check(std::abs(here.x*here.x+here.y*here.y-1.f)<.00001f &&
              std::abs(here.z*WristFit::Width+WristFit::Start-WristFit::Height(j))<.000001f,
              "the cotton coordinates follow the full height of the fitted wristband");
        Check(std::abs((next-here).Length()-2*std::sin(Pi/WristFit::Around))<.00001f,
              "the terry loops wrap across the closing triangle without reversing");
    }
    for (int i:kit.Indices) Check(i>=0 && i<int(kit.Vertices.size()),"trainer mesh indices");
    for (const auto& v:kit.Vertices)
        Check(v.Normal.Dot(v.Normal)>.92f && v.Point.Length()<.29f,"trainer size and normals");
    for (const char* file : {"Saved/Players/Home.skin","Saved/Players/Visitor.skin","Saved/Players/Tour07.skin"})
    {
        std::ifstream stream(LocalFile(file),std::ios::binary);
        if (!stream) continue; // Authoring data stays local.
        std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(stream),{});
        BodyMesh mesh;
        Check(mesh.Load({bytes.data(),bytes.size()}),"fitted body asset");
        Check(!mesh.Load({bytes.data(),bytes.size()-1}),"reject truncated body asset");
        Check(mesh.Vertices.size()>10000,"detailed limbs");
        CheckArmSurface(mesh,rig);
        CheckLegSurface(mesh,rig);
        for (const auto& v:mesh.Vertices)
            if ((v.Segment==4 || v.Segment==7) && -v.PositionA.y<=.834f)
                Check(Vec{v.PositionA.x,0,v.PositionA.z}.Length()<=.0771f,
                      "leg stays inside the folded hem at full flexion");
        BodyMesh reduced;
        AtCourtDistance(mesh,reduced);
        BodyMesh closer;
        AtCourtDistance(mesh,closer,1.51f);
        Check(closer.Vertices.size()>reduced.Vertices.size() && closer.Vertices.size()<mesh.Vertices.size()*.66f,
              "retain fine features at the middle distance");
        for (int i:closer.Indices) Check(i>=0 && i<int(closer.Vertices.size()),"tracking geometry indices");
        std::printf("Tracking body %zu/%zu and accessories %zu/%zu vertices\n",
            closer.Vertices.size(),mesh.Vertices.size(),tracked.Vertices.size(),kit.Vertices.size());
        std::printf("Distant skin %zu/%zu and accessories %zu/%zu vertices\n",
                    reduced.Vertices.size(),mesh.Vertices.size(),small.Vertices.size(),kit.Vertices.size());
        Check(reduced.Vertices.size()<mesh.Vertices.size()*.45f,"distant mesh optimized");
        for (int i:reduced.Indices) Check(i>=0 && i<int(reduced.Vertices.size()),"distant player indices");
        for (int stroke=0;stroke<6;++stroke)
        for (int frame=-20;frame<=20;++frame)
        {
            Player p;
            p.Motion=stroke<3 ? 0 : stroke==3 ? 1 : 2;
            p.Delivery=stroke%3;
            p.Backhand=stroke==5;
            p.MotionTime=frame*.05f;
            p.ServingStance=!p.Motion && frame<=0;
            Pose pose;
            pose.Sample(rig,p);
            BodyPose body(pose,p);
            if (frame%4==0)
            {
                const auto load=MuscleLoad::From(pose,p);
                for (const auto* detail:{&mesh,&closer,&reduced}) CheckMuscleFit(*detail,body,load);
            }
            // On two-handed drives the hitting hand slides a little
            // towards the heel, without drifting off the handle axis.
            const Vec shaft=pose.bone[16].up;
            const Vec hand=body.Parts[15].Point(BodyPose::Handle)-pose.joint[16];
            const float slide=hand.Dot(shaft);
            Check((hand-shaft*slide).Length()<.0001f && slide<=.0001f &&
                  slide>=(BackhandDrive::GuideHand(p)>0 ? -.0076f : -.0001f),"hitting hand follows handle");
            if (p.TwoHands() && frame==0)
            {
                const Vec upper=body.Parts[12].Point(BodyPose::Handle)-pose.joint[16];
                Check(std::abs(slide+.0075f)<.0001f && (upper-shaft*.0842f).Length()<.0001f,
                      "both palms seated at impact");
            }
            for (int j:{4,5,7,8,10,11,12,13,14,15})
            {
                const auto& n=body.Parts[j].Normal;
                Check(std::abs(n.up.Length()-1)<.001f && std::abs(n.right.Length()-1)<.001f &&
                      std::abs(n.front.Length()-1)<.001f && std::abs(n.right.Dot(n.up))<.001f,
                      "stable joint frame");
            }
            auto joints=CourtWear::Fit(pose,body);
            for (const auto& v:kit.Vertices)
            {
                Vec q,normal;
                CourtWear::Mount(v,joints,q,normal);
                Check(std::abs(normal.Dot(normal)-1.f)<.001f,"footwear normal length");
                if ((v.Joint==5 || v.Joint==8) && v.Point.y<.026f)
                {
                    const auto& shoe=joints[v.Joint+1];
                    Vec delta=q-shoe.Origin;
                    const float height=shoe.Rotation.up.Dot(delta);
                    Check(std::abs(height-v.Point.y)<.0001f,"sock follows opening");
                    Check((delta-shoe.Rotation.up*height).Length()<.044f,"sock inside collar");
                }
                Check(q.y>-.004f && q.y<3.f,"shoe above court, cuffs within reach");
            }
            for (const auto& v:mesh.Vertices)
            {
                Vec point,normal;
                v.Sample(body,point,normal);
                Check(point.Dot(point)<9 && point.y>0 && normal.Dot(normal)<=1.01f,"body vertex finite and on court");
            }
            ++tested;
        }
    }
    if (tested) std::printf("Fitted anatomy: %d full mesh poses, continuous grip\n",tested);
}

#include "RacketClearance.h"
#include "ServeRhythmTest.h"
#include "HandContactTest.h"
#include "ServiceSetupTest.h"
#include "ContinuityTest.h"
#include "DriveStepTest.h"
#include "HandPathTest.h"

void CheckToss(const Rig& rig)
{
    for (int style=0;style<3;++style)
    {
        const auto a=ServePath::At(style,0), b=ServePath::At(style,ServePath::Release), c=ServePath::At(style,1);
        Check(a.y==ServePath::StartHeight && !a.vy && b.y==ServePath::ReleaseHeight && b.vy>0 &&
              std::abs(c.y-ServePath::HitHeight)<.0001f && c.vy<0,"ball leaves palm and descends into contact");
        Rally g;
        g.Players[0].Delivery=style;
        g.Step(Dt,0,0,true,Stroke::Drive);
        auto previous=ServePath::At(style,0);
        int frames=0;
        float distance=0;
        while (!g.Hits && ++frames<200)
        {
            auto u=g.Toss();
            g.Step(Dt,1,0,u<g.IdealRelease(),Stroke::Drive);
            if (g.Hits) break;
            const auto& p=g.Players[0];
            if (g.Toss()<=ServePath::Release)
            {
                Pose pose;
                pose.Sample(rig,p);
                Vec delta=pose.joint[12]-Vec{g.ball.X-p.X,g.ball.Y-.049f,g.ball.Z-p.Z};
                distance=std::max(distance,delta.Length());
            }
            auto now=ServePath::At(style,g.Toss());
            if (u>=ServePath::Release)
            {
                Check(p.Run==0 && std::abs(g.ball.Vy-previous.vy+BallMotion::Gravity*Dt)<.0001f,
                      "server plants at release and ball accelerates with gravity");
            }
            previous=now;
        }
        Check(g.Hits==1 && std::abs(frames*Dt-ServePath::Duration(style))<=Dt+.001f,"delivery timing");
        Check(distance<.015f,"palm stays beneath held ball");
    }
}

#include "BaselineLensTest.h"
#include "SolanaLensTest.h"
#include "SolanaFinalTest.h"
#include "ExpressionTest.h"
#include "CloseUpTest.h"
#include "ShoulderTest.h"
#include "ReactionLensTest.h"
#include "TrackingTest.h"

void CheckCourtsideLens()
{
    // A player's centre can leave a long lens while an arm, the
    // strings, or the shadow of a high toss still falls in frame.
    const Vec straightAhead{0,0,1};
    Check(CourtsideLens::Outside({-19,1,8},straightAhead,24) &&
          CourtsideLens::Outside({19,1,8},straightAhead,24) &&
          CourtsideLens::Outside({0,0,-10},straightAhead,70),"skip the opponent off both edges or behind the camera");
    Check(!CourtsideLens::Outside({7,0,12},straightAhead,15) &&
          !CourtsideLens::Outside({12,0,10},straightAhead,74) &&
          !CourtsideLens::Outside({0,0,-5.8f},straightAhead,24),"allow for racket, shadow and extra screen width");
    Check(!CourtsideLens::Outside({23,0,0},straightAhead,0) &&
          !CourtsideLens::Outside({23,0,0},{0,1,0},50),"keep both players before framing or at the pole");
    for (int i=0;i<360;i+=7)
    {
        const float bearing=i*Pi/180.f;
        const Vec axis{.8f*std::sin(bearing),-.6f,.8f*std::cos(bearing)};
        const Vec across{std::cos(bearing),0,-std::sin(bearing)};
        for (float degrees:{8.f,30.f,52.f,110.f})
        for (float side:{-1.f,1.f})
        {
            const float half=degrees*Pi/360.f;
            const Vec edge=axis*15.f+across*(side*15.f*std::tan(half));
            const Vec outward=across*(side*std::cos(half))-axis*std::sin(half);
            Check(!CourtsideLens::Outside(edge+outward*6.45f,axis,degrees) &&
                  CourtsideLens::Outside(edge+outward*6.55f,axis,degrees),"continuous shadow margin while orbiting");
        }
    }
    for (float depth:{-14.55f,-12.05f,-10.9f,-4.48f,-3.13f,3.13f,10.9f,14.55f})
    for (float lateral:{-6.65f,0.f,6.65f})
    for (float tilt:{-.08f,.034f,.134f,.64f,1.054f})
    for (int i=0;i<180;++i)
    {
        const float yaw=Pi*i/90;
        const Vec focus{lateral,1.24f,depth};
        const Vec ray=Vec{std::sin(yaw)*std::cos(tilt),std::sin(tilt),
                          std::cos(yaw)*std::cos(tilt)}*7.66f;
        const float keep=CourtsideLens::ClearFraction(focus,ray,lateral==0.f);
        const auto eye=focus+ray*keep;
        Check(std::abs(eye.z)<17.601f && std::abs(eye.x)<10.251f && eye.y>.359f,
              "interactive camera stays inside the boards and above court");
        if (lateral==0 && depth==-12.05f)
        {
            const float fov=CourtsideLens::Reframe(61.f,keep);
            const float span=std::tan(fov*Pi/360)*keep;
            Check(std::abs(span-std::tan(61.f*Pi/360))<.0001f,
                  "back wall preserves both serve lanes");
        }
    }
    for (int id=0;id<TourSize;++id)
    for (int end:{-1,1})
    for (float lateral:{-6.65f,-2.f,2.f,4.62f,6.65f})
    for (float depth:{1.4f,4.f,6.3f,9.f,11.f,14.55f})
    for (int height:{0,1,2})
    {
        auto p=Player::Select(id);
        p.X=lateral;
        p.Z=-end*depth;
        auto camera=CourtsideLens::Follow(p,end<0,height==2,float(height==1));
        const Vec forward=camera.Focus-camera.Eye;
        Check(camera.Eye.x<=5.57f && camera.Eye.x>=-4.8f,"automatic replay inside sideline equipment");
        Check(std::abs(std::hypot(forward.x,forward.z)-7.65f)<.0002f,"constant lens distance on lateral run");
        const float vertical=std::atan(.5625f*std::tan(camera.Fov*Pi/360));
        const float scale=height==0?2.17f:height==1?2.77f:3.19f;
        const auto above=(camera.Focus+Vec{0,scale*p.Scale()-camera.Focus.y,0})-camera.Eye;
        const auto low=camera.Focus-Vec{0,camera.Focus.y,0}-camera.Eye;
        Check(above.Unit().Dot(forward.Unit())>std::cos(vertical),"top of swing in replay frame");
        Check(low.Unit().Dot(forward.Unit())>std::cos(vertical),"shoes in replay frame");
    }
}

void CheckSplitStep(const Rig& rig)
{
    for (int id=0; id<TourSize; ++id)
    for (int end:{-1,1})
    {
        auto p=Player::Select(id);
        p.Alert=1;
        p.Z=-11.f*end;
        Pose baseline,air,land,net;
        baseline.Sample(rig,p);
        for (int frame=-28; frame<=15; ++frame)
        {
            ReadyStep::Advance(p,true,-frame*Dt,false,0,Dt);
            if (frame==0) air.Sample(rig,p);
            if (frame==14) land.Sample(rig,p);
        }
        for (int ankle:{6,9})
        {
            Check(air.joint[ankle].y>baseline.joint[ankle].y+.025f,"both feet light at opponent contact");
            Check(std::abs(land.joint[ankle].y-baseline.joint[ankle].y)<.001f,"land on court");
        }
        Check(land.joint[0].y<baseline.joint[0].y-.035f,"knees absorb the split step");
        p.Z=-3.f*end;
        p.SplitClock=.5f;
        net.Sample(rig,p);
        Check(net.joint[15].y>baseline.joint[15].y+.04f,"higher ready grip near the net");
        p.VelocityZ=-6.2f*end;
        p.Run=1;
        for (int k=0;k<40;++k) ReadyStep::Advance(p,true,1,true,k<6?2.f:-2.f,Dt);
        Check(p.Pivot*end*p.Hand>.98f,"retreat over the original shoulder");
        Pose chase;
        chase.Sample(rig,p);
        Check(chase.bone[0].front.z<-.55f,"crossover run for a deep lob");
        for (int k=0;k<40;++k) ReadyStep::Advance(p,true,1,false,0,Dt);
        Check(std::abs(p.Pivot)<.0001f,"recover to face the net");
    }
}

void CheckGait(const Rig& rig)
{
    int planted=0;
    float slide=0,leg=0,sole=0,turn=0;
    float widest=0,lowest=1;
    for (int player=0;player<TourSize;++player)
    for (float speed : {2.6f,3.4f,4.6f,7.9f})
    for (int direction=0;direction<8;++direction)
    {
        float a=direction*Pi*.25f;
        for (int end:{-1,1})
        {
            Player p=Player::Select(player);
            p.Z=-11.f*end;
            p.VelocityX=speed*std::sin(a);
            p.VelocityZ=speed*std::cos(a);
            p.Run=std::min(1.f,speed/5.f);
            p.Stride=0;
            Vec last[2]{};
            bool prior[2]{};
            for (int frame=0;frame<100;++frame)
            {
                Pose pose;
                pose.Sample(rig,p);
                // At shuffle speeds the lead shoe used to land before
                // the rear foot lifted. Compare in unscaled rig space.
                if (direction==2 || direction==6)
                {
                    widest=std::max(widest,(pose.joint[6]-pose.joint[9]).Length());
                    lowest=std::min(lowest,pose.joint[0].y);
                }
                for (int i:{0,1})
                {
                    const int j=i?9:6;
                    auto q=pose.joint[j];
                    const Vec shoe=Vec{q.x*p.Hand*end,q.y,q.z*end}*p.Scale()+
                        Vec{p.VelocityX*frame*Dt,0,p.VelocityZ*frame*Dt};
                    bool fixed=q.y<.0852f;
                    if (fixed && prior[i])
                    {
                        ++planted;
                        slide=std::max(slide,(last[i]-shoe).Length());
                    }
                    last[i]=shoe; prior[i]=fixed;
                    float low=q.y-.084f*pose.bone[j].up.y+std::min(-.08f*pose.bone[j].front.y,.207f*pose.bone[j].front.y);
                    sole=std::min(sole,low);
                    leg=std::max(leg,(pose.joint[j]-pose.joint[j-2]).Length());
                }
                turn=std::max(turn,std::abs(pose.bone[0].front.x));
                p.Stride=std::fmod(p.Stride+Dt*speed/p.StrideLength(speed),1.f);
            }
        }
    }
    std::printf("Gait %d plants, max slide %.4f m, leg %.3f, sole %.4f, lateral turn %.2f\n",planted,slide,leg,sole,turn);
    Check(planted>2000 && slide<.004f,"shoe plants while running in every direction");
    Check(leg<=.901f && sole>=-.01f && turn>.8f,"body turns without stretching or clipping through court");
    std::printf("Lateral recovery: widest stride %.3f, lowest hip %.3f\n",widest,lowest);
    Check(widest<1.34f && lowest>.725f,"lateral footwork keeps knees bent and hips supported");
}

#include "BetweenPoints.h"
#include "MatchTVTest.h"
#include "PaceTest.h"
#include "BallCoverTest.h"
#include "ImpactTest.h"
#include "ImpactCamTest.h"
#include "StrokeSoundTest.h"
#include "PointInspectionTest.h"
#include "NetGameTest.h"

#include "TechniqueTest.h"
#include "TurnTest.h"
#include "StrokeViewerTest.h"
#include "PursuitTest.h"
#include "EquipmentTest.h"
#include "WatchPointsTest.h"

#include "ReplayStrokeTest.h"

void CheckArmReplay(const Rig& rig)
{
    Session tracked,lightweight;
    tracked.MotionRig=&rig;
    for (Session* game:{&tracked,&lightweight})
    {
        game->Load(4029);
        Controls start;
        start.Accept=true;
        game->Update(start,Session::Step);
    }
    for (int i=0;i<157;++i)
    {
        Controls k;
        k.Flat=i<84;
        tracked.Update(k,Session::Step);
        lightweight.Update(k,Session::Step);
        const auto& a=tracked.Game;
        const auto& b=lightweight.Game;
        Check(a.State==b.State && a.Hits==b.Hits && a.ball.X==b.ball.X &&
              a.ball.Y==b.ball.Y && a.ball.Z==b.ball.Z,"arm guides leave play unchanged");
    }
    auto& tape=tracked.History;
    Check(tape.Available(),"served ball on tape");
    tape.Toggle();
    Check(tape.Seek(.38f),"seek to stroke");
    auto a=tape.Read(tracked.Game);
    tape.Seek(.8f);
    tape.Seek(.38f);
    auto b=tape.Read(tracked.Game);
    for (int player:{0,1})
    {
        Pose first,last;
        first.Sample(rig,a.Players[player]);
        last.Sample(rig,b.Players[player]);
        BodyPose before(first,a.Players[player]),after(last,b.Players[player]);
        for (int side:{0,1})
        {
            const ArmGuide& track=a.Players[player].Arms[side];
            Check(track.Tracked() && std::abs(track.Palm.Dot(track.Index))<.0001f &&
                  std::abs(track.Reach.Dot(track.Hinge))<.0001f,"orthogonal replay guide");
            int hand=side?15:12;
            Check((before.Parts[hand].Origin-after.Parts[hand].Origin).Length()<.00001f &&
                  before.Parts[hand].Normal.front.Dot(after.Parts[hand].Normal.front)>.9999f,
                  "scrubbing preserves wrists and fingers");
        }
    }
}

void CheckMotion()
{
    auto read=[](const char* path)
    {
        std::ifstream f(LocalFile(path),std::ios::binary);
        return std::vector<uint8_t>(std::istreambuf_iterator<char>(f),{});
    };
    auto bytes=read("Content/Match/Player.bin");
    Athlete athlete;
    Check(athlete.Load({bytes.data(),bytes.size()}),"player data");
    CheckArmReplay(athlete.rig);
    CheckMatchPaths(athlete.rig);
    CheckKineticChain(athlete.rig);
    CheckBodyTurn(athlete.rig);
    CheckHeldTurn(athlete.rig);
    CheckMovingTurn(athlete.rig);
    CheckLobRecovery(athlete.rig);
    CheckDriveRelease(athlete.rig);
    CheckGripContact(athlete.rig);
    CheckLoadTransfer();
    CheckPadFeedback();
    CheckLimbMotion(athlete.rig);
    CheckStringContact(athlete);
    CheckDriveAudio(athlete.rig);
    CheckStrokeSound();
    CheckPointInspection(athlete.rig);
    CheckMatchInspection(athlete.rig);
    CheckStrokeViewer(athlete.rig);
    CheckPursuit(athlete.rig);
    CheckPulse();
    CheckCourtCoverage();
    CheckWatchPoints(athlete.rig);
    FitUpperLegs(athlete.parts.front());
    for (const auto& v:athlete.parts.front().vertices)
    {
        if ((v.primary==4 || v.primary==7) && v.point.y>-.23f)
            Check(v.mix==HipBlend(v.point.y) && v.secondary==0,"skin follows waistband during split step");
    }
    for (int i=0;i<int(athlete.parts.size());++i)
    {
        if (!IsFabric(i)) continue;
        Section& fabric=athlete.parts[i];
        const auto before=fabric.vertices;
        Tailor(fabric);
        for (size_t j=0;j<before.size();++j)
        {
            const auto& v=fabric.vertices[j];
            bool legPanel=(v.primary==4 || v.primary==7) && v.point.y>-.28f && v.point.y<-.09f;
            Check((v.point-before[j].point).Length()<(legPanel?.045f:.007f),"bounded garment fit");
            if (legPanel && v.point.y>-.118f) Check(v.mix>.98f && v.secondary==0,"waistband stays connected");
            Check(std::isfinite(v.normal.Length()),"finite knit normal");
        }
    }
    const Rig& rig=athlete.rig;
    CheckRecovery(rig);
    CheckWalkToServe(rig);
    CheckMatchTV(rig);
    CheckTVWalk(rig);
    CheckTVSkip();
    CheckLivePace(rig);
    CheckRetryPace();
    CheckTVTiming();
    CheckPostPointHands(rig);
    CheckFieldAudio();
    CheckCover();
    CheckImpact();
    CheckGait(rig);
    CheckSplitStep(rig);
    CheckBaselineLenses();
    CheckSolanaLens();
    CheckSolanaFinal(rig);
    CheckExpressions(rig);
    CheckCourtGroom();
    CheckPlayerLens(rig);
    CheckShoulderPerformance(rig);
    CheckReactionLens();
    CheckCourtsidePortrait(rig);
    TrackingAudit{}.Run(rig);
    CheckCourtsideLens();
    CheckCourtsideMotion();
    CheckBody(rig);
    CheckToss(rig);
    CheckServiceShuffle(rig);
    CheckServiceSetup(rig);
    CheckPlaybackClock(rig);
    CheckCourtOnly();
    CheckRecoveryMotion(rig);
    CheckLateBlock(rig);
    CheckDriveStep(rig);
    HandPathTest::Run(rig);
    CheckCradle(rig);
    CheckTossGrip(rig);
    CheckServiceContact(rig);
    CheckServiceLanding(rig);
    CheckServiceMargin();
    CheckShirtLight();
    CheckRibFolds();
    CheckKit<MatchKit>(rig);
    CheckKit<TrackingKit>(rig);
    CheckKit<BroadcastKit>(rig);
    CheckDrape(rig);
    CheckTread(rig);
    CheckVolleys(rig);
    CheckGaze(rig);
    for (float shoulder : {-.55f,0.f,.55f})
    for (float pitch : {-.82f,0.f,.47f})
    for (float yaw : {-.81f,0.f,.81f})
    {
        Pose pose{};
        pose.bone[1]=Frame::Torso(1.07f,shoulder);
        pose.bone[3]=Frame::Torso(yaw,pitch);
        const Vec anchor=pose.bone[1].up*.331f+pose.bone[1].front*.026f;
        pose.joint[3]=anchor+Vec{.03f,.239f,.08f};
        PlayerFocus::SeatHead(pose);
        const auto neck=pose.joint[3]-PlayerFocus::Socket(pose.bone[3])-anchor;
        Check(neck.Length()<=.1071f && neck.y>.048f,"upper spine remains connected during shoulder tilt");
    }
    CheckLayers(athlete);
    for (bool holding : {false,true})
    for (int i=0;i<120;++i)
    {
        Player waiting;
        waiting.ServingStance=holding;
        Pose rest;
        rest.Sample(rig,waiting);
        Pose animated=rest;
        Settle(animated,waiting,float(i)/20.f,.22f);
        for (int j:{6,9}) Check((animated.joint[j]-rest.joint[j]).Length()<.0001f,"feet stay planted at rest");
        if (holding) Check((animated.joint[12]-rest.joint[12]).Length()<.0001f,"serve hand stays under ball");
        Check((animated.joint[3]-rest.joint[3]).Length()<.050f,"bounded breathing motion");
    }
    std::puts("Fabric and 240 idle stance checks passed");
    bytes=read("Content/Match/Pavilion.bin");
    size_t triangles=0;
    Check(LoadClub({bytes.data(),bytes.size()},[&](int,Vec,const auto&,const auto& ids)
    {
        triangles+=ids.size()/3;
    }),"venue data");
    std::printf("Validated %zu court triangles, %zu player sections\n",triangles,athlete.parts.size());
    Pose pose;
    for (int id=0;id<TourSize;++id)
    for (int motion=-1;motion<3;++motion)
    for (int frame=-60;frame<=60;++frame)
    {
        Player p=Player::Select(id);
        p.Motion=motion;
        p.ServingStance=motion==0 && frame<0;
        p.MotionTime=float(frame)/60.f;
        pose.Sample(rig,p);
        Settle(pose,p,float(frame)*Dt,.3f);
        for(int j=0;j<17;++j)
        {
            Check(pose.joint[j].Length()<4.f && pose.bone[j].right.Length()>.99f,"stable joint axes");
        }
        if (frame%20==0)
        {
            for (const auto& part : athlete.parts)
            for (const auto& vertex : part.vertices)
            {
                Vec pos,n;
                vertex.Transform(rig,pose,pos,n);
                Check(pos.Length()<4.f && n.Length()<6.f,"deformed player bounds");
            }
        }
        if (frame==0 && (motion==0 || (motion==2 && !p.Backhand)))
            Check((pose.joint[15]-pose.joint[13]).Length()>.64f,"extended hitting arm");
        if (motion==2 && !p.Backhand && frame==0)
            Check(pose.joint[9].z>pose.joint[6].z+.45f,"step through on one handed backhand");
        if (motion==2 && !p.Backhand && frame==40)
            Check(std::abs(pose.joint[9].z-pose.joint[6].z)<.05f,"rear foot recovers");
        if (motion>=0 && frame==0)
        {
            Vec center=motion==0 ? Vec{.17f,ServePath::HitHeight,.255f}*p.Scale() : Vec{motion==1?.8f:-.8f,1.05f,.46f};
            Check(((pose.joint[16]+pose.bone[16].up*.46f)*p.Scale()-center).Length()<.002f,"contact alignment");
        }
    }
    std::printf("%d player poses passed\n",TourSize*4*121);
}

void CheckSession()
{
    const auto checkClip=[](const MatchCut& clip)
    {
        MatchCut::Range window;
        Check(clip.Locate(window),"broadcast contact exists in the simulated rally");
        if (clip.Contact)
            Check(window.Player>=0 && window.Player<2 && window.LastTick>window.FirstTick,
                    "camera has an active player around contact");
    };
    for (const auto& clip:FilmCuts) checkClip(clip);
    for (const auto& clip:PressureCuts) checkClip(clip);
    Session s;
    Controls k;
    k.Row=Settings::Court;
    s.Update(k,Dt);
    k={}; k.Adjust=-1;
    s.Update(k,Dt);
    Check(s.Game.Surface==2,"surface selection wraps");
    k={}; k.Accept=true;
    s.Update(k,Dt);
    k={}; k.Horizontal=1;
    for (int i=0;i<50;++i) s.Update(k,Dt);
    Check(s.Game.Players[0].X>2.f,"lateral pre-serve movement");
    k={}; k.Spin=true;
    s.Update(k,Dt);
    k.Slice=true;
    for (int i=0;i<240 && s.Game.Hits==0;++i)
    {
        if (s.Game.Toss()>=s.Game.IdealRelease()) k={};
        s.Update(k,Dt);
    }
    Check(s.Game.Hits==1 && s.Game.LastStroke==Stroke::KickSlice,"two-key serve latches");
    float z=s.Game.ball.Z, age=s.Game.age;
    k={}; k.Review=true;
    s.Update(k,Dt);
    k={};
    for (int i=0;i<50;++i) s.Update(k,Dt);
    Check(s.History.Active() && s.History.Read(s.Game).Ball.Z!=z,"review sampled history");
    for (int i=0;i<180;++i)
    {
        s.Update(k,Dt);
        if (!s.History.Active()) break;
    }
    Check(!s.History.Active() && z==s.Game.ball.Z && age==s.Game.age,"review preserves live clock");
    k.Pause=true;
    s.Update(k,Dt);
    k={};
    s.Update(k,.1f);
    Check(s.Paused && s.Game.ball.Z==z,"pause");
    k.Back=true;
    s.Update(k,Dt);
    Check(s.Lobby && !s.Game.Hits,"back to match setup");
    // A passive human plays a full tiebreak. CPU serves, returns and scores.
    for (int i=0;i<18000 && s.Game.State!=Phase::Finished;++i)
    {
        k={};
        k.Flat=s.Game.Server==0 && (s.Game.State==Phase::Ready ||
                            (s.Game.State==Phase::Toss && s.Game.Toss()<s.Game.IdealRelease()));
        s.Update(k,Dt);
    }
    std::printf("Full tiebreak %d - %d, phase %d\n",s.Game.Score[0],s.Game.Score[1],int(s.Game.State));
    Check(s.Game.State==Phase::Finished && s.Game.Score[1]>=7,"complete tiebreak");
    k={}; k.Accept=true;
    s.Update(k,Dt);
    Check(!s.Lobby && !s.Game.Score[1] && !s.History.Available(),"fresh rematch");
    Rally line;
    line.State=Phase::InPlay;
    line.Receiver=1;
    line.ball={4.28f,.04f,8.f,2.f,-4.f,8.f};
    line.Step(Dt,0,0,false,Stroke::Drive);
    Check(line.Fault && line.BallVisible() && line.Score[1]==1,"out call");
    float start=line.ball.Z;
    for (int i=0;i<60;++i) line.Step(Dt,0,0,false,Stroke::Drive);
    Check(line.BallVisible() && line.ball.Z>start && line.Score[1]==1,"loose ball keeps travelling");
    std::puts("Setup, serve, replay, pause, rematch, scoring and out-ball checks passed");
}

void CheckScoring()
{
    Rally g;
    auto win=[&](int winner)
    {
        g.Point(winner);
        if (g.State!=Phase::Finished) g.ResetPoint();
    };
    g.ShortSet=true;
    for (int game=0;game<4;++game)
    {
        Check(g.Server==game%2,"server alternates after games");
        for (int i=0;i<3;++i) {win(0);win(1);}
        win(0);win(1);
        Check(g.Score[0]==g.Score[1] && g.Games[0]+g.Games[1]==game,"deuce after advantage");
        win(game%2);
        win(game%2);
    }
    Check(g.Breaker(),"breaker starts at two all");
    for (int i=0;i<12;++i)
    {
        Check(g.Server==((1+i)/2)%2,"tiebreak service order");
        win(i%2);
    }
    win(0);
    Check(g.State!=Phase::Finished,"win by two");
    win(0);
    Check(g.State==Phase::Finished && g.Games[0]==3 && g.Games[1]==2,"short set");
}

void CheckServeButtons()
{
    ShotButtons kick,slice,mixed,old,flat;
    kick.Spin=slice.Slice=flat.Flat=true;
    mixed.Spin=mixed.Slice=true;
    old.Spin=old.Lob=true;

    // Press the first key, overlap the two, then let one go before the other.
    auto serve=[](ShotButtons start,ShotButtons together,ShotButtons last,Stroke expected)
    {
        Rally game;
        auto tick=[&](ShotButtons keys)
        {
            game.Step(Dt,0,0,keys.Held(game),keys.Select(game));
        };
        tick(start);
        Check(game.State==Phase::Toss,"serve keys start the toss");
        for (int i=0;i<12;++i) tick(together);
        Check(game.ServeChoice==expected && game.Players[0].Swing==expected,"serve choice and windup agree");
        for (int i=0;i<240 && game.Toss()<game.IdealRelease();++i) tick(last);
        tick({});
        Check(game.Release.Locked(),"release when both serve keys are up");
        for (int i=0;i<240 && !game.Hits;++i) tick(together);
        Check(game.Hits==1 && game.LastStroke==expected,"serve stays latched through contact");
    };
    serve(mixed,mixed,mixed,Stroke::KickSlice);
    serve(kick,mixed,slice,Stroke::KickSlice);
    serve(slice,mixed,kick,Stroke::KickSlice);
    serve(kick,old,kick,Stroke::Topspin);
    serve(kick,kick,kick,Stroke::Topspin);
    serve(slice,slice,slice,Stroke::Slice);
    serve(flat,flat,flat,Stroke::Drive);
}

void CheckStrokes()
{
    CheckServeButtons();
    Controls k;
    Rally g;
    k.Spin=k.Slice=true;
    Check(k.Select(g)==Stroke::KickSlice,"J + I serves with kick and slice");
    g.State=Phase::InPlay;
    Check(k.Select(g)==Stroke::Topspin,"no serve combo during rally");
    g.State=Phase::Ready;
    k.Slice=false;
    k.Lob=true;
    Check(k.Select(g)==Stroke::Topspin,"J + L no longer mixes the serve");
    k.Spin=false;
    Check(!k.Held(g),"L cannot start a serve");
    g.State=Phase::InPlay;
    Check(k.Select(g)==Stroke::Lob,"lob button");
    k={}; k.Drop=true;
    Check(k.Select(g)==Stroke::Drop,"drop button");
    k={}; k.Slice=true;
    Check(k.Select(g)==Stroke::Slice,"slice button");
    auto flat=ShotPhysics::Select(Stroke::Drive,false);
    auto top=ShotPhysics::Select(Stroke::Topspin,false);
    Check(flat.Top>0 && flat.Top<top.Top && flat.Pace>top.Pace && top.NetHeight>flat.NetHeight,"distinct flat and topspin");
    ReviewBuffer history;
    const Moment* initial=nullptr;
    for (int i=0;i<ReviewBuffer::MaxSeconds*120+140;++i)
    {
        g.Server=1;
        g.Hits=i<155 ? 2 : 3;
        g.ball.X=float(i);
        history.Record(g);
        if (!i) initial=&history.Recorded(0);
        else if (i<ReviewBuffer::MaxSeconds*120)
            Check(&history.Recorded(0)==initial,"no copying the tape while a rally is in flight");
    }
    history.Toggle();
    Check(history.Read(g).Ball.X==140.f,"review retains the latest 36 seconds");
    Check(history.CameraPlayer()==1,"first retained frame has correct hitter");
    history.Play(44.f/72.f);
    Check(history.Read(g).Hits==3 && history.CameraPlayer()==1,"follow through before cut");
    history.Play(2.f/72.f);
    Check(history.CameraPlayer()==0,"cut to next receiver");
    Check(history.NextContact() && history.Read(g).Ball.X==155.f && history.Frozen(),"seek across wrapped buffer");
    history.Play(20.f);
    Check(history.Read(g).Ball.X==155.f,"held shot stays put");
    history.ToggleHold();
    history.Play(1.f/72.f);
    Check(history.Read(g).Ball.X==156.f,"resume one recorded tick later");
    history.Clear();
    Check(history.CameraPlayer()==-1,"no replay camera after reset");
    for (int style=0;style<3;++style)
    for (int surface=0;surface<3;++surface)
    for (int level=0;level<4;++level)
    {
        Session play;
        play.Setup.Options={style,style==1?0:1,surface,level,0,0};
        k={}; k.Accept=true;
        play.Update(k,Dt);
        int shots=0;
        for (int i=0;i<36000 && play.Game.State!=Phase::Finished;++i)
        {
            const auto& m=play.Game;
            k={};
            if (k.Serving(m)) k.Flat=m.State==Phase::Ready || m.Toss()<m.IdealRelease();
            if (m.State==Phase::InPlay && m.Receiver==0)
            {
                k.Horizontal=float(Sign(m.TargetX-m.Players[0].X));
                if (m.Incoming.Time-m.age<.53f)
                {
                    k.Horizontal=(shots%2)?-1.f:1.f;
                    switch (shots%5)
                    {
                    case 0:k.Flat=true;break;
                    case 1:k.Spin=true;break;
                    case 2:k.Slice=true;break;
                    case 3:k.Lob=true;break;
                    default:k.Drop=true;break;
                    }
                }
            }
            if (play.Update(k,Dt).Contact && m.Receiver==1) ++shots;
            Check(std::isfinite(m.ball.Y) && std::abs(m.ball.Z)<19.1f,"ball within physical bounds");
        }
        Check(play.Game.State==Phase::Finished && shots>0,"complete CPU match");
    }
    std::puts("Scoring, stroke selection and 36 full matches passed");
}

Rally Feed(int style,int surface,int side,float width,float duration)
{
    Rally g;
    Settings settings;
    settings.Options={style,style==1?0:1,surface,1,0,0};
    settings.Apply(g);
    g.State=Phase::InPlay;
    g.Hits=2;
    g.Receiver=0;
    g.Players[0].ServingStance=false;
    g.Players[0].X=0;
    g.Players[0].Z=-11.9f;
    g.ball={-.8f*side,1.1f,10.5f};
    g.TargetX=side*width;
    g.TargetZ=g.depth=-10.2f;
    g.ball.Launch(g.TargetX,g.depth,duration,1.38f,-1750,0);
    g.PredictReturn();
    return g;
}

void CheckApproach()
{
    // Replay the same key timings for all styles. Reaction time is 100 ms,
    // then run for the nominal travel time plus a keyboard timing error.
    for (int delay : {0, 150, 200, 250})
    {
        int total=0, overshoots=0, late=0, hits=0, flips=0;
        for (int style=0; style<3; ++style)
        for (int surface=0; surface<3; ++surface)
        for (int side : {-1,1})
        for (float width : {1.5f,2.5f,3.5f})
        for (float duration : {.78f,.94f,1.10f})
        {
            Rally g=Feed(style,surface,side,width,duration);
            const auto& p=g.Players[0];
            float spacing=side<0 && p.Backhand==0 ? .86f : .75f;
            float stance=g.Incoming.X-side*spacing;
            float runTime=(std::abs(g.Incoming.X)-spacing)/8.35f + .001f*delay;
            float over=0;
            int stroke=0;
            for (int i=0; i<300 && g.Hits==2 && g.State==Phase::InPlay; ++i)
            {
                float t=i*Dt-.1f;
                bool hold=t>=runTime;
                g.Step(Dt,t>=0 ? float(side) : 0.f,0,hold,Stroke::Drive);
                if (hold && !stroke) stroke=p.StrokeSide;
                if (hold) over=std::max(over,(p.X-stance)*side);
            }
            ++total;
            flips+=stroke==-side;
            overshoots+=over>.40f;
            hits+=g.Hits==3;
            late+=g.Hits==3 && g.LateReturn;
        }
        std::printf("Approach +%d ms: %d/%d hits, %d over 40 cm, %d side changes, %d late\n",
            delay,hits,total,overshoots,flips,late);
        Check(hits==total && !overshoots && !flips,"held direction preserves hitting space");
        if (delay==0) Check(!late,"early setup allows a clean drive");
        if (delay==250) Check(late>0,"preparation still matters");
    }

    Rally left=Feed(0,0,1,3.5f,.94f);
    for (int i=0; i<58; ++i) left.Step(Dt,1,0,false,Stroke::Drive);
    Rally right=left;
    for (int i=0; i<200 && left.Hits==2; ++i)
    {
        left.Step(Dt,-1,0,true,Stroke::Drive);
        right.Step(Dt,1,0,true,Stroke::Drive);
        Check(left.Players[0].X==right.Players[0].X,"aim keys cannot move the plant");
    }
    Check(left.Hits==3 && right.Hits==3 && left.TargetX<0 && right.TargetX>0,"aim through contact");

    Rally around=Feed(0,0,-1,1.5f,1.10f);
    const auto& runner=around.Players[0];
    for (int i=0; i<130 && runner.X>around.Incoming.X-.2f; ++i)
        around.Step(Dt,-1,0,false,Stroke::Drive);
    Check(around.Hits==2 && runner.X<around.Incoming.X,"allow deliberate run-around without auto-hit");
    for (int i=0; i<180 && around.Hits==2; ++i)
        around.Step(Dt,0,0,true,Stroke::Drive);
    Check(around.Hits==3 && runner.Motion==1,"run around a backhand to hit a forehand");

    Rally wrong=Feed(0,0,1,3.5f,.78f);
    for (int i=0; i<60; ++i) wrong.Step(Dt,-1,0,false,Stroke::Drive);
    Check(wrong.Players[0].VelocityX < -8.f,"no slowdown when moving away");
    for (int i=0; i<200 && wrong.State==Phase::InPlay && wrong.Hits==2; ++i)
        wrong.Step(Dt,1,0,true,Stroke::Drive);
    Check(wrong.Hits==2,"bad reads can still lose the point");
}

void CheckPointer(float width,float height)
{
    using Action=MenuAction;
    Session match;
    match.HasCourtside=true;
    auto click=[&](Action id)
    {
        const MenuLayout ui(match,width,height);
        const auto& box=ui[id];
        const auto target=ui.HitTest((box.X+box.W/2)*ui.Scale,(box.Y+box.H/2)*ui.Scale);
        Check(target.Action==id,"visible button responds at center");
        Controls keys;
        target.Apply(keys,match.Setup,true);
        match.Update(keys,Dt);
        return keys;
    };
    const MenuLayout lobby(match,width,height);
    const auto& rows=lobby[Action::Options];
    Check(lobby.HitTest(-1,1).Action==Action::None,"pointer outside viewport");
    Check(lobby.HitTest(width*.8f,height*.5f).Action==Action::None,"no invisible lobby button");
    auto option=[&](float x,int row,bool left,bool right,int wheel)
    {
        const auto hit=lobby.HitTest((rows.X+x)*lobby.Scale,(rows.Y+row*MenuLayout::RowHeight+34)*lobby.Scale);
        Check(hit.Action==Action::Options && hit.Row==row,"pointer targets displayed row");
        Controls keys;
        hit.Apply(keys,match.Setup,left,right,wheel);
        match.Update(keys,Dt);
    };
    const auto initial=match.Setup.Options;
    for (int row=0;row<Settings::OptionCount;++row)
    {
        option(426,row,true,false,0);
        Check(match.Setup.Cursor==row && match.Setup.Options[row]!=initial[row],"next option");
        option(162,row,true,false,0);
        Check(match.Setup.Options==initial,"previous arrow");
    }
    option(232,Settings::Court,false,false,0);
    Check(match.Setup.Cursor==Settings::Mode && match.Setup.Options==initial,"hover leaves keyboard selection alone");
    option(232,Settings::Court,false,true,0);
    Check(match.Game.Surface==2,"right click wraps to grass");
    option(232,Settings::Court,false,false,1);
    Check(match.Game.Surface==0,"wheel cycles court forward");
    option(232,Settings::Level,false,false,-1);
    Check(match.Game.Difficulty==0,"wheel cycles opponent backward");
    option(232,Settings::Level,true,false,0);
    Check(match.Game.Difficulty==1,"click value to advance");
    click(Action::Configure);
    Check(match.Options.Shown,"settings open");
    const MenuLayout menu(match,width,height);
    const auto& list=menu[Action::PreferencesList];
    for(int optionIndex=0;optionIndex<Preferences::Count;++optionIndex)
    {
        const auto hover=menu.HitTest((list.X+768)*menu.Scale,
            (list.Y+MenuLayout::PreferenceHeight*(optionIndex+.5f))*menu.Scale);
        Check(hover.Action==Action::PreferencesList && hover.Row==optionIndex,"settings hit test");
        Controls change;
        hover.Apply(change,match.Setup,true);
        const int old=match.Options.Values[optionIndex];
        match.Update(change,Dt);
        Check(match.Options.Selection==optionIndex && old!=match.Options.Values[optionIndex],"click a setting");
        Controls wheel;
        hover.Apply(wheel,match.Setup,false,false,-1);
        match.Update(wheel,Dt);
        Check(old==match.Options.Values[optionIndex],"reverse with wheel");
    }
    click(Action::Audio);
    Check(match.Muted,"settings audio toggle");
    click(Action::Audio);
    click(Action::Defaults);
    Check(match.Options.Values==Preferences{}.Values,"restore settings");
    click(Action::Back);
    Check(!match.Options.Shown && match.Lobby,"settings return to lobby");
    click(Action::Roster);
    Check(match.Selection.Open() && match.Selection.Slot==0,"player roster opens on active player");
    const MenuLayout grid(match,width,height);
    Check(grid[Action::Options].W==0 && grid[Action::Configure].W==0,"roster shields lobby");
    auto choose=[&](int id)
    {
        const auto card=grid.Card(id);
        const auto button=grid.HitTest((card.X+card.W*.75f)*grid.Scale,(card.Y+card.H*.25f)*grid.Scale);
        Check(button.Action==Action::Gallery && button.Row==id,"click the portrait");
        Controls change;
        button.Apply(change,match.Setup,true);
        match.Update(change,Dt);
        Check(match.Selection.Current()==id && match.Game.Players[match.Selection.Slot].Identity==id,
              "roster previews the selected player");
        Check(match.Selection.Pair[0]!=match.Selection.Pair[1],"distinct players even when swapped");
        Check(match.Setup.Options==initial,"browsing does not commit the roster");
    };
    for (int i=0;i<TourSize;++i) choose(i);
    click(Action::PickVisitor);
    choose(6);
    click(Action::Back);
    Check(!match.Selection.Open() && match.Lobby && match.Setup.Options==initial &&
          match.Game.Players[0].Identity==initial[0] && match.Game.Players[1].Identity==initial[1],
          "restore both initial players");
    option(237,Settings::Rival,true,false,0);
    Check(match.Selection.Slot==1,"click an opponent name");
    choose(initial[0]);
    Check(match.Selection.Pair[0]==initial[1],"swap both players in the preview");
    click(Action::PickHome);
    choose(8);
    Controls row;
    row.Row=1;
    match.Update(row,Dt);
    Check(match.Selection.Current()==0,"roster wraps vertically");
    row={};
    row.SwitchPlayer=true;
    match.Update(row,Dt);
    row={};row.Row=1;
    match.Update(row,Dt);
    Check(match.Selection.Current()==0 && match.Selection.Pair[0]==8,"keyboard swaps an already selected player");
    row={};row.Adjust=2;
    match.Update(row,Dt);
    click(Action::Accept);
    Check(!match.Selection.Open() && match.Lobby && match.Setup.Options[0]==8 &&
          match.Setup.Options[1]==2 && match.Game.Players[1].Identity==2,"confirm a pairing without starting the match");
    match.Setup.Options=initial;
    match.Load(391);
    click(Action::Quit);
    Check(match.ConfirmExit && !match.ExitRequested && MenuLayout(match,width,height)[Action::Options].W==0,
          "quit needs confirmation and hides options");
    click(Action::Back);
    Check(!match.ConfirmExit && match.Lobby,"cancel quit");
    click(Action::Audio);
    Check(match.Muted,"mute in setup");
    Check(click(Action::Lighting).Lighting && click(Action::Fullscreen).Fullscreen,"video commands");
    click(Action::Help);
    Check(match.Help && MenuLayout(match,width,height)[Action::Accept].W==0,"help shields lobby");
    click(Action::Back);
    click(Action::Accept);
    Check(!match.Lobby && match.Game.State==Phase::Ready,"play without accidental serve");
    click(Action::Camera);
    Check(match.Camera==1,"click camera");
    click(Action::Stats);
    Check(match.Stats && MenuLayout(match,width,height)[Action::Pause].W==0,"stats blocks match controls");
    click(Action::Back);
    click(Action::Pause);
    Check(match.Paused,"pause from court");
    click(Action::Audio);
    click(Action::Help);
    click(Action::Back);
    Check(match.Paused && !match.Help && !match.Muted,"close returns to pause");
    click(Action::Pause);
    Check(!match.Paused,"resume from pause");
    for (int i=0;i<24;++i)
    {
        auto frame=match.Game;
        frame.Hits=i/8;
        frame.ball.Z=float(i);
        match.History.Record(frame);
    }
    click(Action::Replay);
    Check(match.History.Active(),"open replay");
    const int liveCamera=match.Camera;
    click(Action::Pause);
    Check(match.History.Frozen() && !match.Paused,"freeze replay independently");
    click(Action::NextHit);
    Check(match.ReplaySeek && match.History.Read(match.Game).Ball.Z==8.f,"inspect first contact");
    click(Action::NextHit);
    Check(match.History.Read(match.Game).Ball.Z==16.f,"inspect next contact");
    click(Action::NextHit);
    Check(match.History.Read(match.Game).Ball.Z==8.f,"inspect first contact again");
    click(Action::Pause);
    Check(!match.History.Frozen() && match.History.Active(),"resume playback");
    click(Action::Camera);
    Check(!match.Courtside && match.Camera==liveCamera,"full court replay preserves live camera");
    click(Action::Camera);
    Check(match.Courtside && match.Camera==liveCamera,"courtside replay preserves live camera");
    click(Action::Replay);
    Check(!match.History.Active(),"return from replay");
    match.Game.State=Phase::Finished;
    click(Action::Accept);
    Check(!match.Lobby && match.Game.State==Phase::Ready,"rematch");
    click(Action::Pause);
    click(Action::Back);
    Check(match.Lobby && !match.Paused,"return to setup");
    click(Action::Quit);
    click(Action::Accept);
    Check(match.ExitRequested,"confirmed exit");
}

void CheckRallyResolution()
{
    RallyResolution track;
    int now=0,changes=0;
    auto feed=[&](int count,double work,double idle=0.)
    {
        for (int i=0;i<count;++i)
        {
            int next=track.Observe(work+idle,idle);
            changes+=next!=now;
            now=next;
        }
    };
    for (int i=0;i<36;++i)
    {
        feed(23,.006,1./30.-.006);
        feed(1,.094);
    }
    feed(6,.042);
    Check(!changes,"single hitches and brief spikes preserve the preset");
    feed(18,.052);
    Check(now==1,"sustained load lowers the scene by one step");
    feed(30,.043);
    feed(240,.034);
    feed(1,.75);
    Check(now==2 && changes==2,"long stalls and borderline times do not shift the resolution");
    feed(30,0.);
    Check(now==0,"paused replay is sharp");
    feed(20,.039);
    Check(now==2,"resume the previous workload after a pause");
    feed(110,.013,1./30.-.013);
    Check(now==2,"allow continuous headroom before raising detail");
    feed(45,.014,1./30.-.014);
    Check(now==1,"exclude limiter sleep when restoring detail");
    feed(150,.009,1./30.-.009);
    Check(now==0,"stable play recovers both steps");
    Preferences p;
    p.Values[Preferences::Quality]=0;
    auto height=[&](int stage,int w,int h)
    {
        return RallyResolution::Percent(stage,w,h,p.Resolution(w,h))*float(h)/100.f;
    };
    Check(height(1,1280,720)==630 && height(2,1280,720)==540 &&
          height(2,960,540)==540 && height(2,640,360)==360,"keep the floor without supersampling small windows");
    Check(std::abs(height(2,1920,1080)-540)<.001f && height(2,2560,1440)==540 &&
          std::abs(height(2,3840,2160)-540)<.001f,"bound reductions on larger displays");
}

void CheckSmoothPreset()
{
    CheckRallyResolution();
    Session s;
    s.Options.Values={2,1,2,2,0,0,7,3,1,0,1};
    s.Camera=2;
    const auto prior=PlayerRecords::Encode(s,true);
    const auto& p=s.Options;
    Controls preset,settings;
    settings.Configure=true;
    preset.Preset30=true;
    s.Update(preset,0);
    Check(p.MaxFPS()==120 && !p.CanUndoPreset(),"preset belongs to settings");
    s.Update(settings,0);
    const MenuLayout ui(s,2560,1440);
    const auto area=ui[MenuAction::Preset30];
    const auto target=ui.HitTest((area.X+.5f*area.W)*ui.Scale,(area.Y+.5f*area.H)*ui.Scale);
    Controls click;
    target.Apply(click,s.Setup,true);
    s.Update(click,0);
    Check(click.Preset30 && p.CanUndoPreset() && p.MaxFPS()==30 && p[Preferences::Smoothing]==0 &&
          p[Preferences::Quality]==0 && p.Shown,"one click selects the performance profile");
    Check(p.Resolution(2560,1440)==50 && std::abs(p.Resolution(3840,2160)*21.6f-720)<.01f &&
          p.Resolution(1280,720)==100 && p.Resolution(960,540)==100,"limit internal resolution through 4K");
    bool night=false;
    Session restored;
    Check(PlayerRecords::Decode(restored,night,PlayerRecords::Encode(s,true)) &&
          restored.Options.Values==p.Values && !restored.Options.CanUndoPreset(),"profile survives a restart without stale undo");
    s.Update(preset,0);
    Check(!p.CanUndoPreset() && PlayerRecords::Encode(s,true)==prior,"undo restores all display preferences");
    s.Update(preset,0);
    s.Options.Change(0,-1,Preferences::Crowd);
    s.Update(preset,0);
    Check(p[Preferences::Crowd]==2 && p.MaxFPS()==120 && s.Camera==2,"undo keeps subsequent changes to sound");
    s.Update(preset,0);
    s.Options.Change(0,1,Preferences::Smoothing);
    Check(!p.CanUndoPreset() && p[Preferences::Smoothing]==1,"manual display edits end the preset trial");
    std::printf("30 fps display preset, undo, 4K scaling and record round trip passed\n");
}

void CheckMouseMenus()
{
    CheckSmoothPreset();
    CheckPointer(1280,720);
    CheckPointer(1920,1080);
    CheckPointer(1024,768);
    CheckPointer(3440,1440);
    Check(MenuLayout(Session{},0,0).HitTest(0,0).Action==MenuAction::None,"minimized window");
    Session game;
    const auto hit=MenuLayout(game,1280,720).HitTest(232,335);
    Check(hit.Action==MenuAction::Options && hit.Row==Settings::Court,"720p surface label");
    std::puts("Mouse menus passed at 4 viewport sizes");
}

// Exercise score transitions directly, then run the same formats through Session.
void CheckLongMatch()
{
    Scoreboard game;
    game.StandardSet=true;
    game.SetsNeeded=2;
    auto winGame=[&](int who)
    {
        for (int i=0;i<3;++i) Check(!game.Award(who),"game before game point");
        return game.Award(who);
    };
    for (int i=0;i<12;++i)
    {
        Check(game.ServerForPoint()==i%2,"server through six all");
        Check(!winGame(i%2),"set can reach 6-6");
    }
    Check(game.Breaker() && game.ServerForPoint()==0,"long set tiebreak");
    for (int i=0;i<6;++i) Check(!game.Award(1),"first six tiebreak points");
    Check(game.SetPoint(1) && !game.MatchPoint(1),"set point only");
    Check(!game.Award(1) && game.FirstServer==1 && game.Completed[0][1]==7 &&
          game.Completed[0][0]==6 && game.Sets[1]==1,"7-6 and receiver starts set two");
    for (int i=0;i<10;++i) Check(!winGame(i%2),"5-5");
    Check(!winGame(0) && game.Games[0]==6 && game.Games[1]==5,"must win by two games");
    Check(!winGame(0) && game.Sets[0]==1 && game.Completed[1][0]==7 && game.FirstServer==1,"7-5");
    for (int i=0;i<5;++i) Check(!winGame(1),"5-0");
    for (int i=0;i<3;++i) Check(!game.Award(1),"close out");
    Check(game.MatchPoint(1) && game.Award(1) && game.Sets[1]==2 &&
          game.Completed[2][1]==6 && game.Completed[2][0]==0,"three set match");
}

void CheckServeRules()
{
    Rally g;
    auto feed=[&](float x,float z,bool cord)
    {
        g.State=Phase::InPlay;
        g.Hits=1;
        g.service=true;
        g.Receiver=1;
        g.Cord=cord;
        g.bounces=0;
        g.loose=false;
        g.ball={x,.041f,z,.1f,-5.f,8.f};
        g.Step(Dt,0,0,false,Stroke::Drive);
    };
    auto wait=[&]()
    {
        Check(g.State==Phase::Retry && g.loose && g.BallVisible(),"loose ball remains visible during retry");
        for (int n=0;n<220 && g.State==Phase::Retry;++n) g.Step(Dt,0,0,false,Stroke::Drive);
        Check(g.State==Phase::Ready && g.Server==0 && g.side==1,"retry same side, same server");
    };
    g.Players[0].X=1.94f;
    feed(-1.1f,5.01f,true);
    wait();
    Check(!g.SecondServe && g.FirstAttempts[0]==0 && !g.Points[1],"first-serve let");
    feed(-1.1f,7.02f,false);
    wait();
    Check(g.SecondServe && g.Players[0].X==1.94f && g.FirstAttempts[0]==1 && !g.Points[1],"first fault");
    feed(-1.1f,4.f,true);
    wait();
    Check(g.SecondServe && !g.Points[1],"let must preserve second serve");
    feed(2.f,5.5f,false);
    Check(g.DoubleFault && g.Doubles[0]==1 && g.Points[1]==1 && g.Score[1]==1 &&
          g.State==Phase::Point && !g.Winners[1],"double fault counts once");
    BallMotion ball={0,.939f,.02f,1.f,-2.f,29.f};
    Check(ball.CrossNet(0,.944f,-.17f)==BallMotion::NetImpact::Tape &&
          ball.Vz>0 && ball.Vz<29 && ball.Vy>0 && ball.Z>0,"tape ricochet");
    ball={0,.4f,.06f,2.f,1.f,12.f};
    Check(ball.CrossNet(0,.38f,-.04f)==BallMotion::NetImpact::Stopped &&
          ball.Vz<0 && ball.Z<0,"mesh stops ball");
    for (int surface=0;surface<3;++surface)
    {
        Rally second;
        second.Surface=surface;
        second.SecondServe=true;
        Serve(second,Stroke::Topspin,1);
        for (int n=0;n<650 && second.Hits==1 && second.State==Phase::InPlay;++n)
            second.Step(Dt,0,0,false,Stroke::Drive);
        Check(second.SecondIn[0]==1 && second.FirstAttempts[0]==0 && second.FastestServe[0]>85.f,
              "second serve enters play");
    }
}

void CheckCompetition()
{
    Controls accept;
    accept.Accept=true;
    for (int selected=0;selected<TourSize;++selected)
    {
        Session play;
        play.Setup.Options={selected,(selected+1)%TourSize,selected%3,1,0,int(Event::Cup)};
        play.Update(accept,Dt);
        Check(play.ShowingDraw(),"display cup draw");
        play.Update(accept,Dt);
        std::array<bool,TourSize> seen{};
        for (int id:play.Cup.Draw[0])
        {
            Check(!seen[id],"distinct entrants");
            seen[id]=true;
        }
        for (int round=0;round<3;++round)
        {
            Check(play.Cup.Round==round && play.Game.Players[1].Identity==play.Cup.Opponent(),"next opponent from bracket");
            auto& g=play.Game;
            g.Hits=2;
            g.Score[0]=6;
            g.State=Phase::InPlay;
            g.Receiver=0;
            g.ball={-4.43f,.041f,-8.f,1.3f,-5.f,-8.f};
            play.Update({},Dt);
            Check(g.State==Phase::Finished && play.Cup.Round==round+1,"round result");
            for (int n=0;n<30;++n) play.Update({},Dt);
            Check(play.Matches==round+1 && play.Wins==play.Matches,"no repeated award");
            if (round<2)
            {
                CupCheckpoint ticket;
                Check(ticket.Decode(play.SavedCup.Encode()) && ticket.Draw.Draw==play.Cup.Draw &&
                      ticket.Draw.Round==round+1 && ticket.Draw.Opponent()==play.Cup.Opponent(),
                      "resume saved semifinal or final exactly");
                play.Update(accept,Dt);
                Check(play.ShowingDraw(),"round summary");
                play.Update(accept,Dt);
            }
        }
        Check(play.Cup.Champion()==selected && play.Titles==1,"win tournament");
        play.Update(accept,Dt);
        Check(play.ShowingDraw(),"new draw");
        play.Update(accept,Dt);
        Check(play.Cup.Round==0 && play.Game.State==Phase::Ready && play.Titles==1,"new tournament preserves titles");
    }
    Session local;
    local.Setup.Options[Settings::Mode]=int(Event::Local);
    local.Update(accept,Dt);
    local.Game.Score[0]=1;
    local.Game.ResetPoint();
    for (int n=0;n<180;++n) local.Update({},Dt);
    Check(local.Game.Server==1 && local.Game.State==Phase::Ready,"far player has no automatic serve");
    Controls other;
    other.Second.Spin=other.Second.Lob=true;
    for (int n=0;n<310 && !local.Game.Hits;++n)
    {
        if (local.Game.State==Phase::Toss && local.Game.Toss()>local.Game.IdealRelease()) other={};
        local.Update(other,Dt);
    }
    Check(local.Game.LastStroke==Stroke::KickSlice && local.Game.Hits==1 && local.Game.Receiver==0,"player two combo");

    for (int id=0;id<PracticeSession::Count;++id)
    {
        Session practice;
        practice.Setup.Options={0,1,id%3,1,id,int(Event::Practice)};
        practice.Update(accept,Dt);
        const auto& g=practice.Game;
        for (int step=0;step<42000 && g.State!=Phase::Finished;++step)
        {
            Controls k;
            if (k.Serving(g))
            {
                k.Flat=g.State==Phase::Ready || g.Toss()<g.IdealRelease();
                k.Horizontal=(g.GoalX()+g.side*2.1f)/1.65f;
            }
            else if (g.State==Phase::InPlay && g.Receiver==0)
            {
                if (id<4) k.Spin=true;
                else if (g.Practice==Exercise::Touch) k.Drop=true;
                else k.Flat=true;
                if (g.TargetVisible()) k.Horizontal=g.GoalX()/3.79f;
            }
            practice.Update(k,Dt);
        }
        std::printf("Drill %d, goals %d of %d\n",id,g.Goals,g.CompletedFeeds);
        Check(g.State==Phase::Finished && g.CompletedFeeds==10 && !practice.Matches &&
             practice.BestDrills[id]==g.Goals,"practice finishes without affecting career");
        Check(g.Goals>=7,"drill is achievable");
    }
}

void CheckSave()
{
    Session old;
    old.Setup.Options={8,7,2,3,3,1};
    old.Muted=true;
    old.Options.Values={2,0,2,2,0,0,4,6,1,2,1,2};
    old.Matches=97; old.Wins=69; old.Titles=9; old.Camera=2;
    old.BestDrills={3,6,10,2,7,4,8,6};
    auto data=PlayerRecords::Encode(old,false);
    Session fresh;
    bool night=true;
    Check(PlayerRecords::Decode(fresh,night,data) && PlayerRecords::Encode(fresh,night)==data,"local record round trip");
    Check(fresh.Options.Resolution(3840,2160)==100.f && fresh.Options.MaxFPS()==120,"native resolution settings");
    Check(Preferences{}.MaxFPS()==60,"start a new player with the 60 fps cap");
    for (int cap:{60,90,120,0,30,45})
    {
        Preferences rate;
        for (int k=0;k<Preferences::Limits[Preferences::FrameLimit] && rate.MaxFPS()!=cap;++k)
            rate.Change(0,1,Preferences::FrameLimit);
        Check(rate.DisplayLimit(true,false)==cap && rate.DisplayLimit(false,false)==15 &&
              rate.DisplayLimit(true,true)==(cap==30 ? 30 : 45),"match, menu and background frame caps");
    }
    auto v2=data;
    v2[0]=2;
    Session prior;
    Check(PlayerRecords::Decode(prior,night,v2) && prior.BestDrills[3]==2 &&
          prior.BestDrills[4]==0 && prior.Options[Preferences::Counter]==1 &&
          prior.Options[Preferences::Highlights]==1,"version two keeps options and old drills");
    auto v3=data;
    v3[0]=3;
    Check(PlayerRecords::Decode(prior,night,v3) && prior.BestDrills==old.BestDrills &&
          prior.Options[Preferences::Highlights]==1 && fresh.Options[Preferences::Highlights]==2,
          "legacy settings do not confuse a drill score with an automatic replay choice");
    auto v4=data;
    v4[0]=4;
    Check(PlayerRecords::Decode(prior,night,v4) && prior.BestDrills==old.BestDrills &&
          prior.Options[Preferences::Highlights]==2 && prior.Options[Preferences::Pace]==0 &&
          fresh.Options[Preferences::Pace]==1,"older saves retain quick timing and their highlight setting");
    auto v5=data;
    v5[0]=5;
    Check(PlayerRecords::Decode(prior,night,v5) && prior.Options[Preferences::Pace]==1 &&
          prior.Options[Preferences::Vibration]==1 && fresh.Options[Preferences::Vibration]==2,
          "retain version five settings and select light gamepad feedback");
    Check(PlayerRecords::Matches(2,PlayerRecords::OptionsSize) && !PlayerRecords::Matches(3,PlayerRecords::OptionsSize) &&
          PlayerRecords::Matches(3,PlayerRecords::DrillsSize) && !PlayerRecords::Matches(3,int(data.size())) &&
          PlayerRecords::Matches(4,PlayerRecords::HighlightsSize) && !PlayerRecords::Matches(4,int(data.size())) &&
          PlayerRecords::Matches(5,PlayerRecords::PaceSize) && !PlayerRecords::Matches(5,int(data.size())) &&
          PlayerRecords::Matches(6,int(data.size())) && !PlayerRecords::Matches(6,PlayerRecords::PaceSize),
          "validate version-specific lengths");
    auto legacy=data;
    legacy[0]=1;
    Session migrated;
    Check(PlayerRecords::Decode(migrated,night,legacy) && migrated.Matches==old.Matches &&
          migrated.Options.Values==Preferences{}.Values,"version one keeps saved stats and gets default options");
    Check(migrated.Options.Resolution(2560,1440)==75.f && migrated.Options.Resolution(1280,720)==100.f,
          "display budget");
    data[12]=500;
    data[13]=500;
    Check(PlayerRecords::Decode(fresh,night,data) && fresh.Setup.Options[0]!=fresh.Setup.Options[1] &&
          fresh.Setup.Options[0]<TourSize,"restore validates roster");
    data[0]=0;
    Check(!PlayerRecords::Decode(fresh,night,data),"unknown version ignored");
}

void CheckBroadcast()
{
    BallMotion travel={.1f,.42f,-.014f,1.f,-3.f,27.f,210.f,-15.f,9.f};
    NetStrike mesh;
    mesh.Hit(travel,.3f,.53f,BallMotion::NetImpact::Stopped);
    mesh.Age=.06f;
    Check(mesh.Movement(.3f,.53f)>.08f && mesh.Movement(-6.38f,.53f)==0,"impact bends net, fixed posts");
    mesh.Age=NetStrike::Duration;
    Check(!mesh.Active() && mesh.Movement(.3f,.53f)==0,"net recovery");
    BallRotation q{};
    for (int i=0;i<9000;++i) q.Roll(travel,Session::Step);
    Check(std::abs(q.W*q.W+q.X*q.X+q.Y*q.Y+q.Z*q.Z-1)<.0001f,"unit quaternion after long spin");
    Check(Rally::InCourt(Rally::Singles+.009f,Rally::Baseline+.009f,1,false,1),"footprint covers corner");
    Check(!Rally::InCourt(Rally::Singles+.012f,Rally::Baseline+.012f,1,false,1),"circular contact misses corner");
    Check(Rally::LineMargin(0,4.f,1,true,1)>.039f && Rally::LineMargin(.041f,4,1,true,1)<0,"centre service line");
    Session s;
    s.HasCourtside=true;
    s.Lobby=false;
    Rally& g=s.Game;
    g.ball=travel;
    g.State=Phase::InPlay;
    for (int i=0;i<55;++i)
    {
        g.Response.Tick(travel,Session::Step);
        if (i==23)
        {
            g.Response.Landing.Set(4.11f,7.7f,travel);
            g.Response.Landing.Judged=true;
            g.Response.Landing.Margin=Rally::LineMargin(4.11f,7.7f,1,false,1);
        }
        g.Hits=i<12?1:2;
        s.History.Record(g);
    }
    s.History.Toggle();
    auto button=[&](MenuAction action,float x=.5f)
    {
        const MenuLayout ui(s,1920,1080);
        const auto& box=ui[action];
        const auto target=ui.HitTest((box.X+box.W*x)*ui.Scale,(box.Y+box.H*.5f)*ui.Scale);
        Check(target.Action==action,"replay action hit test");
        Controls keys;
        target.Apply(keys,s.Setup,true);
        s.Update(keys,Session::Step);
    };
    button(MenuAction::Bounce);
    auto spot=s.History.Read(g);
    Check(s.History.LineView() && s.History.Frozen() && spot.Ball.Y==BallMotion::Radius &&
          spot.Ball.X==4.11f && spot.Response.Landing.Margin>0 && g.ball.X==.1f,"bounce review leaves live ball alone");
    button(MenuAction::FrameBack);
    Check(!s.History.LineView() && !s.History.Read(g).Response.Landing.Judged,"step before bounce");
    button(MenuAction::FrameForward);
    Check(s.History.Read(g).Response.Rotation.W==spot.Response.Rotation.W,"rotation survives seeking");
    button(MenuAction::Timeline,.5f);
    Check(s.History.Fraction()==.5f && s.History.Frozen(),"pointer seek");
    button(MenuAction::Rate);
    Check(s.History.Rate()==.25f,"quarter speed playback");
    Controls orbit;
    orbit.Orbit=1.7f;
    orbit.Zoom=100;
    s.Update(orbit,Session::Step);
    Check(s.History.Lens.Orbit>1.6f && s.History.Lens.Zoom<3.f,"orbit and zoom stops");
    button(MenuAction::ResetView);
    Check(s.History.Lens.Zoom==1.f && s.History.Lens.Orbit==0.f,"reset lens");
    std::puts("Net, rotation, line review, slow motion, orbit, scrub and frame steps passed");
}

void CheckGuide()
{
    for (int receiver=0;receiver<2;++receiver)
    for (int side:{-1,1})
    for (bool serve:{false,true})
    for (int ix=-23;ix<=23;++ix)
    for (int iz=0;iz<=56;++iz)
    {
        float x=ix*.214f,z=iz*.235f;
        float direction=receiver?1.f:-1.f;
        auto mark=LineReview::Mark(x,z*direction,receiver,serve,side);
        float left=serve && side*direction<0?-.026f:-Rally::Singles;
        float right=serve && side*direction>0?.026f:Rally::Singles;
        float back=serve?Rally::ServiceLine:Rally::Baseline;
        float u=std::clamp(x,left,right),v=std::min(z,back);
        float d=std::hypot(u-x,v-z);
        Check((mark.Margin>=0)==(d<=Rally::PrintRadius),"line review exact circular intersection");
        Check(std::abs(std::abs(mark.Z)-back)<.0001f || mark.Z==0 || mark.X==left || mark.X==right,
              "review annotation always reaches an actual edge");
    }
    int count=0;
    for (int surface=0;surface<3;++surface)
    for (int kind=0;kind<4;++kind)
    for (int dir:{-1,0,1})
    {
        Rally game;
        game.Surface=surface;
        Stroke shots[]={Stroke::Drive,Stroke::Topspin,Stroke::Slice,Stroke::KickSlice};
        Serve(game,shots[kind],float(dir));
        if (!game.Incoming.FirstBounceKnown) continue;
        for (int k=0;k<600 && game.State==Phase::InPlay && !game.bounces;++k)
            game.Step(Dt,0,0,false,Stroke::Drive);
        if (game.Cord || game.State!=Phase::InPlay || !game.bounces) continue;
        Check(std::abs(game.LandingX-game.Incoming.GuideX)<.001f && std::abs(game.LandingZ-game.Incoming.GuideZ)<.001f,
            "guide uses real flight");
        ++count;
    }
    Check(count>25,"at least 26 guide landings");
}

void CheckPictures()
{
    Rally match;
    match.ResetPoint();
    match.State=Phase::InPlay;
    match.Hits=2;
    match.Players[0].Stride=.991f;
    match.Players[0].Motion=1;
    match.Players[0].MotionTime=-.1f;
    match.Players[0].SwingTime=-.05f;
    match.ball={0,1.f,2.f,0,0,-30,433.f,0,0};
    const Moment first(match);
    match.Players[0].Stride=.021f;
    match.Players[0].MotionTime=-.08f;
    match.Players[0].SwingTime+=Dt;
    match.ball.Z=1.75f;
    match.Response.Rotation.Roll(match.ball,Dt);
    const Moment after(match);
    const auto frame=Moment::Blend(first,after,.5f);
    const auto& p=frame.Players[0];
    Check(std::abs(p.Stride-.006f)<.0001f && std::abs(p.MotionTime+.09f)<.00001f,
          "wrapped stride and subframe swing");
    Check(frame.Ball.Z==1.875f && frame.Response.Rotation.X>.72f &&
        first.Ball.Z==2.f && after.Ball.Z==1.75f,"forward spin and ball path between steps");
    match.Hits=0;
    const auto reset=Moment::Blend(after,Moment(match),.1f);
    Check(reset.Hits==0,"no blending across new points");
    match.Hits=1;
    ReviewBuffer tape;
    for (int i=0;i<48;++i)
    {
        match.ball.X=float(i)*.2f;
        tape.Record(match);
    }
    tape.Toggle();
    tape.Play(.5f/(tape.Rate()*120.f));
    Check(std::abs(tape.Read(match).Ball.X-.10f)<.0001f,"fractional slow-motion picture");
    tape.ToggleHold();
    const float at=tape.Read(match).Ball.X;
    tape.Play(1.f);
    Check(tape.Read(match).Ball.X==at,"paused replay stable");
    tape.Step(1);
    Check(tape.Read(match).Ball.X==.2f,"step lands exactly on physics frame");
}

void CheckOpening()
{
    Session match;
    match.Openings=true;
    match.Load(77);
    Controls press;
    press.Accept=true;
    match.Update(press,Dt);
    Check(match.IntroShot()==0 && !match.Lobby,"venue intro");
    int shown[3]{};
    for (int i=0;i<800 && match.Introducing();++i)
    {
        ++shown[match.IntroShot()];
        match.Update({},Dt);
    }
    for (auto frames:shown) Check(frames>150,"matchup portraits");
    Check(!match.Introducing() && match.Game.Clock==0,"opening does not move ball");
    match.Lobby=true;
    match.Update(press,Dt);
    MenuLayout layout(match,1920,1080);
    const auto& jump=layout[MenuAction::Accept];
    const auto target=layout.HitTest((jump.X+9)*layout.Scale,(jump.Y+9)*layout.Scale);
    Controls click;
    target.Apply(click,match.Setup,true);
    match.Update(click,Dt);
    Check(!match.Introducing() && match.Game.State==Phase::Ready,"skip introduction with mouse");
    match.Lobby=true;
    match.Update(press,Dt);
    Controls flat;
    flat.Flat=true;
    match.Update(flat,Dt);
    Check(!match.Introducing() && match.Game.State==Phase::Toss,"immediate serve during opening");
    match.Lobby=true;
    match.Setup.Options[Settings::Mode]=int(Event::Practice);
    match.Update(press,Dt);
    Check(!match.Introducing() && match.Game.InPractice(),"direct training");
}

#include "CupTest.h"
#include "JournalTest.h"
#include "HighlightTest.h"
#include "StyleTest.h"

void CheckMatchFlow()
{
    CheckCupRecovery();
    CheckShotJournal();
    CheckBroadcast();
    CheckOpening();
    CheckHighlights();
    CheckPictures();
    CheckGuide();
    CheckLongMatch();
    CheckServeRules();
    CheckCompetition();
    CheckSave();
    CheckMouseMenus();
    CheckScoring();
    CheckStrokes();
    for (int i=0; i<int(Effect::Count); ++i)
    {
        auto sound=Synthesize(Effect(i));
        Check(sound.size()>=SampleRate/5 && *std::max_element(sound.begin(),sound.end())>500,"generated sound");
    }
    CheckSession();
}

void CheckDepthApproach()
{
    for (int axis:{-1,1})
    {
        DepthKey brake;
        Check(brake.Apply(float(axis)*7.f,axis*2.f)*axis>=6.6f,"approach keeps the initial sprint");
        Check(std::abs(brake.Apply(float(axis)*7.f,axis*.35f))<3.1f,"approach brakes into the strike");
        Check(brake.Apply(float(axis)*7.f,axis*-.01f)==0,"held key stays at the mark");
        brake.Apply(0,0);
        Check(std::abs(brake.Apply(float(axis)*7.f,axis*-.01f))>=7.f,"a second tap can run through");
    }
    for (int i=0;i<TourSize;++i)
    {
        Session practice;
        practice.Setup.Options={i,(i+1)%TourSize,i%3,i%4,int(Exercise::Rise)-1,int(Event::Practice)};
        Controls k;
        k.Accept=true;
        practice.Update(k,Dt);
        const auto& g=practice.Game;
        for (int tick=0;tick<42000 && g.State!=Phase::Finished;++tick)
        {
            k={};
            if (g.State==Phase::InPlay && !g.Receiver)
            {
                if (g.Incoming.Time-g.age<.516f || g.Players[0].StrokeSide) k.Flat=true;
                else k.Forward=1;
            }
            else if (g.CompletedFeeds%2 && (g.State==Phase::Ready || g.State==Phase::Toss)) k.Forward=1;
            practice.Update(k,Dt);
        }
        Check(g.State==Phase::Finished && g.Goals>=8,"W then H reaches a rising ball");
    }
}

void CheckReturnCoverage()
{
    ShotJournal pattern;
    Check(ServeReturn::Shade(pattern,false,2)==0,"new receiver has no pattern");
    for (int i=0;i<4;++i)
    {
        pattern.Launch(0,Stroke::Drive,ContactType::FirstServe,192,false,false);
        pattern.Record(i%2 ? -3.68f : 3.68f,5.32f,Placement::In);
    }
    const float shade=ServeReturn::Shade(pattern,false,2);
    Check(shade>.47f && shade<1.f && ServeReturn::Shade(pattern,true,2)==0,"cover repeated wide serves");
    pattern.Launch(0,Stroke::Drive,ContactType::FirstServe,192,false,false);
    Check(ServeReturn::Shade(pattern,false,2)==shade,"cannot read current serve direction");
    pattern.Record(.21f,5.88f,Placement::In);
    Check(ServeReturn::Shade(pattern,false,2)<shade-.19f,"change of placement disrupts anticipation");
    auto receiver=Player::Select(1);
    const float reach=ServeReturn::Load(receiver,201.f,2.48f,.458f);
    Check(reach>.54f && ServeReturn::Load(receiver,142.f,1.1f,.61f)<.1f,"serve distance and pace affect backswing");
    receiver.ReturnLoad=reach;
    receiver.VelocityX=5.13f;
    const float running=ServeReturn::Block(receiver);
    receiver.VelocityX=0;
    Check(running>.48f && ServeReturn::Block(receiver)<running*.6f,"planting improves a fast return");
    CheckDepthApproach();
    CheckApproach();
    int replies=0, total=0;
    for (int surface=0; surface<3; ++surface)
    {
        LateBlock(surface);
        for (int level=0; level<4; ++level)
        for (Stroke shot : {Stroke::Drive,Stroke::Topspin,Stroke::Slice,Stroke::KickSlice})
        for (int aim=-1; aim<=1; ++aim)
        for (int spot=-1; spot<=1; ++spot)
        {
            Rally g;
            g.Difficulty=level;
            g.Surface=surface;
            for (int i=0; i<125; ++i) g.Step(Dt,float(spot),0,false,shot);
            Serve(g,shot,float(aim));
            for (int i=0; i<720 && g.State==Phase::InPlay && (g.Hits==1 || !g.bounces); ++i)
                g.Step(Dt,0,0,false,Stroke::Drive);
            replies+=g.Hits==2 && g.bounces==1 && !g.Fault;
            ++total;
        }
    }
    std::printf("%d/%d CPU returns in play\n", replies,total);
    Check(replies>total*.80f,"CPU return coverage");
}
}
