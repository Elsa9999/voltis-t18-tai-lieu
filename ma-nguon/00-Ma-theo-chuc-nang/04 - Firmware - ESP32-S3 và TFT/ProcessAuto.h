// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   ProcessAuto.h
// Giữ kết quả cũ trên màn hình trong lúc đang tạo lượt mới. Chỉ thay cùng lúc khi đủ trường để tránh ghép nhãn và số đo khác lượt.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
namespace q2{static void report(unsigned clip);}
// Đọc mốc thời gian trên bo. Gửi dữ liệu qua cổng nối tiếp.
static uint32_t processAuto(uint32_t number){
  const auto requestedUs=uint32_t(nilmnet::startUs);
  const uint32_t captureStart=millis()-2000;
  const unsigned durationUs=uint32_t(nilmnet::endUs-nilmnet::startUs);
  constexpr bool dumpCsv=false,packed=false,captureTft=false,timingAbort=false;
  constexpr uint16_t count=4000,valid=4000,skipped=0,warmupErrors=0;
  // Dùng lại đường tính điện đã hiệu chỉnh cho cửa sổ hoàn tất. Chỉ cập nhật dữ liệu màn hình sau khi xác định giá trị nào hợp lệ.
  printCurrentMeter(count, valid, skipped, warmupErrors);
  if(hmiPending.currentOK){
    const auto power=power_meter::measure(burstSamples,count);
    hmiPending.currentOK=power.ok;hmiPending.electricalOK=power.ok;if(!power.ok)hmiPending.error="POWER_METER_INVALID";hmiPending.pfOK=power.pfOK;hmiPending.lowSignal=power.lowSignal;
    if(power.ok){hmiPending.currentA=power.I;hmiPending.voltageV=power.U;hmiPending.watts=power.P;hmiPending.powerFactor=power.PF;hmiPending.apparentVA=power.S;}
    char pf[40]="null",line[336];
    if(power.pfOK)snprintf(pf,sizeof pf,"%.9f",power.PF);
    const int total=snprintf(line,sizeof line,"METER_POWER {\"input_current_polarity\":-1,\"ok\":%s,\"U_V\":%.9f,\"I_A\":%.9f,\"P_W\":%.9f,\"PF\":%s,\"PF_valid\":%s,\"calibration_sha256\":\"%s\",\"validated\":false}\n",power.ok?"true":"false",power.U,power.I,power.P,pf,power.pfOK?"true":"false",power_meter::PROFILE);
    if(Serial && total>0 && total<int(sizeof line)){
      // Chia công việc thành các phần nhỏ để có thể nhường thời gian xử lý mà không đổi dữ liệu của lượt.
      for(int k=0;k<total;k+=48){
        Serial.write(reinterpret_cast<const uint8_t*>(line+k),std::min(48,total-k));
        vTaskDelay(1);
      }
    }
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
  unsigned netClip=0;
  for(unsigned i=0;i<count;++i)for(unsigned ch=0;ch<2;++ch)if(burstSamples[i].codes[ch]>=32760||burstSamples[i].codes[ch]<=-32760)++netClip;
  // Đưa kết quả về điểm báo chung của đường tự đo. Số lần cập nhật màn hình và số gói gửi mạng có thể khác nhau.
  q2::report(netClip);
  return finalDisplayAt;
}
