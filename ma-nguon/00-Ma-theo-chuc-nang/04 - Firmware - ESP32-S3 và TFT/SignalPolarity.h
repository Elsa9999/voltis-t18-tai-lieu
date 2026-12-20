// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   SignalPolarity.h
// Quy định dấu kênh đo theo cách lắp. Đảo dấu có thể đổi chiều công suất và pha, không thể sửa bằng một hệ số khuếch đại dương.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
// Installation polarity, independent of positive gain/phase calibration.
// Raw ADC buffers/CSV and the stored touch map are never modified.
namespace signal_polarity {
constexpr int kCurrent = -1;
constexpr const char* kId = "c06-current-negative-20261027-01";
static_assert(kCurrent==1 || kCurrent==-1,"Current polarity must be +1 or -1");
}
