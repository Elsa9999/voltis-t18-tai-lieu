// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   PilotRate.h
// Giảm số gói khi tải ổn định để tiết kiệm kênh truyền. Nhịp này độc lập với nhịp đo và nhịp làm mới TFT.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <cstdint>
// Never throttle ADC, TFT or USB. Keep the latest pending MQTT snapshot.
// Publish the first state and every change of acceptance, alarm, level, or domain.
// Renew an unchanged state after 10 s. Check elapsed times modulo 2^32.
namespace nilmnet_policy {
// Các thao tác của PilotRate gồm key, uint32_t, ready, pushed.
struct PilotRate {
    bool sent=false;
    uint32_t code=0;
    uint32_t at=0;
    // Gửi lại sau 10.000 ms khi trạng thái giữ nguyên. Đây là mốc xét gửi gói mới, không phải thời gian chờ của ADC.
    static constexpr uint32_t period=10000;
    static constexpr uint32_t health=60000;
    // Gộp cờ bật, cờ chấp nhận, nấc quạt, chế độ sấy và tình trạng lỗi thành một khóa. Không dùng từng số lẻ của giá trị W vì nhiễu sẽ làm phát gói liên tục.
    template<class T> static uint32_t key(const T& x){
        return uint32_t(x.on & 15u) | uint32_t((x.accepted & 15u)<<4)
            | uint32_t((x.pilotFan+1)&3)<<8 | uint32_t((x.pilotDryer+1)&7)<<10
            | uint32_t(x.pilotRed)<<13 | uint32_t(x.pilotAmber)<<14 | uint32_t(x.pilotDomain)<<15
            | uint32_t(x.pilotValid)<<16 | uint32_t(x.pilotCaution)<<17 | uint32_t(x.meter_ok)<<18
            | uint32_t(x.ai_ok)<<19 | uint32_t(x.valid!=4000||x.clipped||x.warmup_errors||x.skipped)<<20;
    }
    // Lượt đầu hoặc thay đổi khóa được ưu tiên ngay. Nếu không có thay đổi, so thời gian đã qua từ lần đẩy trước.
    template<class T> bool ready(const T& x,uint32_t now)const {
        return !sent||key(x)!=code||uint32_t(now-at)>=period;
    }
    template<class T> void pushed(const T& x,uint32_t now){
        sent=true;code=key(x);at=now;
    }
};
}
