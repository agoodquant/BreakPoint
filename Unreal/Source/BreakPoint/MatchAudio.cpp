#include "HarbourGameMode.h"
#include "MatchSamples.h"
#include "MatchStands.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

struct FHarbourAudio
{
    FHarbourAudio() { LoadMatchStands(Samples); }
    Harbour::SampleRack Samples;
    Harbour::MatchMix Mix;
    TArray<TWeakObjectPtr<UAudioComponent>> Channels;

    void Trigger(UWorld* World,Harbour::MatchMix::Cue Cue)
    {
        // Stereo panning is relative to the broadcast axis and independent
        // of camera zoom. The far baseline gets a softer direct signal.
        auto Stereo=Samples.StereoFor(Cue);
        const int32 Count=int32(Stereo.size()/2);
        auto* Wave=NewObject<USoundWaveProcedural>();
        Wave->SetSampleRate(Harbour::SampleRate);
        Wave->NumChannels=2;
        Wave->Duration=float(Count)/Harbour::SampleRate;
        Wave->bLooping=false;
        Wave->QueueAudio(reinterpret_cast<const uint8*>(Stereo.data()),int32(Stereo.size())*int32(sizeof(int16)));
        if (auto* Channel=UGameplayStatics::SpawnSound2D(World,Wave,Cue.Gain,Cue.Pitch))
        {
            Channel->StopDelayed(Wave->Duration/Cue.Pitch+.05f);
            Channels.Add(Channel);
        }
    }

    void Tick(UWorld* World,const Harbour::Session& Play,const Harbour::Controls& Keys,
              const Harbour::Cues& Events,float Delta)
    {
        Channels.RemoveAllSwap([](const TWeakObjectPtr<UAudioComponent>& C){return !C.IsValid() || !C->IsPlaying();});
        if (Play.Muted)
        {
            for (auto& C:Channels) if (auto* Channel=C.Get()) Channel->FadeOut(.03f,0);
            Channels.Reset();
        }
        Mix.Update(Play,Keys,Events,Delta,[this,World](Harbour::MatchMix::Cue Cue){ Trigger(World,Cue); });
    }
};

void AHarbourGameMode::UpdateSound(const Harbour::Controls& Keys,const Harbour::Cues& Events,float Delta)
{
    if (FApp::IsUnattended() || !GetWorld()->AllowAudioPlayback()) return;
    if (!Audio) Audio=MakeShared<FHarbourAudio>();
    Audio->Tick(GetWorld(),Tennis,Keys,Events,Delta);
}
