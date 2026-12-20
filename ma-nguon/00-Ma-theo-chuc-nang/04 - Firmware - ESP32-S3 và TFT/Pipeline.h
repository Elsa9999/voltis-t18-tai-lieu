// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   Pipeline.h
// Luân phiên vùng nhớ để thu cửa sổ tiếp theo trong lúc xử lý cửa sổ trước. Lịch sử T18 chỉ có một nơi cập nhật nhằm giữ thứ tự.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include "ComputeBudget.h"
// Two buffers, exactly one mutable T18 history. No work queue deeper than one.
// The normal Arduino task is the only ADC owner. The S3's other CPU owns
// the completed buffer, DSP, TFT commit and timestamped meter publication.
namespace q2 {
using Frame=BurstSample;
struct Job {
 Frame* data;
 uint64_t begin,end;
 uint32_t requested,number;
 adc_health::Window guard;
};
static QueueHandle_t jobs=nullptr;
static TaskHandle_t task=nullptr;
static SemaphoreHandle_t done=nullptr;
static Frame* spare=nullptr;
static bool pending=false;
static voltis18::Lane lane;
static bool deferred=false;
static unsigned deferredClip=0;
// Chuyển kết quả hoàn tất giữa các tác vụ. Chỉ công bố sau khi cả nhánh đo và nhận dạng đã ghi xong cùng lượt.
static void publish(unsigned clip){
 nilmnet::finish(hmiPending,4000,4000,0,0,clip,!scene_worker::stopSeen.load());
}
static void report(unsigned clip){
 if(nilmnet::busy.load()){
   deferred=true;deferredClip=clip;
 }else publish(clip);
}
static std::atomic<bool> stopping{false};
static uint32_t lastDraw=0;
static uint64_t lastMeasure=0;
// Tác vụ xử lý nhận một cửa sổ đã đóng từ hàng đợi. Phần thu có thể chuyển sang vùng đệm khác trong lúc T18 còn tính.
static void worker(void*){
 Job j{};
 calc_budget::begin();
 for(;;){
  if(xQueueReceive(jobs,&j,portMAX_DELAY)!=pdTRUE)continue;
  const uint32_t service=micros();
  // Only this consumer can access the mutable global buffer pointer while running.
  // Chuyển quyền đọc sang cửa sổ đã thu xong. Tránh dùng địa chỉ vùng đệm đang được ghi bởi tác vụ thu.
  burstSamples=j.data;
  hmiPending=scada::Sample{};
  nilmnet::startUs=j.begin;
  nilmnet::endUs=j.end;
  calc_budget::checkpoint();
  liveT18->scratch.lane=&lane;
  const uint32_t outAt=processAuto(j.number);
  liveT18->scratch.lane=nullptr;
  calc_budget::checkpoint();
  const uint32_t period=lastDraw?uint32_t(outAt-lastDraw):0;
  // So thời điểm kết thúc hai cửa sổ để đo nhịp thu. Độ trễ từ lúc đóng cửa sổ tới lúc có kết quả là một đại lượng khác.
  const uint32_t captureDt=lastMeasure?uint32_t(j.end-lastMeasure):0;
  if(Serial)Serial.printf("Q2_IDLE core=%u probe=%u rests=%u misses=%u peak_us=%u\n",
     unsigned(xPortGetCoreID()),unsigned(calc_budget::observing),unsigned(calc_budget::rests),
     unsigned(calc_budget::misses),unsigned(calc_budget::maxIdleGap.load(std::memory_order_relaxed)));
  Serial.printf("Q2_TICK i=%lu interval_us=%lu sample_dt_us=%lu capture_us=%lu ready_us=%lu service_us=%lu min_us=%lu max_us=%lu stack=%u intfree=%u\n",
      (unsigned long)j.number,(unsigned long)period,(unsigned long)captureDt,
      (unsigned long)(j.end-j.begin),(unsigned long)(uint32_t(outAt-uint32_t(j.end))),
      (unsigned long)(micros()-service),(unsigned long)j.guard.dtMin,(unsigned long)j.guard.dtMax,
      unsigned(uxTaskGetStackHighWaterMark(nullptr)),unsigned(nilmnet::internalFree()));
  lastDraw=outAt;lastMeasure=j.end;
  xSemaphoreGive(done);
  vTaskDelay(2);
 }
}
// Hàng đợi hữu hạn giúp nhận biết khi bên xử lý bị chậm. Xếp hàng vô hạn sẽ khiến TFT ngày càng hiển thị dữ liệu cũ.
static bool init(){
 if(task)return true;
 if(!burstSamples || !liveT18 || !psramFound() || !hmiDirect.ready() || !power_meter::storage())return false;
 if(!spare)spare=static_cast<Frame*>(heap_caps_calloc(BURST_SLOTS,sizeof(Frame),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
 if(!jobs)jobs=xQueueCreate(1,sizeof(Job));
 if(!done)done=xSemaphoreCreateBinary();
 if(!scene_worker::screen)scene_worker::screen=xSemaphoreCreateMutex();
 if(!spare||!done||!jobs||!scene_worker::screen||nilmnet::internalFree()<68000)return false;
 lane.checkpoint=calc_budget::checkpoint;
 if(xTaskCreatePinnedToCore(worker,"T18-calc",12288,nullptr,1,&task,1-xPortGetCoreID())!=pdPASS){task=nullptr;return false;}
 return true;
}
// Đợi công việc đang xử lý hoàn tất trước khi tái sử dụng tài nguyên liên quan.
static void join(){
 if(pending){xSemaphoreTake(done,portMAX_DELAY);pending=false;}
 if(deferred){deferred=false;publish(deferredClip);}
 if(nilmnet::busy.exchange(false) && nilmnet::networkTask)xTaskNotifyGive(nilmnet::networkTask);
}
static bool interrupted(){
 return scene_worker::stopSeen.load() || scene_worker::navigate.load() || Serial.available()>0 || stopping.load();
}
// One physical conversion per slot, no interpolated or overlapping samples.
// Absolute deadlines reset at the frame boundary. Give the idle task time there.
// Lấy mẫu theo lịch cách nhau 500 µs. Tính mốc đích từ điểm bắt đầu để thời gian chạy của vòng trước không cộng dồn vào sai số nhịp.
static bool capture(Job& j){
 Frame* dst=j.data;
 const UBaseType_t old=uxTaskPriorityGet(nullptr);
 if(old<4)vTaskPrioritySet(nullptr,4);
 unsigned count=0,valid=0,skipped=0;
 bool interruptedFrame=false;
 j.begin=nilmnet::mono()+55;
 const uint32_t epoch=uint32_t(j.begin);

 for(unsigned i=0;i<BURST_SLOTS;i++){
  if((i&31)==0){
   if(interrupted()){interruptedFrame=true;break;}

  }
  const uint32_t target=epoch+i*BURST_PERIOD_US;
  while(lane.state.load()==1 && int32_t(target-micros())>95){
    if(!lane.take())break;
  }
  while(int32_t(micros()-target)<-28){}
  if(int32_t(micros()-target)>=int32_t(BURST_PERIOD_US)){++skipped;break;}
  int32_t code[8]={};
  uint32_t edge=micros();
  const ReadResult r=readAdcAt(code,target,&edge);
  auto& row=dst[i];
  // Lưu vị trí, thời gian và cờ đọc của từng mẫu để phát hiện cửa sổ bị thiếu dù tổng số lần lặp vẫn đủ 4.000.
  row.tUs=edge-epoch;row.slot=i;row.status=uint8_t(r);
  ++count;
  if(r!=ReadResult::OK)break;
  for(unsigned k=0;k<8;k++)row.codes[k]=code[k];
  ++valid;
 }
 j.end=nilmnet::mono();
 if(old<4)vTaskPrioritySet(nullptr,old);
 if(interruptedFrame)return false;
 j.guard.inspect(dst,count,valid,skipped,0);
 if(count!=BURST_SLOTS||valid!=count||j.guard.missing||j.guard.frameError||j.guard.badIntervals){
  join();
  // Khi chuỗi bị đứt, bỏ mốc tích phân điện năng để không tính Wh cho thời gian không quan sát được.
  nilmnet::energy.cut();
  Serial.printf("Q2_REJECT count=%u valid=%u skipped=%u min_us=%lu max_us=%lu bad=%lu\n",count,valid,skipped,
    (unsigned long)j.guard.dtMin,(unsigned long)j.guard.dtMax,(unsigned long)j.guard.badIntervals);
  return false;
 }
 return true;
}
// Phối hợp thu, bàn giao và chờ hoàn tất. Nhịp 2 giây là mục tiêu của chế độ tự đo, không phải thời gian cam kết của MQTT.
static bool run(){
 if(hmi.page!=scada::HOME || !hmi.autoMonitor || hmi.settings.interval!=0 || hmi.benchPending || r7Frames ||
    resetHoldLevel>=0 || convHoldLevel>=0 || hmiFrozen || !hmiCaptureAllowed())return false;
 if(!init()){Serial.println("Q2_FALLBACK resources");return false;}
 if(Serial.available())return true;
 stopping=false;
 lastMeasure=0;lastDraw=0;
 hmi.beginCapture();hmi.tick(millis());hmiPaint();
 Frame* original=burstSamples;
 Frame* next=original;
 activeSpiClockHz=BURST_SPI_CLOCK_HZ;
 startAcquisition(false);
 if(!acquisitionRunning){hmi.busy=false;hmi.captureRequested=true;return false;}
 uint16_t warm=0;
 for(unsigned i=0;i<BURST_WARMUP;i++){
  int32_t code[8]{};
  if(readAdc(code)!=ReadResult::OK)++warm;
  delayMicroseconds(BURST_PERIOD_US);
 }
 // Đọc khởi động trước khi đo chính thức để kiểm tra đường tín hiệu. Số mẫu làm nóng không tính vào 4.000 mẫu của lượt.
 if(warm){
  releaseAdcPins();hmi.busy=false;hmi.captureRequested=true;nilmnet::energy.cut();
  Serial.println("Q2_FALLBACK warmup");return false;
 }
 scene_worker::stopSeen=false;scene_worker::navigate=false;
 if(!scene_worker::worker){releaseAdcPins();hmi.busy=false;hmi.captureRequested=true;return false;}
 scene_worker::recordNav=true;
 scene_worker::DuringCapture touch;
 Serial.printf("Q2_START sampling_core=%d slots=4000 step_us=500 warm=32\n",xPortGetCoreID());
 uint32_t delivered=0;
 unsigned bad=0;
 bool fallback=false;
 while(!interrupted()){
  Job j{};j.number=delivered+1;j.data=next;j.requested=micros();
  // Keep blocking Wi-Fi association work between ADC windows, just as for manual capture.
  if(!nilmnet::connected.load())nilmnet::busy=true;
  // Khi thu lỗi, tránh dùng vùng nhớ chưa hoàn chỉnh làm đầu vào dự đoán. Theo dõi số lần lỗi liên tiếp để quyết định thử lại.
  if(!capture(j)){
   if(interrupted())break;
   join();
   if(++bad>adc_health::maxRetries){fallback=true;break;}
   vTaskDelay(2);continue;
  }
  bad=0;
  const uint32_t before=micros();
  join();
  const uint32_t waitUs=micros()-before;
  if(waitUs>20000)Serial.printf("Q2_WAIT us=%lu\n",(unsigned long)waitUs);
  if(interrupted())break;
  // Nếu không chuyển được việc cho phía tính toán, chuyển sang đường dự phòng thay vì ghi đè bộ đệm đang được đọc.
  if(xQueueSend(jobs,&j,0)!=pdTRUE){fallback=true;break;}
  pending=true;++delivered;
  next=(next==original)?spare:original;
  // At least one idle tick per frame for the watchdog on the acquisition core.
  vTaskDelay(nilmnet::connected.load()?2:12);
 }
 releaseAdcPins();
 join();
 touch.stop();scene_worker::recordNav=false;
 burstSamples=original;
 hmi.busy=false;hmi.dirty=true;
 // Khi không bảo đảm đường thu nhanh, ngắt mốc Wh để không cộng qua khoảng gián đoạn.
 if(fallback){nilmnet::energy.cut();Serial.println("Q2_FALLBACK guard");}
 if(!hmi.autoMonitor)nilmnet::energy.cut();
 if(scene_worker::navigate.load() && hmi.autoMonitor){
   const auto p=scene_worker::tapPoint;
   hmi.tap(int(std::lround(p.x)),int(std::lround(p.y)));
 }
 hmi.captureRequested=hmi.autoMonitor || hmi.captureRequested;
 Serial.printf("Q2_END submitted=%lu\n",(unsigned long)delivered);
 return !fallback;
}
}
