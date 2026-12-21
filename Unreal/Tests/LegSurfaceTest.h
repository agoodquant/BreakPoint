#pragma once

void CheckLegSurface(const BodyMesh& mesh,const Rig& rig)
{
    std::vector<LegSurface::Site> sites;
    for (int i=0;i<int(mesh.Vertices.size());++i)
    {
        const auto& vertex=mesh.Vertices[i];
        if (vertex.Segment>=10) continue;
        const auto site=LegSurface::Site::Bind(i,vertex);
        const float norm=site.Across*site.Across+site.Front*site.Front;
        Check(site.Along>.24f && site.Along<1.92f && std::abs(norm-1)<.001f,
              "continuous leg coordinates over the skin atlas");
        sites.push_back(site);
    }
    Check(sites.size()>1500,"sample both skinned legs");
    MatchKit kit;
    float worst=0;
    int revealed[2]{},shaded[2]{};
    for (int player:{0,7})
    for (int step=-4;step<=5;++step)
    {
        auto p=Player::Select(player);
        p.Motion=2;
        p.MotionTime=.085f*step;
        Pose pose;
        pose.Sample(rig,p);
        BodyPose body(pose,p);
        const auto load=MuscleLoad::From(pose,p);
        const float shift=.0034f*step;
        p.Cloth.Bands[ClothMotion::LeftShort].Offset={.005f,shift,-.008f};
        p.Cloth.Bands[ClothMotion::RightShort].Offset={-.008f,-shift,.004f};
        kit.FitShorts(pose,KitPalette::Of(player),p.Cloth,player);
        LegSurface surface(pose,p,load);
        for (const auto& site:sites)
        {
            Vec position,normal;
            mesh.Vertices[site.Index].Sample(body,position,normal);
            const auto light=surface.At(site,position);
            Check(light.Tension>=0 && light.Tension<=1.0001f,"leg pressure in material range");
            if (light.Clearance<-.005f) ++shaded[site.Side];
            if (light.Clearance>.041f) ++revealed[site.Side];
            if (site.Along>1.05f)
                Check(light.Clearance>.041f,"the shorts do not shade the calf");
        }
        // Measure against actual cloth positions after lifting one hem
        // and pulling down the other. The vent is curved, not circular.
        for (int side:{0,1})
        for (int col=0;col<MatchKit::LegLoop;++col)
        {
            const int edge=MatchKit::ShortLeg(side ? 1 : -1,MatchKit::LegRows,col);
            const LegSurface::Site sample{0,side,.68f,0,0};
            const auto value=surface.At(sample,kit.Vertices[edge].Position);
            worst=std::max(worst,std::abs(value.Clearance));
        }
    }
    std::printf("Moving shorts edge %.2f mm from shadow on %zu leg vertices\n",worst*1000,sites.size());
    for (int side:{0,1})
        Check(shaded[side]>500 && revealed[side]>1000,"both legs pass through the moving hem");
    Check(worst<.001f,"shadow follows the moving hem to within a millimetre");
}
