// Loaded once alongside the user's original hit and destroy recordings.
// A dry, close strike carries the timing. The plate rings at several
// non-harmonic frequencies, then a very short stereo return gives it width.
// This bank never consumes the engine's or the simulation's random stream.
namespace impact {
enum Material { Soft, Skin, Plate, Down, Destroyed, Materials };
constexpr int variants=3;
using Stereo=std::vector<std::array<float,2>>;

Material material(const CombatEvent& e) {
    const bool soft=e.victim==Unit::Infantry||e.victim==Unit::Laser||e.victim==Unit::Dummy;
    if(e.kind==EventKind::Kill)return soft?Down:Destroyed;
    if(soft)return Soft;
    return isAirUnit(e.victim)||e.victim==Unit::Light||e.victim==Unit::Runner?Skin:Plate;
}

Stereo render(int slot,const Clip& hit,const Clip& kill) {
    const int kind=slot/variants;
    const bool broken=kind==Destroyed, finish=broken||kind==Down;
    const bool metal=broken||kind==Plate||kind==Skin;
    const double length=broken?.51:finish?.29:metal?.165:.098;
    Stereo out(static_cast<std::size_t>(length*hz));
    std::uint32_t seed=0xd724fac1U+std::uint32_t(slot)*1039U;
    auto noise=[&](){
        seed=1664525U*seed+1013904223U;
        return double(seed)/2147483648.-1.;
    };
    // Damped normal modes. The paired partials beat against one another,
    // and each blow excites a different part of the plate.
    const double pitch=(kind==Skin?1.14:broken?.76:1.)*(1.+.068*noise());
    struct Mode { double frequency,force,life; };
    if(metal)for(auto m:std::array<Mode,10>{{
        {283,.121,.009},{457,.110,.015},{794,.084,.017},{1168,.058,.025},
        {1526,.050,.021},{1736,.061,.034},{1971,.048,.020},{2619,.057,.029},
        {3605,.036,.017},{5147,.039,.008}
    }}) {
        const double phase=tau*m.frequency*pitch*(1.+.034*noise())/hz;
        const double gain=m.force*(.96+.36*noise());
        const double decay=std::exp(-1./(hz*m.life*(broken?1.45:1.)));
        // Recur instead of evaluating a sine and exponential at every sample.
        const double a=2.*std::cos(phase)*decay,b=decay*decay;
        double x=gain*std::sin(phase),y=0.;
        for(auto& pair:out){
            pair[0]+=float(x);
            const double next=a*x-b*y;y=x;x=next;
        }
    }
    // Resample directly from the decoded bank. Keep the short, textured
    // contact and the latch of the destroy recording, with different
    // envelopes for infantry and metal. Leave the death cue unmodified.
    const auto recorded=[](const Clip& source,double frame){
        const double p=frame*source.step;
        const auto index=static_cast<std::size_t>(p);
        return index+1>=source.pcm.size()?0.:
            mix(source.pcm[index],source.pcm[index+1],p-double(index))*source.gain;
    };
    const double rate=(broken?.90:finish?1.32:metal?1.13:1.01)*(1.+.042*noise());
    double phase=0.,low=0.,mid=0.,high=0.,dc=0.,grain=0.;
    for(std::size_t i=0;i<out.size();++i) {
        const double t=double(i)/hz;
        const double white=noise();
        low+=.028*(white-low);
        mid+=.23*(white-mid);
        high+=.74*(white-high);
        // Sharp striker, short compression thump and a pressure drop.
        const double snap=(.24*(high-mid)+.49*(mid-low))*std::exp(-t*159.);
        phase+=tau*((broken?71.:finish?113.:137.)+212.*std::exp(-t*158.))/hz;
        const double body=(finish?.26:.125)*std::sin(phase)*
                          std::exp(-t*(broken?18.:finish?37.:81.));
        double dry=out[i][0]+snap+body;
        if(finish) {
            grain+=.57*(recorded(kill,i*rate)-grain);
            dry+=grain*(broken?.94:1.22)*(1.-smooth(.14,length-.025,t));
            dry+=(broken?1.29*low+.24*mid:.59*low+.17*mid)*std::exp(-t*(broken?10.:30.));
        } else {
            grain+=.69*(recorded(hit,i*rate)-grain);
            dry+=grain*(metal?.56:1.12);
            if(metal)dry+=(.51*low+.20*mid)*std::exp(-t*78.);
        }
        dc+=.005*(dry-dc);
        dry=std::tanh((dry-dc)*1.25)*smooth(0.,.00032,t);
        out[i][0]=float(dry);
    }
    // A short return of the strike on the inside of the hull. The wreck
    // scatters fragments, with shorter and dimmer taps as they settle.
    if(metal) {
        for(double delay:{.013,.055,.104,.184,.256}){
            if(!broken&&delay>.02)break;
            const auto start=std::size_t(hz*(delay+.0016*noise()));
            const double speed=1.14+.21*noise();
            const double level=(broken?.33:.23)*(1.-2.6*delay);
            if(start>=out.size())continue;
            const auto samples=std::min(std::size_t(.010*hz),out.size()-start);
            for(std::size_t i=0;i<samples;++i) {
                const double taper=1.-smooth(0.,double(samples),double(i));
                out[start+i][0]+=float(out[std::size_t(i*speed)][0]*level*taper);
            }
        }
    }
    // Read only older dry samples. Backwards traversal keeps them intact.
    const double room=broken?.27:finish?.225:metal?.13:.065;
    for(std::size_t i=out.size();i-->0;) {
        const auto tap=[&](std::size_t delay){return i>=delay?out[i-delay][0]:0.f;};
        const double edge=smooth(0.,.014,double(out.size()-i-1)/hz);
        const double m=out[i][0];
        out[i][0]=float(edge*(m+room*(tap(359)-.51*tap(882)+.29*tap(1553))));
        out[i][1]=float(edge*(m+room*(tap(487)-.56*tap(726)+.25*tap(1757))));
    }
    return out;
}

// The external confirmation bank is independent of the original loop bank.
// No allocation, resampling, file reads or simulation RNG calls in tick().
// The event -> class choice is a practice mapping. The exported table
// identifies the cue groups, but doesn't bind each Airshift weapon to a row.
struct Bank {
    static constexpr int count=29;
    static constexpr int legacyCount=Materials*variants;
    std::array<Stereo,count> waves{};
    bool recorded=false;

