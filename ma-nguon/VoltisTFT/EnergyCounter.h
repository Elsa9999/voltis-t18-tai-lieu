#pragma once
#include <cstdint>
#include <cmath>
// Single writer (acquisition loop), snapshot copied by value into the existing mailbox.
// Scope: positive power, RAM for this boot, automatic measurement only. Not a billing register.
namespace voltis_trial {
struct Total {double wh=0; uint64_t covered_us=0,gaps=0,pairs=0;};
struct Counter {
    Total total{};
    bool anchored=false;
    uint64_t last_us=0,last_seq=0;
    double last_w=0;
    static constexpr uint64_t max_dt=15000000ULL;
    void cut(){if(anchored)++total.gaps;anchored=false;}
    Total add(uint64_t seq,uint64_t end_us,double watts,bool good){
        // A repeated/out-of-order snapshot cannot increment the counter or replace its anchor.
        if(!seq||seq<=last_seq)return total;
        if(seq!=last_seq+1)cut();
        last_seq=seq;
        if(!good||!std::isfinite(watts)||watts<0||end_us==0||end_us<=last_us){
            cut();return total;
        }
        const uint64_t dt=end_us-last_us;
        if(anchored&&dt>max_dt)cut();
        if(anchored) {
            total.wh+=(last_w+watts)*(double(dt)/7200000000.);
            total.covered_us+=dt;
            ++total.pairs;
        }
        last_w=watts;last_us=end_us;anchored=true;
        return total;
    }
};
}
