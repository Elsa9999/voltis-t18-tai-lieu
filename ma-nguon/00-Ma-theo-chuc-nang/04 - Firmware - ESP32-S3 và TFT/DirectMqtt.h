// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   DirectMqtt.h
// Tác vụ mạng của bo nhận bản đo đã hoàn thành và gửi MQTT. Bộ đếm tích phân trên bo không phụ thuộc số lần mạng gửi thành công.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#include "VoltisIdentity.h"
#pragma once
#include <WiFi.h>
#include <esp_wifi.h>
#include "DualWiFi.h"
#include <Preferences.h>
#include <mqtt_client.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <cJSON.h>
#include <atomic>
#include <sys/time.h>
#include "TelemetryPacket.h"
#include "NetworkLifecycle.h"
#include "RuntimeMemory.h"
#include "NetworkPolicy.h"
#include "PilotRate.h"
#include "EnergyCounter.h"
#include <esp_system.h>
// Research integration only. Network credentials are provisioned at runtime into
// a dedicated namespace; default/no config means Wi-Fi remains OFF. No GPIO used.
#include "PzemJ8.h"
#include "OtaUpdate.h"
namespace nilmnet {
static std::atomic<bool> busy{false},connected{false},recycle{false},reload{false};
static QueueHandle_t mailbox=nullptr;static esp_mqtt_client_handle_t client=nullptr;
static nilmnet_lifecycle::StartOnce startOnce;static TaskHandle_t networkTask=nullptr;
static char device[41],boot[33],host[128],ssid[33],pass[65],user[41],password[129],ca[2048];
static char topic[128],statusTopic[128],will[192];static unsigned port=8883;
static voltis_trial::Counter energy;
static uint64_t sequence=0,startUs=0,endUs=0;static uint32_t dropped=0;
static std::atomic<bool> loaded{false};static bool secure=true;static char provision[4096];static size_t provisionN=0;static bool provisioning=false;
inline uint64_t mono(){return uint64_t(esp_timer_get_time());}
// Theo dõi cả tổng bộ nhớ trống lẫn khối liên tục lớn nhất. Có thể còn nhiều bộ nhớ nhưng thiếu một khối đủ lớn cho kết nối bảo mật.
inline uint32_t internalFree(){return heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);}
inline uint32_t internalLargest(){return heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);}
inline bool health(char* p,size_t cap){
 const int n=snprintf(p,cap,
  "{\"schema\":\"nilm-status-v1\",\"online\":true,\"boot_id\":\"%s\",\"firmware\":\"" VOLTIS_KIND "\",\"model_sha256\":\"%s\",\"profile_sha256\":\"%s\",\"uptime_ms\":%lu,\"reset_reason\":%u,\"mqtt_connected\":%s,\"wifi_connected\":%s,\"pipeline_busy\":%s,\"startup_adc_paused\":true,\"resources\":{\"heap\":%lu,\"min_heap\":%lu,\"internal_free\":%lu,\"internal_min\":%lu,\"internal_largest\":%lu,\"psram_total\":%lu,\"psram_free\":%lu,\"psram_test_bytes\":%lu,\"psram_test_passed\":%s,\"flash_bytes\":%lu,\"network_stack_free\":%lu}}",
  boot,nilm_iot::MODEL,nilm_iot::PROFILE,(unsigned long)millis(),unsigned(esp_reset_reason()),connected.load()?"true":"false",WiFi.status()==WL_CONNECTED?"true":"false",busy.load()?"true":"false",
  (unsigned long)ESP.getFreeHeap(),(unsigned long)ESP.getMinFreeHeap(),(unsigned long)internalFree(),
  (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),(unsigned long)internalLargest(),
  (unsigned long)ESP.getPsramSize(),(unsigned long)ESP.getFreePsram(),(unsigned long)nilm_runtime::testedBytes,
  nilm_runtime::psramPassed?"true":"false",(unsigned long)ESP.getFlashChipSize(),
  networkTask?(unsigned long)uxTaskGetStackHighWaterMark(networkTask):0ul);
 return n>0&&size_t(n)<cap;
}
inline bool sendHealth(esp_mqtt_client_handle_t c){char p[1200];return health(p,sizeof p)&&esp_mqtt_client_enqueue(c,statusTopic,p,0,1,1,true)>=0;}
// Gửi dữ liệu qua cổng nối tiếp.
inline void printHealth(){char p[1200];if(health(p,sizeof p)){Serial.print("IOT_STATUS ");Serial.println(p);}}

