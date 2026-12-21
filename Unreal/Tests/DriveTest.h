#pragma once

void CheckPadFeedback()
{
    Session s;
    s.Lobby=false;
    auto& hit=s.Game.Response.Strings;
    hit.Hitter=0;
    hit.Strength=.98f;
    Cues cue;
    cue.Contact=true;
    auto pulse=[&](){return RacketFeedback::Contact(s,cue.LiveOutput(s.Muted),true);};
    auto& level=s.Options.Values[Preferences::Vibration];
    level=2;
    const auto drive=pulse();
    s.Muted=true;
    Check(!cue.LiveOutput(true).Contact && pulse().Weight==drive.Weight,"audio mute leaves the pad independent");
    s.Muted=false;
    hit.Brush=-.9f;
    Check(drive.Weight>.8f && drive.Duration<.1f && drive.Brush<pulse().Brush &&
          pulse().TextureTime>drive.TextureTime,"independent drive and bite on a controller");
    s.Game.Players[0].Swing=Stroke::Drop;
    Check(pulse().Weight<drive.Weight*.4f,"soft hands get a light response");
    s.Game.Players[0].Swing=Stroke::Drive;
    level=1;
    Check(pulse().Weight>0 && pulse().Weight<drive.Weight*.6f,"light setting");
    level=0;
    Check(!pulse().Weight && !pulse().Brush,"vibration off");
    level=2;
    Check(!RacketFeedback::Contact(s,cue.LiveOutput(false),false).Weight,"keyboard strokes stay quiet");
    hit.Hitter=1;
    Check(!pulse().Weight,"no pulse from the other racket");
    hit.Hitter=0;
    s.Game.AutoNear=true;
    Check(!pulse().Weight,"watching a match stays quiet");
    s.Game.AutoNear=false;
    cue.Contact=false;
    cue.ReplayHit=true;
    Check(!pulse().Weight,"no feedback for a miss or a recording");
}

void CheckLoadTransfer()
{
    BallMotion arriving{},leaving{};
    arriving.Vz=-21.f;
    leaving.Vz=32.f;
    const auto hit=ContactLoad::From(arriving,leaving,0,1);
    const auto far=ContactLoad::From(leaving,arriving,1,-1);
    Check(hit.Push.z==-1.f && far.Push.z==-1.f,"both ends yield against the outgoing ball");
    const Vec up{0,1,0},along{1,0,0};
    auto trial=[&](ContactLoad load,float seconds,bool both=false)
    {
        Vec grip{},shaft=up;
        load.Deflect(seconds,both,grip,shaft);
        Check(std::abs(shaft.Length()-1.f)<.00001f,"the head follows a rigid lever");
        return Vec{grip.z,shaft.z*RacketGeometry::Centre,load.Ripple(seconds,along,true,1.f).z};
    };
    for (int ms:{-1,0,18,29,220})
        Check(trial({},ms*.001f).Length()==0,"no reaction on a missed stroke");
    Check(trial(hit,0.f).Length()==0 && trial(hit,.22f).Length()==0,"no contact drift or sustained shake");
    const Vec head=trial(hit,.018f),hand=trial(hit,.029f),two=trial(hit,.018f,true);
    Check(head.y<-.028f && hand.y>head.y && hand.x<-.005f && head.x>hand.x &&
          head.z==0 && hand.z<0 && two.y>head.y && two.y<0,"head yields before hand and shoulder");
    Check(hit.Ripple(.014f,up,false,1.f).Length()>.001f &&
          hit.Ripple(.014f,hit.Push,false,1.f).Length()==0,"soft tissue shifts across the limb only");
}

