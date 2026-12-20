// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   VoltisTFT.ino
// Điểm khởi động trên ESP32-S3. setup chuẩn bị phần cứng, loop điều phối tự đo, lệnh USB và hiển thị. Tìm printNilm để lần từ mẫu đo đến dự đoán.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
// VOLTIS. S3, PSRAM OPI, AD7606, SCADA. Staged by tools/build_s3.py.
// T18 live acquisition. State is cleared at boot or with the explicit USB command !.
#include <Arduino.h>
#include <SPI.h>
#include "driver/gpio.h"
#include "CurrentMeter.h"
#include "AcquisitionHealth.h"
#include "RuntimeMemory.h"


#include "NilmPackets.h"

#include "ScadaArduino.h"
#include "PowerMeter.h"
#include "R7Capture.h"
#include "R7Packed.h"
static bool r7Frames = false;


static scada::Sample hmiPending;
static voltis_dryer::Timer dryerTimer;
#include "DirectMqtt.h"


#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "This wiring is for ESP32-S3. Select ESP32S3 Dev Module, not ESP32 Dev Module."
#endif

constexpr uint8_t PIN_SCLK = 12;   // ADC RD
constexpr uint8_t PIN_MISO = 13;   // ADC DB7 / DOUTA
constexpr uint8_t PIN_CS = 4;
constexpr uint8_t PIN_RESET = 5;
constexpr uint8_t PIN_CONVST = 6;  // BOTH ADC CVA and CVB go here
constexpr uint8_t PIN_BUSY = 7;
constexpr uint8_t PIN_FRST = 10;   // ADC FRST / FRSTDATA; required for this test

constexpr uint32_t SPI_CLOCK_HZ = 100000;
constexpr uint32_t BURST_SPI_CLOCK_HZ = 1000000;
constexpr uint32_t BURST_PERIOD_US = 500;
constexpr uint16_t BURST_SLOTS = 4000;
constexpr uint16_t BURST_WARMUP = 32;
uint32_t activeSpiClockHz = SPI_CLOCK_HZ;
constexpr uint32_t SAMPLE_PERIOD_MS = 50;
constexpr uint32_t PRINT_PERIOD_MS = 500;
constexpr uint32_t BUSY_TIMEOUT_US = 1000;
constexpr float RANGE_VOLTS = 5.0f; // Physical RAGE pin MUST be GND

volatile bool busyRose = false;
uint32_t frames = 0;
uint32_t errors = 0;
uint32_t lastSampleMs = 0;
uint32_t lastPrintMs = 0;
bool acquisitionRunning = false;
bool spiConfigured = false;
uint32_t lastWaitMs = 0;
int8_t resetHoldLevel = -1;
int8_t convHoldLevel = -1;
uint32_t resetHoldStartMs = 0;
constexpr uint32_t RESET_HOLD_TIMEOUT_MS = 300000;

enum class ReadResult {
  OK,
  BUSY_HIGH_BEFORE_TRIGGER,
  BUSY_NO_RISE,
  BUSY_TIMEOUT,
  FRST_NOT_HIGH,
  FRST_NOT_LOW
};

struct BurstSample {
  uint32_t tUs;
  uint16_t slot;
  int16_t codes[8];
  uint8_t status;
};
static_assert(sizeof(BurstSample)==24,"Frozen raw capture slot layout must stay 24 bytes");
static BurstSample* burstSamples=nullptr; // Research allocation; ADC data and slot format unchanged.

// Ngắt báo cạnh BUSY chỉ ghi nhận sự kiện. Làm nhiều việc trong ngắt có thể làm trễ mốc lấy mẫu kế tiếp.
void IRAM_ATTR onBusyRising() {
  // Latch the edge even if the polling loop misses the ~4 us BUSY pulse.
  // No SPI, Serial or digitalRead in the ISR.
  busyRose = true;
}

// Mã ADC 16 bit phải giữ dấu để bán kỳ âm không bị hiểu thành giá trị dương rất lớn.
int32_t signedCode(uint16_t word) {
  // Decode the ADC's two's-complement word without a signed narrowing cast.
  return (word & 0x8000u) ? static_cast<int32_t>(word) - 65536L : word;
}

// Đưa ADC về trạng thái xác định trước khi đọc. Nhờ đó lần đo sau lỗi không kế thừa trạng thái dở dang của lần trước.
void resetAdc() {
  digitalWrite(PIN_CS, HIGH);
  digitalWrite(PIN_CONVST, LOW);
  digitalWrite(PIN_RESET, HIGH);
  delayMicroseconds(10);
  const int resetHigh = digitalRead(PIN_RESET);
  const int convDuringReset = digitalRead(PIN_CONVST);
  const int busyDuringReset = digitalRead(PIN_BUSY);
  digitalWrite(PIN_RESET, LOW);
  delay(1);
  const int resetLow = digitalRead(PIN_RESET);
  Serial.printf("RESET_PAD | high=%d low=%d CV_during=%d BUSY_during=%d BUSY_after=%d\n",
                resetHigh, resetLow, convDuringReset, busyDuringReset, digitalRead(PIN_BUSY));
  busyRose = false;
}

// Đọc mốc thời gian trên bo. Gửi dữ liệu qua cổng nối tiếp.
void diagnosticBootstrapPulse() {
  // One diagnostic trigger may expose an initialization latch. It is discarded
  // unconditionally, and never weakens readAdc's fresh BUSY/FRST requirements.
  const int before = digitalRead(PIN_BUSY);
  busyRose = false;
  digitalWrite(PIN_CONVST, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_CONVST, HIGH);
  const uint32_t startUs = micros();
  delayMicroseconds(20);
  const int cvHigh = digitalRead(PIN_CONVST);
  const int busyAt20 = digitalRead(PIN_BUSY);
  while (digitalRead(PIN_BUSY) == HIGH && uint32_t(micros()-startUs) < BUSY_TIMEOUT_US) {}
  digitalWrite(PIN_CONVST, LOW);
  delayMicroseconds(2);
  Serial.printf("BOOTSTRAP_DISCARDED | BUSY_before=%d CV_HIGH=%d BUSY_20us=%d BUSY_after=%d rise_seen=%d | valid_frame=0\n",
                before, cvHigh, busyAt20, digitalRead(PIN_BUSY), int(busyRose));
  busyRose = false;
}

