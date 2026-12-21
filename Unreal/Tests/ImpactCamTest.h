#pragma once

void CheckFeltLift()
{
    BallMotion in{},out{};
    in.Vz=-21.f;
    out.Vz=33.f;
    out.Wx=3100.f*BallMotion::Rpm;
    out.X=1.5f;
    out.Y=.98f;
    out.Z=-9.f;
    StringImpact hit;
    hit.Strike(0,in,out);
    Check(!FeltLift::Visible(hit),"no loose fibres on approach");
    hit.Age=.004f;
    const auto first=FeltLift::Sample(hit,true);
    hit.Age=.037f;
    Check(!FeltLift::Visible(hit),"short-lived fibre release");
    hit.Age=.004f;
    const auto again=FeltLift::Sample(hit,true);
    const auto grass=FeltLift::Sample(hit,false);
    int clay=0;
    for (int i=0;i<FeltLift::Count;++i)
    {
        const auto& f=first[i];
        clay+=f.Soil && f.Opacity>.10f;
        Check(!grass[i].Soil && f.Opacity>=0 && f.Opacity<=1,"grit only on clay");
        Check((f.Position-again[i].Position).Length()==0 && f.Opacity==again[i].Opacity,
              "scrubbing returns the same airborne fibres");
        Check((f.Position-hit.Origin).Length()<.25f && f.Long<.0017f && f.Wide<f.Long,
              "a few millimetres of nap at the contact patch");
    }
    Check(clay>1,"moving court grains above the visible threshold");
    hit.Strength=.3f;
    Check(!FeltLift::Visible(hit),"a soft touch does not throw up debris");
}

void CheckImpactClock(const Rig& rig)
{
    StrokeStudio view;
    view.Prepare(0,1,0,0,&rig);
    view.ToggleDirector();
    for (const bool whole:{false,true})
    {
        view.Director.WholeSwing=whole;
        for (int i=0;i<=500;++i)
        {
            const float f=i/500.f;
            view.Scrub(f);
            Check(std::abs(view.Fraction()-f)<.00001f,"timeline inverts speed ramp");
        }
        for (const int hz:{30,60,144,240})
        {
            view.Paused=false;
            view.Clock=0;
            int changes=0,peaks=0,frames=0;
            const double start=view.ScreenTime(0);
            while (view.Clock<view.End())
            {
                const int cut=view.Director.Cut(view.Seconds());
                const float prev=view.Clock;
                Check(!view.Advance(1.f/hz) && view.Clock>prev,"monotone playback through impact");
                if (cut!=view.Director.Cut(view.Seconds())) ++changes;
                if (std::abs(view.Seconds())<.002f) ++peaks;
                const double goal=start+double(++frames)/hz;
                Check(std::abs(view.ScreenTime(view.Clock)-goal)<.003,"refresh-independent speed ramp");
            }
            Check(changes==(whole?0:2) && (whole || peaks>hz*.6f),
                  "insert shows both sides of impact, full swing never cuts");
        }
    }
}

