// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   StationTools.h
// Các đại lượng phân tích bổ trợ trên trạm. Khi trình bày phải tách ước tính khỏi dữ liệu đo trực tiếp của từng tải.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include "VoltisIdentity.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

// Descriptive tools only. None of these values feeds the frozen classifier.
namespace scada {
// Các thao tác của StationStats gồm ingest, deviation.
struct StationStats {
 uint32_t attempts=0,valid=0,aiComplete=0,aiPartial=0;
 uint16_t streak[4]={}; unsigned lastOn=0,lastAccepted=0;
 uint32_t lastValidAt=0;bool previousValid=false,deltaAvailable=false;
 float low=0,high=0,lastCurrent=0,delta=0;double mean=0,m2=0;
 template<class S>void ingest(const S& s,uint32_t now,uint32_t maxGap){
   ++attempts;deltaAvailable=false;
   if(s.currentOK){
     ++valid;if(valid==1)low=high=s.currentA;
     low=std::min(low,s.currentA);high=std::max(high,s.currentA);
     const double d=s.currentA-mean;mean+=d/valid;m2+=d*(s.currentA-mean);
     if(previousValid&&uint32_t(now-lastValidAt)<=maxGap){delta=s.currentA-lastCurrent;deltaAvailable=true;}
     lastCurrent=s.currentA;
   }
   if(s.currentOK&&s.aiOK){if(s.accepted==15)++aiComplete;else ++aiPartial;}
   for(int j=0;j<4;++j){unsigned bit=1u<<j;
     if(!s.currentOK||!s.aiOK||!(s.accepted&bit))streak[j]=0;
     else if(previousValid&&uint32_t(now-lastValidAt)<=maxGap&&(lastAccepted&bit)&&!((lastOn^s.on)&bit))streak[j]=uint16_t(std::min(999u,unsigned(streak[j])+1));
     else streak[j]=1;
   }
   previousValid=s.currentOK;lastAccepted=s.currentOK&&s.aiOK?s.accepted:0;lastOn=s.on;
   if(s.currentOK)lastValidAt=now;
 }
 // Tính độ lớn từ các thành phần bình phương.
 double deviation()const{return valid>1?std::sqrt(m2/(valid-1)):0;}
};
// Các thao tác của BenchRecord gồm consistent, displayed, matches, displayed, code.
struct BenchRecord {
 uint32_t id=0,time=0;unsigned truth=0,predicted=0,accepted=0;
 uint8_t fanMode=0,dryerMode=0;
 int predictedFan=-1,predictedDryer=-1;
 bool valid=false,aiValid=false,caution=false;
 int reason=1;
 float current=0;
 static bool consistent(unsigned mask,int f,int d){
   return mask<=15u&&f>=0&&f<=2&&d>=0&&d<=6&&((f!=0)==bool(mask&1u))&&((d!=0)==bool(mask&8u));
 }
 bool displayed() const {
   return valid&&aiValid&&accepted==15u&&consistent(predicted,predictedFan,predictedDryer);
 }
 bool matches() const {
   return displayed()&&truth==predicted&&fanMode==predictedFan&&dryerMode==predictedDryer;
 }
 static void code(char (&s)[5],unsigned mask,int f,int d,bool ok){
   if(!ok||!consistent(mask,f,d)){std::snprintf(s,sizeof s,"----");return;}
   s[0]=char('0'+f);s[1]=char('0'+((mask>>1)&1u));s[2]=char('0'+((mask>>2)&1u));s[3]=char('0'+d);s[4]=0;
 }
};
// Các thao tác của Bench gồm add, exportRecords.
struct Bench {
 BenchRecord records[24]{};uint32_t session=1,total=0,invalid=0,exact=0,wrong=0,uncertain=0;
 uint32_t tp[4]{},fp[4]{},tn[4]{},fn[4]{},unknown[4]{};
 BenchRecord last;
 template<class S>void add(const S& s,uint32_t now,unsigned truth,int fan,int dryer){
   BenchRecord r;r.id=++total;r.time=now;r.truth=truth;r.predicted=s.on;r.accepted=s.accepted;
   r.valid=s.currentOK&&s.electricalOK;r.aiValid=s.aiOK;r.current=r.valid?s.currentA:0;r.fanMode=uint8_t(fan);r.dryerMode=uint8_t(dryer);
   r.predictedFan=s.inferredFanSpeed;r.predictedDryer=s.inferredDryerMode;r.caution=s.nilmCaution;r.reason=s.nilmReason;
   if(!r.valid)++invalid;
   else if(!r.displayed())++uncertain;
   else if(r.matches())++exact;
   else ++wrong;
   // Per-device counters below are binary diagnostics, independent of the exact FLTD score.
   for(int j=0;j<4;++j){const unsigned bit=1u<<j;
     if(!r.displayed()){++unknown[j];continue;}
     if(r.truth&bit){if(r.predicted&bit)++tp[j];else ++fn[j];}
     else {if(r.predicted&bit)++fp[j];else ++tn[j];}
   }
   last=r;records[(total-1)%24]=r;
 }
 template<class P>void exportRecords(P& p,bool demo)const{
   char line[640];p.emit("HMI_EXPORT_BEGIN type=benchmark schema=4");
   for(uint32_t i=total-std::min(total,24u);i<total;++i){const auto& r=records[i%24];
     char truth[5],shown[5];
     BenchRecord::code(truth,r.truth,r.fanMode,r.dryerMode,true);
     BenchRecord::code(shown,r.predicted,r.predictedFan,r.predictedDryer,r.displayed());
     std::snprintf(line,sizeof line,"HMI_TEST,{\"session\":%lu,\"id\":%lu,\"uptime_ms\":%lu,\"truth\":%u,\"predicted\":%u,\"accepted\":%u,\"valid\":%d,\"ai_valid\":%d,\"current_A\":%.6f,\"fan_mode\":%u,\"dryer_mode\":%u,\"truth_fltd\":\"%s\",\"shown_fltd\":\"%s\",\"exact\":%d,\"caution\":%d,\"reason\":%d,\"source\":\"%s\",\"model\":\"" VOLTIS_TAG "\",\"model_sha256\":\"" VOLTIS_SHA256 "\",\"label_source\":\"operator_before_capture\"}",
       (unsigned long)session,(unsigned long)r.id,(unsigned long)r.time,r.truth,r.predicted,r.accepted,r.valid,r.aiValid,r.current,unsigned(r.fanMode),unsigned(r.dryerMode),truth,shown,r.matches(),r.caution,r.reason,demo?"SIMULATION":"DEVICE");p.emit(line);
   }
   p.emit("HMI_EXPORT_END type=benchmark");
 }
};
// Các thao tác của ReferenceCheck gồm freeze, save.
struct ReferenceCheck {
 bool frozen=false;uint32_t capturedAt=0;float frozenA=0,referenceA=0;
 uint32_t count=0;float lastDifference=0,lastRelativePct=0;bool relativeAvailable=false;
 double sumAbsoluteError=0;
 float savedSct=0,savedReference=0;uint32_t savedAt=0;
 void freeze(float current,uint32_t at){frozen=true;capturedAt=at;frozenA=current;referenceA=std::round(current*100)/100;}
 // Ghi kết quả bằng cấu trúc trường mà các bước sau sẽ đọc.
 bool save(uint32_t now){
   if(!frozen||uint32_t(now-capturedAt)>60000||referenceA<0||!std::isfinite(referenceA))return false;
   lastDifference=frozenA-referenceA;relativeAvailable=referenceA>=.05f;
   lastRelativePct=relativeAvailable?100*lastDifference/referenceA:0;
   sumAbsoluteError+=std::fabs(lastDifference);++count;savedSct=frozenA;savedReference=referenceA;savedAt=capturedAt;frozen=false;return true;
 }
};
}
