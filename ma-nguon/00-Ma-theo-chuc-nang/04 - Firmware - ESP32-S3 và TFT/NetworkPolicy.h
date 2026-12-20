// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   NetworkPolicy.h
// Quy định điều kiện thử lại và các mốc tài nguyên. Chừa bộ nhớ cho việc đo trước khi thiết lập kết nối mới.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <cstdint>
namespace nilmnet_policy {
inline bool due(uint32_t now,uint32_t last,uint32_t interval){return uint32_t(now-last)>=interval;}
inline bool fresh(uint64_t now,uint64_t end){return now>=end && now-end<=15000000;}
inline bool canConnect(uint32_t freeBytes,uint32_t largest){return freeBytes>=50000&&largest>=24000;}
inline bool critical(uint32_t freeBytes,uint32_t largest){return freeBytes<30000||largest<16000;}
}
