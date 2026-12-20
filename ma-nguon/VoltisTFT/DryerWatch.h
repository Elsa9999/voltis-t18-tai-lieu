#pragma once
#include <cstdint>

// Duration of accepted dryer-ON readings. Not an estimate of temperature.
// No allocation, wall clock, Wi-Fi or network task needed. All times are
// monotonic capture-end timestamps in microseconds on a single boot.
namespace voltis_dryer {
struct Reading {
    uint32_t session=0;
    uint32_t seconds=0;
    bool known=false,quick=false,cool=false;
    uint8_t level() const {
        return !known||!session||cool?0:quick?(seconds>=45?3:seconds>=30?2:seconds>=15?1:0):seconds>=900?3:seconds>=600?2:seconds>=300?1:0;
    }
};
// One run only, volatile and explicitly armed. Keep the real elapsed time.
struct Trial {
    bool armed=false;
    uint32_t since=0,id=0;
    void clear(){armed=false;id=0;}
    void arm(uint32_t now){since=now;armed=true;id=0;}
    void apply(Reading& d,uint32_t now,bool automatic){
        if(!automatic || (armed && uint32_t(now-since)>120000u))clear();
        if(!d.known)return;
        if(id && (id!=d.session || d.seconds>=90))clear();
        if(armed && d.session){id=d.session;armed=false;}
        d.quick=id && id==d.session;
    }
};
class RunTimer {
    static constexpr uint64_t maxGap=15000000ULL;
    uint64_t lastOn=0, lastSample=0, sum=0;
    bool chain=false;
    unsigned stopped=0;
    uint32_t serial=0;
    Reading reading{};
public:
    void cut(){
        lastOn=lastSample=sum=0;
        stopped=0;chain=false;reading=Reading{};
    }
    Reading add(uint64_t endUs, bool automatic, bool valid, int mode){
        if(!automatic || !endUs){cut();return {};}
        if(lastSample && endUs<=lastSample)return {}; // duplicate / stale
        if(lastOn && endUs-lastOn>maxGap)cut();
        lastSample=endUs;
        if(!valid || mode<0 || mode>6){
            chain=false;stopped=0;
            return {}; // no extrapolation over an uncertain result
        }
        if(!mode){
            chain=false;
            if(lastOn && ++stopped<2)return {}; // ignore one isolated OFF
            cut();lastSample=endUs;reading.known=true;
            return reading;
        }
        if(!lastOn){
            if(++serial==0)++serial;
            reading.session=serial;
        }else if(chain)sum+=endUs-lastOn;
        lastOn=endUs;stopped=0;chain=true;reading.known=true;
        reading.seconds=static_cast<uint32_t>(sum/1000000ULL);
        return reading;
    }
};

// Keep trial elapsed time independent of the continuous heating interval.
// A valid cool reading ends heat immediately without turning the dryer OFF.
class Timer {
    RunTimer all,heat;
public:
    void cut(){all.cut();heat.cut();}
    Reading add(uint64_t endUs,bool automatic,bool valid,int mode,Trial& trial,uint32_t now){
        Reading run=all.add(endUs,automatic,valid,mode);
        const bool cool=run.known&&(mode==1||mode==2);
        Reading warm{};
        if(cool)heat.cut();
        else warm=heat.add(endUs,automatic,valid,mode);
        trial.apply(run,now,automatic);
        if(!run.known||!run.session||run.quick)return run;
        if(cool){run.seconds=0;run.cool=true;return run;}
        return warm;
    }
};
}
