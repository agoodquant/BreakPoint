#pragma once

namespace StrokeAudioChecks
{
using Cue=MatchMix::Cue;
using Pcm=std::vector<int16_t>;

double Energy(const Pcm& pcm,int firstMs=0,int lastMs=175)
{
    const int first=2*(SampleRate*firstMs/1000);
    const int end=std::min(int(pcm.size()),2*(SampleRate*lastMs/1000));
    double sum=0;
    for (int i=first;i<end;++i) sum+=double(pcm[i])*pcm[i];
    return sum;
}

// Feed the same incoming ball through the actual launch solver. At the
// shortest lead the game produces much the same pace for all four shots.
void Return(Rally& g,Stroke shot,float lead)
{
    g.State=Phase::InPlay;
    g.Local=true;
    g.service=false;
    g.Receiver=0;
    g.bounces=1;
    g.Players[1].Z=11.85f;
    auto& p=g.Players[0];
    p.X=0; p.Z=-11.7f;
    p.HeldTime=lead;
    p.Preparation=std::min(1.f,lead/.44f);
    p.Motion=1; p.StrokeSide=1; p.Swing=shot;
    p.Slice=shot==Stroke::Slice || shot==Stroke::Drop;
    g.ball={.91f*p.Hand,1.05f,p.Z+.48f,.31f,1.5f,-17.f,-1770.f*BallMotion::Rpm};
    g.Hit(0,-.33f,shot,false);
}

Cue Sound(const Session& play,Cues event)
{
    MatchMix bus;
    Cue result{};
    int count=0;
    bus.Update(play,{},event,Dt,[&](Cue cue)
    {
        if (cue.Type<=Effect::Touch) {result=cue; ++count;}
    });
    Check(count==1,"one string impact per live or recorded hit");
    return result;
}

Cue Live(const Session& play)
{
    Cues hit;
    hit.Contact=true;
    hit.Speed=play.Game.LastSpeed;
    return Sound(play,hit);
}

void CheckLaunch(const SampleRack& rack,Stroke shot,Effect effect)
{
    float previous=0;
    double energy[3]{};
    for (float lead:{.07f,.27f,.475f})
    {
        Session match;
        match.Lobby=false;
        auto& g=match.Game;
        g.Hits=4;
        Return(g,shot,lead);
        auto cue=Live(match);
        const auto& hit=g.Response.Strings;
        Check(cue.Type==effect && cue.Source && cue.Take>=0 && cue.Take<3,"slow returns keep their stroke");
        Check(hit.Hitter==0 && hit.SpinRPM>0 && cue.Stroke.Ready>previous,
              "the mixer reads the actual preparation, timing and spin at launch");
        Check(lead!=.07f || (g.LastSpeed<62 && hit.Timing<.6f),"exercise a rushed block");
        previous=cue.Stroke.Ready;
        // A long render frame can finish well after the strike.
        g.Players[0].Preparation=0;
        g.ball.Wx=g.ball.Wz=0;
        const auto again=Live(match);
        Check(again.Take==cue.Take && again.Stroke.Ready==cue.Stroke.Ready &&
              again.Stroke.Spin==cue.Stroke.Spin,"contact survives recovery and spin decay");
        for (int j=0;j<3;++j)
        {
            cue.Take=j;
            const auto pcm=rack.StereoFor(cue);
            double now=Energy(pcm)*cue.Gain*cue.Gain;
            Check(now>1.12*energy[j],"a prepared return carries more energy than a checked swing");
            Check(Energy(pcm,0,5)>.01*Energy(pcm) && Energy(pcm,498,500)<1.e-6*Energy(pcm) &&
                  !pcm.back() && !pcm[pcm.size()-2],"prompt onset and a clean reflection fade");
            energy[j]=now;
        }
    }
}

void CheckDynamics(const SampleRack& rack,Effect effect)
{
    // Isolate power, preparation and timing. Render without resampling or
    // final gain so volume and pitch alone could never pass these checks.
    StringImpact mark;
    mark.Hitter=0;
    mark.Strength=.82f;
    mark.SpinRPM=2350;
    auto at=[&](float kmh,float prep,float timing)
    {
        mark.Preparation=prep;
        mark.Timing=timing;
        const auto tone=StrokeSound::Contact(effect,mark,kmh);
        return Cue{effect,tone.Gain(effect),tone.Pitch(),0,0,0,{},tone};
    };
    const auto hard=at(135,1,1),soft=at(46,1,1),late=at(135,.12f,1),jam=at(135,1,.03f);
    const auto full=rack.StereoFor(hard);
    for (const auto& other:{soft,late,jam})
    {
        const auto reduced=rack.StereoFor(other);
        Check(full!=reduced && hard.Gain>other.Gain && hard.Pitch>other.Pitch,
              "preparation, timing and pace independently colour a stroke");
        Check(Energy(full)*hard.Gain*hard.Gain>Energy(reduced)*other.Gain*other.Gain,
              "more power or cleaner contact gives a stronger shot");
        if (other.Stroke.Ready<.6f)
            Check(Energy(full,65)/Energy(full)>Energy(reduced,65)/Energy(reduced),
                  "a blocked shot has less sustain relative to its attack");
    }
    const auto before=at(61.99f,.71f,.64f),after=at(62.01f,.71f,.64f);
    Check(after.Gain>before.Gain && after.Gain-before.Gain<.001f,"no gain jump on soft returns");
    mark.Strength=1;
    mark.SpinRPM=5200;
    mark.Brush=1;
    auto peak=at(228,1,1);
    for (int j=0;j<3;++j)
    for (float x:{-6.5f,6.5f})
    {
        peak.Take=j;
        peak.Source=CourtAcoustics{x,-12.f};
        for (const auto sample:rack.StereoFor(peak))
            Check(std::abs(int(sample))<31801,"the nearer microphone keeps attack headroom");
    }
}

void CheckReplay()
{
    Session s;
    s.Lobby=false;
    s.HasCourtside=true;
    auto& g=s.Game;
    g.Hits=2;
    auto pad=[&](){for (int i=0;i<24;++i) s.History.Record(g);};
    pad();
    Return(g,Stroke::Lob,.07f);
    const auto first=Live(s);
    pad();
    Return(g,Stroke::Drive,.475f);
    const auto last=Live(s);
    pad();
    s.History.Toggle();
    int count=0;
    while (s.History.Active())
    {
        const auto cues=s.Update({},5*Dt);
        if (!cues.ReplayHit) continue;
        const auto heard=Sound(s,cues);
        const auto& want=count ? last : first;
        Check(heard.Type==want.Type && heard.Take==want.Take &&
              heard.Stroke.Ready==want.Stroke.Ready &&
              std::abs(heard.Stroke.Power-want.Stroke.Power)<.0001f,
              "replay uses the original launch even across several frames");
        ++count;
    }
    Check(count==2,"one replay attack for each of two different launches");
    s.History.Toggle();
    Controls seek; seek.NextHit=true;
    Check(!s.Update(seek,Dt).ReplayHit && s.History.Frozen(),"seeking is silent");
    Check(!s.Update({},Dt).ReplayHit,"no repeated hits while paused");
}
}

void CheckStrokeSound()
{
    using namespace StrokeAudioChecks;
    SampleRack rack;
    std::ifstream file(LocalFile("Content/Match/Contacts.bin"),std::ios::binary);
    const std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(file),{});
    Check(rack.LoadContacts(bytes.data(),bytes.size()),"load the layered racket recordings");
    CheckLaunch(rack,Stroke::Drive,Effect::Drive);
    CheckLaunch(rack,Stroke::Topspin,Effect::Spin);
    CheckLaunch(rack,Stroke::Slice,Effect::Cut);
    CheckLaunch(rack,Stroke::Lob,Effect::Lob);
    for (auto type:{Effect::Drive,Effect::Spin,Effect::Cut,Effect::Lob,Effect::Serve,Effect::Touch})
        CheckDynamics(rack,type);
    CheckReplay();
    std::printf("Stroke audio: 6 families, 3 takes, power, preparation, timing, stereo peaks and replay\n");
}