    void load(const std::filesystem::path& path,const Clip& hit,const Clip& kill) {
        // Old installs still work. Never mix a partial bank with fallback clips.
        if(readBank(path)){recorded=true;return;}
        for(int i=0;i<legacyCount;++i)waves[i]=render(i,hit,kill);
    }

    int choose(const CombatEvent& e,unsigned& serial) const {
        const auto kind=material(e);
        if(!recorded)return kind*variants+int(serial++%variants);
        if(kind==Soft)return 0;
        if(kind==Down)return 25;
        if(kind==Destroyed)return 26+draw(serial,4,3);
        // Hit_Marker_Vehicle_Bullet has a short 5-way contact plus a separate
        // 3-way stereo return. Both are baked into the 15 distinct slots.
        if(e.weapon==Weapon::MG762)return 1+draw(serial,0,15);
        switch(e.victim){
            case Unit::Jet: case Unit::Scout: case Unit::Heavy:
            case Unit::Light: case Unit::Runner: return 16+draw(serial,1,3);
            case Unit::Tank: case Unit::LightTank: return 22+draw(serial,3,3);
            default: return 19+draw(serial,2,3);
        }
    }

private:
    // Five 4-bit previous selections and one independent 12-bit deterministic
    // state. No adjacent repeats within an event, even with other impacts in
    // between. The two bullet layers each change on every successive hit.
    static int draw(unsigned& state,unsigned group,unsigned choices) {
        const unsigned bits=4*group;
        const unsigned prior=(state>>bits)&15U;
        const unsigned seed=((state>>20)*109U+729U)&4095U;
        const unsigned steps[8]={1,2,4,7,8,11,13,14};
        const unsigned step=choices==3 ? 1U+(seed>>11) : steps[seed>>9];
        const unsigned next=prior ? (prior-1+step)%choices : 0;
        state=(seed<<20)|(state&0xfffffU&~(15U<<bits))|((next+1)<<bits);
        return int(next);
    }

    bool readBank(const std::filesystem::path& path) {
        std::ifstream file(path,std::ios::binary);
        char magic[4]{};
        std::uint32_t rate=0,size=0;
        if(!read(file,magic)||!std::equal(magic,magic+4,"ASI1")||
           !read(file,rate)||rate!=FlightAudio::sampleRate||!read(file,size)||size!=count)
            return false;
        std::array<Stereo,count> loaded;
        for(int i=0;i<count;++i){
            std::uint32_t id=0,frames=0,digest=0;
            const unsigned ms=i==0?140U:i<16?165U:i<25?178U:i==25?298U:532U;
            if(!read(file,id)||id!=unsigned(i)||!read(file,frames)||frames!=48*ms||
               !read(file,digest))return false;
            std::vector<std::int16_t> pcm(2*frames);
            if(!file.read(reinterpret_cast<char*>(pcm.data()),std::streamsize(frames)*4))
                return false;
            std::uint32_t hash=2166136261U;
            // Check the entire PCM payload before installing it on the mixer.
            for(auto word:pcm){
                auto bits=std::uint16_t(word);
                hash=(hash^(bits&255U))*16777619U;
                hash=(hash^(bits>>8))*16777619U;
            }
            if(hash!=digest)return false;
            auto& out=loaded[i];out.resize(frames);
            for(std::size_t j=0;j<frames;++j)
                out[j]={pcm[2*j]/32768.f,pcm[2*j+1]/32768.f};
        }
        if(file.peek()!=std::char_traits<char>::eof())return false;
        waves=std::move(loaded);
        return true;
    }
};

} // namespace impact
