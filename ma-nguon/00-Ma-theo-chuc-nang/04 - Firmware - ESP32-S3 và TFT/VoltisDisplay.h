// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   VoltisDisplay.h
// Chuyển mã trạng thái sang các trường hiển thị. Giữ đúng thứ tự thiết bị để TFT và dữ liệu gửi đi không đổi nhãn.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include "Voltis.h"
namespace voltis {
// Keep the three representations in sync: four-digit code, SCADA fields and bitmask.
// The four state bits always describe the same burst. No partial carry-forward.
template<class DisplaySample>
inline bool publish(DisplaySample &s, const Prediction &a, bool complete) {
    const bool show=complete && s.currentOK && s.electricalOK && a.available();
    s.aiOK=show;
    s.boardModel=show;
    s.accepted=show?15u:0u;
    s.on=0u;
    s.inferredFanSpeed=-1;
    s.inferredDryerMode=-1;
    if(!show){
        if(!complete)s.error="INCOMPLETE_ADC";
        else if(!s.currentOK || !s.electricalOK)s.error="METER_NOT_READY";
        else s.error="VOLTIS_REVIEW";
        return false;
    }
    const int y=a.shown;
    const int f=y/28,l=y/14%2,t=y/7%2,d=y%7;
    s.on=unsigned((f>0)|(l<<1)|(t<<2)|((d>0)<<3));
    s.inferredFanSpeed=f;
    s.inferredDryerMode=d;
    s.error="";
    return true;
}
} // namespace voltis
