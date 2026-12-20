// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   ScadaCore.h
// Quản lý trang, cờ dữ liệu mới, thao tác chạm và cảnh báo trên TFT. Đây là giao diện tại tủ, khác với trang chạy trong trình duyệt.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#include "VoltisIdentity.h"
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "StationTools.h"
#include "NoLoadMeter.h"
#include "ScadaBrand.h"
#include "DryerWatch.h"

// Platform-independent HMI: the desktop preview and ESP32 execute this same code.
namespace scada {
enum Page { HOME, PROCESS, TREND, WAVE, LOADS, DETAIL, ALARMS, HISTORY, MENU, SETTINGS, SYSTEM, CALIBRATION, RESERVED12, RESERVED13,
 ASSIST, QUALITY, SESSION, BENCH, REFERENCE, HELP, ALARM_DETAIL, BENCH_REPORT, CONFIRM, CAPABILITIES, LOAD_SCENE, PAGE_COUNT };
// Page slots 12, 13 and obsolete action IDs remain unused on the local panel.
enum Action { NONE=0, NAV=100, LOAD=200,
 CAPTURE=315, ACK=316, BRIGHT=317, INTERVAL=318, AUTO=319, LIMIT=320,
 WINDOW=323, WAVE_CH=324, PREV=325, NEXT=326,
 BENCH_RUN=400, BENCH_EXPORT=401, REF_FREEZE=402, REF_SAVE=403, REF_DOWN=404, REF_UP=405,
 REF_STEP=406, RESET_SESSION=407, CONFIRM_YES=408, CONFIRM_NO=409, TRUTH=410, ALARM_SELECT=420,
 DRYER_DETAIL=429, ACK_ONE=428, TREND_FREEZE=425, REF_EXPORT=426, TOUCH_CALIBRATE=427, TREND_CHANNEL=430, DRY_TRIAL=431 };
// Các thao tác của Canvas gồm rect, line, text, appliances, homeAppliances.
struct Canvas {
 virtual void rect(int x,int y,int w,int h,uint32_t color,int radius=0)=0;
 virtual void line(int x,int y,int xx,int yy,uint32_t color)=0;
 virtual void text(int x,int y,const char* value,int size,uint32_t color)=0;
 virtual void appliances(unsigned mask,unsigned phase) {}
 virtual void homeAppliances(unsigned mask,unsigned phase){appliances(mask,phase);}
 virtual ~Canvas()=default;
};
// Các thành phần của Settings dùng chung trạng thái khai báo trong khối này.
struct Settings { int brightness=80, interval=0; float currentLimit=1.0f; };
// Các thao tác của Platform gồm saveSettings, brightness, emit.
struct Platform {
 virtual void saveSettings(const Settings& s)=0;
 virtual void brightness(int percent)=0;
 virtual void emit(const char*){}
 virtual ~Platform()=default;
};
// Các thành phần của Hit dùng chung trạng thái khai báo trong khối này.
struct Hit { int x,y,w,h,action; };
// Các thành phần của Event dùng chung trạng thái khai báo trong khối này.
struct Event { uint32_t time; char message[64]; uint8_t severity; };
// Các thành phần của Point dùng chung trạng thái khai báo trong khối này.
struct Point { uint32_t time; float value[4]; bool valid[4]; }; // I / U / P / PF
struct Sample {
 no_load_meter::Audit zeroAudit{};
 voltis_dryer::Reading dryerClock{};
 bool currentOK=false, aiOK=false, fanWaiting=false, wind1FanApplied=false, hotFanMode=false, boardModel=false;
 int inferredFanSpeed=-1,inferredDryerMode=-1;
 bool electricalOK=false,pfOK=false,lowSignal=false,noLoad=false;float voltageV=0,watts=0,powerFactor=0,apparentVA=0;
 float currentA=0, frequencyHz=0;
 unsigned accepted=0, on=0;
 float support[4]={};
 bool nilmCaution=false; int nilmReason=1;
 bool pilotValid=false,pilotRed=false,pilotAmber=false,pilotDomain=false;float pilotRatio=0.f;
 float wave[2][100]={}; // 50 ms, ADC-input volts after removing DC. Never mains volts.
 uint32_t inferenceMs=0;
 int fanShadow=-1;
 int contextFan=-1;
 int firstFanEdge=-1;
 float fanShadowScore=0;
 bool diagnostics=false,aiDetails=false,globalFanApplied=false,matrixApplied=false;
 uint16_t frameCount=0,invalidFrames=0,skippedFrames=0;
 float sampleRateHz=0,biasV=0,driftVPerSecond=0;
 float onSupport[2][4]{};
 uint32_t freeHeap=0;
 const char* error="Chưa có dữ liệu";
};
static constexpr uint32_t BG=0x080C16, CARD=0x131E31, LINE=0x203047, TEXT=0xF8FAFC, MUTED=0x94A3B8,
 CYAN=0x00E5FF, BLUE=0x38BDF8, AMBER=0xF59E0B, RED=0xF43F5E, GREEN=0x10B981, PURPLE=0xC084FC, SURFACE=0x0E1726;
static const char* const loadNames[]={"Quạt", "Đèn", "Laptop", "Máy sấy"};

// Các thao tác của App gồm say, log, dryerFresh, alarms, box, label.
class App {
 Platform& platform;
 Hit hits[48]{}; int hitCount=0;
 Event events[32]{}; unsigned eventCount=0;
 Point points[72]{},frozenPoints[72]{}; unsigned pointCount=0,frozenCount=0;
 uint32_t lastCapture=0;
 uint8_t alarmBits=0, ackBits=0;
 char notice[80]{};
 uint32_t noticeAt=0;
 int trendChannel=0;
 int historyPage=0, trendSeconds=300, waveChannel=1, selectedLoad=0,menuPage=0,selectedAlarm=0;
 bool trendFrozen=false;uint32_t trendAt=0;
 unsigned truthMask=0,pendingTruth=0;int fanMode=0,dryerMode=0,pendingFan=0,pendingDryer=0;
 int confirmAction=0;Page confirmReturn=SESSION;float refStep=.01f;
 void say(const char* s) { std::snprintf(notice,sizeof notice,"%s",s); noticeAt=now; dirty=true; }
 void log(const char* message,int severity=0){auto& e=events[eventCount++%32];e.time=now;e.severity=severity;std::snprintf(e.message,sizeof e.message,"%s",message);dirty=true;}
 uint8_t dryerStage=0;
 uint32_t dryerSession=0, dryerRepeat=0;
 bool dryerFresh()const{return autoMonitor && fresh() && uint32_t(now-sampledAt)<=15000 && sample.dryerClock.known;}
 // Cảnh báo trên TFT dựa vào trạng thái và tuổi bản ghi. Hiện biểu tượng cảnh báo tại tủ không khẳng định Zalo đã gửi tin.
 void alarms(){
   uint8_t next=0;
   if(haveSample&&!sample.currentOK)next|=1;
   if(haveSample&&uint32_t(now-sampledAt)>staleAfterMs())next|=2;
   if(haveSample&&(!sample.aiOK||sample.accepted!=15))next|=4;
   if(fresh()&&sample.pilotDomain)next|=16;
   if(haveSample&&sample.currentOK&&sample.currentA>settings.currentLimit)next|=8;
   const auto& d=sample.dryerClock;
   if(dryerFresh() && d.level()){
     next|=32;
     const uint32_t repeat=d.seconds>=900u?(d.seconds-900u)/180u:0u;
     if(d.session!=dryerSession||dryerStage!=d.level()||dryerRepeat!=repeat){
       dryerSession=d.session;dryerStage=d.level();dryerRepeat=repeat;
       ackBits&=uint8_t(~32u);
       char msg[62];std::snprintf(msg,sizeof msg,d.quick?"Thử sấy %lu giây":"Máy sấy %lu phút - kiểm tra",(unsigned long)(d.quick?d.seconds:d.seconds/60u));
       log(msg,d.level()>=2?2:1);
     }
   }else if(!autoMonitor || (dryerFresh()&&(!d.session||d.cool))){dryerSession=0;dryerStage=0;dryerRepeat=0;}
   const char* msgs[]={"Lỗi chất lượng dữ liệu", "Quá hạn cập nhật dữ liệu", "AI chưa xác định đủ tải", "Dòng vượt ngưỡng theo dõi", "Lệch miền điện áp"};
   for(int i=0;i<5;++i)if((next&(1<<i))&&!(alarmBits&(1<<i)))log(msgs[i],i==0||i>=3?2:1);
   if(next!=alarmBits){ackBits&=next;alarmBits=next;dirty=true;}
 }
 void box(Canvas& c,int x,int y,int w,int h,uint32_t color=CARD,uint32_t accent=0){
   c.rect(x,y,w,h,color,6);
   if(accent){c.rect(x,y,3,h,accent,2);}
 }
 void label(Canvas& c,int x,int y,const char* s,int size=12,uint32_t color=TEXT){c.text(x,y,s,size,color);}
 void button(Canvas& c,int x,int y,int w,int h,const char* s,int action,bool active=false,int fontSize=12){
    c.rect(x,y,w,h,active?0x064E3B:CARD,6);
    if(active){c.line(x+2,y+h-2,x+w-3,y+h-2,GREEN);}
    c.text(x+8,y+(h-fontSize-1)/2,s,fontSize,active?GREEN:TEXT);
   if(hitCount<48)hits[hitCount++]={x,y,w,h,action};
 }
 static constexpr bool kPrimaryOnOff=true;
 // Quy đổi cờ hợp lệ và trạng thái thành nội dung hiển thị. Phải thể hiện được cả trường hợp chưa nhận dạng.
 const char* loadState(int j)const {
   if(j==0 && fresh() && sample.aiOK && sample.fanWaiting) return "ĐANG XÁC NHẬN";
   if(!fresh()||!sample.aiOK||!(sample.accepted&(1u<<j)))return "CHƯA RÕ";
   if(!(sample.on&(1u<<j)))return "TẮT";
   if(j==0 && (sample.hotFanMode||sample.boardModel))return sample.inferredFanSpeed==1?"SỐ 1":"SỐ 2";
   // A complete VOLTIS result includes both fan speed and dryer mode.
   if(kPrimaryOnOff && !sample.boardModel)return "BẬT";
   if(j==0)return sample.inferredFanSpeed==1?"SỐ 1":sample.inferredFanSpeed==2?"SỐ 2":"BẬT / ?";
   if(j==3){const char* modes[]={"BẬT / ?","G1 mát","G2 mát","G1 vừa","G2 vừa","G1 max","G2 max"};return modes[sample.inferredDryerMode>=1&&sample.inferredDryerMode<=6?sample.inferredDryerMode:0];}
   return "BẬT";
 }
 uint32_t loadColor(int j)const{return !fresh()||!sample.aiOK||!(sample.accepted&(1u<<j))?AMBER:sample.on&(1u<<j)?GREEN:MUTED;}
 void miniLoads(Canvas& c){for(int j=0;j<4;++j){int x=10+(j%2)*155,y=121+(j/2)*42;box(c,x,y,145,36);c.rect(x,y+9,3,18,loadColor(j),1);label(c,x+9,y+5,loadNames[j],12);label(c,x+9,y+21,loadState(j),10,loadColor(j));char b[20];if(fresh()&&sample.aiOK&&(sample.accepted&(1<<j))){std::snprintf(b,sizeof b,"%u lượt",stats.streak[j]);label(c,x+91,y+21,b,10,MUTED);}hits[hitCount++]={x,y,145,36,LOAD+j};}}
 void header(Canvas& c,const char* title){
   c.rect(0,0,320,31,SURFACE);c.line(0,31,320,31,LINE);c.rect(0,0,3,31,CYAN);
   if(page==HOME){c.rect(9,3,25,25,0xFFFFFF,4);scada_brand::drawLogoSmall(c,11,4);label(c,42,9,"PTIT/" VOLTIS_TAG,12);
   if(fresh() && sample.aiOK && sample.accepted==15 && sample.electricalOK){
     char mode[16];std::snprintf(mode,sizeof mode,"%d%d%d%d",sample.inferredFanSpeed,int((sample.on>>1)&1),int((sample.on>>2)&1),sample.inferredDryerMode);
     label(c,137,5,mode,18,sample.nilmCaution?AMBER:GREEN);
   }else label(c,137,5,"---",18,MUTED);
   if(busy)c.rect(226,12,5,6,CYAN,2);}
   else label(c,11,8,title,14);
   if(page==HOME)button(c,233,3,80,25,"Cài đặt",NAV+SETTINGS);
   else button(c,233,3,80,25,"Trang chủ",NAV+HOME);
 }
 void footer(Canvas& c){
   c.rect(0,206,320,34,SURFACE);c.line(0,206,320,206,LINE);
   const char* titles[]={"Tổng quan","Đồ thị","Thiết bị","Cảnh báo","Menu"};const Page pages[]={HOME,TREND,LOADS,ALARMS,MENU};
   for(int i=0;i<5;++i){int x=i*64;if(page==pages[i])c.rect(x+8,206,48,2,CYAN);c.rect(x+2,211,60,27,page==pages[i]?0x17413F:CARD,6);label(c,x+5,219,titles[i],10,page==pages[i]?CYAN:TEXT);hits[hitCount++]={x+2,211,60,27,NAV+pages[i]};}
   if(alarmBits&32)c.rect(244,213,6,6,(ackBits&32)?MUTED:dryerStage>=2?RED:AMBER,3);
 }
public:
 voltis_dryer::Trial dryTrial{};
 int pressedHit=-1;bool touchCalibrationRequested=false;
 void pointer(bool down,int x=0,int y=0){int found=-1;if(down)for(int i=hitCount-1;i>=0;--i){const auto& h=hits[i];if(x>=h.x&&x<h.x+h.w&&y>=h.y&&y<h.y+h.h){found=i;break;}}if(found!=pressedHit){pressedHit=found;dirty=true;}}
 void touchOutline(Canvas& c){if(pressedHit<0||pressedHit>=hitCount)return;auto h=hits[pressedHit];c.line(h.x,h.y,h.x+h.w-1,h.y,CYAN);c.line(h.x,h.y+h.h-1,h.x+h.w-1,h.y+h.h-1,CYAN);c.line(h.x,h.y,h.x,h.y+h.h-1,CYAN);c.line(h.x+h.w-1,h.y,h.x+h.w-1,h.y+h.h-1,CYAN);}
 int focusIndex=0;bool gestureDown=false;
 void focusNext(){if(hitCount)focusIndex=(focusIndex+1)%hitCount;dirty=true;}
 void activateFocused(){if(hitCount){int action=hits[std::min(focusIndex,hitCount-1)].action;act(action);focusIndex=0;dirty=true;}}
 void focusOutline(Canvas& c){if(!hitCount)return;auto h=hits[std::min(focusIndex,hitCount-1)];uint32_t color=gestureDown?GREEN:CYAN;c.line(h.x,h.y,h.x+h.w-1,h.y,color);c.line(h.x,h.y+h.h-1,h.x+h.w-1,h.y+h.h-1,color);c.line(h.x,h.y,h.x,h.y+h.h-1,color);c.line(h.x+h.w-1,h.y,h.x+h.w-1,h.y+h.h-1,color);}
 Page sceneReturn=LOADS; Page page=HOME; Settings settings; Sample sample;
 uint32_t now=0,sampledAt=0;bool haveSample=false,dirty=true,autoMonitor=false,captureRequested=false,busy=false;
 bool demo=false;
 StationStats stats;Bench bench;ReferenceCheck reference;
 bool benchPending=false;
 uint32_t captureRestMs()const{return settings.interval==0?250u:uint32_t(settings.interval)*1000u;}
 explicit App(Platform& p):platform(p){log("Khởi động trạm NILM");}

