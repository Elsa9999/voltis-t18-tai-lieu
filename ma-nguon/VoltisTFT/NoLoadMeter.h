#pragma once
#include <cmath>

namespace no_load_meter {
template<class Sample>
bool withinNoise(const Sample& sample) {
  // Envelope from confirmed empty-branch captures on the R6 100 × 100 board.
  return sample.currentOK && sample.electricalOK &&
         sample.currentA >= 0.f && sample.currentA <= .05f &&
         std::fabs(sample.watts) <= .25f;
}

template<class Sample>
void apply(Sample& sample) {
  sample.noLoad = true;
  sample.currentA = sample.watts = sample.apparentVA = sample.powerFactor = 0.f;
  sample.pfOK = false;
}

template<class Sample>
void finalize(Sample& sample) {
  if (sample.aiOK && sample.accepted == 15u && sample.on == 0u && withinNoise(sample))
    apply(sample);
}
}
