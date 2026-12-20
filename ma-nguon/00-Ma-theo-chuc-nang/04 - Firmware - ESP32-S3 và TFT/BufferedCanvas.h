// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   BufferedCanvas.h
// Vùng vẽ tạm giúp hạn chế nhấp nháy. Khi dùng chung vùng nhớ cho tính toán và hiển thị phải đảm bảo hai bên không cùng ghi.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include "SceneAssets.h"
// Palette framebuffer doubles as FFT scratch only while no HMI painting occurs.
// Hash rows retain the physical LCD contents across scratch use.
// Các thao tác của ArduinoCanvas gồm index, span, ArduinoCanvas, invalidate, scratch, scratchBytes.
class ArduinoCanvas:public scada::Canvas {
 ScadaDisplay& lcd;
 alignas(8) uint8_t pixels[320*240]{};
 uint16_t* previous=nullptr;
 uint32_t colors[256]{},tileHash[30][20]{};uint16_t row[320]{};
 int colorCount=0;bool first=true;
 uint8_t index(uint32_t color){
   for(int j=0;j<colorCount;j++)if(colors[j]==color)return j;
   if(colorCount<255){colors[colorCount]=color;return colorCount++;}
   return 0;
 }
 void span(int x,int y,int w,uint8_t ink){if(y<0||y>=240||w<=0)return;int end=std::min(320,x+w);x=std::max(0,x);if(end>x)memset(pixels+y*320+x,ink,end-x);}
public:
 uint32_t lastFlushUs=0,lastPixels=0,flushCount=0;
 explicit ArduinoCanvas(ScadaDisplay& d):lcd(d){}
 void invalidate(){first=true;}
 // Kết quả trả về theo nhánh của scratch gồm pixels.
 void* scratch(){return pixels;}
 std::size_t scratchBytes()const{return sizeof pixels;}
 // Tính độ lớn từ các thành phần bình phương.
 void rect(int x,int y,int w,int h,uint32_t color,int radius=0)override{
   if(w<=0||h<=0)return;
   if(x==0&&y==0&&w==320&&h==240&&radius==0)colorCount=0;
   uint8_t ink=index(color);radius=std::min(radius,std::min(w,h)/2);
   for(int yy=std::max(0,y);yy<std::min(240,y+h);yy++){
     int inset=0,d=std::min(yy-y,y+h-1-yy);
     if(radius>0&&d<radius){int dy=radius-d-1;inset=radius-int(std::sqrt(float(radius*radius-dy*dy)));}
     span(x+inset,yy,w-2*inset,ink);
   }
 }
 void line(int x,int y,int xx,int yy,uint32_t color)override{
   uint8_t ink=index(color);int dx=abs(xx-x),dy=-abs(yy-y),sx=x<xx?1:-1,sy=y<yy?1:-1,e=dx+dy;
   while(true){if(x>=0&&x<320&&y>=0&&y<240)pixels[y*320+x]=ink;if(x==xx&&y==yy)break;int e2=2*e;if(e2>=dy){e+=dy;x+=sx;}if(e2<=dx){e+=dx;y+=sy;}}
 }
 void text(int x,int y,const char* s,int size,uint32_t color)override{scada_font::draw(*this,x,y,s,size,color);}
 // Reserve pixel index 255 for the RGB565 scene. UI text and buttons
 // keep their normal palette, and the existing dirty-tile transfer stays intact.
 unsigned sceneMask=0,scenePhase=0;
 uint32_t animatedTiles[30]{};
 uint16_t lastTilesExamined=0;
 bool compactScene=false;
 bool refreshHeader=false;
 void appliances(unsigned mask,unsigned phase)override{
   compactScene=false;sceneMask=mask;scenePhase=phase%12;memset(pixels,255,sizeof pixels);
 }
 void homeAppliances(unsigned mask,unsigned phase)override{
   compactScene=true;sceneMask=mask;scenePhase=phase%12;
   for(int y=32;y<179;++y)memset(pixels+y*320,255,232);
 }
 uint16_t scenePixel(int x,int y,bool* moving=nullptr)const{
   if(compactScene){x=std::max(0,std::min(319,(x-116)*210/147+160));y=4+(y-32)*210/147;}
   for(unsigned j=0;j<4;j++)if(sceneMask&(1u<<j)){
     const auto& r=scene_asset::regions[j];int xx=x-r.x,yy=y-r.y;
     if((unsigned)xx<(unsigned)r.w&&(unsigned)yy<(unsigned)r.h){
       if(moving)*moving=true;
       return r.pixels[(scenePhase*r.h+yy)*r.w+xx];
     }
   }
   return scene_asset::background[y*320+x];
 }
 void present(){presentFrom(pixels);}
 void animateFrom(const uint8_t* source,unsigned phase){
   if(!sceneMask || scenePhase==phase)return;
   scenePhase=phase;presentFrom(source,true);
 }
 void animate(unsigned phase){animateFrom(pixels,phase);}
 // Đọc mốc thời gian trên bo. Sao chép theo số byte chỉ định.
 void presentFrom(const uint8_t* source,bool animationOnly=false){
   if(!previous){
     previous=(uint16_t*)heap_caps_malloc(320*240*sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
     if(previous)first=true;
   }
   lastTilesExamined=0;
   if(!animationOnly)memset(animatedTiles,0,sizeof animatedTiles);
   const uint32_t started=micros();lastPixels=0;bool writing=false;
   lcd.setSwapBytes(true);
   for(int ty=0;ty<30;ty++)for(int tx=0;tx<20;tx++){
     const uint32_t bit=1u<<tx;
     if(animationOnly && !(animatedTiles[ty]&bit))continue;
     ++lastTilesExamined;
     bool moving=false;
     uint32_t hash=2166136261u;
     for(int y=0;y<8;y++)for(int x=0;x<16;x++){
       int px=tx*16+x,py=ty*8+y;
       uint8_t ink=source[py*320+px];
       uint16_t v;
       if(ink==255)v=scenePixel(px,py,&moving);
       else{uint32_t c=colors[ink];v=((c>>8)&0xF800)|((c>>5)&0x07E0)|((c>>3)&0x001F);}
       row[y*16+x]=v;hash=(hash^v)*16777619u;
     }
     if(moving&&!animationOnly)animatedTiles[ty]|=bit;
     const bool force=first||(!animationOnly && refreshHeader && ty<4);
     int left=0,right=15,top=0,bottom=7;
     if(previous){
       uint16_t* old=previous+(ty*20+tx)*128;
       if(!force){
         if(!memcmp(old,row,256))continue;
         left=16;right=-1;top=8;bottom=-1;
         for(int y=0;y<8;y++)for(int x=0;x<16;x++){
           const int k=y*16+x;
           if(old[k]!=row[k]){
             if(x<left)left=x;
             if(x>right)right=x;
             if(y<top)top=y;
             if(y>bottom)bottom=y;
           }
         }
       }
       memcpy(old,row,256);
     }else if(!force && hash==tileHash[ty][tx])continue;
     int w=right-left+1,h=bottom-top+1;
     if(!writing){lcd.startWrite();writing=true;}
     if(w!=16||h!=8){
       for(int y=0;y<h;y++)memmove(row+y*w,row+(y+top)*16+left,w*2);
     }
     lcd.pushImage(tx*16+left,ty*8+top,w,h,row);
     tileHash[ty][tx]=hash;lastPixels+=w*h;
   }
   if(!animationOnly)refreshHeader=false;
   if(writing){lcd.endWrite();++flushCount;}first=false;lastFlushUs=micros()-started;
 }
};