 // Xét tuổi dữ liệu theo mốc gần nhất để tránh giữ một nhãn cũ như thể thiết bị vẫn còn bật.
 uint32_t staleAfterMs()const{return std::max(15000u,uint32_t(settings.interval)*1000+5000);}
 bool fresh()const{return haveSample&&sample.currentOK&&uint32_t(now-sampledAt)<=staleAfterMs();}
 unsigned alarmsActive()const{return alarmBits;}
 // Kết quả trả về theo nhánh của alarmsAcknowledged gồm ackBits.
 unsigned alarmsAcknowledged()const{return ackBits;}
 const char* reason(int j)const{
   if(!haveSample)return "Chưa có lượt đo";
   if(!sample.currentOK)return "Lượt đo không hợp lệ";
   if(!fresh())return "Dữ liệu quá hạn";
   if(!sample.aiOK)return "Kiểm tra chất lượng dữ liệu";
   if(sample.matrixApplied)return "Mô hình v43";
   if(j==0&&sample.globalFanApplied)return "Hiệu chỉnh nhận dạng quạt";
   if(sample.accepted&(1u<<j))return VOLTIS_TAG " / 2 s";
   if(sample.aiDetails&&((sample.onSupport[0][j]>.5f)!=(sample.onSupport[1][j]>.5f)))return "Hai cửa sổ khác nhau";
   return "Điểm hỗ trợ sát ngưỡng";
 }
 void tick(uint32_t time){
   now=time;
   if(notice[0]&&uint32_t(now-noticeAt)>2500){notice[0]=0;dirty=true;}
   if(autoMonitor&&!busy&&uint32_t(now-lastCapture)>=captureRestMs())captureRequested=true;
   alarms();
 }
 // Cập nhật số đo và trạng thái cùng lúc trước khi vẽ. Nhờ đó người xem không thấy công suất lượt mới đi với nhãn lượt cũ.
 void ingest(const Sample& s){
   // One frame is one complete measurement.
   sample=s;
   if(!std::isfinite(sample.currentA)||sample.currentA<0)sample.currentOK=false;
   if(!sample.currentOK)sample.aiOK=false;
   for(float v:sample.support)if(!std::isfinite(v)||v<0||v>1)sample.aiOK=false;
   if(sample.aiDetails)for(auto& window:sample.onSupport)for(float v:window)if(!std::isfinite(v)||v<0||v>1)sample.aiOK=false;
   sample.accepted&=15;sample.on&=15;
   if(haveSample&&fresh()&&sample.aiOK){ // log only accepted changes, never infer unknown -> OFF
     for(int j=0;j<4;++j)if((previousAccepted&sample.accepted&(1<<j))&&((previousOn^sample.on)&(1<<j))){char b[64];std::snprintf(b,sizeof b,"%s: %s",loadNames[j],sample.on&(1<<j)?"BẬT":"TẮT");log(b);}
   }
   previousAccepted=sample.aiOK?sample.accepted:0;previousOn=sample.on;
   sampledAt=now;haveSample=true;lastCapture=now;busy=false;captureRequested=false;
   stats.ingest(sample,now,staleAfterMs());
   if(benchPending){bench.add(sample,now,pendingTruth,pendingFan,pendingDryer);benchPending=false;page=BENCH_REPORT;log("Đã lưu một lượt kiểm AI");}
   points[pointCount++%72]={now,{sample.currentA,sample.voltageV,sample.watts,sample.powerFactor},{sample.currentOK,sample.currentOK&&sample.electricalOK,sample.currentOK&&sample.electricalOK,sample.currentOK&&sample.electricalOK&&sample.pfOK}};alarms();dirty=true;
 }
 unsigned previousAccepted=0,previousOn=0;
 void retryNotice(unsigned attempt){say(attempt==0?"Đo lại 1/2":"Đo lại 2/2");}
 void beginCapture(){busy=true;captureRequested=false;dirty=true;}
 void tap(int x,int y){if(notice[0]&&y>=32&&y<57)return;for(int i=hitCount-1;i>=0;--i){const auto h=hits[i];if(x>=h.x&&x<h.x+h.w&&y>=h.y&&y<h.y+h.h){act(h.action);return;}}}
 // Tách thao tác chạm khỏi lệnh thực thi. Một thao tác chạm chỉ nên phát sinh một thay đổi trạng thái.
 void act(int a){
   dirty=true;
   if(a>=NAV&&a<NAV+PAGE_COUNT){
     Page target=Page(a-NAV);
     if(target==RESERVED12||target==RESERVED13)return;
     if(target==LOAD_SCENE)sceneReturn=page==HOME?HOME:LOADS;
     page=target;historyPage=0;return;
   }
   if(a>=LOAD&&a<LOAD+4){selectedLoad=a-LOAD;page=DETAIL;return;}
   if(a>=TRUTH&&a<TRUTH+4){if(benchPending){say("Đang thu lượt kiểm");return;}int j=a-TRUTH;if(j==0){fanMode=(fanMode+1)%3;truthMask=fanMode?truthMask|1:truthMask&~1u;}else if(j==3){dryerMode=(dryerMode+1)%7;truthMask=dryerMode?truthMask|8:truthMask&~8u;}else truthMask^=1u<<j;return;}
   if(a==DRY_TRIAL){
     if(dryTrial.armed){dryTrial.clear();say("Đã hủy thử");}
     else if(!dryerFresh()||sample.dryerClock.session)say("Bật tự đo khi máy sấy tắt");
     else {dryTrial.arm(now);say("Chờ máy sấy bật trong 2 phút");}
     return;
   }
   if(a==DRYER_DETAIL){selectedAlarm=5;page=ALARM_DETAIL;return;}
   if(a>=ALARM_SELECT&&a<ALARM_SELECT+5){selectedAlarm=a-ALARM_SELECT;page=ALARM_DETAIL;return;}
   switch(a){
   case TOUCH_CALIBRATE:touchCalibrationRequested=true;break;
   case CAPTURE:{if(benchPending){say("Đang chờ lượt kiểm AI");break;}captureRequested=true;page=HOME;}break;
   case ACK:{ackBits=alarmBits;log("Đã xác nhận cảnh báo");say("Đã ghi nhận; lỗi vẫn được theo dõi");}break;
   case BRIGHT:{say("Đèn nền DC cố định khi kiểm");}break;
   case INTERVAL:{settings.interval=settings.interval==0?5:settings.interval==5?10:settings.interval==10?15:settings.interval==15?30:0;platform.saveSettings(settings);}break;
   case LIMIT:{settings.currentLimit=settings.currentLimit>=2.0f?0.5f:settings.currentLimit+0.5f;platform.saveSettings(settings);}break;
   case AUTO:if(autoMonitor){autoMonitor=false;captureRequested=false;sample.dryerClock={};alarms();log("Dừng tự đo");break;}{if(benchPending){say("Đang chờ lượt kiểm AI");break;}autoMonitor=true;captureRequested=true;lastCapture=now;log(autoMonitor?"Bật giám sát theo đợt":"Dừng giám sát theo đợt");}break;
   case TREND_CHANNEL:trendChannel=(trendChannel+1)%4;break;
   case WINDOW:trendSeconds=trendSeconds==300?900:trendSeconds==900?3600:300;break;
   case WAVE_CH:waveChannel=1-waveChannel;break;
   case PREV:if(page==MENU)menuPage=0;else if(historyPage>0)--historyPage;break;
   case NEXT:if(page==MENU)menuPage=1;else if((historyPage+1)*5<int(std::min(eventCount,32u)))++historyPage;break;
   case BENCH_RUN:if(!benchPending){autoMonitor=false;benchPending=true;pendingTruth=truthMask;pendingFan=fanMode;pendingDryer=dryerMode;captureRequested=true;log("Bắt đầu lượt kiểm có nhãn");say("Đã chốt nhãn trước lượt đo");}break;
   case BENCH_EXPORT:{bench.exportRecords(platform,demo);say("Đã xuất nhật ký kiểm qua USB");}break;
   case TREND_FREEZE:trendFrozen=!trendFrozen;trendAt=now;if(trendFrozen){std::memcpy(frozenPoints,points,sizeof points);frozenCount=pointCount;}break;
   case REF_FREEZE:{if(!fresh()){say("Cần lượt đo mới hợp lệ");break;}autoMonitor=false;reference.freeze(sample.currentA,sampledAt);log("Chốt mẫu để đối chiếu dòng");}break;
   case REF_STEP:refStep=refStep<.05f?.1f:.01f;break;
   case REF_DOWN:case REF_UP:if(reference.frozen)reference.referenceA=std::max(0.f,std::min(20.f,reference.referenceA+(a==REF_UP?refStep:-refStep)));break;
   case REF_SAVE:{if(reference.save(now)){log("Đã lưu đối chiếu thủ công");say("Đã lưu, giữ nguyên hệ số I");}else say("Chốt lại mẫu mới trong 60 giây");}break;
   case REF_EXPORT:{if(!reference.count){say("Chưa lưu đối chiếu nào");break;}char line[300];std::snprintf(line,sizeof line,"HMI_REFERENCE,{\"source\":\"%s\",\"count\":%lu,\"captured_ms\":%lu,\"SCT_A\":%.6f,\"reference_A\":%.3f,\"last_difference_A\":%.6f,\"MAE_A\":%.6f,\"manual_pair\":true}",demo?"SIMULATION":"DEVICE",(unsigned long)reference.count,(unsigned long)reference.savedAt,reference.savedSct,reference.savedReference,reference.lastDifference,reference.sumAbsoluteError/reference.count);platform.emit(line);say("Đã xuất bản đối chiếu");}break;
   case ACK_ONE:{ackBits|=alarmBits&(1<<selectedAlarm);log("Đã nhận một cảnh báo");}break;
   case RESET_SESSION:{confirmAction=RESET_SESSION;confirmReturn=page;page=CONFIRM;}break;
   case CONFIRM_NO:page=confirmReturn;confirmAction=0;break;
   case CONFIRM_YES:if(confirmAction==RESET_SESSION){stats=StationStats{};const uint32_t nextSession=bench.session+1;bench=Bench{};bench.session=nextSession;reference=ReferenceCheck{};pointCount=0;trendFrozen=false;benchPending=false;captureRequested=false;log("Đã tạo phiên thống kê mới");confirmAction=0;page=SESSION;}break;
   default:break;
   }
 }
 // Dựng màn hình theo trang đang chọn. Kết quả xuất phát từ nhánh đo và T18, giao diện không tự chạy lại mô hình.
 void render(Canvas& c){
   if(unsigned(page)>=unsigned(PAGE_COUNT)||page==RESERVED12||page==RESERVED13)page=HOME;
   hitCount=0;c.rect(0,0,320,240,BG);
   const char* titles[]={"NILM / STATION","Sơ đồ hệ thống","Đồ thị số đo","Dạng sóng ADC","Thiết bị","Chi tiết AI","Cảnh báo","Nhật ký sự kiện","Vận hành","Cài đặt hệ thống","Thông tin trạm","Hiệu chuẩn","","","Trợ lý kiểm tra","Chất lượng đo","Phiên giám sát","Kiểm thử AI","Đối chiếu dòng","Hướng dẫn","Chi tiết cảnh báo","Kết quả kiểm AI","Phiên mới","Năng lực hệ","Mô hình tải"};
   if(page!=LOAD_SCENE)header(c,titles[page]);char b[96];
   switch(page){
   case HOME:{
     const bool validAI=fresh() && sample.electricalOK && sample.aiOK;
     const unsigned known=validAI ? sample.accepted & (sample.fanWaiting?14u:15u) : 0u;
     c.homeAppliances(sample.on & known,(now/150u)%12u);
     hits[hitCount++]={0,32,232,147,NAV+LOAD_SCENE};
     const char* shortNames[]={"Quạt","LED","Laptop","Sấy"};
     const int lx[]={2,179,12,151},ly[]={70,70,162,162};
     for(int j=0;j<4;j++){
       const bool ok=known&(1u<<j),on=sample.on&(1u<<j);
       std::snprintf(b,sizeof b,"%s %s",shortNames[j],ok?loadState(j):"--");
       label(c,lx[j],ly[j],b,10,ok?(on?GREEN:MUTED):AMBER);
       hits[hitCount++]={lx[j],ly[j]-4,53,21,LOAD+j};
     }
     const Sample& meter=sample;
     const bool meterFresh=fresh();
     bool powerOK=meterFresh&&meter.electricalOK;
     label(c,236,37,"Công suất tổng",10,MUTED);
     if(powerOK){
       double watts=double(meter.watts);
       std::snprintf(b,sizeof b,std::fabs(watts)<10.?"%.1f W":"%.0f W",watts);
     }
     else std::snprintf(b,sizeof b,"-- W");
     label(c,236,48,b,strlen(b)>5?18:28,powerOK?GREEN:AMBER);
     c.line(236,81,315,81,LINE);
     const char* meterNames[]={"Điện áp","Dòng điện","Hệ số PF"};
     const char* formats[]={"%.1f V","%.3f A","%.2f"};
     float values[]={meter.voltageV,meter.currentA,meter.powerFactor};
     for(int j=0;j<3;j++){
       int y=84+j*30;
       bool valid=meterFresh&&(j==1?meter.currentOK:meter.electricalOK)&&(j!=2||meter.pfOK);
       if(valid)std::snprintf(b,sizeof b,formats[j],double(values[j]));
       else std::snprintf(b,sizeof b,"--");
       label(c,237,y,meterNames[j],10,MUTED);label(c,237,y+12,b,13,valid?TEXT:AMBER);
     }
     button(c,10,181,95,22,"Đo một lượt",CAPTURE);
     button(c,106,179,104,28,autoMonitor?"Tạm dừng":"Đo tiếp",AUTO,autoMonitor);
     // The previous result stays visible. Only exceptions need a message.
     const char* warning=!haveSample?(busy?"Đang đo":"Chưa có mẫu"):!sample.currentOK?"Lỗi đo":!fresh()?"Dữ liệu cũ":
       !sample.electricalOK?"Lỗi số đo":known!=15u?"Tải chưa rõ":sample.nilmCaution?"Gần ngưỡng":sample.pilotDomain?"Lệch điện áp":sample.noLoad?"Không tải":sample.lowSignal?"Tín hiệu yếu":busy?"Đang đo":"";
     if(alarmBits&32){
       std::snprintf(b,sizeof b,"Sấy %lu:%02lu",(unsigned long)(sample.dryerClock.seconds/60),(unsigned long)(sample.dryerClock.seconds%60));
       c.rect(213,180,103,23,dryerStage>=2?0x841D2C:0x754009,4);
       label(c,219,185,b,11,TEXT);hits[hitCount++]={213,180,103,23,DRYER_DETAIL};
     }else if(*warning)label(c,213,185,warning,10,haveSample&&(!sample.currentOK||!sample.electricalOK)?RED:AMBER);
     break;}
   case PROCESS:{
     const char* names[]={"SCT / ZMPT","AD7606","ESP32-S3"};for(int i=0;i<3;++i){int x=10+i*104;box(c,x,43,92,45);label(c,x+7,51,names[i],11);label(c,x+7,68,i==0?"Đầu đo":i==1?"2 kSPS / đợt":"AI tại thiết bị",10,MUTED);if(i<2){c.line(x+92,65,x+103,65,CYAN);}}
     c.line(264,88,264,104,CYAN);c.line(48,104,264,104,CYAN);
     for(int i=0;i<4;++i){int x=10+i*77;c.line(x+35,104,x+35,115,CYAN);box(c,x,115,71,47);label(c,x+6,123,loadNames[i],11);label(c,x+6,142,loadState(i),10,loadColor(i));hits[hitCount++]={x,115,71,47,LOAD+i};}
     label(c,14,175,"Suy ra trạng thái từ tín hiệu tổng",11,MUTED);label(c,14,190,"Giám sát • chưa có relay điều khiển",10,MUTED);break;}
   case TREND:{
     const char* names[]={"I (A)","U (V)","P (W)","PF"};
     button(c,10,38,90,26,trendSeconds==300?"5 phút":trendSeconds==900?"15 phút":"60 phút",WINDOW,true);
     button(c,106,38,113,26,names[trendChannel],TREND_CHANNEL,true);
     button(c,225,38,85,26,trendFrozen?"Tiếp tục":"Giữ hình",TREND_FREEZE,trendFrozen);
     const Point* series=trendFrozen?frozenPoints:points;const unsigned count=trendFrozen?frozenCount:pointCount;const uint32_t at=trendFrozen?trendAt:now;
     const unsigned n=std::min(count,72u);float low=0,high=trendChannel==0?.02f:trendChannel==1?1.f:trendChannel==2?1.f:.1f;bool found=false;
     for(unsigned k=0;k<n;++k){auto p=series[(count-n+k)%72];if(p.valid[trendChannel]&&uint32_t(at-p.time)<=uint32_t(trendSeconds)*1000){float v=p.value[trendChannel];if(!found){low=high=v;found=true;}else{low=std::min(low,v);high=std::max(high,v);}}}
     float pad=std::max((high-low)*.12f,trendChannel==0?.002f:trendChannel==3?.02f:1.f);high+=pad;low=trendChannel==1?low-pad:std::min(0.f,low-pad);
     for(int g=0;g<4;++g){int y=76+g*34;c.line(51,y,307,y,LINE);std::snprintf(b,sizeof b,trendChannel==0?"%.3f":trendChannel==3?"%.2f":"%.0f",high-(high-low)*g/3);label(c,4,y-4,b,10,MUTED);}
     bool prev=false;int px=0,py=0;uint32_t pt=0;
     for(unsigned k=0;k<n;++k){auto p=series[(count-n+k)%72];uint32_t age=uint32_t(at-p.time);if(age>uint32_t(trendSeconds)*1000||!p.valid[trendChannel]){prev=false;continue;}int x=307-int(age*256ull/(trendSeconds*1000));int y=178-int((p.value[trendChannel]-low)/(high-low)*102);
       if(prev&&uint32_t(p.time-pt)<=uint32_t(settings.interval+5)*1000)c.line(px,py,x,y,CYAN);c.rect(x-1,y-1,3,3,CYAN);px=x;py=y;pt=p.time;prev=true;}
     label(c,51,187,"72 điểm gần nhất • ngắt khi mất mẫu",10,MUTED);if(!found)label(c,95,119,"Chưa có dữ liệu",12,MUTED);break;}
   case WAVE:{
     button(c,10,38,128,26,waveChannel?"V2 / dòng điện":"V1 / điện áp",WAVE_CH,true);label(c,149,45,"50 ms • bỏ DC",10,MUTED);
     for(int g=0;g<5;++g)c.line(15,75+g*25,305,75+g*25,LINE);
     if(fresh()){float peak=.001f;for(float v:sample.wave[waveChannel])if(std::isfinite(v))peak=std::max(peak,std::fabs(v));for(int i=1;i<100;++i)c.line(15+(i-1)*290/99,125-int(sample.wave[waveChannel][i-1]/peak*45),15+i*290/99,125-int(sample.wave[waveChannel][i]/peak*45),waveChannel?CYAN:BLUE);std::snprintf(b,sizeof b,"Biên ±%.3f V tại ADC",peak);label(c,15,184,b,11,MUTED);}else label(c,79,116,"Chờ dữ liệu hợp lệ",12,AMBER);break;}
   case LOADS:{
     for(int j=0;j<4;++j){int y=37+j*35;box(c,10,y,300,33);label(c,20,y+9,loadNames[j],13);label(c,215,y+10,loadState(j),11,loadColor(j));hits[hitCount++]={10,y,300,33,LOAD+j};}button(c,10,178,300,25,"Mô hình tải",NAV+LOAD_SCENE);break;}
   case LOAD_SCENE:{
     const bool usable=fresh() && sample.electricalOK && sample.aiOK;
     unsigned known=usable ? sample.accepted & 15u : 0u;
     if(sample.fanWaiting) known &= ~1u;
     c.appliances(sample.on & known, (now / 150u) % 12u);
     button(c,2,2,55,23,"Trở về",NAV+sceneReturn,false,11);
     if(busy)c.rect(307,9,7,7,CYAN,3);
     c.rect(0,217,320,23,SURFACE);
     const char* names[]={"Quạt","LED","Laptop","Sấy"};
     for(int j=0;j<4;++j){
       bool valid=(known & (1u<<j))!=0;
       bool on=(sample.on & (1u<<j))!=0;
       char status[32];std::snprintf(status,sizeof status,"%s %s",names[j],valid?(on?"BẬT":"TẮT"):"--");
       label(c,3+j*80,224,status,11,valid?(on?GREEN:MUTED):AMBER);
     }
     break;}
   case DETAIL:{
     box(c,10,40,300,46);label(c,20,49,loadNames[selectedLoad],18);label(c,210,56,loadState(selectedLoad),12,loadColor(selectedLoad));
     label(c,13,94,reason(selectedLoad),12,loadColor(selectedLoad));
     if(fresh()&&sample.aiOK&&sample.boardModel){
       std::snprintf(b,sizeof b,"FLTD   %d%d%d%d",sample.inferredFanSpeed,int((sample.on>>1)&1u),int((sample.on>>2)&1u),sample.inferredDryerMode);
       label(c,15,122,b,14,sample.nilmCaution?AMBER:GREEN);
       label(c,15,150,sample.nilmCaution?"Gần ngưỡng, nên đối chiếu":"Đã xuất đủ bốn trạng thái",11,sample.nilmCaution?AMBER:TEXT);
     }else{
       if(fresh()&&sample.pilotDomain)std::snprintf(b,sizeof b,"Dạng áp khác vùng học");
       else if(fresh() && sample.nilmReason>0)std::snprintf(b,sizeof b,"Chưa xuất mã  /  Lỗi %d",sample.nilmReason);
       else std::snprintf(b,sizeof b,"Chưa có kết quả mới");
       label(c,15,123,b,11,AMBER);
     }
     label(c,15,169,"F quạt    L đèn    T sạc    D sấy",10,MUTED);
     std::snprintf(b,sizeof b,"Liên tiếp %u lượt cùng trạng thái",fresh()?stats.streak[selectedLoad]:0);label(c,13,187,b,10,MUTED);break;}
   case ALARMS:{
     const char* names[]={"Chất lượng dữ liệu", "Dữ liệu quá hạn", "AI chưa xác định", "Ngưỡng dòng theo dõi", "Lệch miền điện áp"};
     const auto& d=sample.dryerClock;
     const bool activeDry=dryerFresh() && d.session;
     const uint32_t dc=(alarmBits&32)?(dryerStage>=2?RED:AMBER):activeDry?CYAN:MUTED;
     box(c,10,34,300,25,CARD,dc);
     label(c,18,40,d.quick||dryTrial.armed?"Thử máy sấy":"Máy sấy",11);
     if(activeDry&&d.cool)std::snprintf(b,sizeof b,"%s / Không nhắc",loadState(3));
     else if(activeDry)std::snprintf(b,sizeof b,"%lu:%02lu   %s",(unsigned long)(d.seconds/60),(unsigned long)(d.seconds%60),
       (ackBits&32)?"Đã nhận":d.level()>=3?"Kiểm tra ngay":d.level()==2?"Cho máy nghỉ":d.level()?"Nhắc sớm":"Đang chạy");
     else std::snprintf(b,sizeof b,"%s",!autoMonitor?"Cần tự đo":!dryerFresh()?"Chờ số đo":"Tắt");
     label(c,128,40,b,11,dc);hits[hitCount++]={10,34,300,25,DRYER_DETAIL};
     for(int i=0;i<5;++i){
       const int y=61+i*22;
       bool active=alarmBits&(1<<i),seen=ackBits&(1<<i);
       box(c,10,y,300,20);label(c,18,y+4,names[i],11);
       const char* mark=active?(seen?"ĐÃ NHẬN":(i==4?"LỆCH ÁP":"CÓ LỖI")):
           i==4&&(!fresh()||!sample.pilotValid)?"CHƯA ĐO":i==4&&sample.pilotAmber?"THEO DÕI":"BÌNH THƯỜNG";
       label(c,220,y+5,mark,10,active?(i==4?RED:AMBER):i==4&&fresh()&&sample.pilotAmber?AMBER:MUTED);
       hits[hitCount++]={10,y,300,21,ALARM_SELECT+i};
     }
     button(c,10,172,150,28,"Xác nhận cảnh báo",ACK);label(c,169,180,"Không xóa nguyên nhân",10,MUTED);break;}
   case HISTORY:{
     int n=int(std::min(eventCount,32u));for(int i=0;i<5;++i){int idx=historyPage*5+i;if(idx>=n)break;const auto& e=events[(eventCount-1-idx)%32];int y=40+i*27;std::snprintf(b,sizeof b,"%02lu:%02lu",(unsigned long)(e.time/60000),(unsigned long)(e.time/1000%60));label(c,10,y,b,10,MUTED);label(c,50,y,e.message,10,e.severity==2?RED:e.severity==1?AMBER:TEXT);c.line(10,y+21,310,y+21,LINE);}
     button(c,10,179,70,25,"Trước",PREV);button(c,240,179,70,25,"Sau",NEXT);std::snprintf(b,sizeof b,"RAM %d/32 • trang %d",n,historyPage+1);label(c,95,187,b,10,MUTED);break;}
   case MENU:{
     const char* labels[]={"Sơ đồ hệ thống","Dạng sóng","Chất lượng đo","Trợ lý kiểm tra","Phiên giám sát","Kiểm thử AI","Đối chiếu dòng","Nhật ký sự kiện","Cài đặt","Hiệu chuẩn","Năng lực hệ","Hướng dẫn"};const Page ps[]={PROCESS,WAVE,QUALITY,ASSIST,SESSION,BENCH,REFERENCE,HISTORY,SETTINGS,CALIBRATION,CAPABILITIES,HELP};
     for(int j=0;j<6;++j){int k=menuPage*6+j;button(c,10+(j%2)*155,39+(j/2)*46,145,39,labels[k],NAV+ps[k]);}
     button(c,10,177,75,27,"Trước",PREV);button(c,235,177,75,27,"Tiếp",NEXT);label(c,130,185,menuPage?"2 / 2":"1 / 2",11,MUTED);break;}
   case SETTINGS:{
     button(c,10,40,145,35,"Đèn nền DC",BRIGHT);
     if(settings.interval==0)std::snprintf(b,sizeof b,"Nhanh · chu kỳ 2 s");
     else std::snprintf(b,sizeof b,"Nghỉ %d s",settings.interval);
     button(c,165,40,145,35,b,INTERVAL);
     std::snprintf(b,sizeof b,"Ngưỡng I %.1f A",settings.currentLimit);button(c,10,81,145,35,b,LIMIT);
     button(c,165,81,145,35,autoMonitor?"Tạm dừng":"Đo tiếp",AUTO,autoMonitor);
     button(c,10,122,145,35,"Thông tin trạm",NAV+SYSTEM);button(c,165,122,145,35,"Căn cảm ứng",TOUCH_CALIBRATE);
     button(c,10,163,300,35,"Trở về tổng quan",NAV+HOME);break;}
   case SYSTEM:{
     c.rect(11,36,44,50,0xFFFFFF,5);scada_brand::drawLogoLarge(c,16,40);
     label(c,64,45,"HỌC VIỆN CÔNG NGHỆ",11);label(c,64,61,"BƯU CHÍNH VIỄN THÔNG",11,CYAN);
     const char* lines[]={"ESP32-S3 / AD7606 / MCP6022","TFT ST7789 • 320 x 240","AI: 4 tải + nấc quạt / sấy","Thu 2 giây / 4000 mẫu mỗi đợt","Nhật ký & xu hướng: RAM","Wi-Fi / MQTT trực tiếp từ ESP32-S3"};for(int j=0;j<6;++j)label(c,14,93+j*14,lines[j],11,j?MUTED:CYAN);label(c,14,183,"Quạt 1/2 • sấy 6 nấc • laptop • đèn",10,MUTED);break;}
   case CALIBRATION:{
     box(c,10,40,300,59);label(c,20,49,"Hệ số đo T18 / R3",13,CYAN);label(c,20,74,"KV = 614,2518   KI = 20,2335",11);
     label(c,15,111,"Góc bù pha: 28,03 độ",13);label(c,15,133,"Đối chứng khi thu: PZEM-004T",11,AMBER);label(c,15,157,"Đối chiếu nhiều mốc, không tự sửa hệ số.",10,MUTED);button(c,10,177,300,27,"Mở công cụ đối chiếu dòng",NAV+REFERENCE);break;}
   case ASSIST:{
     const char *title,*a,*d,*e;uint32_t col=CYAN;
     if(!haveSample){title="Bắt đầu một lượt đo";a="Chọn Đo một lượt ở trang Tổng quan.";d="Hệ thống sẽ kiểm dữ liệu trước khi nhận dạng.";e="Chưa có dữ liệu không đồng nghĩa tải đã tắt.";}
     else if(!sample.currentOK){title="Ưu tiên kiểm đường đo";col=RED;a="Lượt vừa rồi không qua kiểm tra dữ liệu.";d="Xem số mẫu, timing và mã lỗi ở Chất lượng.";e="Chưa thể kết luận nhiễu hay dây bị hở.";}
     else if(!fresh()){title="Cần cập nhật lượt mới";col=AMBER;a="Số đang thấy thuộc lượt đo trước.";d="Đo lại hoặc bật giám sát theo đợt.";e="Trạng thái tải được chuyển sang CHƯA RÕ.";}
     else if(!sample.aiOK||sample.accepted!=15){title="AI còn tải chưa chắc";col=AMBER;a="Chạm tải CHƯA RÕ để xem mã lỗi.";d="Giữ điều kiện ổn định, kiểm một lượt mới.";e="Dùng Kiểm thử AI để lưu nhãn thực tế.";}
     else {title="Dữ liệu hiện dùng được";a="Đã qua kiểm dữ liệu và chính sách nhận dạng.";d="Đây chưa phải chứng nhận độ chính xác.";e="Thử thêm tổ hợp ở một phiên độc lập.";}
     box(c,10,40,300,44);label(c,20,53,title,14,col);label(c,13,97,a,10);label(c,13,120,d,10,MUTED);label(c,13,143,e,10,MUTED);
     button(c,10,175,145,29,"Chất lượng đo",NAV+QUALITY);button(c,165,175,145,29,"Kiểm thử AI",NAV+BENCH);break;}
   case QUALITY:{
     box(c,10,39,300,31);label(c,19,48,!haveSample?"CHƯA ĐO":!sample.currentOK?"LỖI DỮ LIỆU":!fresh()?"DỮ LIỆU CŨ":"LƯỢT ĐO HỢP LỆ",12,fresh()?GREEN:AMBER);
     const char* names[]={"Mẫu / lỗi / bỏ","Tốc độ lấy mẫu","DC / trôi V2","Thời gian AI","Heap sau AI"};
     for(int j=0;j<5;++j){int y=79+j*20;label(c,13,y,names[j],10,MUTED);
       if(!haveSample||!sample.diagnostics)std::snprintf(b,sizeof b,"--");
       else if(j==0)std::snprintf(b,sizeof b,"%u / %u / %u",sample.frameCount,sample.invalidFrames,sample.skippedFrames);
       else if(j==1)std::snprintf(b,sizeof b,"%.1f Hz",sample.sampleRateHz);
       else if(j==2)std::snprintf(b,sizeof b,"%.3f V / %.4f V/s",sample.biasV,sample.driftVPerSecond);
       else if(j==3)std::snprintf(b,sizeof b,"%lu ms",(unsigned long)sample.inferenceMs);
       else std::snprintf(b,sizeof b,"%lu KB",(unsigned long)(sample.freeHeap/1024));
       label(c,158,y,b,10);}
     label(c,13,184,haveSample?sample.error:"Chưa có mã kiểm tra",10,haveSample&&sample.currentOK?CYAN:AMBER);break;}
   case SESSION:{
     const char* names[]={"Lượt đo","Hợp lệ","AI đủ 4 tải"};uint32_t values[]={stats.attempts,stats.valid,stats.aiComplete};
     for(int j=0;j<3;++j){int x=10+j*103;box(c,x,40,94,52);label(c,x+9,47,names[j],10,MUTED);std::snprintf(b,sizeof b,"%lu",(unsigned long)values[j]);label(c,x+9,65,b,18,j?CYAN:TEXT);}
     if(stats.valid){std::snprintf(b,sizeof b,"Min %.3f  /  Max %.3f A",stats.low,stats.high);label(c,13,104,b,12);std::snprintf(b,sizeof b,"TB các lượt %.3f A  /  SD %.3f",stats.mean,stats.deviation());label(c,13,127,b,10,MUTED);}
     else label(c,13,110,"Chưa có lượt đo hợp lệ",12,MUTED);
     if(stats.deltaAvailable&&fresh())std::snprintf(b,sizeof b,"Chênh hai lượt gần nhất: %+.3f A",stats.delta);else std::snprintf(b,sizeof b,"Chưa đủ hai lượt mới liên tiếp");label(c,13,150,b,10,MUTED);
     button(c,10,178,145,26,"Phiên mới",RESET_SESSION);button(c,165,178,145,26,"Nhật ký",NAV+HISTORY);break;}
   case BENCH:{
     label(c,13,38,"Chọn đúng tải đang bật • nhãn tách khỏi AI",10,MUTED);
     const char* dryerTruth[]={"TẮT","G1 mát","G2 mát","G1 vừa","G2 vừa","G1 max","G2 max"};
     for(int j=0;j<4;++j){int y=59+j*28;const char* mode=!(truthMask&(1<<j))?"TẮT":j==0?(fanMode==1?"SỐ 1":"SỐ 2"):j==3?dryerTruth[dryerMode]:"BẬT";
       button(c,10,y,300,25,loadNames[j],TRUTH+j,truthMask&(1<<j));label(c,211,y+6,mode,11,truthMask&(1<<j)?CYAN:MUTED);}
     button(c,10,178,145,27,benchPending?"Đang chờ đo":"Chốt nhãn & đo",BENCH_RUN);button(c,165,178,145,27,"Xem kết quả",NAV+BENCH_REPORT);break;}
   case BENCH_REPORT:{
     if(!bench.total){label(c,18,78,"Chưa có lượt kiểm có nhãn",14,MUTED);button(c,10,150,300,40,"Bắt đầu kiểm thử",NAV+BENCH);break;}
     const auto& r=bench.last;
     const char* verdict=!r.valid?"LỖI DỮ LIỆU":!r.displayed()?"KHÔNG XUẤT MÃ":r.matches()?"ĐÚNG CẢ BỐN VÀ NẤC":"SAI MÃ HOẶC NẤC";
     box(c,10,39,300,27);label(c,20,46,verdict,12,r.matches()?GREEN:AMBER);
     label(c,128,71,"Thực tế",10,MUTED);label(c,223,71,"AI",10,MUTED);
     const auto state=[](int j,unsigned mask,int f,int d)->const char*{
        if(!(mask&(1u<<j)))return "TẮT";
        if(j==0)return f==1?"SỐ 1":"SỐ 2";
        if(j==3){const char* mode[]={"?","G1 mát","G2 mát","G1 vừa","G2 vừa","G1 max","G2 max"};return mode[(d>=1&&d<=6)?d:0];}
        return "BẬT";
     };
     for(int j=0;j<4;++j){int y=89+j*16;
       const char* actual=state(j,r.truth,r.fanMode,r.dryerMode);
       const char* guess=r.displayed()?state(j,r.predicted,r.predictedFan,r.predictedDryer):"CHƯA RÕ";
       label(c,13,y,loadNames[j],11);label(c,128,y,actual,10);
       label(c,223,y,guess,10,std::strcmp(guess,actual)?AMBER:CYAN);
     }
     std::snprintf(b,sizeof b,"Đúng %lu / %lu   •   Sai %lu",(unsigned long)bench.exact,(unsigned long)bench.total,(unsigned long)bench.wrong);label(c,13,154,b,10,TEXT);
     std::snprintf(b,sizeof b,"Chưa rõ %lu   •   Lỗi %lu",(unsigned long)bench.uncertain,(unsigned long)bench.invalid);label(c,13,169,b,10,MUTED);
     button(c,10,185,145,20,"Xuất USB / JSON",BENCH_EXPORT);button(c,165,185,145,20,"Lượt tiếp",NAV+BENCH);break;}
   case REFERENCE:{
     box(c,10,39,300,53);label(c,20,46,reference.frozen?"MẪU SCT ĐÃ CHỐT":"ĐỐI CHIẾU THỦ CÔNG",10,MUTED);
     if(reference.frozen)std::snprintf(b,sizeof b,"SCT %.3f / Đối chiếu %.2f A",reference.frozenA,reference.referenceA);
     else if(reference.count)std::snprintf(b,sizeof b,"Sai lệch cuối %+.3f A",reference.lastDifference);
     else std::snprintf(b,sizeof b,"Chốt mẫu rồi nhập dòng đối chiếu");label(c,20,65,b,12,CYAN);
     button(c,10,101,92,30,"Giảm",REF_DOWN);std::snprintf(b,sizeof b,"Bước %.2f",refStep);button(c,112,101,96,30,b,REF_STEP);button(c,218,101,92,30,"Tăng",REF_UP);
     button(c,10,140,145,29,"Chốt mẫu mới",REF_FREEZE);button(c,165,140,145,29,"Lưu đối chiếu",REF_SAVE);
     if(reference.count)std::snprintf(b,sizeof b,"%lu mốc • MAE %.3f A",(unsigned long)reference.count,reference.sumAbsoluteError/reference.count);else std::snprintf(b,sizeof b,"Giữ cùng tải • không tự sửa hệ số");label(c,13,181,b,10,MUTED);button(c,260,178,50,26,"USB",REF_EXPORT);break;}
   case HELP:{
     const char* lines[]={"1. Xem tuổi dữ liệu trước khi đọc số.","2. Chạm tải để xem vì sao AI quyết định.","3. CHƯA RÕ: chưa đủ bằng chứng bật/tắt.","4. Kiểm thử: nhập trạng thái thật rồi đo.","5. Giữ hình đồ thị không dừng lấy mẫu.","6. Nền sấy nóng có thể che tải quạt nhỏ."};
     for(int j=0;j<6;++j)label(c,13,42+j*23,lines[j],10,j?MUTED:TEXT);button(c,10,179,300,25,"Thông tin trạm & phiên bản",NAV+SYSTEM);break;}
   case ALARM_DETAIL:{
     if(selectedAlarm==5){
       const auto& d=sample.dryerClock;
       const uint32_t col=(alarmBits&32)?(d.level()>=2?RED:AMBER):CYAN;
       box(c,10,39,300,43,CARD,col);
       if(dryerFresh()&&d.cool)std::snprintf(b,sizeof b,"Sấy %s   /   Không nhắc",loadState(3));
       else if(dryerFresh()&&d.session)std::snprintf(b,sizeof b,"Sấy %s    %lu:%02lu",loadState(3),(unsigned long)(d.seconds/60),(unsigned long)(d.seconds%60));
       else std::snprintf(b,sizeof b,"Máy sấy   %s",!autoMonitor?"Cần tự đo":!dryerFresh()?"Chờ số đo":"Tắt");
       label(c,20,51,b,14,col);
       label(c,13,89,dryerFresh()&&d.cool?"Gió mát chỉ nhắc khi thử.":dryTrial.armed?"Đã bật thử. Chờ máy sấy chạy.":d.level()>=3&&dryerFresh()?"Kiểm tra ngay, tắt khi không dùng.":d.level()==2&&dryerFresh()?"Hãy tắt và cho máy nghỉ.":d.level()==1?"Kiểm tra nếu máy sấy vẫn chạy.":"Chỉ nhắc khi dùng nhiệt.",12,col);
       label(c,13,111,d.quick||dryTrial.armed?"Thử: 15, 30 và 45 giây.":"Nhắc sau 5, 10 và 15 phút dùng nhiệt.",11,TEXT);
       label(c,13,130,d.quick||dryTrial.armed?"Mở web để nhận Zalo lúc 30 và 45 s.":"Sau đó nhắc lại mỗi 3 phút.",11,MUTED);
       label(c,13,150,"Không đo nhiệt, không tự ngắt điện.",11,MUTED);
       if(dryerFresh()&&!d.session)button(c,10,178,145,27,dryTrial.armed?"Hủy thử":"Thử 45 giây",DRY_TRIAL,dryTrial.armed);
       else if(alarmBits&32)button(c,10,178,145,27,(ackBits&32)?"Đã xác nhận":"Xác nhận",ACK_ONE);
       button(c,165,178,145,27,"Cảnh báo",NAV+ALARMS);break;
     }
     const char* names[]={"Chất lượng dữ liệu","Quá hạn cập nhật","AI chưa xác định","Dòng vượt ngưỡng","Lệch miền điện áp"};
     box(c,10,39,300,42);label(c,20,51,names[selectedAlarm],14,alarmBits&(1<<selectedAlarm)?AMBER:GREEN);
     const char* rows[5][3]={{"Kiểm mã lỗi và thông số từng lượt.","Phần mềm chưa xác nhận được mối hàn.","Lấy lượt mới sau khi kiểm đường đo."},{"Giá trị cũ không phải giá trị hiện tại.","Đo mới hoặc bật đo định kỳ.","Hạn chờ tối thiểu 15 giây."},{"Một hoặc nhiều tải chưa được chốt.","Xem sự đồng thuận và điểm hỗ trợ.","Không đổi thành TẮT khi chưa rõ."},{"Ngưỡng do người dùng đặt để theo dõi.","Đối chiếu tải thật và hệ đo.","Cảnh báo này không tự ngắt điện."},{"Dạng áp khác các đợt đã học.","Kiểm lại nấc và trạng thái tải.","So sánh khi điện áp ổn định."}};
     for(int j=0;j<3;++j)label(c,13,88+j*22,rows[selectedAlarm][j],11,MUTED);
     if(selectedAlarm==4){
       if(fresh()&&sample.pilotValid)std::snprintf(b,sizeof b,"%s",sample.pilotDomain?"Ngoài vùng đã học":"Trong vùng đã học");
       else std::snprintf(b,sizeof b,"Chưa có điểm mới");
       label(c,13,154,b,11,(fresh()&&sample.pilotDomain)?AMBER:CYAN);
     }
     button(c,10,178,145,27,"Xác nhận mục này",ACK_ONE);button(c,165,178,145,27,"Trợ lý kiểm tra",NAV+ASSIST);break;}
   case CONFIRM:{
     label(c,15,53,"Tạo phiên thống kê mới?",18);label(c,15,91,"Xóa bộ đếm, đồ thị và kiểm thử trong RAM.",10,MUTED);label(c,15,114,"Mô hình và hệ số đo được giữ nguyên.",10,MUTED);label(c,15,137,"Nên xuất kết quả kiểm trước khi xóa.",10,AMBER);
     button(c,10,172,145,32,"Giữ phiên hiện tại",CONFIRM_NO);button(c,165,172,145,32,"Tạo phiên mới",CONFIRM_YES);break;}
   case CAPABILITIES:{
     const char* names[]={"Dòng RMS + AI 4 tải","Kiểm thử có nhãn","Đồ thị & log RAM","U / I / P / PF","Wi-Fi / MQTT"};const char* state[]={"ĐÃ TÍCH HỢP","ĐÃ TÍCH HỢP","ĐÃ TÍCH HỢP","ĐÃ TÍCH HỢP","ĐÃ TÍCH HỢP"};
     for(int j=0;j<5;++j){int y=40+j*28;box(c,10,y,300,24);label(c,18,y+6,names[j],10);label(c,202,y+6,state[j],10,j<3?CYAN:MUTED);}
     label(c,13,187,"Giá trị thiếu không được thay bằng số giả.",10,MUTED);break;}
   case RESERVED12:case RESERVED13:case PAGE_COUNT:break;

   }
   if(page!=LOAD_SCENE)footer(c);
   if(demo){c.rect(145,3,81,23,0x423423,4);label(c,151,9,"MÔ PHỎNG",10,AMBER);}
   if(notice[0]){c.rect(8,32,304,25,0x23465A,5);label(c,14,39,notice,10,TEXT);}
   dirty=false;
 }
};
} // namespace scada
