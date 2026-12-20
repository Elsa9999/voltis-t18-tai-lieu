// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   PzemJ8.h
// Đường đối chiếu PZEM qua UART. Chỉ đọc khi điều kiện kết nối phù hợp, tránh xem dữ liệu thiết bị tham chiếu là đầu vào bắt buộc của T18.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <Arduino.h>
#include "WireProtocol.h"

// The ESP32 UART is inactive until a complete, explicit read command arrives.
// Use the ESP32 classic on a separate supervised bench.
constexpr int meterRx = 16;
constexpr int meterTx = 15;
// Gửi dữ liệu qua cổng nối tiếp.
static void dumpHex(const char* label, const uint8_t* bytes, size_t size) {
  Serial.print(label);
  for (size_t i = 0; i < size; ++i) Serial.printf("%02X", unsigned(bytes[i]));
  Serial.println();
}

// Đọc mốc thời gian trên bo. Gửi dữ liệu qua cổng nối tiếp.
static void readOnce(bool v4) {
  constexpr uint8_t address = 1;
  uint8_t request[8];
  uint8_t reply[261];
  size_t count = 0;
  readRequest(request, address, v4);
  Serial1.begin(9600, SERIAL_8N1, meterRx, meterTx);
  delay(10);
  while (Serial1.available()) Serial1.read();
  Serial1.write(request, sizeof(request));
  Serial1.flush();
  const uint32_t started = millis();
  uint32_t lastByte = started;
  while (millis() - started < 850 && (!count || millis() - lastByte < 20) && count < sizeof(reply)) {
    const int byte = Serial1.read();
    if (byte >= 0) {
      reply[count++] = uint8_t(byte);
      lastByte = millis();
    } else {
      delay(1);
    }
  }
  Serial1.end();
  dumpHex("TX ", request, sizeof(request));
  dumpHex("RX ", reply, count);
  Serial.printf("RESULT %s\n", frameStatus(reply, count, address, v4));
}

