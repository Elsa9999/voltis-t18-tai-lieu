// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   ComputeBudget.h
// Chia thời gian tính toán để hệ điều hành có cơ hội chạy tác vụ khác. Không chèn chờ tùy ý vào mốc lấy mẫu ADC.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <esp_freertos_hooks.h>
#include <esp_timer.h>
#include <atomic>

// Only used by T18-calc. Neither the ADC task nor an ISR waits on this code.
// The idle hook is a passive probe. It never feeds or reconfigures the TWDT.
namespace calc_budget {
// Mốc 200.000 µs là ngân sách giữa các lần xét nhường CPU, không phải độ dài cửa sổ ADC hay thời gian suy luận cố định.
static constexpr uint32_t budgetUs=200000;
static_assert(portTICK_PERIOD_MS==1, "Timing qualified for a 1 ms scheduler tick");
static_assert(std::atomic<uint32_t>::is_always_lock_free,"Idle probe needs a lock-free word");
static std::atomic<uint32_t> lastIdle{0}, maxIdleGap{0};
static uint32_t lastRest=0,rests=0,misses=0;
static bool observing=false;
// Ghi lại lần lõi rảnh gần nhất để biết tác vụ tính toán có giữ CPU kéo dài hay không.
static bool IRAM_ATTR idleProbe(){
    const uint32_t now=uint32_t(esp_timer_get_time());
    const uint32_t gap=now-lastIdle.load(std::memory_order_relaxed);
    lastIdle.store(now,std::memory_order_relaxed);
    // This hook is the only writer after initialization.
    if(gap>maxIdleGap.load(std::memory_order_relaxed))
        maxIdleGap.store(gap,std::memory_order_relaxed);
    return true;
}
static void begin(){
    lastRest=uint32_t(esp_timer_get_time());
    lastIdle.store(lastRest,std::memory_order_relaxed);
    observing=esp_register_freertos_idle_hook_for_cpu(idleProbe,xPortGetCoreID())==ESP_OK;
}
// Yield even when USB is closed. Never sleep in the ADC lane or hold an
// acquisition mutex. No absolute deadline, weight or classifier state is changed.
// Kiểm tra ở các điểm an toàn trong tính toán. Sau khi nhường, kiểm tra dấu thời gian thay đổi thay vì mặc định CPU đã thực sự rảnh.
static void checkpoint(){
    const uint32_t stamp=observing?lastIdle.load(std::memory_order_relaxed):lastRest;
    if(uint32_t(esp_timer_get_time())-stamp<budgetUs)return;
    ++rests;
    for(int tries=0;tries<4;++tries){
        vTaskDelay(2);
        if(!observing){lastRest=uint32_t(esp_timer_get_time());return;}
        if(lastIdle.load(std::memory_order_relaxed)!=stamp)return;
    }
    // Bound the pause if a different task is continuously runnable. Retry
    // at the next checkpoint; the real watchdog still handles a stuck CPU.
    ++misses;
}
}
