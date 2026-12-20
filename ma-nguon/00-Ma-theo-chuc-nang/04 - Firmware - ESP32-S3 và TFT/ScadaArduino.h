// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   ScadaArduino.h
// Kết nối lớp màn hình với thư viện Arduino. Tách thao tác phần cứng khỏi phần quyết định nội dung cần vẽ.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <LovyanGFX.hpp>
#include <mbedtls/sha256.h>
#include "esp_system.h"
#include "DisplayConfig.h"
#include "ScadaCore.h"
#include "ScadaFont.h"

// Các thao tác của ScadaDisplay gồm enableTouchIrq, debugTouchRaw, configure.
class ScadaDisplay:public lgfx::LGFX_Device {
 lgfx::Bus_SPI bus;
#if HMI_PANEL_ILI9341
 lgfx::Panel_ILI9341 panel;
#else
 lgfx::Panel_ST7789 panel;
#endif
#if HMI_TOUCH_XPT2046
 lgfx::Touch_XPT2046 touch;
#endif
public:
 // Đặt mức logic trên chân điều khiển.
 void enableTouchIrq(){
   // Complete one 24-clock differential conversion with PD0=0. Do not rely
   // on an 8-clock power-down command or on resetting the S3 to reset XPT2046.
   // XPTEK data sheet p25: PENIRQ re-enables after converted bit 1 clocks out.
   uint8_t packet[4]={0x90,0,0,0};
   digitalWrite(HMI_CS,HIGH);digitalWrite(HMI_TOUCH_CS,HIGH);
   lgfx::spi::beginTransaction(SPI3_HOST,100000,0);digitalWrite(HMI_TOUCH_CS,LOW);
   lgfx::spi::readBytes(SPI3_HOST,packet,3);delayMicroseconds(20);
   digitalWrite(HMI_TOUCH_CS,HIGH);lgfx::spi::endTransaction(SPI3_HOST);digitalWrite(HMI_CS,HIGH);
 }
 // Same 57-byte conversion packet as the installed LovyanGFX 1.2.7 driver.
 // Diagnostic only: it never feeds the mapping or bypasses quality checks.
 // Đọc mốc thời gian trên bo. Gửi dữ liệu qua cổng nối tiếp.
 void debugTouchRaw(){
   uint8_t data[60]{};data[0]=0x91;data[2]=0xB1;data[4]=0xD1;data[6]=0xC1;
   memcpy(data+8,data,8);memcpy(data+16,data,16);memcpy(data+32,data,24);data[56]=0x80;
   int irq=digitalRead(HMI_TOUCH_IRQ);
   digitalWrite(HMI_CS,HIGH);digitalWrite(HMI_TOUCH_CS,HIGH);
   lgfx::spi::beginTransaction(SPI3_HOST,100000,0);digitalWrite(HMI_TOUCH_CS,LOW);
   lgfx::spi::readBytes(SPI3_HOST,data,57);
   digitalWrite(HMI_TOUCH_CS,HIGH);lgfx::spi::endTransaction(SPI3_HOST);digitalWrite(HMI_CS,HIGH);
   Serial.printf("TOUCH_RAW57,ms=%lu,irq_before=%d,packet=",millis(),irq);
   for(int i=0;i<57;++i)Serial.printf("%02X",data[i]);
   Serial.print(",xy_words=");
   for(int j=0;j<7;++j){auto q=data+j*8;Serial.printf("%u:%u%s",(q[5]<<8|q[6])>>3,(q[1]<<8|q[2])>>3,j==6?"":";");}
   Serial.println();enableTouchIrq();
 }
 void configure(){
   auto b=bus.config();b.spi_host=SPI3_HOST;b.spi_mode=0;b.freq_write=1000000;b.freq_read=1000000;
   b.spi_3wire=false;b.use_lock=true;b.dma_channel=0;b.pin_sclk=HMI_SCLK;b.pin_mosi=HMI_MOSI;b.pin_miso=HMI_MISO;b.pin_dc=HMI_DC;bus.config(b);panel.setBus(&bus);
   auto p=panel.config();p.pin_cs=HMI_CS;p.pin_rst=HMI_RST;p.panel_width=240;p.panel_height=320;
   p.offset_x=0;p.offset_y=0;p.readable=false;p.invert=HMI_INVERT;p.rgb_order=HMI_RGB_ORDER;p.bus_shared=true;panel.config(p);
   if(HMI_BL>=0){pinMode(HMI_BL,OUTPUT);digitalWrite(HMI_BL,HIGH);} // Exclusive DC owner; no PWM attachment.
#if HMI_TOUCH_XPT2046
   auto t=touch.config();t.spi_host=SPI3_HOST;t.freq=100000;t.pin_sclk=HMI_SCLK;t.pin_mosi=HMI_MOSI;t.pin_miso=HMI_MISO;t.pin_cs=HMI_TOUCH_CS;t.pin_int=-1;t.bus_shared=true;
   t.x_min=HMI_TOUCH_X_MIN;t.x_max=HMI_TOUCH_X_MAX;t.y_min=HMI_TOUCH_Y_MIN;t.y_max=HMI_TOUCH_Y_MAX;touch.config(t);panel.setTouch(&touch);
#endif
   setPanel(&panel);
 }
};
// Các thao tác của ArduinoPlatform gồm ArduinoPlatform, begin, saveSettings, emit, brightness.
class ArduinoPlatform:public scada::Platform {
 Preferences prefs;
 ScadaDisplay& lcd;
public:
 explicit ArduinoPlatform(ScadaDisplay& d):lcd(d){}
 void begin(scada::Settings& s){prefs.begin("nilm-hmi",false);s.brightness=constrain(prefs.getInt("bright",80),40,100);s.interval=prefs.getInt("r7-rest",0);if(s.interval!=0&&s.interval!=5&&s.interval!=10&&s.interval!=15&&s.interval!=30)s.interval=0;s.currentLimit=prefs.getFloat("limit",1.0);if(!isfinite(s.currentLimit)||s.currentLimit<.5||s.currentLimit>2)s.currentLimit=1;}
 void saveSettings(const scada::Settings& s)override{prefs.putInt("bright",s.brightness);prefs.putInt("r7-rest",s.interval);prefs.putFloat("limit",s.currentLimit);}
 // Gửi dữ liệu qua cổng nối tiếp.
 void emit(const char* line)override{Serial.println(line);}
 void brightness(int p)override{
#if HMI_HW_READY
 pinMode(HMI_BL,OUTPUT);digitalWrite(HMI_BL,HIGH);
#endif
 }
};
#include "BufferedCanvas.h"
#include "DirectTouch.h"
static ScadaDisplay hmiDisplay;
static ArduinoPlatform hmiPlatform(hmiDisplay);
static scada::App hmi(hmiPlatform);
static ArduinoCanvas hmiCanvas(hmiDisplay);
static DirectTouch hmiDirect(hmiDisplay,hmiCanvas);
static bool hmiFrozen=false;

