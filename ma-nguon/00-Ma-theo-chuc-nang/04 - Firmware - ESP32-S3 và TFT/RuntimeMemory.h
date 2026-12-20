// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   RuntimeMemory.h
// Cấp bộ nhớ lúc chạy. Tổng dung lượng trống không đảm bảo còn một khối liên tục đủ cho bộ đệm cần cấp.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <Arduino.h>
#include <esp_heap_caps.h>
namespace nilm_runtime {
static bool psramTested=false,psramPassed=false;
static size_t testedBytes=0;
// Boot-only, ADC remains paused. A buffer larger than the data cache is checked
// with two address-dependent patterns; the allocation is released before use.
// Gửi dữ liệu qua cổng nối tiếp.
inline void checkPsram(){
 psramTested=true;psramPassed=false;testedBytes=0;
 if(psramFound()&&ESP.getPsramSize()>=1024*1024){
  constexpr size_t n=1024*1024;
  auto p=static_cast<volatile uint32_t*>(heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(p){
   psramPassed=true;testedBytes=n;
   for(unsigned pass=0;pass<2;++pass){
    for(size_t i=0;i<n/4;++i)p[i]=(uint32_t(i)*0x9e3779b9u)^ (pass?0xa5a5a5a5u:0x5a5a5a5au);
    for(size_t i=0;i<n/4;++i)if(p[i]!=((uint32_t(i)*0x9e3779b9u)^(pass?0xa5a5a5a5u:0x5a5a5a5au))){psramPassed=false;break;}
   }
   heap_caps_free(const_cast<uint32_t*>(p));
  }
 }
 Serial.printf("MEMORY_PROBE flash_bytes=%lu psram_found=%d psram_bytes=%lu test_bytes=%lu patterns=2 passed=%d internal_free=%lu internal_largest=%lu adc_started=0\n",
  (unsigned long)ESP.getFlashChipSize(),int(psramFound()),(unsigned long)ESP.getPsramSize(),
  (unsigned long)testedBytes,int(psramPassed),
  (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
}
}
