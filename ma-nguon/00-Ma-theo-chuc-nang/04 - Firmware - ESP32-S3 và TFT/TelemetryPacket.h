// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   TelemetryPacket.h
// Đưa cùng số đo, mã nhận dạng và cờ hợp lệ vào bản tin. Trường không biết khác giá trị số bằng 0.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#include "VoltisIdentity.h"
#include "EnergyCounter.h"
#pragma once
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstring>
namespace nilm_iot {
// Mã mô hình và cấu hình giúp máy chủ nhận biết đúng nguồn đo. Không dùng số thứ tự bản tin để xác định phiên bản mô hình.
constexpr const char* MODEL=VOLTIS_SHA256;
constexpr const char* PROFILE="b7cd1c924eff501e5e4f860b0444496a0582835083368f193de54b0f4654c872";
constexpr unsigned MAX_PACKET=2304;
// Chép các trường của cùng lượt vào một cấu trúc. Dữ liệu chưa hợp lệ phải đi cùng cờ tương ứng khi chuyển sang tác vụ mạng.
struct Snapshot {
 voltis_trial::Total energy{};
 bool dryKnown=false,dryTest=false;uint8_t dryLevel=0;uint32_t drySession=0,drySeconds=0;
 int8_t pilotFan=-1,pilotDryer=-1;bool pilotCaution=false;
 int8_t fanShadow=-1;
 int8_t contextFan=-1;
 int8_t firstFanEdge=-1;
 float fanShadowScore=0;
 uint64_t sequence=0,start_us=0,end_us=0,utc_ms=0;
 float U=0,I=0,P=0,PF=0,Hz=0,fs=0;
 uint32_t count=0,valid=0,skipped=0,warmup_errors=0,clipped=0,inference_ms=0;
 uint32_t heap=0,min_heap=0,largest_block=0,stack_free=0,dropped=0;
 unsigned accepted=0,on=0;
 bool meter_ok=false,pf_ok=false,ai_ok=false;
 bool pilotValid=false,pilotRed=false,pilotAmber=false,pilotDomain=false;float pilotRatio=0.f;
};
inline bool safeId(const char* s){if(!s||!*s||strlen(s)>40)return false;for(;*s;++s)if(!((*s>='a'&&*s<='z')||(*s>='A'&&*s<='Z')||(*s>='0'&&*s<='9')||*s=='_'||*s=='-'))return false;return true;}
inline bool quality(const Snapshot& s){return s.count==4000&&s.valid==4000&&!s.skipped&&!s.warmup_errors&&!s.clipped&&s.meter_ok&&std::isfinite(s.U)&&std::isfinite(s.I)&&std::isfinite(s.P);}
// Đường truyền có giới hạn chiều dài gói. Kiểm tra dung lượng còn lại khi ghép các trường để tránh gửi JSON thiếu phần cuối.
inline bool encode(const Snapshot& s,const char* id,const char* boot,uint64_t sent_us,unsigned net_heap,unsigned net_stack,int rssi,char* out,size_t cap){
 if(!safeId(id)||!safeId(boot)||s.sequence==0||s.end_us<s.start_us||sent_us<s.end_us)return false;
 const bool q=quality(s);char utc[32],u[32],i[32],p[32],pf[32],hz[32];
 auto decimal=[](char* dst,uint64_t value){
  char reversed[20];unsigned count=0;
  do{reversed[count++]=char('0'+value%10);value/=10;}while(value);
  for(unsigned n=0;n<count;++n)dst[n]=reversed[count-1-n];
  dst[count]=0;
 };
 char sequence[21],start[21],end[21],sent[21];
 decimal(sequence,s.sequence);decimal(start,s.start_us);decimal(end,s.end_us);decimal(sent,sent_us);
 if(s.utc_ms)decimal(utc,s.utc_ms);else strcpy(utc,"null");
 // Dùng null khi kết quả không hữu hạn hoặc cờ không hợp lệ. Gửi số 0 ở đây sẽ làm giao diện hiểu sai thành không tải.
 auto num=[](char* dst,float n,bool ok){if(ok&&std::isfinite(n))snprintf(dst,32,"%.7g",double(n));else strcpy(dst,"null");};
 num(u,s.U,s.meter_ok);num(i,s.I,s.meter_ok);num(p,s.P,s.meter_ok);num(pf,s.PF,s.pf_ok);num(hz,s.Hz,s.ai_ok);
 size_t used=0;
 {const int n=snprintf(out+used,cap-used,"{\"schema\":\"nilm-direct-v1\",\"source\":\"LIVE\",\"device_id\":\"%s\",\"boot_id\":\"%s\",\"sequence\":%s,\"timestamp_utc_ms\":%s,\"clock\":\"%s\",\"firmware\":\"" VOLTIS_KIND "\",\"model_sha256\":\"%s\",\"profile_sha256\":\"%s\"",id,boot,sequence,utc,s.utc_ms?"SNTP":"UNSYNCED",MODEL,PROFILE);if(n<0||size_t(n)>=cap-used)return false;used+=size_t(n);}
 {const int n=snprintf(out+used,cap-used,",\"electrical\":{\"U_V\":%s,\"I_A\":%s,\"P_W\":%s,\"PF\":%s,\"Hz\":%s}",u,i,p,pf,hz);if(n<0||size_t(n)>=cap-used)return false;used+=size_t(n);}
 auto append=[&](const char* value){
  const size_t length=strlen(value);
  if(length>=cap-used)return false;
  memcpy(out+used,value,length+1);used+=length;return true;
 };
 if(q&&s.ai_ok&&s.accepted==15&&s.pilotFan>=0&&s.pilotFan<=2&&s.pilotDryer>=0&&s.pilotDryer<=6){
    const int n=snprintf(out+used,cap-used,",\"pilot_fltd\":\"%d%d%d%d\",\"pilot_caution\":%s",int(s.pilotFan),int((s.on>>1)&1u),int((s.on>>2)&1u),int(s.pilotDryer),s.pilotCaution?"true":"false");
    if(n<0||size_t(n)>=cap-used)return false;
    used+=size_t(n);
 }else if(!append(",\"pilot_fltd\":null,\"pilot_caution\":false"))return false;
 // session is boot-local. null denotes a manual, uncertain or unobserved interval.
 if(q && s.dryKnown && s.ai_ok && s.accepted==15 && (bool(s.on&8u)==(s.drySession!=0))){
    const int n=snprintf(out+used,cap-used,",\"dryer_run\":[%lu,%lu]",(unsigned long)s.drySession,(unsigned long)s.drySeconds);
    if(n<0||size_t(n)>=cap-used)return false;
    used+=size_t(n);
    if(s.dryTest&&!append(",\"dryer_test\":true"))return false;
 }else if(!append(",\"dryer_run\":null"))return false;
 if(q&&s.pilotValid&&std::isfinite(s.pilotRatio)){
    const int n=snprintf(out+used,cap-used,",\"pilot_u3\":{\"suspected\":%s,\"ratio\":%.7g,\"watch\":%s,\"domain_shift\":%s}",s.pilotRed?"true":"false",double(s.pilotRatio),s.pilotAmber?"true":"false",s.pilotDomain?"true":"false");
    if(n<0||size_t(n)>=cap-used)return false;
    used+=size_t(n);
 }else if(!append(",\"pilot_u3\":null"))return false;
 if(q && s.fanShadow>=0 && std::isfinite(s.fanShadowScore)){
   const int n=snprintf(out+used,cap-used,",\"fan_trial\":{\"on\":%s,\"score\":%.7g}",
       s.fanShadow?"true":"false",double(s.fanShadowScore));
   if(n<0||size_t(n)>=cap-used)return false;
   used+=size_t(n);
 }
 if(q && s.contextFan>=0){
   const int n=snprintf(out+used,cap-used,",\"fan_context_trial\":{\"on\":%s}",s.contextFan?"true":"false");
   if(n<0||size_t(n)>=cap-used)return false;
   used+=size_t(n);
 }
 if(q && s.firstFanEdge>=0){
   const char* decision=s.firstFanEdge==2?"pending":s.firstFanEdge==1?"on":"off";
   const int n=snprintf(out+used,cap-used,",\"fan_edge_trial\":\"%s\"",decision);
   if(n<0||size_t(n)>=cap-used)return false;
   used+=size_t(n);
 }
 const char* labels[]={",\"appliances\":{\"FAN\":",",\"LAMP\":",",\"LAPTOP\":",",\"HAIRDRYER\":"};
 for(unsigned b=0;b<4;++b){
  const unsigned mask=1u<<b;
  if(!append(labels[b]))return false;
  // Xét mặt nạ riêng cho từng thiết bị để phân biệt thiết bị tắt với trạng thái chưa được chấp nhận.
  if(!q || !(s.accepted&mask)){if(!append("null"))return false;}
  else if(s.on&mask){if(!append("true"))return false;}
  else if(!append("false"))return false;
 }
 if(!append("}"))return false;
 {const int n=snprintf(out+used,cap-used,",\"quality\":{\"valid\":%s,\"captured\":%u,\"valid_slots\":%u,\"skipped\":%u,\"warmup_errors\":%u,\"clipped\":%u,\"inference_ok\":%s}",q?"true":"false",s.count,s.valid,s.skipped,s.warmup_errors,s.clipped,s.ai_ok?"true":"false");if(n<0||size_t(n)>=cap-used)return false;used+=size_t(n);}
 {const int n=snprintf(out+used,cap-used,",\"timing\":{\"start_monotonic_us\":%s,\"end_monotonic_us\":%s,\"sent_monotonic_us\":%s,\"inference_ms\":%u}",start,end,sent,s.inference_ms);if(n<0||size_t(n)>=cap-used)return false;used+=size_t(n);}
 {const int n=snprintf(out+used,cap-used,",\"resources\":{\"heap\":%u,\"min_heap\":%u,\"largest_block\":%u,\"stack_free\":%u,\"net_heap\":%u,\"net_stack_free\":%u}",s.heap,s.min_heap,s.largest_block,s.stack_free,net_heap,net_stack);if(n<0||size_t(n)>=cap-used)return false;used+=size_t(n);}
 if(!std::isfinite(s.energy.wh)||s.energy.wh<0)return false;
 {const int n=snprintf(out+used,cap-used,",\"energy\":{\"wh\":%.9f,\"covered_us\":%llu,\"gaps\":%llu,\"pairs\":%llu}",
 s.energy.wh,(unsigned long long)s.energy.covered_us,(unsigned long long)s.energy.gaps,(unsigned long long)s.energy.pairs);
 if(n<0||size_t(n)>=cap-used)return false;
 used+=size_t(n);}
 {const int n=snprintf(out+used,cap-used,",\"network\":{\"dropped\":%u,\"rssi\":%d,\"qos\":1,\"retain\":false}}",s.dropped,rssi);if(n<0||size_t(n)>=cap-used)return false;used+=size_t(n);}
 return true;
}
}
