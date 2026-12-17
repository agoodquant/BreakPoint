#pragma once
// Exercise a whole exchange in the public match loop, including the
// first serve, rather than setting a preselected stroke on each side.
void MeasurePatterns()
{
    const auto path=LocalFile("Saved/MatchTests/Patterns.csv");
    std::filesystem::create_directories(path.parent_path());
    std::ofstream rows(path);
    rows<<"court,id,home,visitor,level,hits,time,firstFault,fault,margin,winner,actions\n";
    int normal=0,longPoints=0;
    for (int court=0;court<3;++court)
    for (int id=0;id<264;++id)
    {
        Session match;
        match.Openings=false;
        MatchPilot::Select(match,court,id);
        Controls play;
        play.Accept=true;
        match.Update(play,0);
        const auto& g=match.Game;
        bool fault=false;
        int shots=0;
        std::string actions;
        for (int t=1;t<=14400;++t)
        {
            const auto events=match.Update(MatchPilot::Play(g,id),Session::Step);
            fault|=events.Fault;
            if (events.Contact)
            {
                ++shots;
                const auto& p=g.Players[1-g.Receiver];
                if (shots>1) actions+=' ';
                actions+=std::to_string(t);
                actions+=g.Receiver==1 ? 'a' : 'b';
                actions+=p.Motion==0 ? "S" : p.Overhead ? "O" : p.Volley ? "V" :
                         p.Motion==1 ? "F" : p.TwoHands() ? "B" : "U";
                actions+=g.LastStroke==Stroke::Drive ? "d" : g.LastStroke==Stroke::Topspin ? "t" :
                         g.LastStroke==Stroke::Slice ? "s" : g.LastStroke==Stroke::Drop ? "k" :
                         g.LastStroke==Stroke::Lob ? "l" : "m";
                if (g.RisingDrive) actions+='+';
                if (g.LateReturn) actions+='-';
                if (std::abs(g.ball.X)>2.7f) actions+='w';
            }
            if (events.Point)
            {
                const auto& bounce=g.Response.Landing;
                const auto margin=bounce.Judged ? bounce.Margin : 99.f;
                rows<<court<<','<<id<<','<<g.Players[0].Description().Family<<','
                    <<g.Players[1].Description().Family<<','<<match.Setup.Options[3]<<','<<shots<<','
                    <<t<<','<<fault<<','<<int(g.Fault)<<','<<margin<<','<<g.LastWinner<<','<<actions<<'\n';
                ++normal;
                longPoints+=int(shots>=5 && !fault);
                break;
            }
        }
    }
    rows.close();
    Check(bool(rows) && normal==3*264,"every seeded point resolved inside two minutes");
    Check(longPoints>=40,"baseline, net and all-court opponents sustain competitive exchanges");
}

void CheckPlayingStyles()
{
    MeasurePatterns();
    struct Sample
    {
        float Roll,Hook,Speed,Depth;
    };
    auto strike=[](int id,Stroke kind,int side=1,bool receive=false,float rise=2.f,float loss=0.f)
    {
        auto p=Player::Select(id);
        auto rival=Player::Select(4);
        p.Z=-11.5f;
        rival.Z=12.f;
        p.Motion=side;
        p.Slice=kind==Stroke::Drop || kind==Stroke::Slice;
        p.Swing=kind;
        p.Preparation=1;
        p.HitDepth=.49f;
        const Situation play{p,rival,{kind,.15f},2,0,1,false,false,receive,false,false};
        BallMotion ball{.76f,1.05f,-11.01f,.75f,rise,-31.5f};
        MatchRandom choices(621),placement(821),tilt(107);
        const BallStrike impulse{play,1,false,false,1,loss};
        const auto target=impulse.Launch(ball,choices,placement,tilt);
        return Sample{ball.Wx/BallMotion::Rpm,ball.Wy/BallMotion::Rpm,
                      BallMotion::Length(ball.Vx,ball.Vy,ball.Vz),target.Depth};
    };
    for (int id=0;id<TourSize;++id)
    {
        const auto& skill=PlayingStyle::For(id);
        Check(*skill.Strength && *skill.Counter && skill.FirstStep<=100 && skill.Return<=100,"scouting notes and ratings");
        for (int other=0;other<id;++other)
            Check(PlayingStyle::For(other).Plan!=skill.Plan,"each player has an individual plan");
        const auto flat=strike(id,Stroke::Drive);
        const auto top=strike(id,Stroke::Topspin);
        const auto late=strike(id,Stroke::Drive,1,false,2,1);
        Check(flat.Roll>530 && top.Roll>flat.Roll+1200 && flat.Speed>top.Speed,"flat drives retain topspin and pace");
        Check(std::abs(late.Roll-360)<1 && late.Depth<flat.Depth && late.Speed<flat.Speed,
              "an emergency block remains a short sitter for every style");
    }
    const auto spin=strike(3,Stroke::Topspin);
    Check(spin.Roll>3900 && spin.Hook>400 && spin.Roll>strike(3,Stroke::Topspin,2).Roll+400,
          "Berni hooks a higher, heavier left-handed forehand");
    Check(strike(0,Stroke::Slice,2).Roll<strike(0,Stroke::Slice).Roll-330 &&
          strike(0,Stroke::Slice,2).Depth>8.6f,"Vale drives a long, skidding backhand slice");
    Check(strike(1,Stroke::Drive,2,true).Depth>strike(1,Stroke::Drive,2,false).Depth+.64f,
          "Dossou uses incoming pace to redirect a first serve deep");
    const auto blocker=Player::Select(1);
    const auto server=Player::Select(2);
    Check(ServeReturn::Load(blocker,172,1.99f,.48f)<ServeReturn::Load(server,172,1.99f,.48f),
          "fast returns reward an early first step");
    Check(strike(5,Stroke::Drive).Speed>strike(5,Stroke::Drive,1,false,-1).Speed*1.05f,
          "Salas takes time away on the rise");
    Check(strike(11,Stroke::Drop).Depth+.58f<strike(7,Stroke::Drop).Depth,"Reid takes more length off the drop");
    auto first=[](int id){
        auto p=Player::Select(id);
        p.Z=-11;
        PlayerMovement::Stride(p,6,0,Session::Step,false);
        return p.VelocityX;
    };
    Check(first(11)>first(10)*1.15f,"different first-step acceleration before the sprint");
}
