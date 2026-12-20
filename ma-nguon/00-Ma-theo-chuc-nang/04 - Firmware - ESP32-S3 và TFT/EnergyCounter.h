// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   EnergyCounter.h
// Cộng công suất tác dụng theo thời gian bằng quy tắc hình thang. Mỗi lần khởi động có bộ đếm riêng nên phải ghép theo mã phiên.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <cstdint>
#include <cmath>
// Single writer (acquisition loop), snapshot copied by value into the existing mailbox.
// Scope: positive power, RAM for this boot, automatic measurement only. Not a billing register.
namespace voltis_trial {
// Các thành phần của Total dùng chung trạng thái khai báo trong khối này.
struct Total {double wh=0; uint64_t covered_us=0,gaps=0,pairs=0;};
// Các thao tác của Counter gồm cut, add.
struct Counter {
    Total total{};
    bool anchored=false;
    uint64_t last_us=0,last_seq=0;
    double last_w=0;
    // Chỉ tích phân giữa hai lần tự đo hợp lệ trong cùng phiên. Mất một lượt hoặc thời gian đi lùi thì bỏ mốc cũ.
    static constexpr uint64_t max_dt=15000000ULL;
    void cut(){if(anchored)++total.gaps;anchored=false;}
    Total add(uint64_t seq,uint64_t end_us,double watts,bool good){
        // Bộ đếm nằm trên bo nên số thứ tự MQTT có thể nhảy do giảm tần suất gửi mà năng lượng vẫn được giữ.
        // A repeated/out-of-order snapshot cannot increment the counter or replace its anchor.
        if(!seq||seq<=last_seq)return total;
        if(seq!=last_seq+1)cut();
        last_seq=seq;
        if(!good||!std::isfinite(watts)||watts<0||end_us==0||end_us<=last_us){
            cut();return total;
        // Quy tắc hình thang nhân công suất trung bình hai đầu với thời gian tính bằng giờ. Hệ số 7,2 tỷ gộp phép chia 2 và đổi µs sang giờ.
        }
        const uint64_t dt=end_us-last_us;
        if(anchored&&dt>max_dt)cut();
        // Chỉ tích phân khi đã có mốc hợp lệ. Lượt đầu sau khoảng mất dữ liệu chỉ đặt mốc, không truy thu công suất của khoảng chưa biết.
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