// Compare the rendered polygon at the sleeve edge with the skinned
// upper arm, including the coarsest geometry used at the far baseline.
template<typename Fabric>
void CheckSleeve(const Player& p,const Pose& pose,const BodyPose& body,const BodyMesh& mesh,
                 Fabric& kit,float& clearance)
{
    const auto load=MuscleLoad::From(pose,p);
    std::vector<Vec> skin(mesh.Vertices.size());
    mesh.Skin(body,load,[&](int i,Vec point,Vec){skin[i]=point;});
    SleeveFit fit;
    fit.Measure(body,load,mesh,[&](int i){return skin[i];});
    kit.Fit(pose,false,0,p.Effort,p.Identity,p.Cloth,0,load,&fit);
    for (int side:{-1,1})
    {
        const auto& band=fit.Band[side>0];
        Check(band.Length>.152f && band.Length<.170f,"cuff clears both ends of its binding");
        auto edge=[&](int i)
        {
            const auto& v=kit.Vertices[Fabric::Sleeve(side,Fabric::SleeveRows-1,i%Fabric::Loop)];
            const Vec d=v.Position-band.Centre;
            Check(d.Dot(v.Normal)>0 && std::abs(d.Dot(band.Axis))<.0001f,"no turned cuff normals");
            return d;
        };
        int crossings=0;
        // Distant meshes can span the plane without a single vertex at
        // that depth. Intersect each triangle edge with the actual plane.
        for (size_t k=0;k<mesh.Indices.size();++k)
        {
            const int u=mesh.Indices[k];
            if (mesh.Vertices[u].Segment!=(side<0?10:13)) continue;
            const int v=mesh.Indices[k%3==2 ? k-2 : k+1];
            const Vec from=skin[u]-band.Centre,to=skin[v]-band.Centre;
            const float height=from.Dot(band.Axis),next=to.Dot(band.Axis);
            if (height>0 || next<=0) continue;
            const Vec d=Mix(from,to,-height/(next-height));
            const Vec dir=d.Unit();
            for (int i=0;i<Fabric::Loop;++i)
            {
                const Vec a=edge(i),b=edge(i+1);
                if (dir.Dot(a+b)<=0 || a.Cross(dir).Dot(band.Axis)*b.Cross(dir).Dot(band.Axis)>0) continue;
                const auto n=(a-b).Cross(band.Axis).Unit();
                clearance=std::min(clearance,n.Dot(a)/n.Dot(dir)-dir.Dot(d));
                ++crossings;
                break;
            }
        }
        Check(crossings>=12,"each mesh has a complete band of upper arm skin");
    }
}

// Test the final skin against the actual shaft. A palm origin at the
// correct location doesn't prevent curled fingers from crossing the wrap.
// Read the roll across the four upper corners of a shirt's armholes.
// A square cut can look fine at the shared seam and leave a sharp ridge
// one or two rows down the sleeve. Use opposite sides of the same edge.
float ShoulderBend(const MatchKit& kit)
{
    float smallest=1.f;
    for (int side:{-1,1})
    for (int seam:{-MatchKit::Arc,MatchKit::Arc})
    for (int j=1;j<=7;++j)
    {
        const auto v=[&](int row,int delta)
        {
            const int i=(seam+delta+MatchKit::Loop)%MatchKit::Loop;
            return kit.Vertices[MatchKit::Sleeve(side,row,i)].Position;
        };
        const Vec edge=v(j+1,0)-v(j,0);
        // Convert to cm before taking the cross product. These
        // triangles can be smaller than ten square millimetres.
        const Vec a=((v(j,0)-v(j+1,-1))*100.f).Cross(edge*100.f).Unit();
        const Vec b=((v(j,1)-v(j,0))*100.f).Cross(edge*100.f).Unit();
        smallest=std::min(smallest,a.Dot(b));
    }
    return std::acos(std::clamp(smallest,-1.f,1.f))*180.f/Pi;
}