// Keep the pin edge and clock reading together. Only the last ~8 us of a
// scheduled trigger are protected, never the ADC read, BUSY wait or SPI.
// Outside capture, use the original unscheduled diagnostic path.
static portMUX_TYPE edgeMux=portMUX_INITIALIZER_UNLOCKED;
// Mỗi thời điểm cần một cặp áp và dòng cùng lần chuyển đổi. Đọc sai vị trí kênh sẽ làm đổi cả công suất tác dụng và pha dùng để nhận dạng.
ReadResult readAdcAt(int32_t (&codes)[8],uint32_t targetUs,uint32_t* tEdge) {
  if (digitalRead(PIN_BUSY) == HIGH) {
    return ReadResult::BUSY_HIGH_BEFORE_TRIGGER;
  }

  busyRose = false;
  digitalWrite(PIN_CONVST, LOW);
  delayMicroseconds(2);
  uint32_t startedUs;
  if(tEdge){
    while (static_cast<int32_t>(micros()-targetUs)<-8) {}
    portENTER_CRITICAL(&edgeMux);
    while (static_cast<int32_t>(micros()-targetUs)<0) {}
    digitalWrite(PIN_CONVST,HIGH);
    startedUs=micros();
    portEXIT_CRITICAL(&edgeMux);
    *tEdge=startedUs;
  }else{
    digitalWrite(PIN_CONVST,HIGH);
    startedUs=micros();
  }

  // Both CONVST inputs rise together. Require evidence of a new conversion.
  while (!busyRose && digitalRead(PIN_BUSY) == LOW) {
    if (static_cast<uint32_t>(micros() - startedUs) >= BUSY_TIMEOUT_US) {
      digitalWrite(PIN_CONVST, LOW);
      return ReadResult::BUSY_NO_RISE;
    }
  }
  while (digitalRead(PIN_BUSY) == HIGH) {
    if (static_cast<uint32_t>(micros() - startedUs) >= BUSY_TIMEOUT_US) {
      digitalWrite(PIN_CONVST, LOW);
      return ReadResult::BUSY_TIMEOUT;
    }
  }
  digitalWrite(PIN_CONVST, LOW);
  delayMicroseconds(1);

  // AD7606 shifts subsequent bits on rising SCLK, sampled on falling SCLK.
  // MODE2 = idle HIGH / sample on falling edge. CS stays LOW for 128 clocks.
  SPI.beginTransaction(SPISettings(activeSpiClockHz, MSBFIRST, SPI_MODE2));
  delayMicroseconds(1);
  digitalWrite(PIN_CS, LOW);
  delayMicroseconds(1);
  const bool firstHigh = digitalRead(PIN_FRST) == HIGH;
  bool firstLowAfterWord = false;
  for (uint8_t channel = 0; channel < 8; ++channel) {
    const uint8_t highByte = SPI.transfer(0x00);
    const uint8_t lowByte = SPI.transfer(0x00);
    codes[channel] = signedCode((static_cast<uint16_t>(highByte) << 8) | lowByte);
    if (channel == 0) {
      // FRSTDATA must drop after the first channel's 16th falling edge.
      delayMicroseconds(1);
      firstLowAfterWord = digitalRead(PIN_FRST) == LOW;
    }
  }
  digitalWrite(PIN_CS, HIGH);
  SPI.endTransaction();

  if (!firstHigh) return ReadResult::FRST_NOT_HIGH;
  if (!firstLowAfterWord) return ReadResult::FRST_NOT_LOW;
  return ReadResult::OK;
}

// Đọc các kênh của một lần chuyển đổi. Phải giữ đúng cặp giá trị áp và dòng cùng thời điểm.
ReadResult readAdc(int32_t (&codes)[8]) {
  return readAdcAt(codes,0,nullptr);
}

const char *resultName(ReadResult result) {
  switch (result) {
    case ReadResult::OK: return "OK";
    case ReadResult::BUSY_HIGH_BEFORE_TRIGGER: return "BUSY_HIGH_BEFORE_TRIGGER";
    case ReadResult::BUSY_NO_RISE: return "BUSY_NO_RISE";
    case ReadResult::BUSY_TIMEOUT: return "BUSY_TIMEOUT";
    case ReadResult::FRST_NOT_HIGH: return "FRST_NOT_HIGH";
    case ReadResult::FRST_NOT_LOW: return "FRST_NOT_LOW";
  }
  return "UNKNOWN";
}

// Khung nối tiếp mang theo trạng thái đọc để khi kiểm tra trên máy có thể phân biệt số 0 đo được với mẫu lỗi.
void printFrame(const int32_t (&codes)[8]) {
  Serial.printf("frames=%lu errors=%lu | ", static_cast<unsigned long>(frames),
                static_cast<unsigned long>(errors));
  for (uint8_t channel = 0; channel < 8; ++channel) {
    Serial.printf("V%u=%ld (", channel + 1, static_cast<long>(codes[channel]));
    Serial.print(codes[channel] * (RANGE_VOLTS / 32768.0f), 4);
    Serial.print(channel == 7 ? " V)\n" : " V) | ");
  }
}

// Gửi dữ liệu qua cổng nối tiếp.
void printHelp() {
  Serial.println("R6_TFT_SCENE_RGB AD7606_TFT_DIRECT_MQTT PZEM_GAINS_UPDATED PHASE_UNCHANGED AUTO_AT_BOOT");
  Serial.println("\nAD7606 SPI check - ESP32-S3 / HW-AD7606-F4");
  Serial.println("R1=10k; R2 empty; +5V=5V; VIO=3.3V; RAGE/OS0/OS1/OS2=GND.");
  Serial.println("RD=12 DB7=13 CS=4 RST=5 CVA+CVB=6 BUSY=7 FRST=10.");
  Serial.println("100kHz SPI MODE2; read all 8 channels; slow 20 frames/s.");
  Serial.println("No MOSI. DB8 unused: leave open. Ground unused DB pins per README.");
  Serial.println("V3..V8 grounded as assembled; V1/V2 depend on the connected analog front-end. ADC-input volts are not calibrated mains volts/amps.");
  Serial.println("Commands: auto on boot; p=pause/high-Z before USB service; a=toggle auto; s=diagnostic AFTER measured AVCC/VIO; r=reset while running; h=help. Zero data alone is not PASS.");
  Serial.println("b=bounded 2 s RAM burst, target 2000 slots/s, SPI 1 MHz; discard 32 warmup reads; CSV dump after ADC IO release.");
  Serial.println("Diagnostic: d=hold ADC RESET HIGH for DC probe; l=hold RESET LOW; p=release. Auto-release after 300 s. No conversions in HOLD.");
  Serial.println("Diagnostic: c=hold CONVST HIGH (one rising edge); v=hold CONVST LOW. Startup bootstrap pulse is always discarded.");
}

