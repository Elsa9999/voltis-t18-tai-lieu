// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   R7Rolling.h
// Quản lý cửa sổ trượt. Theo dõi chỉ số đầu và cuối để không nhầm vùng vừa ghi với cửa sổ đã hoàn tất.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include "esp_timer.h"

// ADC is owned by the timer callback during this optional TFT-only bench mode.
// The foreground owns burstSamples and never reads from the producer's ring.
namespace r7_rolling {
constexpr unsigned hop=2000;
constexpr unsigned ringSize=2*BURST_SLOTS;
static BurstSample* ring=nullptr;
static SemaphoreHandle_t lock=nullptr;
static esp_timer_handle_t timer=nullptr;
static bool running=false;
static unsigned next=0,total=0,generation=0,consumed=0;
static uint32_t previous=0;

// Đọc mốc thời gian trên bo.
inline void tick(void*) {
  if(xSemaphoreTake(lock,0)!=pdTRUE)return;
  if(!running){xSemaphoreGive(lock);return;}
  const uint32_t stamp=micros();
  int32_t code[8]{};
  const auto state=readAdc(code);
  if(previous && (uint32_t(stamp-previous)<450 || uint32_t(stamp-previous)>550)){
    // Never concatenate samples on opposite sides of a timing gap.
    total=0;
  }
  previous=stamp;
  auto& sample=ring[next];
  sample.tUs=stamp;sample.status=static_cast<uint8_t>(state);
  for(unsigned ch=0;ch<8;++ch)sample.codes[ch]=code[ch];
  next=(next+1)%ringSize;
  ++total;
  if(total>=BURST_SLOTS && total%hop==0)++generation;
  xSemaphoreGive(lock);
}

inline bool start() {
  if(acquisitionRunning||!burstSamples||!hmiCaptureAllowed()||resetHoldLevel>=0||convHoldLevel>=0)return false;
  if(!ring)ring=static_cast<BurstSample*>(heap_caps_malloc(ringSize*sizeof(BurstSample),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!lock)lock=xSemaphoreCreateMutex();
  if(!ring||!lock)return false;
  if(!timer){
    esp_timer_create_args_t config{};
    config.callback=tick;config.name="r7-roll";
    if(esp_timer_create(&config,&timer)!=ESP_OK)return false;
  }
  activeSpiClockHz=BURST_SPI_CLOCK_HZ;
  startAcquisition(false);
  if(!acquisitionRunning)return false;
  for(unsigned i=0;i<BURST_WARMUP;++i){
    int32_t code[8];
    if(readAdc(code)!=ReadResult::OK){releaseAdcPins();return false;}
    delayMicroseconds(BURST_PERIOD_US);
  }
  next=total=generation=consumed=previous=0;
  running=true;
  if(esp_timer_start_periodic(timer,BURST_PERIOD_US)!=ESP_OK){
    running=false;releaseAdcPins();return false;
  }
  return true;
}

inline void stop() {
  esp_timer_stop(timer);
  xSemaphoreTake(lock,portMAX_DELAY);
  running=false;
  xSemaphoreGive(lock);
  releaseAdcPins();
}

// Sao chép theo số byte chỉ định.
inline bool snapshot(uint16_t& valid, uint32_t& startMs) {
  if(xSemaphoreTake(lock,0)!=pdTRUE)return false;
  if(generation==consumed||total<BURST_SLOTS){xSemaphoreGive(lock);return false;}
  // The most recent 4000 samples are consecutive. Release before doing any analysis.
  const unsigned start=(next+ringSize-BURST_SLOTS)%ringSize;
  const unsigned tail=std::min(BURST_SLOTS+0u,ringSize-start);
  consumed=generation;
  xSemaphoreGive(lock);
  // The writer is at least 4000 slots away and advances only at 2 kHz.
  std::memcpy(burstSamples,ring+start,tail*sizeof(BurstSample));
  std::memcpy(burstSamples+tail,ring,(BURST_SLOTS-tail)*sizeof(BurstSample));
  const uint32_t first=burstSamples[0].tUs;
  const uint64_t nowUs = uint64_t(esp_timer_get_time());
  const uint32_t ageUs = uint32_t(nowUs) - first;
  startMs = uint32_t((nowUs - ageUs) / 1000u);
  valid=0;
  for(unsigned i=0;i<BURST_SLOTS;++i){
    auto& sample=burstSamples[i];
    sample.tUs-=first;sample.slot=i;
    if(sample.status==static_cast<uint8_t>(ReadResult::OK))++valid;
  }
  return true;
}
}