inline bool hmiCaptureAllowed(){return !hmiFrozen&&hmiDirect.ready()&&!hmiDirect.interacting();}
inline void hmiStatus(){
 Serial.printf("SCADA_STATUS,page=%d,coordinates_verified=%d,control=%s,have_sample=%d,current_ok=%d,power_ok=%d,auto=%d,heap=%u,low_signal=%d,display_zero=%d,fan_speed=%d,dryer_mode=%d\n",int(hmi.page),hmiDirect.ready(),hmiDirect.ready()?"direct_xy":"calibration_required",hmi.haveSample,hmi.sample.currentOK,hmi.sample.electricalOK,hmi.autoMonitor,ESP.getFreeHeap(),hmi.sample.lowSignal,hmi.fresh()&&(hmi.sample.lowSignal||hmi.sample.noLoad)&&hmi.sample.currentOK&&hmi.sample.electricalOK,hmi.sample.inferredFanSpeed,hmi.sample.inferredDryerMode);
 Serial.printf("HMI_DISPLAY_DIAG,bl_gpio=%d,last_flush_us=%lu,last_pixels=%lu,flushes=%lu,dc_fixed=1\n",digitalRead(HMI_BL),(unsigned long)hmiCanvas.lastFlushUs,(unsigned long)hmiCanvas.lastPixels,(unsigned long)hmiCanvas.flushCount);
 Serial.println("HMI_LOCAL,profile=T18_LIVE,access=direct");
 hmiDirect.status();
}
// Đọc mốc thời gian trên bo. Đặt mức logic trên chân điều khiển.
inline void hmiBegin(){
 hmiPlatform.begin(hmi.settings);hmi.tick(millis());
#if HMI_HW_READY
 pinMode(HMI_TOUCH_CS,OUTPUT);digitalWrite(HMI_TOUCH_CS,HIGH);pinMode(HMI_TOUCH_IRQ,INPUT);
 hmiDisplay.configure();hmiDisplay.init();hmiDisplay.setRotation(HMI_ROTATION);hmiPlatform.brightness(hmi.settings.brightness);
 hmiDirect.begin();
 if(hmiDirect.ready()){hmi.render(hmiCanvas);hmiCanvas.present();}
#endif
}
inline void hmiPaint(){
#if HMI_HW_READY
 if(!hmiFrozen&&hmiDirect.ready()){
   static int previousPage=-1;
   if(previousPage!=int(hmi.page)){hmiCanvas.invalidate();previousPage=int(hmi.page);}
   hmi.render(hmiCanvas);hmi.touchOutline(hmiCanvas);hmiCanvas.present();}
#endif
}
// Đọc mốc thời gian trên bo.
inline void hmiLoop(){
 hmi.tick(millis());
 if(hmiFrozen)return;
 if(hmi.touchCalibrationRequested){hmi.touchCalibrationRequested=false;hmi.autoMonitor=false;hmi.captureRequested=false;hmi.pointer(false);hmiDirect.restart();}
 hmiDirect.tick(hmi);
 if(!hmiDirect.ready())return;
 if(hmi.dirty){hmiPaint();return;}
 if((hmi.page==scada::HOME || hmi.page==scada::LOAD_SCENE) && !hmi.busy &&
     !hmi.captureRequested && !hmiDirect.interacting())
   hmiCanvas.animate((millis()/150u)%12u);
}
