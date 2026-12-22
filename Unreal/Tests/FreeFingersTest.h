#pragma once

void CheckBalanceHand()
{
    const Vec pad{.11f,.04f,.073f},normal{1,0,0};
    const auto sample=[&](const Player& p,int index,float clasp=0.f,float spread=0.f)
    {
        FreeFingers hand;
        hand.Follow(p,clasp,spread);
        Vec point=pad,direction=normal;
        FingerWeights weights{};
        if (index>=0) weights.Digit[index]=255;
        hand.Apply(weights,point,direction);
        constexpr Vec axis{.096f,0,.024f};
        Check(std::abs((point-axis).Length()-(pad-axis).Length())<1.e-6f &&
              std::abs(direction.Length()-1.f)<1.e-6f && point.y==pad.y,
              "the guide fingers hinge without losing length");
        return point;
    };
    auto player=Player::Select(7);
    player.Motion=1;
    player.Preparation=1.f;
    player.Impact.Speed=34.f;
    player.MotionTime=.18f;
    const auto fore=sample(player,0);
    Check(fore.x>sample(player,1).x+.009f && sample(player,1).x>sample(player,2).x+.005f &&
          sample(player,2).x>sample(player,3).x+.002f,"loose fingers uncurl from the index out");
    Check(sample(player,-1)==pad && sample(player,0,.6f)==pad && sample(player,0,0,.4f)==pad,
          "leave the wrist, grip and unthreading thumb alone");
    player.Impact.Speed=9.f;
    Check(fore.x>sample(player,0).x+.001f,"follow the pace of the drive");
    player.MotionTime=-.046f;
    const auto before=sample(player,0);
    player.Impact.Speed=42.f;
    Check(before==sample(player,0),"the hand cannot anticipate the exit speed");
    for (int k=0;k<4;++k)
    {
        Vec prior=pad;
        for (int tick=-60;tick<=60;++tick)
        {
            player.MotionTime=tick/60.f;
            const auto finger=sample(player,k);
            Check((prior-finger).Length()<.0035f,"smooth finger travel as the palm gathers");
            prior=finger;
        }
        Check(prior==pad,"return to the ready hand");
    }
    player.MotionTime=.18f;
    player.Motion=0;
    Check(sample(player,0)==pad,"keep the calibrated toss");
    player.Motion=2;
    player.Backhand=true;
    Check(sample(player,0)==pad,"protect the two-handed drive");
    player.Backhand=false;
    Check(sample(player,0).x>pad.x+.012f,"open the balancing hand on a single-handed finish");
    player.Feeding=true;
    Check(sample(player,0)==pad,"keep the feeding palm");
}

void CheckFingerBinding(const BodyMesh& mesh,const std::vector<uint8_t>& bytes)
{
    const bool extension=bytes[3]=='3';
    int tips[4]{};
    for (const auto& v:mesh.Vertices)
    {
        if (v.Segment!=11 || !extension)
        {
            Check(!v.Extension.Total(),"no guide weights on the racket or legacy body");
            continue;
        }
        for (int k=0;k<4;++k)
            if (v.Extension.Digit[k]==255 && v.PositionB.x>.122f) ++tips[k];
    }
    if (!extension) return;
    for (int count:tips) Check(count>33,"separate control for each fingertip");
    const size_t prefix=12+mesh.Vertices.size()*sizeof(BodyPoint)+mesh.Indices.size()*sizeof(int32_t);
    std::vector<uint8_t> test=bytes;
    BodyMesh legacy;
    test[3]='2';
    Check(legacy.Load({test.data(),prefix}) && legacy.Vertices.size()==mesh.Vertices.size(),
          "the original two-pose limb format still loads");
    Check(!legacy.Load({test.data(),test.size()}),"legacy limb data cannot have trailing bytes");
    test[3]='3';
    test[prefix]=test[prefix+1]=255;
    Check(!legacy.Load({test.data(),test.size()}),"reject a corrupt knuckle blend");
}
