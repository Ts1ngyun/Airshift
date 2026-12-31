#include "FlightRun.h"
#include "AirshiftGameMode.h"
#include "AudioDeviceManager.h"
#include "AudioMixerDevice.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"

// Read the UE game’s master submix only on the deliberately offline audio
// renderer. No desktop input/output endpoint, microphone or loopback access.
void FFlightAudit::BeginReadback(const FAirshiftRun& Run){
    auto* Device=FAudioDeviceManager::GetAudioMixerDeviceFromWorldContext(Run.Host);
    if(!Device||!Run.Mixer||!Run.Stream||!Device->IsNonRealtime()||End>6000){
        UE_LOG(LogTemp,Error,TEXT("AIRSHIFT_AUDIO No offline device or readback too long"));
        return;
    }
    Device->StartRecording(nullptr,float(End)/Hz+.3f);
    Readback=true;
}
void FFlightAudit::EndReadback(const FAirshiftRun& Run){
    Readback=false;
    auto* Device=FAudioDeviceManager::GetAudioMixerDeviceFromWorldContext(Run.Host);
    if(!Device)return;
    float Channels=0,Rate=0;
    const auto& Samples=Device->StopRecording(nullptr,Channels,Rate);
    if(Samples.Num()==0||Channels<=0||Rate<=0){
        UE_LOG(LogTemp,Error,TEXT("AIRSHIFT_AUDIO Empty offline submix"));return;
    }
    std::ofstream Dest(std::filesystem::path(*Folder)/"master.wav",std::ios::binary);
    const auto Word=[&](uint16 V){Dest.write(reinterpret_cast<const char*>(&V),2);};
    const auto Dword=[&](uint32 V){Dest.write(reinterpret_cast<const char*>(&V),4);};
    const auto Bytes=uint32(Samples.Num())*2u;
    Dest.write("RIFF",4);Dword(Bytes+36);Dest.write("WAVEfmt ",8);Dword(16);
    Word(1);Word(uint16(Channels));Dword(uint32(Rate));Dword(uint32(Rate*Channels*2));
    Word(uint16(Channels*2));Word(16);Dest.write("data",4);Dword(Bytes);
    float Peak=0;
    for(const float V:Samples){
        Peak=FMath::Max(Peak,FMath::Abs(V));
        Word(uint16(int16(FMath::RoundToInt(FMath::Clamp(V,-1.f,1.f)*32767.f))));
    }
    Dest.close();
    UE_LOG(LogTemp,Display,TEXT("AIRSHIFT_AUDIO channels=%.0f sample_rate=%.0f frames=%d peak=%.5f queued=%d playing=%d"),
        Channels,Rate,int(Samples.Num()/Channels),Peak,Run.Stream->GetAvailableAudioByteCount(),int(Run.Mixer->IsPlaying()));
    if(!Dest||Peak<.0001f)UE_LOG(LogTemp,Error,TEXT("AIRSHIFT_AUDIO Silent or unwritable submix"));
}
