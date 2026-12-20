#pragma once

void CheckSkinAtlas()
{
    // Two triangles have the same geometric front. One is mirrored on
    // the UV sheet, then the whole surface turns with the wrist.
    BodyMesh skin;
    skin.Vertices.resize(7);
    skin.Indices={0,1,2,3,4,5,0,1,6};
    skin.Vertices[1].U=1;
    skin.Vertices[2].V=1;
    skin.Vertices[4].U=-1;
    skin.Vertices[5].V=1;
    Vec points[]={{},{1,0,0},{0,1,0},{},{1,0,0},{0,1,0},{}};
    const auto read=[&](int i,bool n=false){return n ? Vec{0,0,1} : points[i];};
    std::vector<SurfaceDirection> directions;
    SurfaceDirection::Bind(directions,skin,read);
    Check(directions.size()==7 && !directions[1].Flip && directions[5].Flip,"mirrored tangent islands");
    for (int tick=0;tick<64;++tick)
    {
        const auto frame=Frame::Torso(.23f*tick,.084f*tick);
        points[1]=points[4]=frame.right;
        points[2]=points[5]=frame.up;
        for (int i=0;i<7;++i)
        {
            const auto u=directions[i].Tangent(i,frame.front,read);
            Check(std::abs(u.Dot(frame.front))<1.e-5f && u.Dot(u)>.999f,"finite tangent on a collapsed UV");
            if (i<6)
                Check(u.Dot(frame.right)*(i<3?1.f:-1.f)>.9999f,"pores turn on the same axis as the forearm");
        }
    }
}

void CheckShoulderPerformance(const Rig& rig)
{
    CheckSkinAtlas();
    // Apply one sharp stop, replay half a tick, then let the cheek
    // settle. Masked displacement is physically small even at the stop.
    MuscleMotion tissue;
    Vec joints[18]{};
    tissue.Advance(joints,{},0);
    joints[3]={.08f,.016f,.007f};
    tissue.Advance(joints,{},.44f);
    const Vec soft=tissue.CheekLag(0);
    Check(soft.x<0 && soft.Length()>.00012f && soft.Length()<.00122f &&
          tissue.CheekLag(1).Length()<.64f*soft.Length(),"the cheek trails the skull and a clenched jaw resists");
    const auto struck=tissue;
    tissue.Advance(joints,{},.44f);
    const auto between=MuscleMotion::Blend(struck,tissue,.5f);
    Check((between.CheekLag(0)-Mix(soft,tissue.CheekLag(0),.5f)).Length()<1.e-7f,"sub-frame tissue sample");
    for (int n=0;n<90;++n) tissue.Advance(joints,{},0);
    Check(tissue.CheekLag(0).Length()<1.e-6f,"soft tissue settles at rest");
    int frames=0;
    float minLift=1.f,most=0.f;
    for (int id:{0,7})
    for (int swing:{0,1,2})
    {
        auto player=Player::Select(id);
        player.Motion=swing;
        player.Cloth.Warm=true;
        player.Cloth.Clock=1.32f;
        const auto sample=[&](int tick)
        {
            Pose pose;
            const float t=tick*Session::Step;
            player.MotionTime=t/(t<0 ? (swing ? .56f : ServePath::Duration(player.Delivery)) : player.FollowTime());
            player.SwingTime=t;
            pose.Sample(rig,player);
            return MuscleLoad::From(pose,player);
        };
        const auto start=sample(-17),hit=sample(0),brake=sample(14),quiet=sample(67);
        Check(start.Expansion>.64f && start.Brace>.48f && brake.Expansion<-.51f &&
              std::abs(quiet.Expansion)<.00001f,"inhale on the turn, brace then recover");
        Check(start.Pull[1]>.6f && start.Check[1]==0 && brake.Check[1]>.82f && brake.Pull[1]==0,
              "pectoral pull then posterior braking");
        Check(hit.Limb[14].Grip>.95f && brake.Limb[14].Grip<.73f && quiet.Limb[14].Grip==0,
              "grip tendons peak at contact");
        if (swing==2 && player.TwoHands())
            Check(hit.Limb[11].Grip>.90f,"the guide hand drives a two-handed backhand");
        else Check(hit.Limb[11].Grip<.23f,"a free arm does not grip the racket");
        const auto lift=[](const MuscleLoad& load) {
            return ShirtDrape::Inflate(.36f,0,1,load.Expansion,load.Brace);
        };
        const float range=(lift(start)-lift(brake)).Length();
        minLift=std::min(minLift,range);
        Check(range>.009f && range<.016f && lift(start).y>0 && lift(brake).y<0,"sternum rise in metres");
        auto prev=sample(-65);
        for (int tick=-64;tick<66;++tick)
        {
            const auto load=sample(tick);
            const auto delta=(lift(load)-lift(prev)).Length();
            most=std::max(most,delta);
            Check(delta<.00174f && std::abs(load.Limb[13].Shorten)<=1.f,"smooth chest and bounded peak shift");
            Check(ShirtDrape::Inflate(.012f,1,0,load.Expansion,load.Brace).Length()==0,"hem stays put");
            prev=load;
            ++frames;
        }
        if (swing==1)
        {
            player.Swing=Stroke::Drop;
            const auto drop=sample(0);
            Check(drop.Limb[14].Grip<.5f && std::abs(sample(14).Expansion)<.41f,"quiet hand and breath on a drop");
        }
    }
    std::printf("Shoulder and chest passed %d samples, travel >=%.2f mm, largest step %.3f mm\n",
                frames,minLift*1000,most*1000);
}
