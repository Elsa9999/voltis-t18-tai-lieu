// Kiểm thử · Dữ liệu và đánh giá   /   Bộ T18   /   CheckT18.ino
// Chương trình phát lại mẫu lưu sẵn trên bo. Không yêu cầu cảm biến hay kết nối mạng. Chỉ số bản ghi trong dữ liệu bắt đầu từ 0.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
// Standalone replay. No acquisition pins, network or load control.
// Record numbers below are zero-based offsets within the archived H stream.
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include "t18.hpp"
#include "trained.hpp"
#include <new>
using namespace voltis18;
extern const Sample records[][N];
extern const int reference[][3];
extern const unsigned numFrames;
// Gửi dữ liệu qua cổng nối tiếp.
static void replay(void*){
    void* a=heap_caps_malloc(sizeof(Monitor),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    void* b=heap_caps_malloc(sizeof(Work),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!a||!b){
        Serial.println("No PSRAM available.");
        if(a)heap_caps_free(a);
        if(b)heap_caps_free(b);
        vTaskDelete(nullptr);return;
    }
    Monitor* mon=new(a) Monitor(trained);
    Work* scratch=new(b) Work;
    unsigned fail=0;
    Serial.printf("T18,frames=%u,state=%u,work=%u,params=%u\n",numFrames,(unsigned)sizeof(Monitor),(unsigned)sizeof(Work),(unsigned)sizeof(trained));
    for(unsigned j=0;j<numFrames;j++){
        Decision out{};
        int64_t t=esp_timer_get_time();
        bool ok=mon->push(records[j],N,*scratch,out);
        int64_t us=esp_timer_get_time()-t;
        bool match=ok&&!out.duplicate&&out.reason==reference[j][0]&&out.t18==reference[j][1]&&out.forced==reference[j][2];
        fail+=!match;
        Serial.printf("%u,%d,%d,%d,%lld,%d\n",j,out.reason,out.t18,out.forced,(long long)us,(int)match);
        delay(10);
    }
    Serial.printf("DONE,difference=%u,stack-watermark=%u\n",fail,(unsigned)uxTaskGetStackHighWaterMark(nullptr));
    scratch->~Work();mon->~Monitor();heap_caps_free(a);heap_caps_free(b);vTaskDelete(nullptr);
}
void setup(){
    Serial.begin(115200);delay(2500);
    if(xTaskCreate(replay,"T18-check",24576,nullptr,1,nullptr)!=pdPASS)Serial.println("Task allocation failed.");
}
void loop(){delay(1000);}