void CheckRacketCap(Athlete& model)
{
    const int base=int(model.parts[8].indices.size());
    const int original=int(model.parts[8].vertices.size());
    RacketCap::Fit(model);
    const auto& cap=model.parts[8];
    const Vec end=model.rig.bind[16]+Vec{0,RacketGeometry::Butt,0};
    const Vec grip=model.rig.bind[16];
    int matched=0;
    for (int i=original;i<int(cap.vertices.size());++i)
    {
        const auto& v=cap.vertices[i];
        const Vec local=v.point-grip;
        const auto r=Vec{local.x,0,local.z};
        if (v.primary!=16 || std::abs(r.Length()-RacketGeometry::TrimRadius)>.000001f ||
            std::abs(local.y-RacketGeometry::TrimTop)>.000001f) continue;
        bool flush=false;
        for (int k=0;k<original && !flush;++k)
            flush=(cap.vertices[k].point-v.point).Length()<.000001f;
        Check(flush,"moulded throat matches the existing rim");
        ++matched;
    }
    Check(matched==RacketCap::TrimSides,"throat collar has an outer lip");
    float area=0,topArea=0,lowerArea=0;
    for (int i=base;i<int(cap.indices.size());i+=3)
    {
        const auto& a=cap.vertices[cap.indices[i]];
        const Vec edge=cap.vertices[cap.indices[i+1]].point-a.point;
        const Vec side=cap.vertices[cap.indices[i+2]].point-a.point;
        const Vec cross=edge.Cross(side);
        Check(a.primary==16 && cross.Dot(a.normal)>0,"racket end faces outward");
        if (a.point.y<=end.y) area-=.5f*cross.y;
        else if (a.point.y>=grip.y+RacketGeometry::TrimTop-.000001f) topArea+=.5f*cross.y;
        else lowerArea-=.5f*cross.y;
    }
    const float radius=RacketGeometry::Radius;
    const float expected=.5f*RacketCap::Sides*radius*radius*std::sin(2*Pi/RacketCap::Sides);
    Check(std::abs(area-expected)<.000001f,"closed grip covers the full end of the handle");
    const float r=RacketGeometry::TrimRadius;
    const float disc=.5f*RacketCap::TrimSides*r*r*std::sin(2*Pi/RacketCap::TrimSides);
    Check(std::abs(topArea-disc)<.000001f && lowerArea>.00012f,
          "trim closes against the overgrip and both sides of the throat");
}

void CheckWeave(const Athlete& source)
{
    Athlete model;
    model.rig=source.rig;
    model.parts.resize(StringBed::Part+1);
    model.parts[4]=source.parts[4];
    model.parts[8]=source.parts[8];
    auto& weave=model.parts.back();
    weave=source.parts[StringBed::Part];
    const int first=int(weave.vertices.size());
    Check(StringBed::Fit(model),"fit the woven racket");
    CheckRacketCap(model);
    const Vec grip=model.rig.bind[16];
    int faces=0;
    const auto& tape=model.parts[4];
    for (size_t i=0;i<tape.indices.size();i+=3)
    {
        const auto& a=tape.vertices[tape.indices[i]];
        // The three long badge strokes sit below the tape on the end cap.
        if (a.primary!=16 || a.point.y>grip.y+.13f || a.point.y<grip.y+RacketGeometry::Butt-.0001f) continue;
        const Vec x=tape.vertices[tape.indices[i+1]].point-a.point;
        const Vec y=tape.vertices[tape.indices[i+2]].point-a.point;
        Check(x.Cross(y).Dot(a.normal)>0 && x.Length()<.02f && y.Length()<.02f,
              "outward tape triangles without a gap under the hand");
        ++faces;
    }
    Check(faces>=800,"grip resolves the individual finger pads");
    // The string bed used to carry an extra raised cord on the tape.
    for (int index:weave.indices)
    {
        const auto& v=weave.vertices[index];
        Check(v.primary!=16 || v.point.y-grip.y>=.18f,"no protruding wire on the grip");
    }
    for (int n=0;n<=16;++n)
    {
        const float theta=2*Pi*n/16;
        const Vec spoke{std::cos(theta),0,std::sin(theta)};
        const auto p=spoke*RacketGeometry::Shaft+Vec{0,RacketGeometry::Butt,0};
        const Vec low=RacketCap::Wrap(p);
        const Vec high=RacketCap::Wrap({p.x,RacketGeometry::TrimTop,p.z});
        Check((low-Vec{spoke.x,spoke.z,0}).Length()<.00001f &&
              (high-low-Vec{0,0,1}).Length()<.00001f && RacketCap::OnTape(p) &&
              !RacketCap::OnTape(p-Vec{0,.0014f,0}) &&
              !RacketCap::OnTape({p.x,RacketGeometry::Centre,p.z}),
              "unbroken tape coordinates exclude the end badge and rim");
    }
    int heel=0;
    for (size_t i=0;i<source.parts[4].vertices.size();++i)
    {
        const auto& prev=source.parts[4].vertices[i];
        const auto& now=model.parts[4].vertices[i];
        const Vec local=now.point-grip;
        if (prev.primary!=16 || prev.point.y>=grip.y)
            Check((now.point-prev.point).Length()==0,"fitting the grip must leave the hoop and apparel fixed");
        else
        {
            Check(local.y>=RacketGeometry::Butt-.000001f,"overgrip ends at the cap");
            if (std::abs(local.y-RacketGeometry::Butt)<.00001f)
            {
                const float radial=Vec{local.x,0,local.z}.Length();
                Check(std::abs(radial-RacketGeometry::Radius)<.00001f,"flush lip on the grip");
                ++heel;
            }
        }
    }
    Check(heel>=16 && RacketGeometry::Butt<-.052f && RacketGeometry::Butt>-.065f,
          "the end of the handle fits beneath the little finger");
    int crossing=0;
    for (size_t i=0;i<weave.indices.size();i+=3)
    {
        const int index=weave.indices[i];
        if (index<first) continue;
        const auto& a=weave.vertices[index];
        const Vec b=weave.vertices[weave.indices[i+1]].point-a.point;
        const Vec c=weave.vertices[weave.indices[i+2]].point-a.point;
        Check(a.primary==16 && b.Cross(c).Dot(a.normal)>0 && b.Length()<.055f && c.Length()<.055f,
              "outward cord faces and intermediate crossings");
        const Vec delta=a.point-grip-Vec{0,RacketGeometry::Centre,0};
        if (delta.Length()<.032f) ++crossing;
    }
    Check(crossing>150,"string bed has movable vertices in the contact patch");
}

