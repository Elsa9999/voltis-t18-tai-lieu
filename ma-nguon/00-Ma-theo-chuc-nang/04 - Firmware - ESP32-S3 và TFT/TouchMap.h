// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   TouchMap.h
// Ánh xạ tọa độ cảm ứng sang điểm trên màn hình. Cần hiệu chỉnh theo chiều đặt và kích thước để tránh chạm lệch nút.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

// Portable touch calibration and tap logic. No guessed screen coordinates.
namespace direct_touch {
// Các thành phần của Point dùng chung trạng thái khai báo trong khối này.
struct Point { float x,y;Point(float xx=0,float yy=0):x(xx),y(yy){} };
inline bool rawOK(float x,float y){return std::isfinite(x)&&std::isfinite(y)&&x>10&&x<4085&&y>10&&y<4085;}
// Tính độ lớn từ các thành phần bình phương.
inline float distance(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
// Các thao tác của Mapping gồm map, finite, fit.
struct Mapping {
 float c[6]{};float fitError=0,centreError=0;
 Point map(Point p)const{return {c[0]*p.x+c[1]*p.y+c[2],c[3]*p.x+c[4]*p.y+c[5]};}
 bool finite()const{for(float v:c)if(!std::isfinite(v))return false;return std::isfinite(fitError)&&std::isfinite(centreError)&&fitError>=0&&fitError<=8&&centreError>=0&&centreError<=12&&std::fabs(c[0]*c[4]-c[1]*c[3])>1e-9f;}
 bool fit(const Point* raw,const Point* target){
   float m[3][5]{};float xmin=4095,xmax=0,ymin=4095,ymax=0;
   for(int i=0;i<4;++i){if(!rawOK(raw[i].x,raw[i].y))return false;
     xmin=std::min(xmin,raw[i].x);xmax=std::max(xmax,raw[i].x);ymin=std::min(ymin,raw[i].y);ymax=std::max(ymax,raw[i].y);
     float v[3]={raw[i].x/4095.f,raw[i].y/4095.f,1};
     for(int a=0;a<3;++a){for(int b=0;b<3;++b)m[a][b]+=v[a]*v[b];m[a][3]+=v[a]*target[i].x;m[a][4]+=v[a]*target[i].y;}
   }
   if(xmax-xmin<1000||ymax-ymin<1000)return false;
   for(int k=0;k<3;++k){int p=k;for(int i=k+1;i<3;++i)if(std::fabs(m[i][k])>std::fabs(m[p][k]))p=i;
     if(std::fabs(m[p][k])<1e-7f)return false;
     if(p!=k)for(int j=k;j<5;++j)std::swap(m[p][j],m[k][j]);
     float div=m[k][k];for(int j=k;j<5;++j)m[k][j]/=div;
     for(int i=0;i<3;++i)if(i!=k){float f=m[i][k];for(int j=k;j<5;++j)m[i][j]-=f*m[k][j];}
   }
   c[0]=m[0][3]/4095.f;c[1]=m[1][3]/4095.f;c[2]=m[2][3];c[3]=m[0][4]/4095.f;c[4]=m[1][4]/4095.f;c[5]=m[2][4];
   fitError=0;for(int i=0;i<4;++i)fitError=std::max(fitError,distance(map(raw[i]),target[i]));
   // The centre is deliberately held out of the least-squares fit.
   if(!rawOK(raw[4].x,raw[4].y))return false;
   centreError=distance(map(raw[4]),target[4]);return finite();
 }
};
// Các thao tác của StableWindow gồm clear, add.
class StableWindow {
 Point p[8]{};
public:
 int count=0;
 void clear(){count=0;}
 bool add(Point v,Point& median){
   if(!rawOK(v.x,v.y)){clear();return false;}
   if(count<8)p[count++]=v;else{for(int i=1;i<8;++i)p[i-1]=p[i];p[7]=v;}
   if(count<8)return false;
   float x[8],y[8];for(int i=0;i<8;++i){x[i]=p[i].x;y[i]=p[i].y;}std::sort(x,x+8);std::sort(y,y+8);
   if(x[7]-x[0]>140||y[7]-y[0]>140)return false;
   median={(x[3]+x[4])*.5f,(y[3]+y[4])*.5f};return true;
 }
};
// Các thao tác của Tap gồm reset, active, feed.
class Tap {
 bool held=false,reject=false;int samples=0;uint32_t started=0,last=0;
 float xmin=0,xmax=0,ymin=0,ymax=0;Point end{};
public:
 // Đưa trạng thái đang lưu về mốc ban đầu.
 void reset(){held=false;reject=false;samples=0;}
 // Kết quả trả về theo nhánh của active gồm held.
 bool active()const{return held;}
 bool feed(bool down,bool valid,Point p,uint32_t now,Point& hit){
   if(down){
     if(!held){held=true;reject=false;samples=0;started=now;last=now;}
     if(!valid){if(uint32_t(now-last)>150)reject=true;return false;}
     if(!samples){xmin=xmax=p.x;ymin=ymax=p.y;}else{xmin=std::min(xmin,p.x);xmax=std::max(xmax,p.x);ymin=std::min(ymin,p.y);ymax=std::max(ymax,p.y);}
     if(xmax-xmin>12||ymax-ymin>12)reject=true;
     end=p;++samples;last=now;return false;
   }
   bool accept=held&&!reject&&samples>=3&&uint32_t(now-started)>=40&&uint32_t(now-last)<=150;
   hit=end;reset();return accept;
 }
};
// Các thao tác của Calibration gồm target, samples, verified, begin, fail, feed.
class Calibration {
 StableWindow window;Tap buttonTap;bool downBefore=false;
public:
 enum Stage{TARGET,LIFT,BUTTONS,READY,FAILED};
 Stage stage=TARGET;int point=0,button=0;uint32_t revision=0;
 Point raw[5]{};Mapping mapping;const char* message="Hold stylus on +";
 static Point target(int i){const Point t[5]={{40,40},{280,40},{280,200},{40,200},{160,120}};return t[i];}
 int samples()const{return window.count;}
 bool verified()const{return stage==READY;}
 void begin(){*this=Calibration{};++revision;}
 void fail(const char* why){stage=FAILED;message=why;++revision;}
 void feed(bool down,bool valid,Point p,uint32_t now){
   if(stage==FAILED||stage==READY)return;
   if(stage==TARGET){
     if(!down){window.clear();downBefore=false;return;}
     Point median;int old=window.count;
     if(valid&&window.add(p,median)){raw[point]=median;stage=LIFT;message="Captured - lift stylus";++revision;}
     else {if(!valid)window.clear();if(old!=window.count)++revision;}
   }else if(stage==LIFT&&!down){
     window.clear();if(point<4){++point;stage=TARGET;message="Hold stylus on +";}
     else {Point targets[5];for(int i=0;i<5;++i)targets[i]=target(i);
       if(!mapping.fit(raw,targets)){fail("XY quality failed - USB k retry");return;}
       stage=BUTTONS;button=0;buttonTap.reset();message="Tap 1 then 2 then 3";
     }++revision;
   }else if(stage==BUTTONS){
     Point hit;Point screen=valid?mapping.map(p):Point{};
     bool in=valid&&screen.x>=0&&screen.x<320&&screen.y>=0&&screen.y<240;
     if(buttonTap.feed(down,in,screen,now,hit)){
       int b=(hit.y>=90&&hit.y<160)?(hit.x>=15&&hit.x<101?0:hit.x>=117&&hit.x<203?1:hit.x>=219&&hit.x<305?2:-1):-1;
       if(b==button){++button;message="Correct - lift between taps";if(button==3){stage=READY;message="Direct touch verified";}}
       else {button=0;message="Wrong position - start at 1";}++revision;
     }
   }
   downBefore=down;
 }
};
// Validated mapping only; separate NVS namespace and exact hardware signature.
struct Record {
 uint32_t magic=0x54434631u,version=1,signature=0;
 Mapping mapping;uint32_t crc=0;
};
inline uint32_t crc32(const void* data,unsigned length){uint32_t c=0xffffffffu;auto p=static_cast<const uint8_t*>(data);while(length--){c^=*p++;for(int i=0;i<8;++i)c=(c>>1)^(0xedb88320u&uint32_t(-int(c&1)));}return ~c;}
inline uint32_t recordCRC(const Record& r){return crc32(&r,unsigned(reinterpret_cast<const uint8_t*>(&r.crc)-reinterpret_cast<const uint8_t*>(&r)));}
inline bool recordOK(const Record& r,uint32_t signature){return r.magic==0x54434631u&&r.version==1&&r.signature==signature&&r.crc==recordCRC(r)&&r.mapping.finite();}
} // namespace direct_touch
