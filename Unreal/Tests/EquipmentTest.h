#pragma once

// Sample the generated mesh as well as the skeleton. A planted ankle
// alone cannot tell us whether a toe slides or goes through the paint.
void CheckTread(const Rig& rig)
{
    CourtWear trainers;
    trainers.Build({.2f,.25f,.5f},{.4f,.2f,.6f});
    std::array<std::vector<CourtWear::Vertex>,2> tread;
    for (const auto& v:trainers.Vertices)
        if ((v.Joint==6 || v.Joint==9) && v.Point.y<-.065f)
            tread[int(v.Joint==9)].push_back(v);
    Check(tread[0].size()>100 && tread[0].size()==tread[1].size(),"both tread meshes");
    int frames=0,plants=0,pivots=0,catches=0;
    float minFloor=1.f,slide=0;
    for (int id=0;id<TourSize;++id)
    for (int index=0;index<StrokeStudio::Count;++index)
    {
        StrokeStudio study;
        study.Prepare(id,(id+1)%TourSize,0,index,&rig);
        float gap[2]={1.f,1.f};
        Vec pad[2]{};
        for (int i=0;i<=study.End();++i)
        {
            study.Clock=float(i);
            const Player p=study.Picture().Players[0];
            Pose pose;
            pose.Sample(rig,p);
            const auto mounts=CourtWear::Fit(pose,BodyPose(pose,p));
            ++frames;
            for (int side:{0,1})
            {
                const int shoe=side?9:6;
                float lowest=2.f;
                for (const auto& v:tread[side])
                {
                    Vec point,normal;
                    CourtWear::Mount(v,mounts,point,normal);
                    lowest=std::min(lowest,point.y*p.Scale());
                    Check(std::abs(normal.Dot(normal)-1)<.002f,"tread normals turn with the rubber");
                }
                minFloor=std::min(minFloor,lowest);
                const auto& mount=mounts[shoe];
                const auto current=FootPlant::Origin(p)+mount.Origin+mount.Rotation.Apply(mount.Roll.Local(.111f));
                const bool chase=study.Shot().Path==Route::Wide;
                if (chase && lowest<.004f && gap[side]<.004f)
                {
                    slide+=(current-pad[side]).Length()*p.Scale()/Dt;
                    ++plants;
                }
                if (lowest<.002f && mount.Roll.Bend>.22f) ++pivots;
                gap[side]=lowest;
                pad[side]=current;
            }
            if (i==study.Impact && study.Shot().Path==Route::Wide)
            {
                const int outside=int(p.Motion==1);
                Check(gap[outside]<.004f,"brake on the outside shoe at contact");
                ++catches;
            }
        }
    }
    std::printf("Shoe mesh %d frames, %d pivots, %.2f mm lowest, %d planted samples on the run, %.3f m/s mean\n",
        frames,pivots,1000*minFloor,plants,slide/std::max(1,plants));
    Check(minFloor>=-.0001f && minFloor<.002f,"tread reaches court and stays above it");
    Check(plants>1050 && slide<.19f*plants && catches==2*TourSize,"traction through the run and recovery");
    Check(pivots>1100,"rolling forefoot keeps contact with the court");

    for (int end:{-1,1})
    for (int id:{0,3})
    {
        auto p=Player::Select(id);
        p.Z=-end*12.f;
        p.X=2.f;
        p.VelocityX=5.f;
        p.Sole[0]=FootPlant::Origin(p)+Vec{-.3f,.152f,0};
        p.Sole[1]=FootPlant::Origin(p)+Vec{.3f,.085f,0};
        p.Steps.Shoe[0].Gap=.067f;
        p.Steps.Shoe[1].Gap=.04f;
        Footfall contact;
        const auto air=contact.Update(p,p,5.2f,5.f,Dt,true,false);
        Check(!air.Slide && !air.Step,"defer scuff while airborne");
        const Player before=p;
        p.Steps.Shoe[1].Gap=.0004f;
        const auto plant=contact.Update(p,before,5,4.9f,Dt,true,false);
        ShoeMark mark;
        contact.Print(mark,plant,p);
        Check(plant.Step && plant.Slide && plant.Foot==1,"footfall at first contact");
        Check(std::abs(mark.X-p.X-end*p.Hand*p.Scale()*.3f)<.0001f &&
              std::abs(mark.Z-p.Z-end*p.Scale()*.124f)<.0001f,"skid starts at planted shoe on both baselines");
        Check(!contact.Update(p,before,5,4.9f,Dt,true,false).Slide,"one scuff per change of direction");
    }
}

void CheckDrape(const Rig& rig)
{
    ClothMotion garment;
    const Vec stride{.033f,0,.009f};
    Vec joints[18]{};
    Frame bones[17]{};
    for (int k=0;k<110;++k) garment.Advance(joints,bones,stride,1);
    const auto moving=garment.Offset(ClothMotion::LeftHem);
    for (int k=0;k<4;++k) garment.Advance(joints,bones,{},0);
    const auto stop=garment.Offset(ClothMotion::LeftHem);
    Check(moving.x<-.001f && stop.x>.009f,"hem trails on run and swings forward on stop");
    for (int k=0;k<70;++k) garment.Advance(joints,bones,{},0);
    Check(garment.Offset(ClothMotion::LeftHem).Length()<.0001f,"cloth settles at rest");

    int samples=0;
    float maxEdge=0,largest=0;
    MatchKit kit;
    for (int id=0;id<TourSize;++id)
    for (int index:{1,2,8,13,14,15})
    {
        StrokeStudio study;
        study.Prepare(id,(id+1)%TourSize,id%3,index,&rig);
        for (int offset:{-25,0,18,36})
        {
            study.Contact();
            study.StepBy(offset);
            const Player p=study.Picture().Players[0];
            Pose pose;
            pose.Sample(rig,p);
            kit.Fit(pose,false,9,p.Run,id,p.Cloth,.65f);
            for (const auto& spring:p.Cloth.Bands)
            {
                Check(spring.Offset.Length()<.0291f,"finite bounded cloth inertia");
                largest=std::max(largest,spring.Offset.Length());
            }
            for (size_t i=0;i<kit.Triangles.size();i+=3)
            for (int j=0;j<3;++j)
            {
                const auto& a=kit.Vertices[kit.Triangles[i+j]];
                const auto& b=kit.Vertices[kit.Triangles[i+(j+1)%3]];
                const float edge=(a.Position-b.Position).Length();
                Check(std::isfinite(edge) && std::isfinite(a.Normal.Length()),"steady garment under load");
                maxEdge=std::max(maxEdge,edge);
            }
            const auto hem=kit.Vertices[3].Position;
            study.Scrub(.76f);
            study.Contact();
            study.StepBy(offset);
            const auto restored=study.Picture().Players[0];
            pose.Sample(rig,restored);
            kit.Fit(pose,false,93,restored.Run,id,restored.Cloth,.65f);
            Check((hem-kit.Vertices[3].Position).Length()<.00001f,"same drape after reverse seek");
            ++samples;
        }
    }
    std::printf("Cloth %d poses, peak lag %.1f mm, longest edge %.1f mm\n",samples,1000*largest,1000*maxEdge);
    Check(largest>.012f && maxEdge<.098f,"loaded kit stays connected");
}
