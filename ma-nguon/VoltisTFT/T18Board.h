#pragma once
#include "t18.hpp"
#include "trained.hpp"
#include <new>
// One acquisition task, one causal state. Read the *raw* sequence, exactly as in rawparse.py.
// Neither the power-meter gain nor the display fields feed classification.
namespace t18_live {
struct Session {
    voltis18::Monitor mon;
    voltis18::Work scratch;
    voltis18::Sample input[voltis18::N];
    uint32_t frames;
    Session():mon(voltis18::trained),frames(0){}
    template<class Burst>
    bool push(const Burst* s, size_t count, voltis18::Decision& out) {
        if(!s || count!=voltis18::N)return false;
        for(int i=0;i<voltis18::N;++i){
            if(s[i].status || s[i].slot!=i)return false;
            int64_t err=int64_t(uint32_t(s[i].tUs-s[0].tUs))-500LL*i;
            if(err < -32768LL || err > 32767LL)return false;
            input[i]={int16_t(err),int16_t(s[i].codes[0]),int16_t(s[i].codes[1])};
        }
        const bool ok=mon.push(input,count,scratch,out);
        if(ok && !out.duplicate)++frames;
        return ok;
    }
    void bindPowers(void* p){scratch.bindPowers(p);}
    void reset(){mon.reset();frames=0;}
};
}
