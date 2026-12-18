#pragma once
#include <cstdint>
#include <cstddef>

namespace adc_health {
// Mirror CurrentMeter, without fitting or replacing missing samples.
// A retry is a new acquisition. Never splice slots from two windows.
constexpr unsigned expected=4000;
constexpr unsigned maxRetries=2;
struct Window {
    uint32_t dtMin=0,dtMax=0,badIntervals=0,firstBad=expected;
    unsigned missing=0;
    bool frameError=false;
    template<class Row>
    void inspect(const Row* a,unsigned count,unsigned valid,unsigned skipped,unsigned warmup){
        *this=Window{};
        missing=skipped;
        frameError=!a || count>expected || warmup!=0 || valid!=count;
        if(!a||count>expected)return;
        for(unsigned i=0;i<count;i++){
            if(a[i].status!=0||a[i].slot>=expected)frameError=true;
            if(i==0)continue;
            if(a[i].slot<=a[i-1].slot)frameError=true;
            uint32_t dt=a[i].tUs-a[i-1].tUs;
            if(i==1 || dt<dtMin)dtMin=dt;
            if(dt>dtMax)dtMax=dt;
            if(dt<450u || dt>550u){
                if(!badIntervals)firstBad=a[i].slot;
                ++badIntervals;
            }
        }
    }
    bool retry(unsigned round,bool frontPanel,bool labeled,bool stop,bool usbWaiting)const{
        return frontPanel && !labeled && !stop && !usbWaiting && round<maxRetries &&
               !frameError && (badIntervals!=0 || missing!=0);
    }
};
}
