#pragma once
#include <cmath>
#include <cstdint>

// One decision per completed burst, after T18 and before both consumers.
// The ADC/calibration record remains raw. Never learn a zero from an unknown load.
namespace no_load_meter {
constexpr float noiseA=.050f, noiseW=.25f;
constexpr float checkW=.20f, edgeA=.060f, edgeW=.35f;
constexpr uint64_t maxAdjacentUs=3000000ULL; // automatic 2 s stream only
enum Decision : uint8_t { Pass=0, Floor=1, Transient=2, WeakLoad=3 };
struct Audit {
  float rawA=0,rawW=0;
  Decision decision=Pass;
};
template<class Sample>
inline bool eligible(const Sample& s) {
  return s.currentOK && s.electricalOK && s.aiOK && s.accepted==15u &&
         s.on==0u && std::isfinite(s.currentA) && std::isfinite(s.watts) &&
         s.currentA>=0.f;
}
template<class Sample>
inline bool withinNoise(const Sample& s) {
  return s.currentOK && s.electricalOK && s.currentA>=0.f && s.currentA<=noiseA &&
         std::fabs(s.watts)<=noiseW;
}
template<class Sample>
inline void apply(Sample& s) {
  s.noLoad=true;
  s.currentA=s.watts=s.apparentVA=s.powerFactor=0.f;
  s.pfOK=false;
}
struct Filter {
  uint64_t lastIdleUs=0;
  void cut() {lastIdleUs=0;}
  // first() uses the same calibrated estimator on samples 0..1999.
  // Its value is evidence only. Never average it into the measured output.
  template<class Sample,class First>
  void finalize(Sample& s,uint64_t endUs,bool automatic,First first) {
    s.zeroAudit={s.currentA,s.watts,Pass};
    s.noLoad=false;
    const bool afterIdle=automatic && lastIdleUs && endUs>lastIdleUs &&
                         endUs-lastIdleUs<=maxAdjacentUs;
    cut();
    if(!eligible(s))return;
    const bool inside=withinNoise(s);
    if(inside) {
      // Preserve even a weak import inside the old deadband when present
      // in both seconds. If the second measurement fails, fail open.
      if(s.watts>=checkW) {
        const auto a=first();
        if(!a.ok || !std::isfinite(a.P) || a.P>=double(checkW)){
          s.zeroAudit.decision=WeakLoad;
          return;
        }
      }
      s.zeroAudit.decision=Floor;
      apply(s);
      if(automatic)lastIdleUs=endUs;
      return;
    }
    // Never raise the steady floor. Suppress only ONE marginal excursion
    // after an idle frame with a quiet first second. A repeated excursion
    // passes even if the first half keeps dropping back to the floor.
    if(!afterIdle || s.currentA>edgeA || std::fabs(s.watts)>edgeW)return;
    const auto a=first();
    if(a.ok && a.I>=0. && a.I<=double(noiseA) && std::fabs(a.P)<double(checkW)){
      s.zeroAudit.decision=Transient;
      apply(s);
    }
  }
};
}
