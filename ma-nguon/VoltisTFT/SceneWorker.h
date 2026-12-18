#pragma once
#include <atomic>

// The ADC loop owns its SPI bus. During a burst this worker is the sole
// writer to the TFT bus and uses a frozen copy of the index plane. The live
// canvas is loaned to the power meter for its FFT and must not be read here.
namespace scene_worker {
static TaskHandle_t worker=nullptr;
static SemaphoreHandle_t finished=nullptr,screen=nullptr;
static uint8_t* snapshot=nullptr;
static std::atomic<bool> running{false};
static bool watchStop,drawFrames,recordNav=false;static direct_touch::Point tapPoint{};
static std::atomic<bool> stopSeen{false},navigate{false};
static uint32_t frames=0,lastFrames=0;
static void run(void*) {
  for(;;){
    ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    unsigned contacts=0;direct_touch::Tap taps;
    while(running.load()){
      if(watchStop && !stopSeen.load()){
        if(screen)xSemaphoreTake(screen,portMAX_DELAY);
        bool valid=false;
        direct_touch::Point p{},hit{};
        const bool down=digitalRead(HMI_TOUCH_IRQ)==LOW;
        const bool stop=down&&hmiDirect.stopContact(&valid,&p);
        contacts=stop?contacts+1:0;
        if(stop)taps.reset();
        else if(recordNav && !navigate.load() && taps.feed(down,valid,p,millis(),hit)){
          tapPoint=hit;navigate.store(true);
        }
        if(screen)xSemaphoreGive(screen);
        if(contacts>=2)stopSeen.store(true);
      }
      unsigned phase=(millis()/150u)%12u;
      if(drawFrames && phase!=hmiCanvas.scenePhase){
        hmiCanvas.animateFrom(snapshot,phase);
        ++frames;
      }
      vTaskDelay(pdMS_TO_TICKS(12));
    }
    xSemaphoreGive(finished);
  }
}
static void init(){
  snapshot=static_cast<uint8_t*>(heap_caps_malloc(hmiCanvas.scratchBytes(),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(snapshot)finished=xSemaphoreCreateBinary();
  if(finished && xTaskCreatePinnedToCore(run,"nilm-tft-anim",4096,nullptr,1,&worker,1-xPortGetCoreID())==pdPASS)return;
  if(finished)vSemaphoreDelete(finished);
  heap_caps_free(snapshot);finished=nullptr;snapshot=nullptr;worker=nullptr;
  Serial.println("TFT_ANIMATION_WORKER_UNAVAILABLE");
}
class DuringCapture {
 bool active=false,stopped=false;
 const bool enabled;
public:
 explicit DuringCapture(bool enabled=true):enabled(enabled){
   if(!enabled || !worker || hmiFrozen || !hmiDirect.ready() || (hmi.page!=scada::HOME && hmi.page!=scada::LOAD_SCENE))return;
   watchStop=hmi.page==scada::HOME && hmi.autoMonitor;
   // Touch stop remains available. Only animate outside the ADC window.
   drawFrames=false;
   if(!watchStop && !drawFrames)return;
   stopSeen.store(false);
   if(drawFrames)memcpy(snapshot,hmiCanvas.scratch(),hmiCanvas.scratchBytes());
   frames=0;running.store(true);active=true;xTaskNotifyGive(worker);
 }
 ~DuringCapture(){stop();}
 void stop(){
   if(!enabled || stopped)return;
   stopped=true;
   if(active){
     running.store(false);xSemaphoreTake(finished,portMAX_DELAY);
     if(stopSeen.load()){
       hmi.autoMonitor=false;hmi.captureRequested=false;hmiDirect.suppressUntilLift=true;
       Serial.println("AUTO_STOP_TOUCH");
     }
   }
   lastFrames=active?frames:0;
   hmiCanvas.refreshHeader=true;
   hmi.dirty=true;
 }
};
}
