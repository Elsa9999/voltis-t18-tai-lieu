// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   AcquisitionHealth.h
// Xét chất lượng thu trước khi dùng dữ liệu. Khi cần đo lại phải lấy cửa sổ mới, nội suy lấp mẫu mất sẽ tạo ra phổ không có trong tín hiệu gốc.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <cstdint>
#include <cstddef>

namespace adc_health {
// Mirror CurrentMeter, without fitting or replacing missing samples.
// A retry is a new acquisition. Never splice slots from two windows.
// Một lượt đủ 4.000 mẫu mới giữ đúng cửa sổ 2 giây. Giới hạn số lần thử tránh chạy mãi khi lỗi phần cứng kéo dài.
constexpr unsigned expected=4000;
constexpr unsigned maxRetries=2;
struct Window {
    uint32_t dtMin=0,dtMax=0,badIntervals=0,firstBad=expected;
    unsigned missing=0;
    bool frameError=false;
    // Đọc cả vị trí và trạng thái từng mẫu, vì chỉ đếm số phần tử không phát hiện được mẫu mất thay bằng mẫu lặp.
    template<class Row>
    void inspect(const Row* a,unsigned count,unsigned valid,unsigned skipped,unsigned warmup){
        *this=Window{};
        missing=skipped;
        frameError=!a || count>expected || warmup!=0 || valid!=count;
        if(!a||count>expected)return;
        for(unsigned i=0;i<count;i++){
            if(a[i].status!=0||a[i].slot>=expected)frameError=true;
            if(i==0)continue;
            if(a[i].slot<=a[i-1].slot)frameError=true;
            uint32_t dt=a[i].tUs-a[i-1].tUs;
            if(i==1 || dt<dtMin)dtMin=dt;
            if(dt>dtMax)dtMax=dt;
            if(dt<450u || dt>550u){
                if(!badIntervals)firstBad=a[i].slot;
                ++badIntervals;
            }
        }
    }
    // Xét yêu cầu dừng và lượt đã gắn nhãn trước khi thu lại. Thu lại không đúng lúc có thể gán nhãn cũ cho một tổ hợp vừa thay đổi.
    bool retry(unsigned round,bool frontPanel,bool labeled,bool stop,bool usbWaiting)const{
        return frontPanel && !labeled && !stop && !usbWaiting && round<maxRetries &&
               !frameError && (badIntervals!=0 || missing!=0);
    }
};
}
