// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   R7Packed.h
// Quy ước đóng gói mẫu để tiết kiệm bộ nhớ. Khi đọc lại cần khôi phục đúng độ rộng và dấu của từng trường.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <Arduino.h>

namespace r7_packed {
inline void put(uint8_t*& target,uint32_t word,unsigned n) {
  for(unsigned j=0;j<n;++j){*target++=word&255;word>>=8;}
}
template<class Sample>
void row(const Sample& s,uint8_t* bytes) {
  put(bytes,s.slot,2);put(bytes,s.tUs,4);put(bytes,s.status,1);
  for(auto code:s.codes)put(bytes,s.status?0u:static_cast<uint16_t>(code),2);
}
// Đọc mốc thời gian trên bo. Gửi dữ liệu qua cổng nối tiếp.
inline bool writeAll(const uint8_t* data,size_t size) {
  const uint32_t start=millis();
  while(size && uint32_t(millis()-start)<250) {
    const size_t done=Serial.write(data,size);
    data+=done;size-=done;
    if(size)delay(1);
  }
  return !size;
}
// Gửi dữ liệu qua cổng nối tiếp.
template<class Sample>
bool send(const Sample* samples,unsigned count,bool reliable=false) {
  constexpr unsigned width=23, batch=32;
  uint8_t data[width*batch+1];
  uint32_t crc=0xffffffffu;
  for(unsigned i=0;i<count;++i){
    row(samples[i],data);
    for(unsigned n=0;n<width;++n){
      crc^=data[n];
      for(unsigned b=0;b<8;++b)crc=(crc>>1)^((crc&1u)?0xedb88320u:0u);
    }
  }
  Serial.printf("RAW_PACKED_V1 %u %u %08lx\n",count,count*width,static_cast<unsigned long>(~crc));
  for(unsigned i=0;i<count;i+=batch){
    const unsigned n=min(batch,count-i);
    for(unsigned j=0;j<n;++j)row(samples[i+j],data+width*j);
    size_t size=n*width;
    if(reliable) {
      if(i+n==count)data[size++]='\n';
      if(!writeAll(data,size))return false;
    }else Serial.write(data,size);
  }
  if(!reliable)Serial.write(static_cast<uint8_t>('\n'));
  return true;
}
}
