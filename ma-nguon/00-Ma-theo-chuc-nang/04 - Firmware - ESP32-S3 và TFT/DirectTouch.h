// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   DirectTouch.h
// Đọc cảm ứng sau giao dịch màn hình. Nếu hai thiết bị cùng giành đường truyền có thể xuất hiện tọa độ sai hoặc hình bị lỗi.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include "TouchMap.h"

// All SPI reads occur in the foreground, after LCD transactions have ended.
// IRQ pulses produced by XPT2046 conversions are never counted as user taps.
// Các thao tác của DirectTouch gồm signature, store, paintCalibration, DirectTouch, begin….
class DirectTouch {
 ScadaDisplay& lcd;ArduinoCanvas& canvas;
 Preferences prefs;direct_touch::Calibration cal;direct_touch::Tap tap;
 direct_touch::Mapping map;
 bool verified=false,dirty=true,loaded=false,reportedDown=false;
 int candidate=1,stable=1;uint32_t since=0,lastPoll=0,lastPaint=0,lastRevision=0,lastLog=0;
 int rawX=0,rawY=0;bool rawValid=false;uint32_t presses=0,releases=0,actions=0,lastRawDiagnostic=0;
 static uint32_t signature(){
   const int values[]={320,240,HMI_ROTATION,HMI_SCLK,HMI_MOSI,HMI_MISO,HMI_CS,HMI_TOUCH_CS,HMI_TOUCH_IRQ,100000,1};
   return direct_touch::crc32(values,sizeof values);
 }
 // Gửi dữ liệu qua cổng nối tiếp.
 void store(){
   direct_touch::Record r{};r.signature=signature();r.mapping=map;r.crc=direct_touch::recordCRC(r);
   bool saved=prefs.putBytes("affine",&r,sizeof r)==sizeof r;
   Serial.printf("TOUCH_MAP_SAVED,%d,fit=%.3f,centre=%.3f\n",saved,map.fitError,map.centreError);
 }
 // Đọc mốc thời gian trên bo.
 void paintCalibration(){
   constexpr uint32_t bg=0x071B2Du,white=0xF4F9FFu,cyan=0x38D9D0u,amber=0xFFD06Bu;
   canvas.rect(0,0,320,240,bg);
   canvas.text(10,8,"PTIT / CAN CAM UNG",12,white);
   char b[90];
   if(cal.stage==direct_touch::Calibration::TARGET||cal.stage==direct_touch::Calibration::LIFT){
     auto p=direct_touch::Calibration::target(cal.point);
     uint32_t c=cal.stage==direct_touch::Calibration::LIFT?cyan:amber;
     canvas.line(p.x-12,p.y,p.x+12,p.y,c);canvas.line(p.x,p.y-12,p.x,p.y+12,c);
     std::snprintf(b,sizeof b,"Diem %d / 5",cal.point+1);canvas.text(102,65,b,14,white);
     canvas.text(58,88,cal.stage==direct_touch::Calibration::LIFT?"DA NHAN - NHAC BUT":"AN NHE VA GIU DAU +",12,c);
     canvas.text(52,144,cal.point==4?"Diem giua: kiem doc lap":"Can 8 mau XY on dinh",11,white);
     std::snprintf(b,sizeof b,"Mau on dinh: %d / 8",cal.samples());canvas.text(78,166,b,11,white);
   }else if(cal.stage==direct_touch::Calibration::BUTTONS){
     canvas.text(15,42,"Bam 1 > 2 > 3, nhac but moi lan",11,white);
     for(int i=0;i<3;++i){canvas.rect(15+102*i,90,86,70,i==cal.button?0x0F766Eu:0x1B3950u,6);char n[2]={char('1'+i),0};canvas.text(47+102*i,108,n,32,white);}
     std::snprintf(b,sizeof b,"Fit %.1f px / tam %.1f px",map.fitError,map.centreError);canvas.text(15,174,b,11,white);
   }else{
     canvas.text(12,65,"CHUA CAN DUOC TOA DO",14,amber);
     canvas.text(12,96,"Khong tu chuyen o / chon so",11,white);
     canvas.text(12,120,"USB: k de thu lai",12,cyan);
   }
   canvas.text(10,214,stable==0?(rawValid?"DANG CHAM - CO XY":"DANG CHAM - XY CHUA DAT"):"DA NHAC BUT",11,rawValid?cyan:amber);
   std::snprintf(b,sizeof b,"RAW %d / %d | %s",rawX,rawY,rawValid?"valid":"invalid");canvas.text(10,230,b,10,white);
   canvas.present();dirty=false;lastPaint=millis();
 }
public:
 DirectTouch(ScadaDisplay& d,ArduinoCanvas& c):lcd(d),canvas(c){}
 // Đọc mốc thời gian trên bo. Gửi dữ liệu qua cổng nối tiếp.
 void begin(){
   pinMode(HMI_TOUCH_IRQ,INPUT);lcd.enableTouchIrq();candidate=digitalRead(HMI_TOUCH_IRQ);stable=1;since=millis();
   prefs.begin("nilm-touch",false);direct_touch::Record r{};
   if(prefs.getBytesLength("affine")==sizeof r){prefs.getBytes("affine",&r,sizeof r);if(direct_touch::recordOK(r,signature())){map=r.mapping;verified=true;loaded=true;}}
   if(!verified)cal.begin();
   Serial.printf("TOUCH_DIRECT_BEGIN,verified=%d,loaded=%d,no_focus_scan=1\n",verified,loaded);
 }
 bool suppressUntilLift=false;
 bool stopContact(bool* valid=nullptr,direct_touch::Point* point=nullptr){
   if(digitalRead(HMI_TOUCH_IRQ)!=LOW)return false;
   lgfx::touch_point_t raw{};
   bool ok=lcd.getTouchRaw(&raw,1)>0;
   lcd.enableTouchIrq();
   if(!ok || !direct_touch::rawOK(raw.x,raw.y))return false;
   auto p=map.map({float(raw.x),float(raw.y)});
   if(point)*point=p; if(valid)*valid=p.x>=0 && p.x<320 && p.y>=0 && p.y<240;
   return p.x>=106 && p.x<210 && p.y>=179 && p.y<207;
 }
 // Kết quả trả về theo nhánh của ready gồm verified.
 bool ready()const{return verified;}
 bool interacting()const{return candidate==0||stable==0||tap.active();}
 void restart(){verified=false;loaded=false;tap.reset();cal.begin();dirty=true;lastRevision=0;Serial.println("TOUCH_CAL_BEGIN,NO_KEY_ACTIONS_UNTIL_VERIFIED");}
 void status(){Serial.printf("TOUCH_DIRECT,verified=%d,loaded=%d,stage=%d,target=%d,button=%d,irq=%d,raw_valid=%d,x=%d,y=%d,presses=%lu,releases=%lu,actions=%lu,fit=%.3f,centre=%.3f\n",verified,loaded,int(cal.stage),cal.point,cal.button,stable,rawValid,verified?-1:rawX,verified?-1:rawY,presses,releases,actions,map.fitError,map.centreError);}
 bool tick(scada::App& app){
   uint32_t now=millis();if(uint32_t(now-lastPoll)<20)return false;lastPoll=now;
   // Read real PENIRQ only while the touch bus is idle.
   int level=digitalRead(HMI_TOUCH_IRQ);
   if(suppressUntilLift){
     if(level==HIGH){suppressUntilLift=false;stable=candidate=1;tap.reset();app.pointer(false);}
     return false;
   }
   if(level!=candidate){candidate=level;since=now;}
   bool edge=false;
   if(candidate!=stable&&uint32_t(now-since)>=25){stable=candidate;edge=true;dirty=true;if(!stable)++presses;else ++releases;}
   rawValid=false;
   if(stable==0&&candidate==0){
     digitalWrite(HMI_CS,HIGH);lgfx::touch_point_t p{};
     bool got=lcd.getTouchRaw(&p,1)>0;
     lcd.enableTouchIrq();
     digitalWrite(HMI_TOUCH_CS,HIGH);digitalWrite(HMI_CS,HIGH);
     rawX=p.x;rawY=p.y;rawValid=got&&direct_touch::rawOK(p.x,p.y);
     if(!verified&&!rawValid&&uint32_t(now-lastRawDiagnostic)>=500){lastRawDiagnostic=now;lcd.debugTouchRaw();}
   }
   direct_touch::Point raw{float(rawX),float(rawY)};
   // No dispatch after the last calibration button: its release is consumed here.
   if(!verified){
     auto oldStage=cal.stage;cal.feed(stable==0,rawValid,raw,now);
     if(cal.stage==direct_touch::Calibration::BUTTONS)map=cal.mapping;
     if(cal.revision!=lastRevision){lastRevision=cal.revision;dirty=true;}
     if(cal.verified()){
       map=cal.mapping;verified=true;tap.reset();store();app.dirty=true;
       for(int i=0;i<5;++i)Serial.printf("TOUCH_CAL_POINT,%d,%.3f,%.3f\n",i,cal.raw[i].x,cal.raw[i].y);
       Serial.print("TOUCH_CAL_AFFINE");for(float c:map.c)Serial.printf(",%.9f",c);Serial.println();
       Serial.println("TOUCH_DIRECT_READY,KEYS_AT_ACTUAL_XY,NO_FOCUS_SCAN");return true;
     }
     if(oldStage!=cal.stage)status();
     if(dirty&&uint32_t(now-lastPaint)>=120)paintCalibration();
   }else{
     direct_touch::Point hit,screen=rawValid?map.map(raw):direct_touch::Point{};
     bool in=rawValid&&screen.x>=0&&screen.x<320&&screen.y>=0&&screen.y<240;
     app.pointer(stable==0&&in,int(std::lround(screen.x)),int(std::lround(screen.y)));
     if(tap.feed(stable==0,in,screen,now,hit)){
       app.tap(int(std::lround(hit.x)),int(std::lround(hit.y)));++actions;
       // Keep touch coordinates off the serial console.
       Serial.printf("HMI_DIRECT_TAP,action_count=%lu,page=%d\n",actions,int(app.page));return true;
     }
   }
   // Throttle telemetry. Never log key coordinates once calibration is verified.
   if(edge||(stable==0&&!verified&&uint32_t(now-lastLog)>=1000)){lastLog=now;if(!verified)status();else Serial.printf("HMI_CONTACT,down=%d,xy_valid=%d\n",stable==0,rawValid);}
   return false;
 }
};