void CheckStringContact(const Athlete& athlete)
{
    CheckFeltLift();
    CheckWeave(athlete);
    CheckImpactClock(athlete.rig);
    int frames=0;
    float penetration=0,atRest=0;
    for (int id=0;id<TourSize;++id)
    for (int shot=0;shot<StrokeStudio::Count;++shot)
    {
        StrokeStudio view;
        view.Prepare(id,(id+1)%TourSize,0,shot,&athlete.rig);
        view.ToggleDirector();
        Vec previous{};
        for (int tick=-32;tick<=100;++tick)
        {
            // The 120 Hz simulation cannot sample the whole impact pulse.
            const float seconds=tick*.00025f;
            view.Clock=view.Impact+seconds*view.Hz;
            const auto frame=view.Picture();
            const auto& hit=frame.Response.Strings;
            const auto& p=frame.Players[0];
            Check(std::abs(hit.Age-seconds)<.000002f && hit.Hitter==0 && !hit.Active(1),
                  "one launch travels with the correct player on either side of the recorded tick");
            Pose pose;
            pose.Sample(athlete.rig,p);
            const auto& f=pose.bone[16];
            const auto flex=RacketFlex::Sample(hit,p,pose,frame.Ball,false);
            Vec face=pose.StringCentre(),n=f.front;
            flex.Deform({flex.OffsetX,RacketGeometry::Centre+flex.OffsetY,0},f,true,face,n);
            Check(n.Dot(f.front)>.85f,"no inverted string normals");
            Vec handle=pose.joint[16];
            flex.Deform({},f,false,handle,n);
            Check((handle-pose.joint[16]).Length()<.000001f,"the grip never slips at impact");
            const Vec ball=Vec{frame.Ball.X,frame.Ball.Y,frame.Ball.Z}+flex.Ball.Shift;
            const auto world=[&](Vec a){return Vec{a.x*p.Hand,a.y,a.z};};
            const Vec axis=world(f.front);
            const Vec surface=world(face)*p.Scale()+Vec{p.X,0,p.Z};
            const Vec difference=ball-surface;
            const float gap=difference.Dot(axis)-BallMotion::Radius*(1-flex.Ball.Compression)-
                            StringBed::Gauge*p.Scale();
            if ((difference-axis*difference.Dot(axis)).Length()<.096f)
                penetration=std::max(penetration,-gap);
            if (!tick)
            {
                atRest=std::max(atRest,std::abs(gap));
                Check(hit.Pressure()>.999f && flex.Ball.Compression>.1f && flex.Pocket<-.004f,
                      "a real, loaded contact at the measured strike");
                Vec felt=axis*(-BallMotion::Radius),normal=axis*-1.f;
                flex.Ball.Shape(axis,felt,normal);
                Check(normal.Dot(axis)<-.999f && std::abs((ball+felt-surface).Dot(axis))<.0016f,
                      "the folded front panel meets the loaded weave");
            }
            if (tick>-32) Check((ball-previous).Length()<.018f,"no sub-frame ball jump at the launch");
            previous=ball;
            if (std::abs(tick)<=6)
            {
                const auto lens=ImpactLens::Compose(view,athlete.rig,frame,flex.Ball.Shift);
                Check((lens.Focus-ball).Length()<.099f && lens.Eye.y>.30f && lens.Fov>=15,
                      "insert keeps the contact inside the frame on every wing");
            }
            ++frames;
        }
    }
    Check(penetration<.00065f && atRest<.00008f,"the felt stays on the striking side of the strings");
    std::printf("String bed: %d samples, %.3f mm worst penetration, %.3f mm error at peak\n",
                frames,penetration*1000,atRest*1000);
}