void CheckGripContact(const Rig& rig)
{
    std::vector<float> bends;
    int hands=0,poses=0,supports=0;
    float worst=0.f,leastGive=1.f;
    MatchKit close;
    TrackingKit track;
    BroadcastKit wide;
    float seam=1;
    for (int id=0;id<TourSize;++id)
    {
        const std::string path=std::string("Saved/Players/")+Profile(id).Slot+".skin";
        std::ifstream stream(LocalFile(path.c_str()),std::ios::binary);
        if (!stream) continue;
        std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(stream),{});
        BodyMesh mesh;
        Check(mesh.Load({bytes.data(),bytes.size()}),"read authored grips");
        BodyMesh rail,far;
        AtCourtDistance(mesh,rail,1.51f);
        AtCourtDistance(mesh,far);
        ++hands;
        for (int shot:{0,1,2,6,8,10,12,14,16})
        {
            StrokeStudio view;
            view.Prepare(id,(id+1)%TourSize,0,shot,&rig);
            float rest=0.f;
            for (int tick:{-36,-27,-18,-12,-8,-5,-2,0,2,5,8,12,18,26,34})
            {
                view.Clock=std::clamp(float(view.Impact+tick),0.f,float(view.End()));
                const auto m=view.Picture();
                const auto& player=m.Players[0];
                Pose pose;
                pose.Sample(rig,player);
                BodyPose body(pose,player);
                if (tick==0 || tick==-8 || tick==12)
                {
                    CheckSleeve(player,pose,body,mesh,close,seam);
                    if (StrokeBreath::Fitted(id)) bends.push_back(ShoulderBend(close));
                    CheckSleeve(player,pose,body,rail,track,seam);
                    CheckSleeve(player,pose,body,far,wide,seam);
                }
                const Vec shaft=pose.bone[16].up;
                for (int bone:{14,11})
                {
                    if (bone==11 && (!player.TwoHands() || tick!=0)) continue;
                    if (bone==11) ++supports;
                    int touch=0,distal=0;
                    float gap=0;
                    for (const auto& v:mesh.Vertices)
                    {
                        if (v.Segment!=bone || v.Weight<.99f) continue;
                        Vec point,normal;
                        v.Sample(body,point,normal);
                        const Vec r=point-pose.joint[15];
                        const float height=shaft.Dot(r);
                        const float clearance=(r-shaft*height).Length()-RacketGeometry::HandleRadius(height);
                        Check(std::isfinite(clearance) && normal.Dot(normal)<=1.001f,"finite curled grip");
                        worst=std::max(worst,-clearance);
                        if (std::abs(clearance)<.001f) ++touch;
                        if (v.PositionB.x+.39f*v.PositionB.z>.161f)
                        {
                            gap+=clearance;
                            ++distal;
                        }
                    }
                    Check(touch>=32,"finger pads make a patch of contact");
                    if (shot==0 && bone==14)
                    {
                        Check(distal>100,"the fingers have physical endpoints");
                        if (tick==-36) rest=gap/distal;
                        if (tick==0) leastGive=std::min(leastGive,rest-gap/distal);
                    }
                    ++poses;
                }
            }
        }
    }
    if (!hands) return;
    if (!bends.empty())
    {
        std::sort(bends.begin(),bends.end());
        const float typical=bends[bends.size()/2],high=bends[9*bends.size()/10];
        std::printf("Shoulder roll across %d poses, median %.1f degrees, p90 %.1f\n",int(bends.size()),typical,high);
        Check(typical<38.f && high<69.f,"the armhole corner rolls over the shoulder");
    }
    std::printf("Sleeve clearance at three mesh densities, minimum %.3f mm\n",1000*seam);
    Check(seam>.0001f && seam<.006f,"shirt is fitted to the contracting arm");
    std::printf("Grip: %d athletes, %d poses, %d upper hands, peak overlap %.3f mm, squeeze >=%.3f mm\n",
                hands,poses,supports,1000*worst,1000*leastGive);
    Check(worst<.00095f && leastGive>.00135f,"grasp moves with the shaft through release");
}

