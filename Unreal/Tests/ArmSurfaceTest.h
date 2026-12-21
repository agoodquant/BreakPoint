#pragma once

void CheckElbowVolume()
{
    ElbowVolume bend;
    float previous=-1.f;
    for (int angle=0;angle<=155;++angle)
    {
        const float a=angle*Pi/180.f,c=std::cos(a),s=std::sin(a);
        bend.Set(Frame{},{Vec{1,0,0},Vec{0,c,-s},Vec{0,s,c}});
        Check(bend.Depth>=previous && bend.Depth<.012f,"elbow support increases with bend");
        if (angle<42) Check(bend.Depth==0,"straight arm leaves elbow alone");
        if (angle==135) Check(bend.Depth>.0104f,"bent elbow retains the point of the ulna");
        if (previous>=0) Check(bend.Depth-previous<.00028f,"no snap in elbow volume");
        previous=bend.Depth;
        for (float front:{-1.f,1.f})
        {
            ElbowVolume::Binding site{};
            site.Fit({1,1.006f,{0,0,front}});
            Vec point{},normal=bend.Hinge.front*front;
            site.Apply(bend,point,normal);
            const float depth=front<0 ? bend.Depth : 0.f;
            Check(std::abs(point.Length()-depth)<1.e-6f && std::abs(normal.Length()-1.f)<.0001f,
                  "preserve the outer elbow without filling the inner fold");
        }
    }
}

void CheckGripLight(const BodyMesh& mesh,const Rig& rig)
{
    std::vector<int> fingers;
    for (int i=0;i<int(mesh.Vertices.size());++i)
        if (GripLight::Finger(mesh.Vertices[i])) fingers.push_back(i);
    Check(fingers.size()>500,"finger samples cover the fitted grip");
    GripLight tape;
    const auto around=[&](float y)
    {
        float sum=0;
        for (int j=0;j<32;++j)
        {
            const auto a=2.f*Pi*j/32;
            const Vec x{.017f*std::cos(a),y,.017f*std::sin(a)};
            const float shade=tape.Shadow(x);
            Check(shade>=0 && shade<=1.00001f &&
                  std::abs(shade-tape.Shadow(GripLight::Sample(j,x)))<.00001f,
                  "handle shading agrees with cached samples");
            sum+=shade;
        }
        return sum/32;
    };
    float guide=0;
    for (int hands:{2,1})
    {
        auto p=Player::Select(hands==1 ? 0 : 7);
        p.Motion=hands;
        p.Backhand=hands==2;
        p.MotionTime=0;
        p.Preparation=1;
        p.Swing=Stroke::Drive;
        Pose pose;
        pose.Sample(rig,p);
        BodyPose body(pose,p);
        auto read=[&](int i)
        {
            Vec point,n;
            mesh.Vertices[i].Sample(body,point,n);
            return point;
        };
        tape.Measure(pose,fingers,read);
        const float low=around(0),high=around(.081f);
        Check(low>.34f,"lower grip carries pressure in both strokes");
        if (hands==2) guide=high;
        else Check(guide>high+.225f,"the upper hand leaves the tape on a forehand");
        tape.Measure(pose,std::vector<int>{},read);
        Check(around(0)==0 && around(.083f)==0,"no ghost pressure after seeking");
    }
}

void CheckArmSurface(const BodyMesh& mesh,const Rig& rig)
{
    CheckElbowVolume();
    CheckGripLight(mesh,rig);
    // The atlas does not depend on the number or order of the wedges.
    std::vector<ArmSurface::Site> sites;
    std::vector<float> along(mesh.Vertices.size());
    for (int i=0;i<int(mesh.Vertices.size());++i)
    {
        const auto& v=mesh.Vertices[i];
        if (v.Segment<10) continue;
        const auto s=ArmSurface::Site::Bind(i,v,mesh.Arms);
        sites.push_back(s);
        along[i]=s.Along;
        Check(s.Along>=0 && s.Along<=2.21f && s.Across*s.Across+s.Front*s.Front<=1.0001f,
              "finite fitted arm coordinates");
    }
    Check(sites.size()>1000,"detailed arm surface");
    int elbows[2]{};
    for (const auto& shape:mesh.Shapes)
    {
        if (shape.Elbow.Height<=0) continue;
        const auto i=shape.Vertex;
        Check(shape.Bone>=10 && shape.Bone<=14 && std::abs(along[i]-1.006f)<.185f,
              "support stays on the elbow");
        if (shape.Elbow.Height>.76f) ++elbows[shape.Bone>=13];
    }
    Check(elbows[0]>6 && elbows[1]>6,"both fitted elbows have volume support");
    for (size_t i=0;i<mesh.Indices.size();i+=3)
    for (size_t k=0;k<3;++k)
        Check(std::abs(along[mesh.Indices[i+k]]-along[mesh.Indices[i+(k+1)%3]])<.25f,
              "skin coordinates continue across elbow and wrist");

    auto player=Player::Select(0);
    player.Motion=1;
    player.Swing=Stroke::Drive;
    player.Preparation=.96f;
    player.SwingTime=.042f;
    player.MotionTime=player.SwingTime/player.FollowTime();
    Pose pose;
    pose.Sample(rig,player);
    BodyPose body(pose,player);
    const auto load=MuscleLoad::From(pose,player);
    SleeveFit sleeves;
    std::vector<Vec> points(mesh.Vertices.size()),normals(points.size());
    mesh.SkinRange(body,load,0,int(points.size()),[&](int i,Vec p,Vec n)
    {
        points[i]=p;
        normals[i]=n.Unit();
    });
    sleeves.Measure(body,load,mesh,[&](int i){return points[i];});
    ArmSurface surface(pose,body,load,sleeves);
    float peak[2]{};
    for (const auto& site:sites)
    {
        const auto v=surface.At(site,points[site.Index],normals[site.Index]);
        Check(v.Shadow>=0 && v.Shadow<=.91f && v.Tension>=0 && v.Tension<=1.0001f &&
              std::abs(v.Clearance)<1.f,"arm surface remains finite under load");
        if (site.Along>1.34f && site.Along<1.6f) peak[site.Side]=std::max(peak[site.Side],v.Tension);
    }
    Check(peak[1]>peak[0]+.3f,"forehand grip tightens on the hitting arm");
    for (int side:{0,1})
    {
        const auto& rim=sleeves.Band[side];
        const auto& forearm=body.Parts[11+3*side].Normal;
        const Vec wrist=body.Parts[12+3*side].Origin;
        for (float d:{-.006f,0.f,.012f,.047f})
        {
            const auto cuff=surface.At({0,side,.52f,0,1},rim.Centre+rim.Axis*d,rim.Direction[0]);
            const Vec outside=wrist+forearm.up*(WristFit::Start+WristFit::Width+d);
            const auto band=surface.At({0,side,1.63f,0,1},outside,forearm.front);
            Check(std::abs(cuff.Clearance-d)<.00001f && std::abs(band.Clearance-d)<.00001f,
                  "contact shade agrees with both moving bands");
        }
    }
}
