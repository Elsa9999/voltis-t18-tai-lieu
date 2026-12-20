// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   R7Capture.h
// Điều phối thu dữ liệu của nhánh kiểm thử R7. Kiểm tra nơi gọi trước khi dùng mốc thời gian của nhánh này cho chương trình chính.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once

#include <Arduino.h>
#include <cmath>
#include "SignalPolarity.h"

// Phase-grid export for the R7 companion. Runs after acquisition and R6 inference.
namespace r7_capture {
constexpr size_t kSamples = 4000;
constexpr size_t kBins = 64;

// Tính độ lớn từ các thành phần bình phương. Kiểm tra số hữu hạn.
template<class Samples>
bool phaseWave(const Samples* samples, double rmsAmps, float (&wave)[kBins]) {
  if (!std::isfinite(rmsAmps) || rmsAmps < 0) return false;
  double volts = 0, amps = 0, ampsSquared = 0;
  for (size_t i = 0; i < kSamples; ++i) {
    const double code = samples[i].codes[1];
    volts += samples[i].codes[0];
    amps += code;
    ampsSquared += code * code;
  }
  volts /= kSamples;
  amps /= kSamples;
  const double variance = ampsSquared / kSamples - amps * amps;
  if (variance <= 0) return false;

  double last = -1;
  unsigned used = 0;
  size_t sampleIndex = 0;
  for (size_t i = 1; i < kSamples; ++i) {
    const double a = samples[i - 1].codes[0] - volts;
    const double b = samples[i].codes[0] - volts;
    if (a >= 0 || b < 0) continue;
    const double cross = samples[i - 1].tUs - a * (samples[i].tUs - samples[i - 1].tUs) / (b - a);
    const double period = cross - last;
    if (last >= 0 && period >= 18000 && period <= 22000) {
      for (size_t j = 0; j < kBins; ++j) {
        const double time = last + period * j / kBins;
        while (sampleIndex + 1 < i && samples[sampleIndex + 1].tUs < time) ++sampleIndex;
        const auto& left = samples[sampleIndex];
        const auto& right = samples[sampleIndex + 1];
        const double mix = (time - left.tUs) / (right.tUs - left.tUs);
        wave[j] += left.codes[1] - amps + mix * (right.codes[1] - left.codes[1]);
      }
      ++used;
    }
    last = cross;
  }
  if (used < 80) return false;
  const double gain = signal_polarity::kCurrent * rmsAmps / (used * std::sqrt(variance));
  for (auto& value : wave) value *= gain;
  return true;
}

// Đọc mốc thời gian trên bo. Gửi dữ liệu qua cổng nối tiếp.
template<class Samples, class Meter>
void emit(const Samples* samples, size_t count, unsigned valid, unsigned clipped,
          const Meter& meter, const char* profile) {
  if (count != kSamples || valid != kSamples || clipped || !meter.electricalOK || !meter.currentOK) {
    Serial.println("R7_FRAME_REJECTED");
    return;
  }
  float wave[kBins]{};
  if (!phaseWave(samples, meter.currentA, wave)) {
    Serial.println("R7_FRAME_REJECTED");
    return;
  }
  Serial.printf("R7_FRAME {\"schema\":1,\"ms\":%lu,\"profile\":\"%s\",\"v\":%.5f,\"w\":%.5f,\"mask\":%u,\"accepted\":%u,\"wave\":[",
      static_cast<unsigned long>(millis()), profile, double(meter.voltageV), double(meter.watts),
      unsigned(meter.on & 15u), unsigned(meter.accepted & 15u));
  for (size_t j = 0; j < kBins; ++j) {
    if (j != 0) Serial.print(',');
    Serial.print(wave[j], 7);
  }
  Serial.println("]}");
}
}
