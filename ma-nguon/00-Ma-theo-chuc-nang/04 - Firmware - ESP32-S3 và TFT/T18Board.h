// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   T18Board.h
// Ghép khung ADC trên bo với bộ nhận dạng T18. Cần bảo toàn thứ tự kênh, dấu và trạng thái giữa các lượt.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include "t18.hpp"
#include "trained.hpp"
#include <new>
// One acquisition task, one causal state. Read the *raw* sequence, exactly as in rawparse.py.
// Neither the power-meter gain nor the display fields feed classification.
namespace t18_live {
// Một phiên giữ một thể hiện bộ nhớ nhận dạng. Tạo đối tượng mới trong từng lượt sẽ vô tình xóa lịch sử quạt.
struct Session {
    voltis18::Monitor mon;
    voltis18::Work scratch;
    voltis18::Sample input[voltis18::N];
    uint32_t frames;
    Session():mon(voltis18::trained),frames(0){}
    template<class Burst>
    // Chuyển kiểu khung thu của bo về đúng đầu vào mà T18 yêu cầu. Cột thời gian phải giữ đúng quy ước tương đối.
    bool push(const Burst* s, size_t count, voltis18::Decision& out) {
        if(!s || count!=voltis18::N)return false;
        for(int i=0;i<voltis18::N;++i){
            if(s[i].status || s[i].slot!=i)return false;
            int64_t err=int64_t(uint32_t(s[i].tUs-s[0].tUs))-500LL*i;
            if(err < -32768LL || err > 32767LL)return false;
            input[i]={int16_t(err),int16_t(s[i].codes[0]),int16_t(s[i].codes[1])};
        }
        // Sau khi chuẩn bị đủ mẫu mới gọi bộ nhận dạng. Phân biệt việc hàm chạy thành công với việc kết quả được phép hiển thị.
        const bool ok=mon.push(input,count,scratch,out);
        if(ok && !out.duplicate)++frames;
        return ok;
    }
    void bindPowers(void* p){scratch.bindPowers(p);}
    // Đưa trạng thái đang lưu về mốc ban đầu.
    void reset(){mon.reset();frames=0;}
};
}
