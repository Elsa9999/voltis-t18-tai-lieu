// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   DualWiFi.h
// Chọn mạng sẵn có và thử lại theo trạng thái. Tách việc thử Wi-Fi khỏi nhịp thu để khi tắt điểm phát điện thoại bo vẫn đo được.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Network task owns the policy. No scans while connected, no delay() in the ADC loop.
namespace pairwifi {
enum Link : int { NONE=0, HOME=1, BACKUP=2, TRIAL=3 };
enum Result : int { IDLE=0, WAITING=1, SAVED=2, NO_WIFI=3, NO_MQTT=4, STORAGE=5, REMOVED=6, DUPLICATE=7, STOPPED=8 };
// Các thành phần của Profile dùng chung trạng thái khai báo trong khối này.
struct Profile { char name[33]; char key[65]; };
static_assert(sizeof(Profile)==98,"v1 profile size");
inline void wipe(void *buf,size_t n){volatile unsigned char *b=(volatile unsigned char*)buf;while(n--)*b++=0;}
inline int digit(char c){
 if(c>='0'&&c<='9')return c-'0';
 if(c>='a'&&c<='f')return c-'a'+10;
 if(c>='A'&&c<='F')return c-'A'+10;
 return -1;
}
// Kiểm tra tên mạng và mật khẩu trong cấu trúc có kích thước cố định. Không đưa nội dung thật của các trường này vào nhật ký.
inline bool valid(const Profile &p){
 if(p.name[32]||p.key[64]||!p.name[0])return false;
 for(const char *s=p.name;*s;s++)if((unsigned char)*s<32||*s==127)return false;
 size_t n=strlen(p.key);
 if(n<8||n>63)return false;
 for(size_t i=0;i<n;i++)if((unsigned char)p.key[i]<32||(unsigned char)p.key[i]>=127)return false;
 return true;
}
// Giải mã từng trường với giới hạn vùng chứa. Từ chối cấu hình dang dở để tránh làm hỏng cấu hình đang dùng.
inline bool parseField(char *out,size_t cap,const char* in,size_t n){
 if(!n||n%2||n/2>=cap)return false;
 for(size_t i=0;i<n;i+=2){
  int hi=digit(in[i]),lo=digit(in[i+1]);if(hi<0||lo<0||!(hi|lo))return false;
  out[i/2]=char((hi<<4)|lo);
 }
 out[n/2]=0;return true;
}
inline bool decode(const char *hex,Profile &p){
 const char* space=strchr(hex,' ');
 return space&&parseField(p.name,sizeof p.name,hex,space-hex)
   &&parseField(p.key,sizeof p.key,space+1,strlen(space+1))&&valid(p);
}
// Các thao tác của Policy gồm tick, trial, check, accept.
struct Policy {
 Link trying=NONE;
 uint32_t since=0,downSince=0;
 bool joined=false,wanTried=false;
 // Return a new target only when the radio actually needs to change.
 // Tách việc đã vào Wi-Fi khỏi việc đã nối MQTT. Broker gặp sự cố không có nghĩa mạng Wi-Fi nhà sai mật khẩu.
 Link tick(uint32_t now,bool home,bool wifi,bool mqtt){
  if(trying==TRIAL)return NONE;
  Link next=NONE;
  if(trying==NONE)next=home?HOME:BACKUP;
  else if(wifi){
   if(!joined){joined=true;downSince=now;}
   if(mqtt){downSince=now;wanTried=false;}
   // One alternate-route probe per broker outage. A dead broker must not cause
   // endless switches between two otherwise healthy access points.
   else if(home&&!wanTried&&uint32_t(now-downSince)>=90000u){
    wanTried=true;next=trying==HOME?BACKUP:HOME;
   }
  }else if(joined)next=home?HOME:BACKUP;
  else if(uint32_t(now-since)>=15000u)next=(home&&trying==BACKUP)?HOME:BACKUP;
  if(next!=NONE){trying=next;since=now;joined=false;}
  return next;
 }
 void trial(uint32_t now){trying=TRIAL;since=now;joined=false;}
 Result check(uint32_t now,bool wifi,bool mqtt)const{
  if(trying!=TRIAL)return IDLE;
  // Chỉ xác nhận lưu cấu hình mới khi mạng và kênh dữ liệu đều sử dụng được.
  if(wifi&&mqtt)return SAVED;
  uint32_t age=now-since;
  if(!wifi&&age>=18000)return NO_WIFI;
  if(age>=45000)return NO_MQTT;
  return WAITING;
 }
 void accept(uint32_t now){trying=HOME;joined=true;wanTried=false;since=downSince=now;}
};
}
