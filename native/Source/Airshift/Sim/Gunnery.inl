// Included by FlightAudio.cpp in namespace air. No runtime Wwise dependency.
// ASG1 is backwards compatible. Only the vehicle explosion tracks are active.
namespace gunnery {
constexpr int rate=FlightAudio::sampleRate;
using Pair=std::array<std::int16_t,2>;
static_assert(sizeof(Pair)==4&&rate==48000);
struct Bank {
    static constexpr int slots=45;
    bool ready=false;
    std::array<std::vector<Pair>,slots> clips;
    void load(const std::filesystem::path& path){
        if(readBank(path)){ready=true;return;}
        for(auto& words:clips)std::vector<Pair>().swap(words);
        ready=false;
    }
    bool readBank(const std::filesystem::path& path){
        std::ifstream f(path,std::ios::binary);
        char type[4]{};
        std::uint32_t hz=0,total=0,bytes=0,expected=0;
        if(!sound::read(f,type)||!std::equal(type,type+4,"ASG1")||!sound::read(f,hz)||hz!=rate||
           !sound::read(f,total)||total!=slots||!sound::read(f,bytes)||bytes>40u*1024u*1024u||
           !sound::read(f,expected))return false;
        // The versioned schema fixes all durations, including the 16 ms
        // overlap removed from the loop beds. Reject swaps and truncation.
        std::uint32_t hash=2166136261u;
        auto consume=[&](void* dst,std::uint32_t size){
            if(size>bytes||!f.read(static_cast<char*>(dst),size))return false;
            const auto* data=static_cast<unsigned char*>(dst);
            for(std::uint32_t n=0;n<size;++n)hash=(hash^data[n])*16777619u;
            bytes-=size;
            return true;
        };
        for(std::uint32_t i=0;i<total;++i){
            const auto frames=i<9?32640u:i<11?575232u:i==11?455232u:
                              i<15?158400u:i<21?115200u:i<39?180000u:230400u;
            std::uint32_t id=0,n=0;
            if(!consume(&id,4)||!consume(&n,4)||id!=i||n!=frames)return false;
            if(i<39){
                // Verify the whole bank without retaining unused automatic gun beds.
                std::array<char,16384> scratch;
                for(auto left=n*4;left;){
                    auto chunk=std::min(left,std::uint32_t(scratch.size()));
                    if(!consume(scratch.data(),chunk))return false;
                    left-=chunk;
                }
                continue;
            }
            clips[i].resize(n);
            if(!consume(clips[i].data(),n*4))return false;
        }
        return !bytes&&expected==hash&&f.peek()==std::char_traits<char>::eof();
    }
};

int Mix::draw(int& previous,int options){
    // Separate stream from simulation dispersion and from UI confirmation.
    seed=seed*1664525u+1013904223u;
    const int n=static_cast<int>((seed>>8)%static_cast<unsigned>(options-(previous>=0)));
    previous=n+(previous>=0&&n>=previous);
    return previous;
}
Mix::Voice& Mix::take(){
    Voice* best=&voices.front();
    for(auto& v:voices){
        if(v.state==State::Idle){best=&v;break;}
        if(v.age>best->age)best=&v;
    }
    *best=Voice{};
    return *best;
}
void Mix::tick(const Ordnance& ord,Vec3 listener,const AlertListener& ear){
    for(const auto& e:ord.events){
        if((e.kind==EventKind::Kill&&!e.enemy)||e.kind==EventKind::Death){
            // Physical world effect only. UI-only notifications carry no
            // projectile and must not explode. Crashes are real contacts.
            if(e.victim>Unit::Hauler||(e.id<=0&&!(e.weapon==Weapon::Crash&&e.amount>0.)))continue;
            auto& v=take();
            v.state=State::Blast;
            v.startPick=39+draw(blastIndex,6);
            v.local=e.kind==EventKind::Death;
            v.pos=e.pos;
        }
    }
    count=0;
    for(int slot=0;slot<static_cast<int>(voices.size());++slot){
        auto& v=voices[slot];
        if(v.state==State::Idle)continue;
        const Vec3 delta=v.pos-listener;
        v.distance=v.local?0.:delta.length();
        if(!std::isfinite(v.distance)){v.state=State::Idle;continue;}
        const double d=v.distance;
        const double pan=v.local?0.:ear.pan(delta);
        auto& a=v.target;
        const double level=(v.local?.76:.68)*(1.-smooth(1150.,1550.,d))/(1.+.0025*d);
        a.left=level*std::sqrt(1.-pan);
        a.right=level*std::sqrt(1.+pan);
        a.filter=v.local?1.:.86/(1.+.004*d);
        if(v.age==0)v.gain=a;
        active[count++]=slot;
    }
}
void Mix::frame(const Bank& bank,double& left,double& right,double level){
    for(int k=0;k<count;++k){
        auto& v=voices[active[k]];
        if(v.state==State::Idle)continue;
        auto& g=v.gain;
        auto& a=v.target;
        const auto ease=[](double& current,double wanted){current+=.002*(wanted-current);};
        ease(g.left,a.left);ease(g.right,a.right);ease(g.filter,a.filter);
        const auto& pcm=bank.clips[v.startPick];
        const double l=pcm[v.age][0],r=pcm[v.age][1];
        if(v.age+1>=static_cast<int>(pcm.size()))v.state=State::Idle;
        // Distant stereo recordings shrink into positional point sources.
        const double mid=(l+r)*.5;
        const double side=(l-r)*(v.local?.5:.095);
        v.lowL+=g.filter*(mid+side-v.lowL);
        v.lowR+=g.filter*(mid-side-v.lowR);
        const double gain=level/32768.;
        left+=gain*g.left*v.lowL;
        right+=gain*g.right*v.lowR;
        ++v.age;
    }
}
} // namespace gunnery
