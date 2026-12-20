// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   CurrentMeter.h
// Kiểm tra riêng chất lượng kênh dòng và biên độ hiệu dụng. Khi đối chiếu số A hiển thị ở bản mới, tra phép đổi đơn vị trong PowerMeter.h.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

// Signal quality and RMS volts only. Amperes are computed only by PowerMeter.
// No heap allocation, no zero suppression and no change to raw ADC samples.
namespace current_meter {
// Giữ 4.000 mẫu để kiểm tra lượt. Mốc 2.000 đánh dấu điểm bắt đầu một giây cuối dùng cho giá trị hiệu dụng.
constexpr std::size_t kCaptureSamples = 4000;
constexpr std::size_t kWindowStart = 2000;
constexpr double kVoltsPerCount = 5.0 / 32768.0;
constexpr const char* kAlgorithmId = "diagnostic-raw-volts-last1s-v2";

struct Result {
  bool ok = false;
  const char* error = "NOT_COMPUTED";
  double rmsInputV = 0.0;
  double meanV = 0.0;
  double driftVPerSecond = 0.0;
};

// Tính độ lớn từ các thành phần bình phương. Kiểm tra số hữu hạn.
template <typename Sample>
Result measure(const Sample* samples, std::size_t count, std::size_t valid,
               std::size_t skipped, std::size_t warmupErrors) {
  Result out;
  if (count != kCaptureSamples || valid != count || skipped || warmupErrors) {
    out.error = "INCOMPLETE_CAPTURE";
    return out;
  }
  double fullMean = 0.0;
  for (std::size_t n = 0; n < count; ++n) {
    const Sample& s = samples[n];
    if (s.slot != n || s.status != 0) {
      out.error = "INVALID_FRAME";
      return out;
    }
    if (n) {
      if (s.tUs <= samples[n-1].tUs || s.tUs - samples[n-1].tUs < 450 ||
          s.tUs - samples[n-1].tUs > 550) {
        out.error = "INVALID_TIMING";
        return out;
      }
    }
    for (std::size_t ch = 0; ch < 2; ++ch) {
      if (s.codes[ch] == -32768 || s.codes[ch] == 32767) {
        out.error = "ADC_FULLSCALE";
        return out;
      }
    }
    fullMean += static_cast<double>(s.codes[1]) * kVoltsPerCount;
  }
  fullMean /= static_cast<double>(count);
  if (!(fullMean > 1.5 && fullMean < 3.5)) {
    out.error = "V2_BIAS_OUTSIDE_PROFILE";
    return out;
  }
  const double actualRate = 3999e6 / (samples[count-1].tUs - samples[0].tUs);
  if (std::fabs(actualRate / 2000.0 - 1.0) > 0.01) {
    out.error = "INVALID_RATE";
    return out;
  }
  // Điện áp phân cực có thể lớn hơn tín hiệu AC khi tải nhỏ. Trừ nền trước khi bình phương để không cộng thành phần DC vào kết quả.
  constexpr double windowSize = static_cast<double>(kCaptureSamples-kWindowStart);
  double meanTime = 0.0;
  double meanV = 0.0;
  for (std::size_t n = kWindowStart; n < count; ++n) {
    meanTime += static_cast<double>(samples[n].tUs) * 1e-6;
    meanV += static_cast<double>(samples[n].codes[1]) * kVoltsPerCount;
  }
  meanTime /= windowSize;
  meanV /= windowSize;
  double timeVariance = 0.0;
  double covariance = 0.0;
  for (std::size_t n = kWindowStart; n < count; ++n) {
    const double ramp = static_cast<double>(samples[n].tUs) * 1e-6 - meanTime;
    const double centered = static_cast<double>(samples[n].codes[1]) * kVoltsPerCount - meanV;
    timeVariance += ramp * ramp;
    covariance += ramp * centered;
  }
  const double slope = covariance / timeVariance;
  double squared = 0.0;
  for (std::size_t n = kWindowStart; n < count; ++n) {
    const double ramp = static_cast<double>(samples[n].tUs) * 1e-6 - meanTime;
    const double residual = static_cast<double>(samples[n].codes[1]) * kVoltsPerCount - meanV - slope * ramp;
    squared += residual * residual;
  }
  out.meanV = meanV;
  out.driftVPerSecond = slope;
  out.rmsInputV = std::sqrt(squared / windowSize);
  if (!std::isfinite(out.rmsInputV)) {
    out.error = "NONFINITE_RESULT";
    return out;
  }
  out.ok = true;
  out.error = "OK";
  return out;
}
} // namespace current_meter
