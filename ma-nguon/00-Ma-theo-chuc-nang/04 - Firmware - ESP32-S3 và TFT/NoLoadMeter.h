// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   NoLoadMeter.h
// Xét nền sau khi nhận dạng, trước khi công bố số điện. Dòng hiệu dụng từ nhiễu vẫn có thể dương dù đã rút tải.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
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
// Giữ dòng thô (A), công suất thô (W) và mã quyết định để đối chiếu kết quả trước và sau lọc.
struct Audit {
  float rawA=0,rawW=0;
  Decision decision=Pass;
};
template<class Sample>
// Chỉ xét đưa về 0 khi cả bốn trạng thái đều được chấp nhận và cùng tắt. Một kết quả bị ẩn không có nghĩa là không tải.
inline bool eligible(const Sample& s) {
  return s.currentOK && s.electricalOK && s.aiOK && s.accepted==15u &&
         s.on==0u && std::isfinite(s.currentA) && std::isfinite(s.watts) &&
         s.currentA>=0.f;
}
template<class Sample>
// Phải đồng thời nằm dưới ngưỡng dòng và trị tuyệt đối công suất. Dòng RMS có thể còn dương do nhiễu dù công suất rất gần 0.
inline bool withinNoise(const Sample& s) {
  return s.currentOK && s.electricalOK && s.currentA>=0.f && s.currentA<=noiseA &&
         std::fabs(s.watts)<=noiseW;
}
template<class Sample>
// Dùng chung một quyết định cho I, W và VA. Khi VA bằng 0, PF không xác định nên hạ cờ pfOK.
inline void apply(Sample& s) {
  s.noLoad=true;
  s.currentA=s.watts=s.apparentVA=s.powerFactor=0.f;
  s.pfOK=false;
}
// Các thao tác của Filter gồm cut, finalize.
struct Filter {
  uint64_t lastIdleUs=0;
  // Xóa mốc vừa không tải. Khoảng ngắt hoặc lượt không đủ điều kiện không được làm căn cứ cho lần lọc kế tiếp.
  void cut() {lastIdleUs=0;}
  // first() uses the same calibrated estimator on samples 0..1999.
  // Its value is evidence only. Never average it into the measured output.
  template<class Sample,class First>
  void finalize(Sample& s,uint64_t endUs,bool automatic,First first) {
    // Chụp lại số đo trước lọc để có thể truy vết. Không can thiệp mẫu ADC đầu vào của T18.
    s.zeroAudit={s.currentA,s.watts,Pass};
    s.noLoad=false;
    // Chỉ chấp nhận bằng chứng từ một lượt không tải vừa qua ở chế độ tự đo. Không nối khoảng nghỉ giữa hai lần bấm đo thủ công.
    const bool afterIdle=automatic && lastIdleUs && endUs>lastIdleUs &&
                         endUs-lastIdleUs<=maxAdjacentUs;
    cut();
    if(!eligible(s))return;
    const bool inside=withinNoise(s);
    if(inside) {
      // Preserve even a weak import inside the old deadband when present
      // in both seconds. If the second measurement fails, fail open.
      // Nếu công suất sát ngưỡng, kiểm tra thêm nửa đầu. Nếu nửa đầu cũng có công suất hoặc không kiểm tra được, giữ giá trị để tránh xóa tải yếu.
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
    // Chỉ bỏ một lần nhô nhẹ ngay sau trạng thái nền. Nếu lặp lại thì giữ số đo để một tải nhỏ thật không bị loại liên tục.
    if(!afterIdle || s.currentA>edgeA || std::fabs(s.watts)>edgeW)return;
    const auto a=first();
    if(a.ok && a.I>=0. && a.I<=double(noiseA) && std::fabs(a.P)<double(checkW)){
      s.zeroAudit.decision=Transient;
      apply(s);
    }
  }
};
}
