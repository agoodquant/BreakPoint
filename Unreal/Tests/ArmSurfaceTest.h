#pragma once

void CheckArmSurface(const BodyMesh& mesh,const Rig& rig)
{
    // The atlas does not depend on the number or order of the wedges.
    std::vector<ArmSurface::Site> sites;
    std::vector<float> along(mesh.Vertices.size());
    for (int i=0;i<int(mesh.Vertices.size());++i)
    {
        const auto& v=mesh.Vertices[i];
        if (v.Segment<10) continue;
        const auto s=ArmSurface::Site::Bind(i,v);
        sites.push_back(s);
        along[i]=s.Along;
        Check(s.Along>=0 && s.Along<=2.21f && s.Across*s.Across+s.Front*s.Front<=1.0001f,
              "finite fitted arm coordinates");
    }
    Check(sites.size()>1000,"detailed arm surface");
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