void CheckLimbMotion(const Rig& rig)
{
    float peak=0,step=0,turn=0;
    int count=0;
    for (int id=0;id<TourSize;++id)
    for (int shot:{0,1,2,8,10,12,13,14,15})
    {
        StrokeStudio view;
        view.Prepare(id,(id+1)%TourSize,id%3,shot,&rig);
        MuscleLoad prior;
        for (int i=0;i<=view.End();++i)
        {
            view.Clock=float(i);
            const auto moment=view.Picture();
            const auto& p=moment.Players[0];
            Pose pose;
            pose.Sample(rig,p);
            const auto load=MuscleLoad::From(pose,p);
            for (int bone:{4,5,7,8,10,11,13,14})
            {
                const auto& layer=load.Limb[bone];
                const float motion=layer.Travel.Length();
                const float change=(layer.Travel-prior.Limb[bone].Travel).Length();
                Check(std::isfinite(motion) && motion<.0048f,"bounded muscle movement");
                Check(std::abs(layer.Roll)<.173f,"no turn across the grip seam");
                peak=std::max(peak,motion);
                step=std::max(step,change);
                turn=std::max(turn,std::abs(layer.Roll));
            }
            if (i==view.Impact)
            {
                view.Clock+=.5f;
                const auto half=view.Picture();
                view.Clock+=.5f;
                const auto next=view.Picture();
                for (int b=0;b<8;++b)
                {
                    const auto interpolated=Mix(p.Tissue.Mass[b].Offset,next.Players[0].Tissue.Mass[b].Offset,.5f);
                    Check((half.Players[0].Tissue.Mass[b].Offset-interpolated).Length()<1.e-6f,
                          "the same tissue motion is available on a subframe seek");
                }
            }
            prior=load;
            ++count;
        }
        auto p=view.Reply().Players[0];
        Pose pose;
        pose.Sample(rig,p);
        for (int i=0;i<96;++i) p.Tissue.Advance(pose.joint,{},0);
        for (const auto& mass:p.Tissue.Mass)
            Check(mass.Offset.Length()<.00001f && mass.Velocity.Length()<.0001f,"no vibration at rest");
    }
    std::printf("Limb motion: %d frames, peak %.3f mm, max step %.3f mm, rotation %.2f deg\n",
                count,1000*peak,1000*step,turn*180/Pi);
    Check(peak>.002f && step<.0079f && turn>.12f,"moves and settles with wrist and elbow");
}

// Measure the final pose, including elbow constraints, grip correction and
// the two-handed support arm. A beautiful curve that fails to survive the
// solve should fail the test. Time is in 120 Hz ticks relative to contact.
void CheckDriveRelease(const Rig& rig)
{
    struct Sample
    {
        float Hips{},Chest{},Elbow{};
        Vec Wrist{},Strings{},Tip{};
        MuscleLoad Load;
    };
    struct Peak
    {
        float Value{};
        int Tick{};
        void Visit(float value,int tick)
        {
            if (value>Value) { Value=value; Tick=tick; }
        }
    };
    float lowestSpeed=100.f,highestSpeed=0.f,shortestCarry=1.f;
    for (int id=0;id<TourSize;++id)
    for (int shot:{0,1,2})
    {
        StrokeStudio studio;
        studio.Prepare(id,(id+1)%TourSize,0,shot,&rig);
        Sample samples[43]{};
        auto at=[&](int t)->Sample& { return samples[t+23]; };
        for (int i=-23;i<=19;++i)
        {
            studio.Clock=float(studio.Impact+i);
            const auto moment=studio.Picture();
            const auto& p=moment.Players[0];
            Pose pose;
            pose.Sample(rig,p);
            const auto& j=pose.joint;
            auto& s=at(i);
            const auto yaw=[](const Vec& v){ return std::atan2(-v.z,v.x); };
            s.Hips=yaw(pose.bone[0].right);
            s.Chest=yaw(pose.bone[1].right);
            s.Elbow=std::acos(std::clamp((j[13]-j[14]).Unit().Dot((j[15]-j[14]).Unit()),-1.f,1.f));
            const Vec root{p.X*p.Hand,0,p.Z};
            s.Wrist=root+BodyPose(pose,p).Parts[15].Origin*p.Scale();
            s.Strings=root+pose.StringCentre()*p.Scale();
            s.Tip=s.Strings+pose.bone[16].up*(RacketGeometry::HalfLength*p.Scale());
            s.Load=MuscleLoad::From(pose,p);
        }
        Peak hips,chest,wrist,tip,elbow;
        const auto speed=[](Vec v){ return std::sqrt(v.x*v.x+v.z*v.z)/(2*Session::Step); };
        for (int i=-17;i<=5;++i)
        {
            const auto& a=at(i-1);
            const auto& b=at(i+1);
            hips.Visit(std::abs(b.Hips-a.Hips),i);
            chest.Visit(std::abs(b.Chest-a.Chest),i);
            wrist.Visit(speed(b.Wrist-a.Wrist),i);
            tip.Visit(speed(b.Tip-a.Tip),i);
            if (i>=-10) elbow.Visit(std::abs(b.Elbow-a.Elbow)/(2*Session::Step),i);
        }
        const float through=at(8).Strings.z-at(0).Strings.z;
        Check(hips.Tick<chest.Tick && chest.Tick<0 && hips.Tick<=-5,
              "the belt leads the chest into a prepared drive");
        Check(std::abs(tip.Tick)<=1 && tip.Value>22 && tip.Value<36 && tip.Value>wrist.Value*2,
              "the tip overtakes the hand and peaks within one tick of impact");
        Check(at(4).Elbow>at(-6).Elbow+.24f && through>(shot?.395f:.58f),
              "extension and forward carry survive the grip solve");
        if (shot==2 && studio.Reply().Players[0].TwoHands())
            Check(at(0).Elbow<2.56f && at(4).Elbow>at(0).Elbow+.08f && elbow.Value<19.f,
                  "a two-handed backhand retains some elbow extension for the follow-through");
        const auto& load=at(0).Load;
        Check(load.Limb[13].Extend>at(-23).Load.Limb[13].Extend+.28f &&
              load.Limb[14].Flex>at(19).Load.Limb[14].Flex+.39f,
              "the upper arm drives and the forearm releases after the strike");
        if (shot!=0) continue;
        Check(chest.Tick<=wrist.Tick && wrist.Tick<=-2 && at(19).Elbow<at(4).Elbow-.15f,
              "forehand hand speed peaks early, then the elbow wraps");
        lowestSpeed=std::min(lowestSpeed,tip.Value);
        highestSpeed=std::max(highestSpeed,tip.Value);
        shortestCarry=std::min(shortestCarry,through);
    }
    std::printf("Drive timing: %d players, horizontal tip %.1f to %.1f m/s, flat carry >=%.1f cm at +67 ms\n",
                TourSize,lowestSpeed,highestSpeed,shortestCarry*100.f);
}

