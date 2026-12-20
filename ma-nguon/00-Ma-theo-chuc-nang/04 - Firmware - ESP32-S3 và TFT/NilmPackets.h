// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   NilmPackets.h
// Định dạng dữ liệu nhận dạng cho đường truyền. Bên nhận cần đúng thứ tự trường và cờ chất lượng để phân biệt kết quả ẩn với tắt tải.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#include "VoltisIdentity.h"
#pragma once
namespace nilm_packets {
template<class Stream, class Sample>
void emit(Stream& serial, const Sample& s, unsigned long elapsed, unsigned long before,
          unsigned long after, unsigned long minimum, unsigned long largest) {
  const auto appliance = [&](unsigned bit) {
    return !(s.accepted & bit) ? "null" : (s.on & bit) ? "true" : "false";
  };
  serial.printf("NILM_RESULT {\"ok\":%s,\"model_sha256\":\"%s\","
    "\"board_model_sha256\":\"%s\",\"model_kind\":\"" VOLTIS_KIND "\","
    "\"input_current_polarity\":-1,\"recognition_scope\":\"VOLTIS_CONDITIONAL_84\","
    "\"accepted_mask\":%u,\"independent_accepted_mask\":%u,\"mask\":%u,",
    s.aiOK ? "true" : "false", VOLTIS_SHA256, VOLTIS_SHA256,
    s.accepted, s.accepted, s.on);
  serial.printf("\"appliances\":{\"FAN\":%s,\"LAMP\":%s,\"LAPTOP\":%s,\"HAIRDRYER\":%s},",
    appliance(1), appliance(2), appliance(4), appliance(8));
  if(s.pilotValid)serial.printf("\"pilot_u3\":{\"suspected\":%s,\"ratio\":%.7g,\"watch\":%s,\"domain_shift\":%s},",s.pilotRed?"true":"false",double(s.pilotRatio),s.pilotAmber?"true":"false",s.pilotDomain?"true":"false");
  else serial.printf("\"pilot_u3\":null,");
  serial.printf("\"component_decisions\":{\"accepted_mask\":%u,\"on_mask\":%u,"
    "\"operating_modes\":{\"fan_speed\":%d,\"dryer_mode\":%d}},"
    "\"caution\":%d,\"reason\":%d,\"inference_us\":%lu,\"free_heap_before\":%lu,\"free_heap_after\":%lu,"
    "\"runtime\":{\"heap_min_since_boot\":%lu,\"largest_internal_free_block\":%lu},\"error\":\"%s\"}\n",
    s.accepted, s.on, s.inferredFanSpeed, s.inferredDryerMode, s.nilmCaution, s.nilmReason, elapsed, before, after, minimum,
    largest, s.aiOK ? "" : s.error);
}
}
