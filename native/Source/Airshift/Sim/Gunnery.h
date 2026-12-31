// Airshift · active voices are per simulation. The decoded PCM is shared and immutable.
#pragma once
#include "Ordnance.h"
#include <array>

namespace air {
struct AlertListener;
namespace gunnery {
struct Bank;
struct Mix {
    void tick(const Ordnance&,Vec3 listener,const AlertListener&);
    void frame(const Bank&,double& left,double& right,double level);
private:
    enum class State { Idle, Blast };
    struct Voice {
        State state=State::Idle;
        bool local=false;
        int age=0,startPick=0;
        Vec3 pos{};
        double distance=0.;
        struct Gain {
            double left=0.,right=0.,filter=1.;
        } gain,target;
        double lowL=0.,lowR=0.;
    };
    std::array<Voice,12> voices{};
    std::array<int,12> active{};
    int count=0;
    unsigned seed=0xa1ac4e1u;
    int blastIndex=-1;
    int draw(int& previous,int options);
    Voice& take();
};
}
}