// Trả các chân về trạng thái nghỉ khi dừng thu để không tiếp tục phát xung chuyển đổi trong lúc xuất dữ liệu.
void releaseAdcPins() {
  if (resetHoldLevel >= 0) digitalWrite(PIN_RESET, LOW);
  if (convHoldLevel >= 0) digitalWrite(PIN_CONVST, LOW);
  if (spiConfigured) {
    digitalWrite(PIN_CS, HIGH);
    digitalWrite(PIN_CONVST, LOW);
    detachInterrupt(digitalPinToInterrupt(PIN_BUSY));
    SPI.end();
  }
  const uint8_t pins[] = {PIN_SCLK, PIN_MISO, PIN_CS, PIN_RESET, PIN_CONVST, PIN_BUSY, PIN_FRST};
  for (uint8_t pin : pins) pinMode(pin, INPUT);
  spiConfigured = false;
  acquisitionRunning = false;
  resetHoldLevel = -1;
  convHoldLevel = -1;
  activeSpiClockHz = SPI_CLOCK_HZ;
}

void printResetHold() {
  const uint32_t elapsed = millis() - resetHoldStartMs;
  Serial.printf("RESET_HOLD | target=%d PAD_RST=%d PAD_CV=%d BUSY=%d remaining_ms=%lu | ADC_ACQUISITION=OFF\n",
                int(resetHoldLevel), digitalRead(PIN_RESET), digitalRead(PIN_CONVST),
                digitalRead(PIN_BUSY), static_cast<unsigned long>(elapsed < RESET_HOLD_TIMEOUT_MS ? RESET_HOLD_TIMEOUT_MS-elapsed : 0));
}

void printConvHold() {
  const uint32_t elapsed = millis()-resetHoldStartMs;
  Serial.printf("CONVST_HOLD | target=%d PAD_RST=%d PAD_CV=%d BUSY=%d remaining_ms=%lu | ADC_ACQUISITION=OFF\n",
                int(convHoldLevel), digitalRead(PIN_RESET), digitalRead(PIN_CONVST),
                digitalRead(PIN_BUSY), static_cast<unsigned long>(elapsed < RESET_HOLD_TIMEOUT_MS ? RESET_HOLD_TIMEOUT_MS-elapsed : 0));
}

// Đọc mốc thời gian trên bo. Đặt mức logic trên chân điều khiển.
void holdResetHigh() {
  releaseAdcPins();
  digitalWrite(PIN_CS, HIGH);
  gpio_set_direction(gpio_num_t(PIN_CS), GPIO_MODE_INPUT_OUTPUT);
  digitalWrite(PIN_CONVST, LOW);
  gpio_set_direction(gpio_num_t(PIN_CONVST), GPIO_MODE_INPUT_OUTPUT);
  digitalWrite(PIN_RESET, LOW);
  gpio_set_direction(gpio_num_t(PIN_RESET), GPIO_MODE_INPUT_OUTPUT);
  digitalWrite(PIN_RESET, HIGH);
  resetHoldLevel = 1;
  resetHoldStartMs = millis();
  lastWaitMs = millis();
  printResetHold();
}

void holdConvHigh() {
  releaseAdcPins();
  digitalWrite(PIN_CS, HIGH);
  gpio_set_direction(gpio_num_t(PIN_CS), GPIO_MODE_INPUT_OUTPUT);
  digitalWrite(PIN_RESET, LOW);
  gpio_set_direction(gpio_num_t(PIN_RESET), GPIO_MODE_INPUT_OUTPUT);
  digitalWrite(PIN_CONVST, LOW);
  gpio_set_direction(gpio_num_t(PIN_CONVST), GPIO_MODE_INPUT_OUTPUT);
  delayMicroseconds(2);
  digitalWrite(PIN_CONVST, HIGH);
  convHoldLevel = 1;
  resetHoldStartMs = millis();
  lastWaitMs = millis();
  printConvHold();
}

void traceStartup(const char *stage) {
  // Read pad levels after each initialization step; never drive BUSY/FRST/MISO.
  delay(3);
  Serial.printf("INIT %-18s | CS=%d RST=%d CV=%d SCK=%d BUSY=%d FRST=%d MISO=%d\n",
                stage, digitalRead(PIN_CS), digitalRead(PIN_RESET),
                digitalRead(PIN_CONVST), digitalRead(PIN_SCLK),
                digitalRead(PIN_BUSY), digitalRead(PIN_FRST), digitalRead(PIN_MISO));
}

// Chuẩn bị đường thu và kiểm tra khả năng đọc trước khi nhận một cửa sổ. Lỗi khởi động ADC khác với kết quả AI bị ẩn.
void startAcquisition(bool trace=true) {
  if (acquisitionRunning) return;
  if (resetHoldLevel >= 0 || convHoldLevel >= 0) {
    Serial.println("DIAGNOSTIC_HOLD_ACTIVE: send p before s.");
    return;
  }
  if (trace) traceStartup("before outputs");
  digitalWrite(PIN_CS, HIGH);
  pinMode(PIN_CS, OUTPUT);
  gpio_set_direction(gpio_num_t(PIN_CS), GPIO_MODE_INPUT_OUTPUT);
  if (trace) traceStartup("CS HIGH");
  digitalWrite(PIN_RESET, LOW);
  pinMode(PIN_RESET, OUTPUT);
  gpio_set_direction(gpio_num_t(PIN_RESET), GPIO_MODE_INPUT_OUTPUT);
  if (trace) traceStartup("RESET LOW");
  digitalWrite(PIN_CONVST, LOW);
  pinMode(PIN_CONVST, OUTPUT);
  gpio_set_direction(gpio_num_t(PIN_CONVST), GPIO_MODE_INPUT_OUTPUT);
  if (trace) traceStartup("CONVST LOW");
  pinMode(PIN_BUSY, INPUT_PULLDOWN);
  pinMode(PIN_FRST, INPUT_PULLDOWN);
  if (trace) traceStartup("input pulldowns");

  // Custom pins; MOSI is physically unused, so no MOSI pin is attached.
  SPI.begin(PIN_SCLK, PIN_MISO, -1, -1);
  if (trace) traceStartup("SPI begin");
  SPI.beginTransaction(SPISettings(SPI_CLOCK_HZ, MSBFIRST, SPI_MODE2));
  SPI.endTransaction();
  if (trace) traceStartup("SPI MODE2");
  attachInterrupt(digitalPinToInterrupt(PIN_BUSY), onBusyRising, RISING);
  delay(100); // Allow supplies/reference to settle before reset and conversion.
  if (trace) traceStartup("before RESET pulse");
  resetAdc();
  if (trace) traceStartup("after RESET pulse");
  diagnosticBootstrapPulse();
  spiConfigured = true;
  acquisitionRunning = true;
  lastSampleMs = millis() - SAMPLE_PERIOD_MS;
  lastPrintMs = millis() - PRINT_PERIOD_MS;
  Serial.println("ADC_ACTIVE: host requested start; supply is not measured by firmware.");
}

