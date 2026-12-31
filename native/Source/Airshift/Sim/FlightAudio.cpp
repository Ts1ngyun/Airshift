// Airshift · 48 kHz stereo, game-clock driven, independent of device callback sizes.
// Only one warning loop may play. Weapons, radio and machinery use separate voices.
#include "FlightAudio.h"
#include "WarningView.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <fstream>
#include <vector>

namespace air {
namespace sound {
constexpr double hz=FlightAudio::sampleRate;
constexpr double tau=2.*pi;
enum ClipId {
    Pending, Locked, Incoming, Seek, Ready, LaserHeld,
    AltPending, AltLocked, AltIncoming,
    Laser, OldHeld, OldPending, OldLocked, OldIncoming, OldSeek, OldReady, Rocket, Cleared, Marked,
    Hit, Kill, MG, Cannon25, Cannon30, Shift, Vehicle, Cannon20, Infantry, Wire,
    RecordedCount,
    Strike=RecordedCount, Dust, Evade, Repair, Refill, Hot, Cool, Missile,
    ClipCount
};
struct Clip {
    std::vector<float> pcm;
    double step=1., gain=1.;
};
template<typename T>
bool read(std::ifstream& f,T& x) {
    return static_cast<bool>(f.read(reinterpret_cast<char*>(&x),sizeof(T)));
}
bool decode(std::ifstream& f, int index, Clip& out) {
    std::uint32_t id=0,rate=0,n=0;
    float gain=0;
    if(!read(f,id) || !read(f,rate) || !read(f,n) || !read(f,gain) ||
       id!=static_cast<std::uint32_t>(index) || !(rate==24000 || rate==44100 || rate==48000) ||
       n<64 || n>rate*10 || !(gain>0 && gain<=1)) return false;
    std::vector<std::int16_t> pcm(n);
    if(!f.read(reinterpret_cast<char*>(pcm.data()),static_cast<std::streamsize>(n)*2)) return false;
    out.step=static_cast<double>(rate)/hz;
    out.gain=gain;
    out.pcm.resize(n);
    // Several archived warnings have DC > 0.1. Warm a 25 Hz DC blocker with
    // the previous loop tail. Keep the source PCM intact in audio.dat.
    const double filter=-std::expm1(-tau*25./rate);
    double dc=0;
    const auto removeDC=[&](std::int16_t word) {
        const double x=word/32768.;
        dc+=filter*(x-dc);
        return x-dc;
    };
    for(std::uint32_t i=n-std::min(n,rate/5);i<n;++i) removeDC(pcm[i]);
    const double ramp=std::min(rate*.0018,n*.02);
    for(std::uint32_t i=0;i<n;++i) {
        const double edge=smooth(0.,ramp,static_cast<double>(std::min(i,n-1-i)));
        out.pcm[i]=static_cast<float>(edge*removeDC(pcm[i]));
    }
    return true;
}

// Missing mechanical and UI sounds are short game effects, generated once.
// They share neither an oscillator nor a random stream with the simulation.
Clip effect(int slot) {
    const bool burst=slot==Strike || slot==Dust || slot==Missile;
    const double length=slot==Strike ? .57 : slot==Missile ? .62 : slot==Dust ? .18 : .21;
    Clip c;
    c.gain=slot==Strike ? .46 : slot==Missile ? .32 : slot==Dust ? .16 : .105;
    c.pcm.resize(static_cast<std::size_t>(hz*length));
    std::uint32_t seed=static_cast<std::uint32_t>(slot)+5U;
    double slow=0, fast=0, phase=0;
    for(std::size_t i=0;i<c.pcm.size();++i) {
        const double t=static_cast<double>(i)/hz;
        const double life=t/length;
        seed=1664525U*seed+1013904223U;
        const double white=seed/2147483648.-1.;
        slow+=.028*(white-slow);
        fast+=.26*(white-fast);
        double v=0;
        if(burst) {
            const double f=slot==Missile ? 430.+780.*std::exp(-7.*life) :
                           slot==Dust ? 100. : 41.+133.*std::exp(-t*29.);
            phase+=tau*f*(1.+.08*slow)/hz;
            const double attack=(.8*white+.45*fast)*std::exp(-172.*t);
            const double rush=(3.3*slow+1.05*fast+.16*white)*std::exp(-4.*life);
            const double body=(slot==Missile ? .2 : .54)*std::sin(phase)*std::exp(-6.*life);
            v=std::tanh(attack+body+rush);
        } else {
            const double f=slot==Evade ? 610.+510.*life :
                           slot==Hot ? 288.-148.*life :
                           slot==Cool ? 521.-40.*life :
                           slot==Refill ? 640.+170.*life : 710.-280.*life;
            phase+=tau*f/hz;
            v=(.62*std::sin(phase)+.26*fast)*std::exp(-life*3.);
        }
        c.pcm[i]=static_cast<float>(v*smooth(0.,.001,t)*smooth(0.,.012,length-t));
    }
    return c;
}

#include "ImpactAudio.inl"

int launch(Weapon w) {
    switch(w) {
        case Weapon::MG762: return MG;
        case Weapon::Cannon20: return Cannon20;
        case Weapon::Cannon25: return Cannon25;
        case Weapon::Cannon30: case Weapon::AA30: return Cannon30;
        case Weapon::Wire: case Weapon::FootWire: return Wire;
        case Weapon::Infantry: return Infantry;
        case Weapon::Rocket70: return Rocket;
        case Weapon::Vehicle: return Vehicle;
        case Weapon::Runner20: return Strike;
        case Weapon::Hauler: case Weapon::Tank: case Weapon::LightTank: return Strike;
        default: return Missile;
    }
}
int loopClip(AlertStage stage, bool laserHeld, double lock, int bank) {
    if(stage==AlertStage::None) {
        if(lock<=0) return -1;
        if(lock<1) return bank==2 ? OldSeek : Seek;
        return bank==2 ? OldReady : Ready;
    }
    switch(stage) {
        case AlertStage::Laser: return laserHeld ? (bank==2 ? OldHeld : LaserHeld) : Laser;
        case AlertStage::Pending: return bank==2 ? OldPending : bank==1 ? AltPending : Pending;
        case AlertStage::Locked: return bank==2 ? OldLocked : bank==1 ? AltLocked : Locked;
        case AlertStage::Incoming: return bank==2 ? OldIncoming : bank==1 ? AltIncoming : Incoming;
        default: return -1;
    }
}
std::int16_t toPCM(double x) {
    // Bounded soft saturation with >0.7 dBFS sample headroom.
    return static_cast<std::int16_t>(std::lround(30000.*std::tanh(x)));
}
} // namespace sound

#include "Gunnery.inl"

struct AudioBank {
    gunnery::Bank guns;
    std::array<sound::Clip,sound::ClipCount> clips;
    sound::impact::Bank responses;
};

bool FlightAudio::load(const std::filesystem::path& file) {
    static_assert(std::endian::native==std::endian::little);
    std::ifstream f(file,std::ios::binary);
    std::uint32_t n=0;
    char magic[4]{};
    if(!sound::read(f,magic) || !std::equal(magic,magic+4,"ASA1") ||
       !sound::read(f,n) || n!=sound::RecordedCount) return false;
    auto bank=std::make_shared<AudioBank>();
    for(int i=0;i<sound::RecordedCount;++i)
        if(!sound::decode(f,i,bank->clips[i])) return false;
    if(f.peek()!=std::char_traits<char>::eof()) return false;
    for(int i=sound::RecordedCount;i<sound::ClipCount;++i) bank->clips[i]=sound::effect(i);
    bank->responses.load(file.parent_path()/"impacts.dat",bank->clips[sound::Hit],bank->clips[sound::Kill]);
    bank->guns.load(file.parent_path()/"gunnery.dat");
    clips_=std::move(bank);
    reset();
    return true;
}
void FlightAudio::reset() {
    auto saved=std::move(clips_);
    *this=FlightAudio{};
    clips_=std::move(saved);
}
void FlightAudio::contactSound(bool water,bool severe,double strength,double pan) {
    if(!clips_)return;
    pan=clamp(pan,-.94,.94);
    const double gain=.22+.68*sat(strength);
    // Layer the existing local mechanical and pressure transients. They
    // direct the ear to the point of impact without retriggering a lock.
    play(sound::Dust,water?1.12:gain,pan,water?.34:1.07);
    if(severe||strength>.18)play(sound::Strike,gain*(severe?1.:.59),pan,water?.42:severe?.58:1.32);
    if(severe)play(sound::Dust,.64,-pan*.53,.46);
}
void FlightAudio::release(double age,double duration,std::int16_t* stereo) {
    // Continue only the already active voices. No duplicated events,
    // engine synthesis, alerts or gameplay advancement at round end.
    for(int i=0;i<framesPerTick;++i) {
        double left=0,right=0;
        const double now=age+double(i)/sampleRate;
        for(auto& v:effects_)if(v.slot>=0) {
            const double gain=sample(v);
            left+=gain*std::sqrt(.5*(1.-v.pan));
            right+=gain*std::sqrt(.5*(1.+v.pan));
        }
        if(clips_&&clips_->guns.ready)guns_.frame(clips_->guns,left,right,1.-smooth(.38*duration,.84*duration,now));
        feedbackFrame(left,right,1.);
        const double fade=master_*(1.-smooth(duration*.72,duration,now));
        stereo[2*i]=sound::toPCM(left*fade);
        stereo[2*i+1]=sound::toPCM(right*fade);
    }
}
void FlightAudio::gate(int result) {
    // Short quiet feedback on the effects bus. Never replaces a lock cue.
    if(!clips_)return;
    if(result==1)play(sound::Hot,.20,0.,.82);
    if(result==2)play(sound::Cool,.24,0.,1.1);
    if(result==3)play(sound::Evade,.24,0.,1.16);
}
void FlightAudio::marked() {
    if(clips_ && radio_.slot!=sound::Marked) radio_={sound::Marked,0,1,.8,0};
}
void FlightAudio::play(int clip, double level, double pan, double rate) {
    // At full auto several muzzle reports legitimately overlap. A quiet
    // tail may be displaced under overload, but never the alarm or the radio.
    Voice* best=&effects_.front();
    for(auto& v:effects_) {
        if(v.slot<0) {best=&v;break;}
        if(v.gain<best->gain || (v.gain==best->gain && v.offset>best->offset)) best=&v;
    }
    *best={clip,0.,rate,level,pan};
}
double FlightAudio::sample(Voice& voice, bool loop) const {
    if(voice.slot<0) return 0;
    const auto& c=clips_->clips[voice.slot];
    const auto i=static_cast<std::size_t>(voice.offset);
    const auto j=i+1<c.pcm.size() ? i+1 : 0;
    const double signal=mix(c.pcm[i],c.pcm[j],voice.offset-static_cast<double>(i));
    voice.offset+=c.step*voice.rate;
    const double length=static_cast<double>(c.pcm.size());
    if(voice.offset>=length) {
        if(loop) voice.offset-=length;
        else voice.slot=-1;
    }
    return signal*c.gain*voice.gain;
}
void FlightAudio::confirm(const CombatEvent& e,double pan) {
    const bool finish=e.kind==EventKind::Kill;
    const int slot=clips_->responses.choose(e,feedbackSerial_);
    // Ordinary hits use eight lanes, terminal cues have two reserved lanes.
    // At 40 rounds/s a fresh hit can already be audible every 25 ms.
    const auto split=feedback_.begin()+hitVoices;
    const auto begin=finish?split:feedback_.begin(), end=finish?feedback_.end():split;
    auto voice=begin;
    for(auto v=begin;v!=end;++v){
        if(v->slot<0){voice=v;break;}
        if(v->cursor>voice->cursor)voice=v;
    }
    const double weight=e.weapon==Weapon::MG762?.81:e.amount>=20.?1.14:1.;
    const double level=finish?.87:weight*mix(.43,.78,smooth(2.,17.,double(sinceHit_)));
    *voice={slot,0,level,clamp(pan,-1.,1.)*.23};
    sinceHit_=0;
}
void FlightAudio::feedbackFrame(double& left,double& right,double target) {
    feedbackMix_+=.006*(target-feedbackMix_);
    for(auto& v:feedback_)if(v.slot>=0) {
        // A new contact clears space in the previous recorded returns over
        // this 400-frame block. The new attack and both kill lanes stay intact.
        if(clips_->responses.recorded&&v.slot<25&&sinceHit_==0&&v.cursor>=framesPerTick)
            v.level*=.9983;
        const auto& clip=clips_->responses.waves[v.slot];
        const auto& pair=clip[v.cursor++];
        const double scale=v.level*feedbackMix_;
        left+=scale*(1.-v.pan)*pair[0];
        right+=scale*(1.+v.pan)*pair[1];
        if(v.cursor==clip.size())v.slot=-1;
    }
}
double FlightAudio::noise() {
    noise_=1664525U*noise_+1013904223U;
    return noise_/2147483648.-1.;
}

// Vehicle audio follows the 120 Hz driving and turret simulation. The
// smoother runs at sample rate so a change of view cannot click or repitch
// the firing sound. No playback thread, file access or allocation in tick.
void FlightAudio::groundTick(const Ordnance& ord,Vec3 pos,double heading,
                             double speed,double throttle,const Jet* listener){
    auto& m=ground_;
    auto& a=m.aim;
    const auto safe=[](double x){return std::isfinite(x)?x:0.;};
    const double velocity=clamp(safe(speed),0.,30.);
    const double load=sat(safe(throttle));
    const double rpm=clamp(listener?safe(listener->rpm):810.+1800.*load+55.*velocity,0.,4000.);
    // On a shift the driveline speed stays nearly constant while the
    // simulated engine moves sharply in the opposite direction. Detect
    // that break in torque, including a downshift, without guessing gear.
    if(m.clutch>0)--m.clutch;
    if(!m.clutch&&a.rpm>1450.&&velocity>3.&&std::abs(velocity-a.speed)<.2&&
       ((rpm<a.rpm-38.&&velocity>=a.speed-.01)||(rpm>a.rpm+52.&&velocity<a.speed))){
        m.gear=1.;
        m.clutch=35;
        play(sound::Dust,.36,-.24,.64);
        play(sound::Strike,.15,.15,1.84);
    }
    a.rpm=rpm;
    a.load=load;
    a.speed=velocity;
    a.yaw=listener?clamp(safe(listener->yawRate)/(120.*rad),-1.,1.):0.;
    a.pitch=listener?clamp(safe(listener->pitchRate)/(90.*rad),-1.,1.):0.;
    a.seat=listener&&listener->pilot?1.:0.;
    a.optic=listener?sat(safe(listener->zoom)):0.;

    // Airborne motor noise is purely positional. Nothing can be heard
    // before an actual launch, and these voices never claim a lock cue.
    const AlertListener ear{heading};
    for(auto& voice:m.approaching)voice.thrust=0.;
    for(const auto& s:ord.shots){
        const bool wire=s.weapon==Weapon::Wire;
        if(!s.enemy||(!wire&&s.weapon!=Weapon::Vehicle&&s.weapon!=Weapon::Rocket70))continue;
        const auto delta=s.pos-pos;
        const double distance=delta.length();
        if(!(distance<206.))continue;
        auto& voice=m.approaching[wire?0:1];
        const double weight=(1.-smooth(50.,206.,distance))/(1.+.018*distance);
        if(weight<=voice.thrust)continue;
        const double closing=-dot(s.dir,delta)*s.speed/std::max(1.,distance);
        voice.thrust=weight;
        voice.balance=ear.pan(delta);
        voice.frequency=(wire?670.:382.)*343./(343.-clamp(safe(closing),-144.,127.));
    }
}

bool FlightAudio::groundLaunch(Weapon w,double level,bool inside){
    auto& m=ground_;
    if(w==Weapon::AA20||w==Weapon::AA30){
        // One report per actual trigger, including heat stops. The 20 mm
        // clip overlaps six shots at full rate, the 30 mm has time to ring.
        const bool heavy=w==Weapon::AA30;
        // The supplied 88 ms 30 mm report fits inside the 170 ms cycle.
        // One actual launch, one sample. Recoil is mechanical, not a hit cue.
        const double side=(++m.rounds&1u)?-.12:.12;
        const double rate=(heavy?(inside?.844:.895):1.095)+.016*std::sin(2.39*m.rounds);
        play(heavy?sound::Cannon30:sound::Cannon20,level*(heavy?(inside?1.38:1.54):.48),side,rate);
        m.kick=heavy?1.:.47;
        return true;
    }
    if(w==Weapon::AAPair||w==Weapon::AARadar){
        const bool radar=w==Weapon::AARadar;
        const double side=(++m.rails&1u)?-.51:.51;
        play(radar?sound::Wire:sound::Rocket,level*.80,side,radar?.91:.84);
        play(sound::Missile,level*.89,side*.59,radar?.74:1.07);
        play(sound::Dust,level*.54,-side*.5,1.8);
        return true;
    }
    return false;
}

void FlightAudio::GroundMix::frame(double& center,double& width){
    using namespace sound;
    const auto random=[&](){
        seed=1664525u*seed+1013904223u;
        return seed/2147483648.-1.;
    };
    const auto low=[](double& value,double goal,double coefficient){
        value+=coefficient*(goal-value);
    };
    const auto advance=[](double& phase,double frequency){
        phase+=frequency/hz;
        phase-=std::floor(phase);
        return phase*tau;
    };
    low(now.rpm,aim.rpm,.00145);low(now.load,aim.load,.00069);
    low(now.speed,aim.speed,.00084);low(now.seat,aim.seat,.00061);
    low(now.optic,aim.optic,.00061);
    low(now.yaw,aim.yaw,.0011);low(now.pitch,aim.pitch,.0011);
    const double white=random(),hiss=random(),left=random(),right=random();
    const double running=smooth(70.,620.,now.rpm);
    const double speed=sat(now.speed/19.45);
    const double load=now.load*(1.-.81*gear);
    const double revs=now.rpm/60.;
    // Four-stroke V8. Uneven exhaust banks excite the intake and block
    // separately. The second low pass removes the DC of each pressure pulse.
    static constexpr double firing[]={1.,.91,.84,.99,.88,.93,1.07,.89};
    low(intake,white,.019+.009*load);
    const auto previous=static_cast<int>(cycle*8.);
    const double crank=advance(cycle,revs*.5*(1.+.026*intake));
    const auto cylinder=static_cast<int>(cycle*8.);
    if(previous!=cylinder){
        pulse=firing[cylinder]*(.92+.10*white);
        burn=1.;
    }
    pulse*=.987;
    burn*=.9973;
    low(pressure,pulse,.084);
    low(body,pressure,.0061);
    low(knock,hiss,.39);
    const double firingOrder=std::sin(8.*crank+.33);
    const double exhaust=.071*(pressure-body)+.013*firingOrder+.007*std::sin(4.*crank)
        +.004*std::sin(16.*crank+.42);
    const double clatter=burn*(.023*knock+.008*hiss);
    const double blower=std::sin(advance(turbo,275.+23.8*revs+.94*load*revs));
    const double engine=running*((.83+.92*load)*exhaust+clatter+(.043+.072*load)*intake
        +.0033*load*blower);
    // Contact patches have separate road noise and a shared tread rate.
    low(road,left,.034+.046*speed);
    low(grit,right,.037+.042*speed);
    low(rim,left+right,.0062);
    const double blocks=std::sin(advance(tread,now.speed*9.7));
    const double tyre=(.036+.066*speed)*speed*(1.+.32*blocks);
    const double rolling=tyre*(.6*(road+grit)+1.64*rim+.08*blocks);
    const double treadSide=tyre*.74*(grit-road);

    const double azimuth=std::abs(now.yaw),lift=std::abs(now.pitch);
    const double horizontal=std::sin(advance(servo,144.+550.*azimuth+11.*intake));
    const double vertical=std::sin(advance(elevation,231.+746.*lift+19.*intake));
    low(hydraulic,white,.18);
    const double turn=(horizontal*.011+.026*hydraulic)*std::sqrt(azimuth);
    const double raise=(vertical*.009+.023*hydraulic)*std::sqrt(lift);
    const double carriage=(turn+raise)*(1.+.48*now.seat+.27*now.optic);
    // Mechanical noise stays outside the alarm and radio paths.
    center=(engine+rolling)*(1.-.31*now.seat-.14*now.optic)+carriage
        +gear*(.099*intake+.023*knock)+kick*(.16*intake+.038*knock);
    width=(treadSide+running*.009*burn*knock)*(1.-.27*now.seat)-turn*now.yaw*.48;
    kick=kick>.000001?kick*.9978:0.;
    gear=gear>.000001?gear*.99965:0.;
    for(auto& fly:approaching){
        low(fly.level,fly.thrust,fly.thrust>fly.level?.0017:.00063);
        // Consume the same random sequence when no projectiles are near.
        // Otherwise an expired projectile would change the engine texture.
        const double jetNoise=random();
        if(fly.level<.00001){fly.level=0.;continue;}
        low(fly.pan,fly.balance,.0021);
        low(fly.hz,fly.frequency,.0024);
        low(fly.tone,jetNoise,.210);
        const auto phase=advance(fly.phase,fly.hz*(1.+.09*intake));
        const double rush=fly.level*(.043*std::sin(phase)+.24*fly.tone+.067*white);
        center+=rush;
        width-=fly.pan*rush;
    }
}

void FlightAudio::tick(const Ordnance& ord, Vec3 pos, Quat rot, Unit kind, double speed,
                       double throttle, bool boosting, double blend, int bank, double gain,
                       std::int16_t* stereo,const WarningView* view,const Jet* listener,Weapon selected,bool duel,bool /*firing*/) {
    using namespace sound;
    if(!stereo) return;
    if(!clips_) {
        std::fill_n(stereo,channels*framesPerTick,std::int16_t{});
        return;
    }
    const Vec3 nose=rot.forward();
    const bool gunner=kind==Unit::AA;
    const AlertListener ear=listener&&!gunner?AlertListener::from(*listener):AlertListener{std::atan2(nose.y,nose.x)};
    if(gunner)groundTick(ord,pos,ear.yaw,speed,throttle,listener);
    if(clips_->guns.ready)guns_.tick(ord,pos,ear);
    bank=std::clamp(bank,0,2);
    const Alert* primary=ord.alerts.empty() ? nullptr : &ord.alerts.front();
    const bool laserActive=std::any_of(ord.alerts.begin(),ord.alerts.end(),
        [](const Alert& a){return a.stage==AlertStage::Laser;});
    cueIntro_=laserActive ? std::min(79,cueIntro_+1) : 0;
    // audio.js:11-20,213-236. Terminal radar is never a local seek/ready tone.
    auto stage=primary?primary->stage:AlertStage::None;
    if(view&&ord.enhanced())stage=view->sound(stage);
    const bool local=!listener||(selected!=Weapon::None&&ord.lockId&&!ear.rear&&ord.spec(selected).terminal==0.);
    const int next=ord.hp>0 ? loopClip(stage,cueIntro_>78,local?ord.lock:0.,bank) : -1;
    const double targetPan=primary?ear.pan(primary->pos-pos):0.;
    const bool changed=next!=cueStage_ || cueBank_!=bank;
    if(changed) {
        cueStage_=next;
        cueBank_=bank;
        cue_={next,0,1,1.,targetPan};
    }
    // A changed source can move the loop's stereo image, never restart it.
    // Concurrent identical muzzle impulses are coherent. Share headroom
    // only between triggers on this tick; tails already playing stay steady.
    const auto launches=std::count_if(ord.events.begin(),ord.events.end(),
        [](const CombatEvent& e){return e.kind==EventKind::Launch;});
    const double muzzleGain=3./std::max(3.,static_cast<double>(launches));
    const CombatEvent* contact=nullptr;
    sinceHit_=std::min(120,sinceHit_+1);
    for(const auto& e:ord.events) {
        const Vec3 v=e.pos-pos;
        const double pan=ear.pan(v);
        const double attenuation=1./(1.+.005*v.length());
        switch(e.kind) {
            case EventKind::Launch: {
                if(gunner&&!e.enemy&&groundLaunch(e.weapon,muzzleGain,listener&&listener->pilot))break;
                if(e.enemy&&e.weapon==Weapon::AA30){
                    const double gain=1.32*attenuation*(1.-smooth(900.,1000.,v.length()));
                    if(gain>0.)play(Cannon30,gain*muzzleGain,pan,.89-.08*sat(v.length()/800.));
                    break;
                }
                const double level=e.enemy ? attenuation*.62 : .89;
                const double rate=e.weapon==Weapon::AA30 ? .89 :
                    e.weapon==Weapon::Runner20 ? 1.28 : 1.+.018*std::sin(2.39*ord.time*120.);
                play(launch(e.weapon),level*muzzleGain,e.enemy ? pan : 0.,rate);
                break;
            }
            case EventKind::Hit:
            case EventKind::Kill:
                // A lethal projectile emits both events in this same tick.
                // Render one confirmation and give the kill priority.
                if(e.enemy)break;
                if(!contact || (e.kind==EventKind::Kill&&contact->kind==EventKind::Hit) ||
                   (contact->kind==e.kind&&e.amount>contact->amount))contact=&e;
                if(e.kind==EventKind::Kill&&(duel||e.victim==Unit::AA)&&radio_.slot!=Marked)
                    radio_={Cleared,0,1,.79,0};
                break;
            case EventKind::Damage: if(e.weapon!=Weapon::Crash)play(sound::Strike,.9,pan); break;
            case EventKind::Death: if(e.weapon!=Weapon::Crash)play(Kill,.84,0.,.79); break;
            case EventKind::Impact: play(Dust,.75*attenuation,pan); break;
            case EventKind::Burst: play(sound::Strike,.55*attenuation,pan,1.22); break;
            case EventKind::Flare:
                if(e.enemy){play(Shift,.40*attenuation,pan);break;}
                play(Shift,.64,-.8,.97);
                play(Shift,.64,.8,1.03);
                break;
            case EventKind::Evade: if(!primary) play(Evade,.87); break;
            case EventKind::Repair: if(!e.enemy)play(Repair,.75); break;
            case EventKind::Resupply: play(Refill,.72); break;
            case EventKind::Hot: if(!e.enemy) play(Hot,.86); break;
            case EventKind::Cooled: if(!e.enemy) play(Cool,.57); break;
            default: break;
        }
    }
    if(contact)confirm(*contact,ear.pan(contact->pos-pos));
    struct Active {
        Voice* voice;
        double left, right;
    };
    Active active[24];
    int count=0;
    for(auto& v:effects_) if(v.slot>=0)
        active[count++]={&v,std::sqrt(.5*(1.-v.pan)),std::sqrt(.5*(1.+v.pan))};

    // A small engine body and two filtered air bands follow the *unshaken*
    // aircraft state, with independent spool, blade modulation and afterburner.
    const double throttleTarget=sat(.46+.43*clamp(throttle,-1.,1.)+(boosting ? .2 : 0.));
    const double rotorTarget=kind==Unit::Scout || kind==Unit::Heavy ? 1. :
                             kind==Unit::Transport ? .62+.38*sat(blend) : .25*sat(blend);
    const double speedTarget=sat(speed/125.);
    const double volume=std::isfinite(gain) ? sat(gain) : 0.;
    if(volume==0.) master_=0;
    const double bridgeLeft=changed ? tailLeft_ : 0, bridgeRight=changed ? tailRight_ : 0;
    const double fxLevel=next>=0 ? .79 : 1.;
    for(int frame=0;frame<framesPerTick;++frame) {
        master_+=(volume-master_)*.00130;
        double centre,width;
        if(gunner)ground_.frame(centre,width);
        else{
            rpm_+=(throttleTarget-rpm_)*.000112;
            speed_+=(speedTarget-speed_)*.00028;
            push_+=((boosting ? 1. : 0.)-push_)*.00036;
            rotor_+=(rotorTarget-rotor_)*.00025;
            const double white=noise(), stereoAir=noise();
            windLow_+=(white-windLow_)*(.016+.026*speed_);
            windHigh_+=(white-windHigh_)*(.083+.14*speed_+.09*push_);
            crackle_+=(stereoAir-crackle_)*.107;
            const double engineHz=(1.-rotor_)*(71.+65.*rpm_+15.*speed_)+rotor_*(13.+3.*rpm_);
            const double fanHz=(1.-rotor_)*(475.+655.*rpm_+85.*push_)+rotor_*92.;
            enginePhase_+=engineHz*(1.+.031*windLow_)/hz;
            fanPhase_+=fanHz*(1.+.047*windHigh_)/hz;
            enginePhase_-=std::floor(enginePhase_);
            fanPhase_-=std::floor(fanPhase_);
            const double motor=std::sin(tau*enginePhase_);
            const double fan=std::sin(tau*fanPhase_);
            const double wind=(.055+.073*speed_+.10*push_)*windLow_+
                              (.029+.052*speed_+.055*push_)*(windHigh_-windLow_);
            const double body=(.009+.008*rpm_+.008*push_)*motor*(1.-.85*rotor_)+
                              (.0025+.0015*rpm_+.015*rotor_)*fan;
            centre=(wind+body)*(1.+rotor_*.52*motor);
            width=(.008+.013*speed_+.009*push_)*crackle_;
        }
        const double radio=sample(radio_)*(next>=0 ? .50 : .78);
        double left=centre+width+radio, r=centre-width+radio;
        for(int j=0;j<count;++j) {
            const double value=sample(*active[j].voice)*fxLevel;
            left+=value*active[j].left;
            r+=value*active[j].right;
        }
        if(gunner){
            // Muffle only the external mix through the hull. Intercom
            // and warning tones retain their original gain and direction.
            const double seat=ground_.now.seat;
            const double damp=.58*seat+.16*ground_.now.optic;
            ground_.muffleL+=.215*(left-radio-ground_.muffleL);
            ground_.muffleR+=.215*(r-radio-ground_.muffleR);
            left=mix(left,ground_.muffleL+radio,damp);
            r=mix(r,ground_.muffleR+radio,damp);
        }
        if(clips_->guns.ready)guns_.frame(clips_->guns,left,r,next>=0?.57:1.);
        // Confirmations are local, including through the AA sight. Duck
        // only this bus when a lock cue needs the player's attention.
        feedbackFrame(left,r,next>=0?.55:1.);
        cue_.pan+=(targetPan-cue_.pan)*(-std::expm1(-1./(sampleRate*.012)));
        const double signal=sample(cue_,true);
        // The old loop is stopped at this tick boundary. Blend only its last
        // sample for 1 ms to avoid a click, with no continuation of the clip.
        const double release=sat(1.-frame/48.);
        tailLeft_=signal*std::sqrt(.5*(1.-cue_.pan))+release*bridgeLeft;
        tailRight_=signal*std::sqrt(.5*(1.+cue_.pan))+release*bridgeRight;
        stereo[2*frame]=toPCM(master_*(left+tailLeft_));
        stereo[2*frame+1]=toPCM(master_*(r+tailRight_));
    }
}
} // namespace air
