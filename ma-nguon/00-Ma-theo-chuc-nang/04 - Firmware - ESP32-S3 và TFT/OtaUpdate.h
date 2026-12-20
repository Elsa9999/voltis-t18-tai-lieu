// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   OtaUpdate.h
// Điều phối cập nhật từ xa. Kiểm tra bản đề nghị và chọn lúc thích hợp để ghi flash nhằm hạn chế gián đoạn chu kỳ đo.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include "OtaTrust.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <esp_ota_ops.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>

namespace release_ota {
// Các thành phần của Offer dùng chung trạng thái khai báo trong khối này.
struct Offer { uint8_t digest[32]; uint32_t length; };
static QueueHandle_t offers;
static std::atomic<bool> pending{false};
static unsigned long lastCheck;
constexpr size_t headerBytes=76;

inline bool get(WiFiClientSecure& tls, HTTPClient& http,const String& path){
  tls.setCACert(otaCert);
  tls.setHandshakeTimeout(4);
  http.setConnectTimeout(2500);
  http.setTimeout(3500);
  return http.begin(tls,String(otaUrl)+path) && http.GET()==HTTP_CODE_OK;
}
// Sao chép theo số byte chỉ định.
inline bool unpack(const uint8_t* m,size_t n,Offer& o){
  const auto* app=esp_ota_get_app_description();
  if(n<=headerBytes || n>headerBytes+72 || memcmp(m,"NILMOTA1",8) ||
     memcmp(m+8,app->app_elf_sha256,32))return false;
  memcpy(&o.length,m+40,4);
  if(o.length<256 || o.length>0x200000)return false;
  uint8_t hash[32];mbedtls_sha256_ret(m,headerBytes,hash,0);
  mbedtls_pk_context pk;mbedtls_pk_init(&pk);
  bool valid=mbedtls_pk_parse_public_key(&pk,(const unsigned char*)otaKey,sizeof otaKey)==0 &&
     mbedtls_pk_verify(&pk,MBEDTLS_MD_SHA256,hash,sizeof hash,m+headerBytes,n-headerBytes)==0;
  mbedtls_pk_free(&pk);
  if(valid)memcpy(o.digest,m+44,32);
  return valid;
}
// Only the network task checks offers. Flash writes run in the idle main loop.
// Đọc mốc thời gian trên bo. Trao đổi dữ liệu giữa các tác vụ bằng hàng đợi.
inline void poll(){
  if(!offers || pending.load() || millis()-lastCheck<60000 || time(nullptr)<1704067200)return;
  lastCheck=millis();
  WiFiClientSecure tls;HTTPClient http;
  if(!get(tls,http,"/manifest"))return;
  uint8_t manifest[headerBytes+72];int n=http.getSize();Offer offer{};
  if(n<=int(headerBytes)||n>int(sizeof manifest))return;
  if(http.getStream().readBytes(manifest,n)!=size_t(n)||!unpack(manifest,n,offer))return;
  pending.store(true);
  if(xQueueSend(offers,&offer,0)!=pdTRUE)pending.store(false);
}
inline bool install(const Offer& o){
  const auto* slot=esp_ota_get_next_update_partition(nullptr);
  if(!slot || slot==esp_ota_get_running_partition() || slot->size<o.length)return false;
  char path[66]="/";
  for(unsigned i=0;i<32;i++)snprintf(path+1+i*2,3,"%02x",o.digest[i]);
  WiFiClientSecure tls;HTTPClient http;
  if(!get(tls,http,path)||http.getSize()!=int(o.length))return false;
  esp_ota_handle_t handle;
  if(esp_ota_begin(slot,o.length,&handle)!=ESP_OK)return false;
  mbedtls_sha256_context sha;mbedtls_sha256_init(&sha);mbedtls_sha256_starts_ret(&sha,0);
  uint8_t chunk[1024],hash[32];size_t written=0;
  while(written<o.length){
    size_t need=std::min(sizeof chunk,size_t(o.length-written));
    if(http.getStream().readBytes(chunk,need)!=need || esp_ota_write(handle,chunk,need)!=ESP_OK)break;
    mbedtls_sha256_update_ret(&sha,chunk,need);written+=need;delay(1);
  }
  mbedtls_sha256_finish_ret(&sha,hash);mbedtls_sha256_free(&sha);
  if(written!=o.length || memcmp(hash,o.digest,32)){esp_ota_abort(handle);return false;}
  return esp_ota_end(handle)==ESP_OK && esp_ota_set_boot_partition(slot)==ESP_OK;
}
// Gửi dữ liệu qua cổng nối tiếp. Trao đổi dữ liệu giữa các tác vụ bằng hàng đợi.
inline void applyWhenIdle(){
  Offer o{};
  if(!offers||xQueueReceive(offers,&o,0)!=pdTRUE)return;
  Serial.println("OTA_INSTALL_BEGIN");
  if(install(o)){Serial.println("OTA_IMAGE_VERIFIED");ESP.restart();}
  Serial.println("OTA_INSTALL_FAILED");pending.store(false);
}
}