void printCurrentMeter(uint16_t count, uint16_t valid, uint16_t skipped, uint16_t warmupErrors) {
  const uint32_t beginUs = micros();
  const auto meter = current_meter::measure(burstSamples, count, valid, skipped, warmupErrors);
  const uint32_t calculateUs = micros() - beginUs;
  hmiPending.currentOK=meter.ok; hmiPending.currentA=0; hmiPending.error=meter.error; hmiPending.biasV=meter.meanV; hmiPending.driftVPerSecond=meter.driftVPerSecond;
  if (!meter.ok) {
    Serial.printf("METER_CURRENT {\"ok\":false,\"error\":\"%s\",\"current_A\":null}\n", meter.error);
    return;
  }
  Serial.printf("METER_CURRENT {\"ok\":true,\"diagnostic_only\":true,\"method\":\"%s\",\"rms_input_V\":%.12f,\"mean_V\":%.12f,\"slope_V_per_s\":%.12f,\"used_samples\":2000,\"start_slot\":2000,\"calculation_us\":%lu}\n",
                current_meter::kAlgorithmId, meter.rmsInputV, meter.meanV, meter.driftVPerSecond,
                static_cast<unsigned long>(calculateUs));
}


#include "NoLoadMeter.h"
static no_load_meter::Filter zeroFilter;
#include "VoltisDisplay.h"
#include "T18Board.h"
static t18_live::Session* liveT18=nullptr;
// Khởi tạo bộ nhận dạng bằng bộ tham số cố định. Bộ nhớ lịch sử được giữ giữa các lượt trong cùng phiên.
static bool startT18(){
 if(liveT18)return true;
 void* addr=heap_caps_malloc(sizeof(t18_live::Session),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 if(addr){
   liveT18=new(addr)t18_live::Session;
   void* p=heap_caps_malloc(sizeof(voltis18::C)*4000*19,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
   if(p){using Row=voltis18::C[19];liveT18->bindPowers(new(p)Row[4000]);}
 }
 return liveT18!=nullptr;
}
// Xuất thông tin chẩn đoán của bộ nhận dạng để đối chiếu mã và trạng thái trên bo.
static void statusT18(){
 Serial.printf("T18_METER profile=%s KV=%.9f KI=%.9f phase=%.2f\n", power_meter::PROFILE,power_meter::KV,power_meter::KI,power_meter::PHASE);
 Serial.printf("T18_STATUS ready=%d frames=%lu bytes=%u stack_free_min=%u psram_free=%u hash=%s\n",
    int(liveT18!=nullptr),liveT18?(unsigned long)liveT18->frames:0UL,unsigned(sizeof(t18_live::Session)),
    unsigned(uxTaskGetStackHighWaterMark(nullptr)),unsigned(ESP.getFreePsram()),VOLTIS_SHA256);
}
static bool packedNormalTft=true;
#include "SceneWorker.h"
// Người đo cần hai kết quả từ cùng một cửa sổ. T18 xác định trạng thái thiết bị, nhánh đo điện tính U, I và P. Thay hệ số hiển thị không huấn luyện lại T18.
void printNilm(uint16_t count,uint16_t valid,uint16_t skipped,uint16_t warmupErrors,
               bool tracking,uint32_t captureStart,bool verbose,uint32_t& finalDisplayAt,bool holdDisplay) {
 const uint32_t freeBefore=ESP.getFreeHeap(), beginUs=micros();
 bool good=count==4000 && valid==count && !skipped && !warmupErrors && !holdDisplay;
 voltis18::Decision z{};
 bool ok=good && startT18() && liveT18->push(burstSamples,count,z);
 voltis::Prediction a=voltis::invalid(1);
 if(ok){a.reason=z.reason;a.forced=z.forced;a.shown=z.t18;}
 const bool meterReady=hmiPending.currentOK && hmiPending.electricalOK;
 const bool show=voltis::publish(hmiPending,a,ok && meterReady);
 hmiPending.nilmCaution=false;
 hmiPending.pilotValid=hmiPending.pilotRed=hmiPending.pilotAmber=hmiPending.pilotDomain=false;
 hmiPending.pilotRatio=0.f;
 hmiPending.nilmReason=show?0:(!ok?1:(!meterReady?13:(a.reason?a.reason:15)));
 if(!liveT18)hmiPending.error="T18_ALLOC";
 else if(!hmiPending.currentOK && hmiPending.error){} // Keep the original acquisition error on the diagnostic page.
 else if(!ok)hmiPending.error="INCOMPLETE_ADC";
 else if(!meterReady)hmiPending.error="METER_NOT_READY";
 const uint32_t elapsedCore=micros()-beginUs;
 Serial.printf("VOLTIS_CORE model=%s forced_id=%d shown_id=%d caution=0 reason=%d hz=%.5f core_us=%lu\n",
        VOLTIS_TAG,a.forced,show?a.shown:-1,hmiPending.nilmReason,z.f,(unsigned long)elapsedCore);
 Serial.printf("T18_TRACE ok=%d frame=%lu dup=%d g4c=%d n17=%d t18=%d why=%d neg=%d pos=%d extra=%d x=%.9f u=%.9f p=%.9f stack_min=%u\n",
  int(ok),liveT18?(unsigned long)liveT18->frames:0UL,int(z.duplicate),ok?z.g4c:-1,ok?z.n17:-1,ok?z.t18:-1,ok?z.reason:1,
  z.negative,z.positive,int(z.extra),z.base.x,z.u,z.p,unsigned(uxTaskGetStackHighWaterMark(nullptr)));
 // Tách thời gian suy luận khỏi thời gian thu 2 giây. Đo thời gian xử lý ở đây để phát hiện lúc tính toán không theo kịp cửa sổ tiếp theo.
 const uint32_t inferenceUs=micros()-beginUs, freeAfter=ESP.getFreeHeap();
 hmiPending.inferenceMs=inferenceUs/1000;
 hmiPending.diagnostics=true;hmiPending.frameCount=count;hmiPending.invalidFrames=count-valid;
 hmiPending.skippedFrames=skipped;hmiPending.freeHeap=freeAfter;
 if (count>1 && burstSamples[count-1].tUs>burstSamples[0].tUs)
   hmiPending.sampleRateHz=(count-1)*1000000.0/(burstSamples[count-1].tUs-burstSamples[0].tUs);
 if (hmiPending.currentOK && count==4000) {
   for (int ch=0;ch<2;++ch) {
     double dc=0;
     for (int i=2000;i<4000;++i) dc+=burstSamples[i].codes[ch]/2000.0;
     for (int i=0;i<100;++i)
       hmiPending.wave[ch][i]=(burstSamples[3900+i].codes[ch]-dc)*5.0/32768.0*
           (ch==1 ? signal_polarity::kCurrent : 1);
   }
 }
 // One finalized sample feeds display, trend, telemetry and Wh. No second ADC capture.
 zeroFilter.finalize(hmiPending,nilmnet::endUs,tracking && good,[&](){
   return power_meter::measure(burstSamples,count,true);
 });
 // Monitor the accepted output only. This does not change input samples,
 // power calibration, or any training or inference state.
 // Chỉ cộng thời gian sấy khi các cờ hợp lệ và kết luận bật phù hợp với chế độ. Nếu kết quả bị ẩn, không suy đoán rằng máy vẫn chạy.
 bool dryerOk=good && hmiPending.currentOK && hmiPending.electricalOK &&
    hmiPending.aiOK && hmiPending.accepted==15 && hmiPending.boardModel &&
    bool(hmiPending.on&8u)==(hmiPending.inferredDryerMode>0);
 if(dryerOk && tracking){
   for(unsigned n=0;n<count && dryerOk;++n)for(unsigned ch=0;ch<2;++ch){
     const auto a=burstSamples[n].codes[ch];if(a>=32760||a<=-32760)dryerOk=false;
   }
 }
 // Mốc cuối lượt là thời điểm đo của bo. Dùng mốc này tránh cộng thêm thời gian mạng hoặc thời gian vẽ giao diện.
 hmiPending.dryerClock=dryerTimer.add(nilmnet::endUs,tracking, dryerOk,hmiPending.inferredDryerMode,hmi.dryTrial,millis());
 if (!holdDisplay) {
   hmi.tick(millis());hmi.ingest(hmiPending);
   if ((!verbose || packedNormalTft) && !hmiFrozen && hmiDirect.ready()) {
     if(scene_worker::screen)xSemaphoreTake(scene_worker::screen,portMAX_DELAY);
     hmiPaint();
     finalDisplayAt=micros();
     if(scene_worker::screen)xSemaphoreGive(scene_worker::screen);
   }
 }
 nilm_packets::emit(Serial,hmiPending,inferenceUs,freeBefore,freeAfter,ESP.getMinFreeHeap(),
     heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
}


static_assert(BURST_SLOTS==adc_health::expected,"Guard size");
#include "R7Rolling.h"

// Đây là đường thu một cửa sổ. Khi tự đo nhanh, xem thêm Pipeline.h để biết vì sao có thể xử lý lượt trước trong lúc thu lượt sau.
void captureBurst(bool dumpCsv=true,bool packed=false) {
  
  if(!burstSamples){Serial.println("BURST_RAM_UNAVAILABLE: no ADC capture");return;}
  const uint32_t requestedUs=micros();
  const bool startedAuto=hmi.autoMonitor;
  for(unsigned attempt=0;;++attempt) {
  const bool captureTft=(packed && packedNormalTft);
  const bool quickRetry=packed && captureTft;
  hmiPending=scada::Sample{};
  if (!quickRetry) {hmi.tick(millis());hmi.beginCapture();hmiPaint();}
  scene_worker::DuringCapture animate(!quickRetry);
  if (resetHoldLevel >= 0 || convHoldLevel >= 0) {
    hmiPending.error="DIAGNOSTIC_HOLD_ACTIVE";hmi.ingest(hmiPending);
    Serial.println("DIAGNOSTIC_HOLD_ACTIVE: send p before b.");
    return;
  }
  if (acquisitionRunning) releaseAdcPins();
  activeSpiClockHz = BURST_SPI_CLOCK_HZ;
  startAcquisition(dumpCsv);
  if (!acquisitionRunning) {hmi.ingest(hmiPending);return;}

  nilmnet::markStart();
  uint16_t warmupErrors = 0;
  for (uint16_t n = 0; n < BURST_WARMUP; ++n) {
    int32_t discarded[8] = {};
    if (readAdc(discarded) != ReadResult::OK) ++warmupErrors;
    delayMicroseconds(BURST_PERIOD_US);
  }
  Serial.printf("SIGNAL_POLARITY {\"schema\":\"nilm-current-polarity-v1\",\"id\":\"%s\",\"voltage\":1,\"current\":%d,\"raw_codes_unmodified\":true}\n",signal_polarity::kId,signal_polarity::kCurrent);
  Serial.printf("BURST_BEGIN slots=%u period_us=%lu spi_hz=%lu warmup_discarded=%u warmup_errors=%u\n",
                BURST_SLOTS, static_cast<unsigned long>(BURST_PERIOD_US),
                static_cast<unsigned long>(BURST_SPI_CLOCK_HZ), BURST_WARMUP, warmupErrors);
  if(dumpCsv)Serial.flush();
  // Lưu cả vị trí mẫu và thời gian thực. Nếu lỡ một mốc, gắn cờ thay vì dồn các lần đọc để đủ số lượng trên danh nghĩa.
  uint16_t count = 0;
  uint16_t skipped = 0;
  uint16_t valid = 0;
  // State is advanced after each complete capture by T18.
  nilmnet::sampleStart();
  const uint32_t captureStart=millis();
  const UBaseType_t oldPriority=uxTaskPriorityGet(nullptr);
  // Give the ADC its window. Interrupts remain enabled for BUSY and USB.
  const bool raisePriority=oldPriority<4;
  if (raisePriority) vTaskPrioritySet(nullptr,4);
  const uint32_t epochUs = micros()+40u;
  uint32_t slot = 0, faultInterval=0;
  bool timingAbort=false;
  while (slot < BURST_SLOTS) {
    const uint32_t targetUs = epochUs + slot * BURST_PERIOD_US;
    // Prepare the conversion before the target. Keep the absolute schedule.
    while (static_cast<int32_t>(micros() - targetUs) < -28) {}
    const uint32_t nowUs = micros();
    const uint32_t elapsedSlot=static_cast<int32_t>(nowUs-targetUs)<0 ?
        slot : (nowUs-epochUs)/BURST_PERIOD_US;
    if(quickRetry && elapsedSlot>slot){
      skipped=uint16_t(elapsedSlot-slot);
      faultInterval=count?nowUs-epochUs-burstSamples[count-1].tUs:0;
      timingAbort=true;
      break;
    }
    if (elapsedSlot > slot) {
      const uint32_t nextSlot = min(elapsedSlot, static_cast<uint32_t>(BURST_SLOTS));
      skipped += nextSlot - slot;
      slot = nextSlot;
      if (slot >= BURST_SLOTS) break;
    }
    BurstSample &sample = burstSamples[count++];
    sample.slot = slot;
    int32_t codes[8] = {};
    uint32_t edge=nowUs;
    const ReadResult result=readAdcAt(codes,epochUs+slot*BURST_PERIOD_US,&edge);
    sample.tUs=edge-epochUs;
    if(quickRetry && count>1 && result==ReadResult::OK){
      faultInterval=sample.tUs-burstSamples[count-2].tUs;
      if(faultInterval<450 || faultInterval>550){
        --count;
        timingAbort=true;
        break;
      }
    }
    sample.status = static_cast<uint8_t>(result);
    if (result == ReadResult::OK) {
      ++valid;
      for (uint8_t ch = 0; ch < 8; ++ch) sample.codes[ch] = codes[ch];
    }
    ++slot;
  }
  const uint32_t durationUs = micros() - epochUs;
  if (raisePriority) vTaskPrioritySet(nullptr,oldPriority);
  nilmnet::sampleEnd();
  releaseAdcPins();
  animate.stop();
  if (timingAbort) Serial.printf("R7_ADC_TIMING_ABORT slot=%lu interval_us=%lu offset_us=%lu\n",
      (unsigned long)slot,(unsigned long)faultInterval,(unsigned long)durationUs);
  Serial.println("BURST_IO_RELEASED: ADC IO INPUT; dumping captured RAM, no conversions.");
  if(packed){if(!captureTft)r7_packed::send(burstSamples,count);}
  else if(dumpCsv){
  Serial.println("slot,t_us,status,V1_code,V2_code,V3_code,V4_code,V5_code,V6_code,V7_code,V8_code");
  for (uint16_t n = 0; n < count; ++n) {
    const BurstSample &sample = burstSamples[n];
    Serial.printf("%u,%lu,%s", sample.slot, static_cast<unsigned long>(sample.tUs),
                  resultName(static_cast<ReadResult>(sample.status)));
    for (uint8_t ch = 0; ch < 8; ++ch) {
      if (sample.status == static_cast<uint8_t>(ReadResult::OK)) Serial.printf(",%d", sample.codes[ch]);
      else Serial.print(',');
    }
    Serial.println();
  }
  }
  Serial.printf("BURST_END captured=%u valid=%u invalid=%u skipped=%u duration_us=%lu warmup_discarded=%u warmup_errors=%u range_assumed_V=5\n",
                count, valid, count-valid, skipped, static_cast<unsigned long>(durationUs), BURST_WARMUP, warmupErrors);
  if(!dumpCsv){
    adc_health::Window health;
    health.inspect(burstSamples,count,valid,skipped,warmupErrors);
    const bool retry=health.retry(attempt,true,hmi.benchPending,
        startedAuto&&!hmi.autoMonitor,Serial.available()>0);
    Serial.printf("ADC_GUARD attempt=%u min_us=%lu max_us=%lu bad=%lu first=%lu missing=%u frame_error=%d retry=%d\n",
         attempt+1,(unsigned long)health.dtMin,(unsigned long)health.dtMax,
         (unsigned long)health.badIntervals,(unsigned long)health.firstBad,
         health.missing,int(health.frameError),int(retry));
    if(retry){
      // Keep the previously timestamped HMI sample, never re-emit it.
      // Do not update T18 state, counters, MQTT or bench history with a retry.
      nilmnet::busy=false;
      hmi.tick(millis());
      hmi.retryNotice(attempt);
      hmiPaint();
      delay(5);
      continue;
    }
  }
  printCurrentMeter(count, valid, skipped, warmupErrors);
  if(hmiPending.currentOK){
    const auto power=power_meter::measure(burstSamples,count);
    hmiPending.currentOK=power.ok;hmiPending.electricalOK=power.ok;if(!power.ok)hmiPending.error="POWER_METER_INVALID";hmiPending.pfOK=power.pfOK;hmiPending.lowSignal=power.lowSignal;
    if(power.ok){hmiPending.currentA=power.I;hmiPending.voltageV=power.U;hmiPending.watts=power.P;hmiPending.powerFactor=power.PF;hmiPending.apparentVA=power.S;}
    Serial.printf("METER_POWER {\"input_current_polarity\":-1,\"ok\":%s,\"U_V\":%.9f,\"I_A\":%.9f,\"P_W\":%.9f,\"PF\":",power.ok?"true":"false",power.U,power.I,power.P);
    if(power.pfOK)Serial.print(power.PF,9);else Serial.print("null");
    Serial.printf(",\"PF_valid\":%s,\"calibration_sha256\":\"%s\",\"validated\":false}\n",power.pfOK?"true":"false",power_meter::PROFILE);
  }

  // Keep UI values from the prior complete burst until the new one can be committed.
  constexpr uint32_t previewUs=0;
  uint32_t finalDisplayAt=0;
  const uint32_t previousFlush=hmiCanvas.flushCount;
  printNilm(count,valid,skipped,warmupErrors,!dumpCsv && hmi.autoMonitor && !hmi.benchPending,captureStart,dumpCsv,finalDisplayAt,timingAbort);
  if(!dumpCsv || captureTft)Serial.printf("R7_LATENCY capture_us=%lu preview_us=%lu tft_final_us=%lu tft_flush_us=%lu tft_changed=%u tft_page=%u\n",
    static_cast<unsigned long>(durationUs),static_cast<unsigned long>(previewUs),
    static_cast<unsigned long>(finalDisplayAt?finalDisplayAt-requestedUs:0),
    static_cast<unsigned long>(finalDisplayAt?hmiCanvas.lastFlushUs:0),
    unsigned(hmiCanvas.flushCount!=previousFlush),unsigned(hmi.page));
  if(packed && captureTft && !r7_packed::send(burstSamples,count,true))
    Serial.println("RAW_PACKED_WRITE_INCOMPLETE");
  Serial.println("PAUSED: ADC IO released to INPUT.");
  unsigned netClip=0;
  for(unsigned i=0;i<count;++i)for(unsigned ch=0;ch<2;++ch)if(burstSamples[i].codes[ch]>=32760||burstSamples[i].codes[ch]<=-32760)++netClip;
  nilmnet::finish(hmiPending,count,valid,skipped,warmupErrors,netClip,startedAuto && hmi.autoMonitor && !dumpCsv && !timingAbort && !hmi.benchPending);
  if (r7Frames) r7_capture::emit(burstSamples, count, valid, netClip, hmiPending, power_meter::PROFILE);
  lastWaitMs = millis();
  break;
  }
}

#include "ProcessAuto.h"
#include "Pipeline.h"
extern "C" bool verifyRollbackLater(){return true;}
// Khởi động màn hình, bộ nhớ đo và tác vụ. Khi xem lỗi tự khởi động lại cần tách nguyên nhân reset khỏi thông báo mất kết nối của web.
void setup() {
  // Keep the ADC pins released until the first locally authorized capture.
  releaseAdcPins();
  #if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxBufferSize(4096);
  #endif
  Serial.begin(115200);
  const uint32_t serialStart = millis();
  while (!Serial && static_cast<uint32_t>(millis() - serialStart) < 2500) delay(10);
  Serial.println("R6_TFT_SCENE_RGB AD7606_TFT_DIRECT_MQTT PZEM_GAINS_UPDATED PHASE_UNCHANGED AUTO_AT_BOOT");
  printHelp();
  Serial.println("R7_FAST_USB: Y enables phase frames, y disables.");
  Serial.println("USB_RAW_PACKED_V1; u probes capability, f reads packed, ~ starts experimental rolling TFT.");
  nilm_runtime::checkPsram();
  burstSamples=static_cast<BurstSample*>(heap_caps_calloc(BURST_SLOTS,sizeof(BurstSample),psramFound()?(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT):(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)));
  startT18();statusT18();
  hmiBegin();
  scene_worker::init();
  const size_t bytes=sizeof(power_meter::Workspace);
  void* fft=heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(fft)power_meter::bind(fft,bytes);
  void* plan=heap_caps_malloc(sizeof(power_meter::Plan),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(plan)power_meter::plan()=new(plan)power_meter::Plan;
  else Serial.println("FFT_BUFFER_UNAVAILABLE");
  release_ota::offers=xQueueCreate(1,sizeof(release_ota::Offer));
  // Start once, after local resources and touch calibration have been checked.
  // Never wait for Wi-Fi. A later pause on the TFT or USB must stay in effect.
  const bool localReady=liveT18 && nilm_runtime::psramPassed && burstSamples &&
                        power_meter::storage() && hmiDirect.ready() && scene_worker::worker;
  if(localReady && !hmi.autoMonitor)hmi.act(scada::AUTO);
  Serial.printf("VOLTIS_AUTO_BOOT enabled=%d interval=%d\n",int(hmi.autoMonitor),hmi.settings.interval);
  Serial.printf("BURST_BUFFER bytes=%u allocated=%d external_requested=%d\n",unsigned(BURST_SLOTS*sizeof(BurstSample)),int(burstSamples!=nullptr),int(psramFound()));
  nilmnet::begin(nilm_runtime::psramPassed && burstSamples!=nullptr);
  Serial.println("VOLTIS_DRYER_V2 heat_modes=3-6 time_only=1 levels_sec=300,600,900 repeat_sec=180");
  Serial.println("SCADA_BACKLIGHT,DC_HIGH,NO_PWM");
  Serial.println("SCADA_READY,ST7789,DIRECT_TOUCH,CALIBRATION_REQUIRED_UNLESS_VERIFIED_MAP");hmiStatus();
  esp_ota_img_states_t imageState;
  if(esp_ota_get_state_partition(esp_ota_get_running_partition(),&imageState)==ESP_OK &&
     imageState==ESP_OTA_IMG_PENDING_VERIFY){
    if(!liveT18 || !fft || !burstSamples || !nilm_runtime::psramPassed || !hmiDirect.ready() ||
       !scene_worker::worker || !release_ota::offers || !nilmnet::networkTask)
      esp_ota_mark_app_invalid_rollback_and_reboot();
    else esp_ota_mark_app_valid_cancel_rollback();
  }
  lastWaitMs = millis() - 1000;
}

// Vòng lặp điều phối giữa tự đo, thao tác trên TFT và lệnh USB. Khi trạm yêu cầu dữ liệu, phải trả quyền điều khiển lại cho đường xử lý lệnh.
void loop() {
  if(!hmi.autoMonitor){zeroFilter.cut();nilmnet::energy.cut();dryerTimer.cut();hmi.dryTrial.clear();}
  if(r7_rolling::running){
    hmiLoop();
    while(Serial.available() && (Serial.peek()==13||Serial.peek()==10))Serial.read();
    if(hmi.captureRequested || hmiDirect.interacting() || Serial.available()){
      r7_rolling::stop();
      
      Serial.println("R7_ROLL_STOP");
      return; // Leave the incoming command for normal dispatch.
    }
    uint16_t valid=0;
    uint32_t windowStartMs;
    if(r7_rolling::snapshot(valid,windowStartMs)){
      const uint32_t started=micros();
      hmiPending=scada::Sample{};
      printCurrentMeter(BURST_SLOTS,valid,0,0);
      if(hmiPending.currentOK){
        const auto power=power_meter::measure(burstSamples,BURST_SLOTS);
        hmiPending.currentOK=power.ok;hmiPending.electricalOK=power.ok;if(!power.ok)hmiPending.error="POWER_METER_INVALID";hmiPending.lowSignal=power.lowSignal;hmiPending.pfOK=power.pfOK;
        if(power.ok){
          hmiPending.currentA=power.I;hmiPending.voltageV=power.U;hmiPending.watts=power.P;
          hmiPending.powerFactor=power.PF;hmiPending.apparentVA=power.S;
        }
      }
      uint32_t displayAt=0;
      printNilm(BURST_SLOTS,valid,0,0,false,windowStartMs,false,displayAt,false);
      Serial.printf("R7_ROLL_WINDOW valid=%u process_us=%lu\n",unsigned(valid),static_cast<unsigned long>(micros()-started));
    }
    delay(1);
    return;
  }
  if(!hmi.autoMonitor && !hmi.captureRequested && !hmi.busy && !acquisitionRunning &&
     !hmi.benchPending && !hmiDirect.interacting() && resetHoldLevel<0 && convHoldLevel<0)
    release_ota::applyWhenIdle();
  
  if(!acquisitionRunning && resetHoldLevel<0 && convHoldLevel<0){hmiLoop();
    if(hmi.captureRequested&&hmiCaptureAllowed()){
      if(!q2::run())captureBurst(false);
    }}
  while (Serial.available()) {
    const char command = Serial.read();
    // Consume every byte of a network frame before dispatching single-byte capture commands.
    if (nilmnet::provisioning || command == '@') {
      if (command == '@' && !nilmnet::provisioning) {
        hmi.autoMonitor = false;
        hmi.captureRequested = false;
      }
      nilmnet::serial(command);
      continue;
    }
    if (command == 'Y') {
      r7Frames = true;
      Serial.println("R7_FRAME_STREAM_ON");
      continue;
    }
    if (command == 'y') {
      r7Frames = false;
      Serial.println("R7_FRAME_STREAM_OFF");
      continue;
    }
    if(command>='0'&&command<='5'){
      packedNormalTft=command!='0';
      // Packed display mode never selects a label or contextual prior.
      if(command!='0'){hmi.page=scada::HOME;hmi.dirty=true;hmiPaint();}
      Serial.printf("VOLTIS_PACKED_PREVIEW mode=%c\n",command);
      continue;
    }
    if(command=='u'){Serial.println("USB_RAW_PACKED_V1");continue;}
    if(command=='f'){
      if(hmiCaptureAllowed())captureBurst(true,true);else Serial.println("ADC_DEFERRED_FOR_TOUCH");
      continue;
    }
    if(command=='~'){
      if(!hmi.autoMonitor && !hmi.captureRequested && !hmi.benchPending && r7_rolling::start()){
        
        Serial.println("R7_ROLL_START");
        return;
      }
      Serial.println("R7_ROLL_UNAVAILABLE");
      continue;
    }
    if(command=='!'){if(liveT18)liveT18->reset();statusT18();continue;}
    if (command == '?'){Serial.printf("DRYER_R10 heat_modes=3-6 cool=%d armed=%d known=%d test=%d seconds=%lu stage=%u\n",int(hmi.sample.dryerClock.cool),int(hmi.dryTrial.armed),int(hmi.sample.dryerClock.known),int(hmi.sample.dryerClock.quick),(unsigned long)hmi.sample.dryerClock.seconds,unsigned(hmi.sample.dryerClock.level()));nilmnet::diagnose();statusT18();hmiStatus();Serial.printf("TFT_BURST_ANIMATION,ready=%d,last_frames=%lu\n",scene_worker::worker!=nullptr,(unsigned long)scene_worker::lastFrames);}
    else if (command == 'z'){hmiFrozen=!hmiFrozen;Serial.printf("SCADA_FREEZE,%d\n",hmiFrozen);}
    else if (command == 'k'){hmi.autoMonitor=false;hmi.captureRequested=false;releaseAdcPins();hmiDirect.restart();}
    else if (command == 'n'||command == 'e'){Serial.println("FOCUS_SCAN_DISABLED: use direct touch after calibration");}
    else if (command == 'a'){hmi.autoMonitor=!hmi.autoMonitor;hmi.captureRequested=hmi.autoMonitor;hmi.dirty=true;}
    else if (command == 's' || command == 'S'){if(hmiCaptureAllowed())startAcquisition();else Serial.println("ADC_DEFERRED_FOR_TOUCH");}
    else if (command == 'b' || command == 'B'){if(hmiCaptureAllowed())captureBurst();else Serial.println("ADC_DEFERRED_FOR_TOUCH");}
    else if (command == 'p' || command == 'P') {
      
      hmi.autoMonitor=false;hmi.captureRequested=false;
      hmi.benchPending=false;releaseAdcPins();
      Serial.println("PAUSED: ADC IO released to INPUT.");
    } else if ((command == 'r' || command == 'R') && acquisitionRunning) resetAdc();
    else if (command == 'd' || command == 'D') holdResetHigh();
    else if ((command == 'l' || command == 'L') && resetHoldLevel >= 0) {
      digitalWrite(PIN_RESET, LOW);
      resetHoldLevel = 0;
      resetHoldStartMs = millis();
      printResetHold();
    }
    else if (command == 'c' || command == 'C') holdConvHigh();
    else if ((command == 'v' || command == 'V') && convHoldLevel >= 0) {
      digitalWrite(PIN_CONVST, LOW);
      convHoldLevel = 0;
      resetHoldStartMs = millis();
      printConvHold();
    }
    else if (command == 'h' || command == 'H') printHelp();
  }
  if (resetHoldLevel >= 0 || convHoldLevel >= 0) {
    if (uint32_t(millis()-resetHoldStartMs) >= RESET_HOLD_TIMEOUT_MS) {
      releaseAdcPins();
      Serial.println("DIAGNOSTIC_HOLD_TIMEOUT: ADC IO released to INPUT.");
    } else if (uint32_t(millis()-lastWaitMs) >= 1000) {
      lastWaitMs = millis();
      if (resetHoldLevel >= 0) printResetHold();
      else printConvHold();
    }
    delay(5);
    return;
  }
  if (!acquisitionRunning) {
    if (uint32_t(millis() - lastWaitMs) >= 1000) {
      lastWaitMs = millis();
      Serial.printf("WAIT_POWER | ADC_IO=INPUT | BUSY=%d FRST=%d MISO=%d | send s only after AVCC/VIO checked\n",
                    digitalRead(PIN_BUSY), digitalRead(PIN_FRST), digitalRead(PIN_MISO));
    }
    delay(5);
    return;
  }
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastSampleMs) < SAMPLE_PERIOD_MS) {
    delay(1);
    return;
  }
  lastSampleMs = now; // No catch-up bursts; this sketch is a slow bring-up check.
  int32_t codes[8] = {};
  const ReadResult result = readAdc(codes);
  if (result == ReadResult::OK) ++frames;
  else ++errors;

  if (static_cast<uint32_t>(now - lastPrintMs) >= PRINT_PERIOD_MS) {
    lastPrintMs = now;
    if (result == ReadResult::OK) {
      printFrame(codes);
    } else {
      Serial.printf("ERROR %s | frames=%lu errors=%lu | see README\n",
                    resultName(result), static_cast<unsigned long>(frames),
                    static_cast<unsigned long>(errors));
    }
  }
}

SET_LOOP_TASK_STACK_SIZE(24576);