// Only non-secret connection diagnostics are sent over the local USB port.
static std::atomic<int> diagType{0},diagTls{0},diagSock{0},diagRefused{0},diagErrors{0};
inline void destroy();
// Single-slot USB handoff. Only the network worker can change Wi-Fi or NVS.
// USB receives non-secret states only. The existing nilmnet profile remains untouched.
static pairwifi::Profile homeProfile{},proposed{};
static std::atomic<int> homeRequest{0},homeResult{0},activeLink{0};
static std::atomic<bool> hasHome{false};
// Đọc cấu hình Wi-Fi nhà đã lưu để có lựa chọn khi không phát điểm truy cập từ điện thoại.
inline void loadHome(){
 Preferences prefs;
 pairwifi::wipe(&homeProfile,sizeof homeProfile);
 bool ok=false;
 if(prefs.begin("voltis_wifi",true)){
  ok=prefs.getBytesLength("home1")==sizeof homeProfile &&
     prefs.getBytes("home1",&homeProfile,sizeof homeProfile)==sizeof homeProfile &&
     pairwifi::valid(homeProfile);
  prefs.end();
 }
 if(!ok)pairwifi::wipe(&homeProfile,sizeof homeProfile);
 hasHome=ok;
}
inline bool saveHome(bool remove){
 Preferences prefs;
 if(!prefs.begin("voltis_wifi",false))return false;
 bool ok=remove?(!prefs.isKey("home1")||prefs.remove("home1")):
  prefs.putBytes("home1",&proposed,sizeof proposed)==sizeof proposed;
 prefs.end();
 loadHome();
 return ok && (remove?!hasHome.load():(hasHome.load()&&!memcmp(&homeProfile,&proposed,sizeof proposed)));
}
// Hoàn tất lần thử mạng mới trước khi thay cấu hình. Nếu mạng không dùng được vẫn cần một đường kết nối đã biết.
inline void finishHome(pairwifi::Result result){
 pairwifi::wipe(&proposed,sizeof proposed);
 homeResult=result;homeRequest=0;
}
inline bool requestHome(const char *msg){
 if(!networkTask||!loaded||homeRequest.load()||reload.load())return false;
 bool remove=!strcmp(msg,"CLEAR");
 if(!remove&&!pairwifi::decode(msg,proposed)){
  pairwifi::wipe(&proposed,sizeof proposed);return false;
 }
 homeResult=pairwifi::WAITING;homeRequest=remove?2:1;
 xTaskNotifyGive(networkTask);return true;
}
inline const char *targetName(pairwifi::Link link){
 return link==pairwifi::HOME?homeProfile.name:link==pairwifi::TRIAL?proposed.name:ssid;
}
inline void startLink(pairwifi::Link link){
 activeLink=0;destroy();recycle=false;
 WiFi.persistent(false);WiFi.setAutoReconnect(false);
 if(WiFi.getMode()&WIFI_MODE_STA)WiFi.disconnect(link==pairwifi::TRIAL,false);
 if(!WiFi.mode(WIFI_STA))return;
 const char *key=link==pairwifi::HOME?homeProfile.key:link==pairwifi::TRIAL?proposed.key:pass;
 WiFi.begin(targetName(link),key);
}
inline bool linkReady(pairwifi::Link link){
 if(link==pairwifi::NONE||WiFi.status()!=WL_CONNECTED||uint32_t(WiFi.localIP())==0)return false;
 wifi_ap_record_t ap{};
 return esp_wifi_sta_get_ap_info(&ap)==ESP_OK && !strncmp((const char*)ap.ssid,targetName(link),33);
}
inline void diagnose(){
 Serial.printf("WIFI_PAIR home=%d link=%d state=%d pending=%d\n",
  int(hasHome.load()),activeLink.load(),homeResult.load(),int(homeRequest.load()!=0));
 Serial.printf("NET_CHECK wifi=%d mqtt=%d clock=%d internal=%u largest=%u failures=%d type=%d tls=%d sock=%d refused=%d\n",
  int(WiFi.status()==WL_CONNECTED),int(connected.load()),int(time(nullptr)>=1704067200),
  unsigned(internalFree()),unsigned(internalLargest()),diagErrors.load(),diagType.load(),
  diagTls.load(),diagSock.load(),diagRefused.load());
}
// Nhận sự kiện kết nối để tác vụ mạng đổi trạng thái mà không chặn vòng lấy mẫu.
inline void event(void*,esp_event_base_t,int32_t id,void* data){
 auto e=static_cast<esp_mqtt_event_handle_t>(data);
 if(id==MQTT_EVENT_ERROR && e && e->error_handle){
   auto err=e->error_handle;
   ++diagErrors;diagType=int(err->error_type);
   diagTls=err->esp_tls_last_esp_err;diagSock=err->esp_transport_sock_errno;
   diagRefused=int(err->connect_return_code);
 }
 if(id==MQTT_EVENT_CONNECTED){connected=true;sendHealth(e->client);}
 if(id==MQTT_EVENT_DISCONNECTED){connected=false;recycle=true;}
}
// Nạp dữ liệu cho các bước xử lý bên dưới.
inline bool load(){
 Preferences p;if(!p.begin("nilmnet",true))return false;
 p.getString("id","").toCharArray(device,sizeof device);p.getString("host","").toCharArray(host,sizeof host);
 p.getString("ssid","").toCharArray(ssid,sizeof ssid);p.getString("wifi","").toCharArray(pass,sizeof pass);
 p.getString("user","").toCharArray(user,sizeof user);p.getString("pwd","").toCharArray(password,sizeof password);
 p.getString("ca","").toCharArray(ca,sizeof ca);port=p.getUInt("port",8883);secure=p.getBool("tls",true);p.end();
 return nilm_iot::safeId(device)&&!strcmp(device,user)&&*host&&*ssid&&*password&&port>0&&port<=65535&&(!secure||strstr(ca,"BEGIN CERTIFICATE"));
}
inline void destroy(){connected=false;if(client){esp_mqtt_client_stop(client);esp_mqtt_client_destroy(client);client=nullptr;}}
// Đồng hồ cần hợp lệ để kiểm tra thời hạn chứng thư. Kết nối Wi-Fi thành công chưa đồng nghĩa đã vào được MQTT.
inline bool connectClient(){
 if(secure&&time(nullptr)<1704067200)return false; // certificate dates require a valid clock
 if(!nilmnet_policy::canConnect(internalFree(),internalLargest()))return false;
 snprintf(topic,sizeof topic,"nilm/v1/%s/telemetry",device);snprintf(statusTopic,sizeof statusTopic,"nilm/v1/%s/status",device);
 snprintf(will,sizeof will,"{\"online\":false,\"boot_id\":\"%s\"}",boot);
 esp_mqtt_client_config_t c={};c.host=host;c.port=port;c.transport=secure?MQTT_TRANSPORT_OVER_SSL:MQTT_TRANSPORT_OVER_TCP;
 c.client_id=device;c.username=user;c.password=password;c.cert_pem=secure?ca:nullptr;
 c.skip_cert_common_name_check=false;c.disable_clean_session=0;c.keepalive=20;c.disable_auto_reconnect=true;
 c.network_timeout_ms=3000;c.reconnect_timeout_ms=5000;c.task_prio=1;c.task_stack=6144;c.buffer_size=256;c.out_buffer_size=nilm_iot::MAX_PACKET;
 c.lwt_topic=statusTopic;c.lwt_msg=will;c.lwt_qos=1;c.lwt_retain=1;
 client=esp_mqtt_client_init(&c);if(!client)return false;esp_mqtt_client_register_event(client,esp_mqtt_event_id_t(ESP_EVENT_ANY_ID),event,nullptr);
 if(esp_mqtt_client_start(client)!=ESP_OK){destroy();return false;}return true;
}
// Tách công việc mạng khỏi nhịp lấy mẫu. Khi mạng chậm, tủ vẫn phải tiếp tục tính và hiển thị tại chỗ.
inline void worker(void*){
 nilmnet_policy::PilotRate rate{};uint8_t priorTest=0;
 pairwifi::Policy network{};
 uint32_t lastConnect=millis()-5000,lastHealth=0;
 nilm_iot::Snapshot pending{};bool have=false;static char json[nilm_iot::MAX_PACKET];
 loadHome();
 for(;;){
  ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(200));if(busy.load())continue;
  if(reload.exchange(false)){
   destroy();WiFi.disconnect(true);activeLink=0;network={};loaded=load();have=false;
   if(homeRequest.load())finishHome(pairwifi::STOPPED);
   loadHome();
  }
  if(!loaded)continue;
  if(recycle.exchange(false)){destroy();have=false;}
  // Kiểm tra tài nguyên trước khi nối lại mạng để tránh tạo thêm tải bộ nhớ đúng lúc đang thiếu chỗ.
  if(nilmnet_policy::critical(internalFree(),internalLargest())){
   destroy();WiFi.disconnect(true);network={};activeLink=0;have=false;
   if(homeRequest.load())finishHome(pairwifi::STOPPED);
   continue;
  }
  uint32_t now=millis();
  if(homeRequest.load()==2){
   bool removed=saveHome(true);
   finishHome(removed?pairwifi::REMOVED:pairwifi::STORAGE);
   if(removed)network={};
  }else if(homeRequest.load()==1 && network.trying!=pairwifi::TRIAL){
   if(!strcmp(proposed.name,ssid)){finishHome(pairwifi::DUPLICATE);}
   else {
    network.trial(now);have=false;startLink(pairwifi::TRIAL);lastConnect=now-5000;continue;
   }
  }
  bool wifi=linkReady(network.trying);
  activeLink=wifi?int(network.trying):0;
  if(network.trying==pairwifi::TRIAL){
   auto result=network.check(now,wifi,connected.load());
   if(result==pairwifi::SAVED){
    if(saveHome(false)){network.accept(now);activeLink=pairwifi::HOME;}
    else result=pairwifi::STORAGE;
   }
   if(result!=pairwifi::WAITING){
    finishHome(result);
    if(result!=pairwifi::SAVED){network={};activeLink=0;wifi=false;}
   }
  }
  auto next=network.tick(now,hasHome.load(),wifi,connected.load());
  if(next!=pairwifi::NONE){have=false;startLink(next);lastConnect=now-5000;continue;}
  if(!wifi)continue;
  if(!client){if(nilmnet_policy::due(millis(),lastConnect,5000)){lastConnect=millis();configTime(0,0,"pool.ntp.org","time.cloudflare.com");connectClient();}continue;}
  if(!connected.load())rate.sent=false;
  if(connected.load()&&nilmnet_policy::due(millis(),lastHealth,nilmnet_policy::PilotRate::health)&&esp_mqtt_client_get_outbox_size(client)==0){
   if(sendHealth(client))lastHealth=millis();
  }
  if(connected.load())release_ota::poll();
  if(xQueueReceive(mailbox,&pending,0)==pdTRUE)have=true;
  if(!connected.load()||!have||esp_mqtt_client_get_outbox_size(client)>0)continue;
  if(!nilmnet_policy::fresh(mono(),pending.end_us)){have=false;continue;}
  const uint8_t testLevel=pending.dryTest?1+pending.dryLevel:0;
  if(testLevel==priorTest&&!rate.ready(pending,millis()))continue;
  if(nilm_iot::encode(pending,device,boot,mono(),ESP.getFreeHeap(),uxTaskGetStackHighWaterMark(nullptr),WiFi.RSSI(),json,sizeof json)){
   if(esp_mqtt_client_enqueue(client,topic,json,0,1,0,true)>=0){priorTest=testLevel;rate.pushed(pending,millis());have=false;}
  }
 }
}
// Các thao tác của StartOps gồm psramReady, createQueue, startWorker, xTaskCreatePinnedToCore….
struct StartOps {
 bool externalCaptureReady;
 bool psramReady() const { return externalCaptureReady && psramFound(); }
 // Trao đổi dữ liệu giữa các tác vụ bằng hàng đợi.
 bool createQueue() {mailbox=xQueueCreate(1,sizeof(nilm_iot::Snapshot));return mailbox!=nullptr;}
 bool startWorker() {
  snprintf(boot,sizeof boot,"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());
  loaded=load();
  return xTaskCreatePinnedToCore(worker,"nilmnet",12288,nullptr,1,&networkTask,0)==pdPASS;
 }
 void releaseQueue() {if(mailbox)vQueueDelete(mailbox);mailbox=nullptr;networkTask=nullptr;}
};
inline void begin(bool externalCaptureReady){
 StartOps ops{externalCaptureReady};const auto result=startOnce.begin(ops);
 if(!result.owner)return;
 Serial.printf("IOT_INIT state=%u raw_external=%d psram_found=%d psram_total=%lu psram_free=%lu heap=%lu largest=%lu\n",
  unsigned(result.state),int(externalCaptureReady),int(psramFound()),
  (unsigned long)heap_caps_get_total_size(MALLOC_CAP_SPIRAM),(unsigned long)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
  (unsigned long)ESP.getFreeHeap(),(unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
 if(result.state==nilmnet_lifecycle::State::Ready)
  Serial.println("IOT_RESEARCH_READY: one worker; ADC boot PAUSED; runtime validation required");
 else Serial.println("IOT_LOCKED: no worker; initialization will not retry until reboot");
}
inline void markStart(){busy=true;startUs=mono();}
inline void sampleStart(){startUs=mono();}
inline void sampleEnd(){endUs=mono();}
// Đóng gói số đo đã chốt, quyết định T18, bộ đếm Wh và trạng thái máy sấy của cùng lượt để người nhận không ghép chéo hai thời điểm.
template<class S> inline void finish(const S& s,unsigned count,unsigned valid,unsigned skipped,unsigned warmup,unsigned clipped,bool automatic){
 {nilm_iot::Snapshot p{};p.sequence=++sequence;p.start_us=startUs;p.end_us=endUs;
  timeval tv{};gettimeofday(&tv,nullptr);if(tv.tv_sec>=1704067200){const uint64_t now=mono();p.utc_ms=uint64_t(tv.tv_sec)*1000+tv.tv_usec/1000-(now-endUs)/1000;}
  if(automatic && s.dryerClock.known){p.dryKnown=true;p.dryTest=s.dryerClock.quick;p.dryLevel=s.dryerClock.level();p.drySession=s.dryerClock.session;p.drySeconds=s.dryerClock.seconds;}
  p.contextFan=s.contextFan;
  p.firstFanEdge=s.firstFanEdge;
  p.fanShadow=s.fanShadow;p.fanShadowScore=s.fanShadowScore;
  p.U=s.voltageV;p.I=s.currentA;p.P=s.watts;p.PF=s.powerFactor;p.Hz=s.frequencyHz;p.fs=s.sampleRateHz;
  p.meter_ok=s.electricalOK;p.pf_ok=s.pfOK;p.ai_ok=s.aiOK;p.accepted=s.accepted;p.on=s.on;
  p.pilotFan=s.inferredFanSpeed;p.pilotDryer=s.inferredDryerMode;p.pilotCaution=s.nilmCaution;
  p.pilotValid=s.pilotValid;p.pilotRed=s.pilotRed;p.pilotRatio=s.pilotRatio;p.pilotAmber=s.pilotAmber;p.pilotDomain=s.pilotDomain;
  p.count=count;p.valid=valid;p.skipped=skipped;p.warmup_errors=warmup;p.clipped=clipped;p.inference_ms=s.inferenceMs;
  p.heap=ESP.getFreeHeap();p.min_heap=ESP.getMinFreeHeap();p.largest_block=heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);p.stack_free=uxTaskGetStackHighWaterMark(nullptr);
  p.energy=energy.add(p.sequence,p.end_us,p.P,automatic && p.start_us<p.end_us && nilm_iot::quality(p));
  // USB audit in integer units, only with a host attached. No added MQTT packets.
  // seq, decision, raw uA/mW, committed uA/mW, cumulative uWh, accepted on-mask (-1 = unknown).
  if(Serial && automatic && nilm_iot::quality(p)){
    // Nhật ký Z1 giữ số trước và sau lọc, số thứ tự và Wh. Đổi ngược các đơn vị µA, mW, µWh khi so với TFT.
    const auto& a=s.zeroAudit;
    Serial.printf("Z1 %llu %u %ld %ld %ld %ld %llu %d\n",
      (unsigned long long)p.sequence,unsigned(a.decision),
      lround(double(a.rawA)*1e6),lround(double(a.rawW)*1e3),
      lround(double(p.I)*1e6),lround(double(p.P)*1e3),
      (unsigned long long)(p.energy.wh*1e6+.5),p.ai_ok&&p.accepted==15u?int(p.on):-1);
  }
  // Hộp thư chỉ giữ bản mới nhất. Khi mạng chậm có thể bỏ một gói hiển thị, vì vậy điện năng phải được cộng trước lúc đưa vào hộp thư.
  if(mailbox){if(uxQueueMessagesWaiting(mailbox))++dropped;p.dropped=dropped;xQueueOverwrite(mailbox,&p);}
 }busy=false;
 if(networkTask)xTaskNotifyGive(networkTask);
}
// Called only from the existing serial dispatch loop. @NET owns the entire line;
// embedded 's'/'b'/'a' in a password can never become ADC commands.
inline bool serial(char ch){
 if(!provisioning){if(ch!='@')return false;provisioning=true;provisionN=0;return true;}
 if(ch!='\n'&&ch!='\r'){if(provisionN<sizeof(provision)-1)provision[provisionN++]=ch;else provisionN=sizeof(provision);return true;}
 if(ch=='\r')return true;
 provisioning=false;if(provisionN>=sizeof(provision)||busy.load()){pairwifi::wipe(provision,sizeof provision);Serial.println("NET_CONFIG_REJECTED");return true;}
 provision[provisionN]=0;
 if(!strncmp(provision,"HOME ",5)){
  bool ok=strlen(provision)==provisionN && requestHome(provision+5);
  pairwifi::wipe(provision,sizeof provision);
  Serial.println(ok?"WIFI_PAIR_QUEUED":"WIFI_PAIR_REJECTED");return true;
 }
 if(!strcmp(provision,"STATUS")){printHealth();return true;}if(!strcmp(provision,"PZEM FC03 1")||!strcmp(provision,"PZEM FC04 1")){readOnce(provision[8]=='3');return true;}if(strncmp(provision,"NET ",4)){Serial.println("NET_CONFIG_REJECTED");return true;}
 cJSON* j=cJSON_Parse(provision+4);if(!j){Serial.println("NET_CONFIG_REJECTED");return true;}
 auto str=[&](const char* k){auto v=cJSON_GetObjectItemCaseSensitive(j,k);return cJSON_IsString(v)?v->valuestring:"";};
 auto po=cJSON_GetObjectItem(j,"port");auto tl=cJSON_GetObjectItem(j,"tls");const bool tls=!cJSON_IsFalse(tl);
 const char* h=str("host");bool hostOK=*h&&strlen(h)<128;for(const char* c=h;*c;++c)if(!isalnum(*c)&&*c!='.'&&*c!='-')hostOK=false;
 bool ok=hostOK&&nilm_iot::safeId(str("id"))&&!strcmp(str("id"),str("user"))&&strlen(str("ssid"))>0&&strlen(str("ssid"))<=32&&strlen(str("wifi"))<=64&&strlen(str("pwd"))>0&&strlen(str("pwd"))<=128&&cJSON_IsNumber(po)&&po->valueint>0&&po->valueint<=65535&&(!tls||strstr(str("ca"),"BEGIN CERTIFICATE"))&&strlen(str("ca"))<2048;
 if(ok){Preferences p;ok=p.begin("nilmnet",false);if(ok){for(const char* key:{"id","host","ssid","wifi","user","pwd","ca"})p.putString(key,str(key));p.putUInt("port",po->valueint);p.putBool("tls",tls);p.end();reload=true;}}
 cJSON_Delete(j);memset(provision,0,sizeof provision);Serial.println(ok?"NET_CONFIG_SAVED_RESTART_NETWORK_PENDING":"NET_CONFIG_REJECTED");return true;
}
}
