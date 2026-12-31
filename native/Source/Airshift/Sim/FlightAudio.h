// Airshift · fixed-step PCM mixer. No graphics/audio API dependency.
#pragma once
#include "Ordnance.h"
#include "Gunnery.h"
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>

namespace air {
struct AudioBank;
struct WarningView;
class Jet;
class FlightAudio {
public:
    static constexpr int sampleRate=48000, framesPerTick=400, channels=2;
    bool load(const std::filesystem::path& file);
    bool loaded() const { return static_cast<bool>(clips_); }
    void reset();
    void contactSound(bool water,bool severe,double strength,double pan);
    void release(double age,double duration,std::int16_t* stereo);
    void gate(int result);
    void marked(); // one-shot local high-threat radio message
    // Call once immediately after EVERY Ordnance::step. Replaces 800 samples.
    // For Unit::AA, rot is the world camera pose and listener supplies
    // driveline RPM, relative turret rates and the current sight state.
    void tick(const Ordnance& ord, Vec3 pos, Quat rot, Unit kind, double speed,
              double throttle, bool boosting, double blend, int bank, double gain,
              std::int16_t* stereo,const WarningView* view=nullptr,const Jet* listener=nullptr,
              Weapon selected=Weapon::None,bool duel=false,bool firing=true);
private:
    gunnery::Mix guns_;
    // AA-only machinery. The aircraft oscillators and random stream remain
    // independent even when a vehicle is present elsewhere in the world.
    struct GroundMix {
        struct Motion {
            double rpm=0,load=0,speed=0,yaw=0,pitch=0,seat=0,optic=0;
        } aim,now;
        struct Pass {
            double level=0,pan=0,hz=0,phase=0,tone=0,thrust=0,balance=0,frequency=0;
        };
        std::array<Pass,2> approaching{}; // wire, rocket
        std::uint32_t seed=0x412acce5;
        unsigned rounds=0,rails=0;
        int clutch=0;
        double cycle=0,pulse=0,burn=0,pressure=0,body=0,intake=0,knock=0,turbo=0;
        double road=0,grit=0,rim=0,tread=0,servo=0,elevation=0,hydraulic=0;
        double kick=0,gear=0,muffleL=0,muffleR=0;
        void frame(double& center,double& width);
    } ground_;
    void groundTick(const Ordnance&,Vec3,double heading,double speed,double throttle,const Jet*);
    bool groundLaunch(Weapon,double level,bool inside);
    struct Voice {
        int slot=-1;
        double offset=0, rate=1, gain=0, pan=0;
    };
    std::shared_ptr<const AudioBank> clips_;
    std::array<Voice,24> effects_{};
    Voice cue_{}, radio_{};
    // Separate from the effects pool, so a burst of gunfire cannot
    // steal a kill confirmation. Stereo clips are baked at load time.
    struct FeedbackVoice {
        int slot=-1;
        std::size_t cursor=0;
        double level=0,pan=0;
    };
    static constexpr int hitVoices=8;
    std::array<FeedbackVoice,hitVoices+2> feedback_{};
    unsigned feedbackSerial_=0;
    int sinceHit_=120;
    double feedbackMix_=1.;
    void confirm(const CombatEvent& event,double pan);
    void feedbackFrame(double& left,double& right,double target);
    int cueStage_=0, cueBank_=-1, cueIntro_=0;
    double tailLeft_=0, tailRight_=0;
    double enginePhase_=0, fanPhase_=0, rpm_=0, speed_=0, push_=0, rotor_=0;
    double master_=0, windLow_=0, windHigh_=0, crackle_=0;
    std::uint32_t noise_=1;
    void play(int clip, double level, double pan=0, double rate=1.);
    double sample(Voice& voice, bool loop=false) const;
    double noise();
};
} // namespace air