void CheckDriveAudio(const Rig& rig)
{
    SampleRack source;
    std::ifstream file(LocalFile("Content/Match/Contacts.bin"),std::ios::binary);
    std::vector<uint8_t> data(std::istreambuf_iterator<char>(file),{});
    Check(source.LoadContacts(data.data(),data.size()),"load the recorded attack");
    const auto plain=source.StereoFor({Effect::Drive,.9f,1.f,0,0});
    const auto hit=source.StereoFor({Effect::Drive,.9f,1.f,0,0,0.f,{},{.88f,1.f,false}});
    Check(hit.size()==plain.size() && hit!=plain,"the resonance follows the original take");
    double a=0,b=0;
    for (int i=0;i<int(hit.size());++i)
    {
        Check(std::abs(int(hit[i]))<31801,"leave headroom above loaded strikes");
        if (i<SampleRate*.02f || i>SampleRate*.068f) continue;
        a+=double(plain[i])*plain[i];
        b+=double(hit[i])*hit[i];
    }
    Check(b>a*1.12 && b<a*2.3,"add body to the drive without burying the initial attack");
    const auto left=source.StereoFor({Effect::Air,.12f,1.f,0,0,0.f,{},{.9f,-1.f,true}});
    const auto right=source.StereoFor({Effect::Air,.12f,1.f,0,0,0.f,{},{.9f,1.f,true}});
    Check(left.size()==right.size() && left!=right,"swing sweeps across the close microphone");
    for (int i=0;i<int(left.size());++i)
        Check(left[i]==right[i^1],"left-handed stroke mirrors the swing pan");

    for (int mode:{0,1,2})
    {
        Session match;
        match.MotionRig=&rig;
        match.Load(811);
        Controls show;
        show.Studio=true;
        match.Update(show,0);
        auto& view=match.Studio;
        if (mode) view.ToggleDirector();
        if (mode==2) view.Angle();
        int plays=0,passes=0,air=-1,contact=-1;
        for (int i=0;i<1200 && view.Clock<view.End();++i)
        {
            const auto cue=match.Update({},Session::Step);
            if (cue.ReplayHit) {++plays; contact=i;}
            if (cue.Sweep[0]) {++passes; air=i;}
        }
        Check(plays==1 && passes==1 && contact-air>=15 && contact-air<=21,
              "one rush of air followed by one contact at every camera speed");
        Controls jump;
        jump.NextHit=true;
        const auto seek=match.Update(jump,Session::Step);
        Check(!seek.ReplayHit && !seek.Sweep[0],"seeking directly to the strike is silent");
    }
}