// Each LOD indexes its own sparse targets. No part of the grip can move
// relative to the handle and no surface can fold back onto its underside.
#include "WristFitTest.h"

void CheckMuscleFit(const BodyMesh& mesh,const BodyPose& body,const MuscleLoad& load)
{
    std::vector<Vec> points(mesh.Vertices.size());
    size_t next=0;
    float peak=0;
    mesh.Skin(body,load,[&](int i,Vec point,Vec normal)
    {
        points[i]=point;
        Vec source,original;
        mesh.Vertices[i].Sample(body,source,original);
        const float distance=(point-source).Length();
        Check(std::isfinite(distance) && distance<.013f && normal.Dot(original)>0,
              "muscle displacement and normal stay on the outside of the limb");
        if (next<mesh.Shapes.size() && mesh.Shapes[next].Vertex==i)
        {
            const int bone=mesh.Shapes[next++].Bone;
            Check(bone>=4 && bone<=14 && bone%3!=0,"no corrections on the hands or shoes");
            peak=std::max(peak,distance);
        }
        else Check(distance<.000001f,"unbound joints retain their solved positions");
    });
    // A worker can start in the middle of a run of flexed vertices or
    // a gap in the sparse map. Check both against the full serial pass.
    int seen=0;
    const int count=int(points.size());
    for (int block=3;block>=0;--block)
    {
        const int begin=count*block/4,end=count*(block+1)/4;
        int expected=begin;
        mesh.SkinRange(body,load,begin,end,[&](int i,Vec point,Vec)
        {
            Check(i==expected && i<end && (point-points[i]).Length()<1.e-6f,
                  "muscle correction belongs to its vertex batch");
            ++expected;
            ++seen;
        });
        Check(expected==end,"complete vertex range");
    }
    Check(seen==count,"every fitted vertex updated once");
    CheckWristFit(mesh,body,points);
    Check(next==mesh.Shapes.size() && peak>.001f,"body detail binds and moves with the athlete");
}
