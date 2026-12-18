#pragma once
// Installation polarity, independent of positive gain/phase calibration.
// Raw ADC buffers/CSV and the stored touch map are never modified.
namespace signal_polarity {
constexpr int kCurrent = -1;
constexpr const char* kId = "c06-current-negative-20261027-01";
static_assert(kCurrent==1 || kCurrent==-1,"Current polarity must be +1 or -1");
}
