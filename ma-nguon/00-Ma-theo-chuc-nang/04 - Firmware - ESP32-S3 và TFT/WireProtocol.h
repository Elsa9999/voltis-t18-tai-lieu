// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   WireProtocol.h
// Kiểm tra toàn vẹn khung nối tiếp. Phải loại khung sai trước khi giải mã giá trị điện để tránh báo số đo từ byte lỗi.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <cstddef>
#include <cstdint>

inline uint16_t modbusCRC(const uint8_t* data, size_t length) {
    uint16_t crc = 0xffff;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc & 1) ? (crc >> 1) ^ 0xa001 : crc >> 1;
    }
    return crc;
}

inline void readRequest(uint8_t* out, uint8_t address, bool v4) {
    out[0] = address;
    out[1] = v4 ? 3 : 4;
    out[2] = v4 ? 1 : 0;
    out[3] = out[4] = 0;
    out[5] = v4 ? 11 : 10;
    const auto crc = modbusCRC(out, 6);
    out[6] = crc & 255;
    out[7] = crc >> 8;
}

inline const char* frameStatus(const uint8_t* data, size_t length, uint8_t address, bool v4) {
    if (!length) return "TIMEOUT";
    if (length < 5) return "SHORT_FRAME";
    if (length > 260) return "BAD_LENGTH";
    const uint16_t crc = data[length - 2] | (uint16_t(data[length - 1]) << 8);
    if (modbusCRC(data, length - 2) != crc) return "CRC_ERROR";
    if (data[0] != address) return "BAD_ADDRESS";
    const uint8_t function = v4 ? 3 : 4;
    if (data[1] == (function | 0x80)) return length == 5 ? "MODBUS_EXCEPTION" : "BAD_LENGTH";
    if (data[1] != function) return "BAD_FUNCTION";
    if (length != (v4 ? 27u : 25u) || data[2] != (v4 ? 22 : 20)) return "BAD_LENGTH";
    return "VALID";
}
