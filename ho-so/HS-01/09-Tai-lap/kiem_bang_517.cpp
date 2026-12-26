// Kiểm thử · Đối chiếu   /   kiem_bang_517.cpp
// Mục đích · Kiểm kích thước cấu trúc dữ liệu theo quy ước của bộ biên dịch ESP32-S3. Dùng để tính vùng
// nhớ, kể cả khoảng đệm do căn hàng.
// Đầu vào · Kiểu dữ liệu và thiết lập biên dịch của chương trình.
// Đầu ra · Dung lượng theo byte để kiểm tra nhu cầu bộ nhớ của các cấu trúc.
// Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
#include "T18Board.h"
// Kiểm tra đúng ABI của ESP32-S3. Đây chỉ là tệp đối tượng, không ghi thiết bị.
// Mỗi tên là một ký hiệu để nm đọc số byte. Nhiều mảng biểu diễn thành phần
// nằm sẵn trong session_bytes nên không cộng dồn các dòng bên dưới.
// table_if_allocated chỉ tính dung lượng nếu cấp phát riêng bảng phụ thành công.
// Chỉ biên dịch với -c. Không liên kết tệp này vào chương trình của tủ.
extern "C" {
unsigned char session_bytes[sizeof(t18_live::Session)];
unsigned char state_bytes[sizeof(voltis18::Monitor)];
unsigned char work_bytes[sizeof(voltis18::Work)];
unsigned char sample_bytes[sizeof(voltis18::Sample)*voltis18::N];
unsigned char coeff_bytes[sizeof(voltis18::Model)];
unsigned char complex_bytes[sizeof(voltis18::C)];
unsigned char decision_bytes[sizeof(voltis18::Decision)];
unsigned char table_if_allocated[sizeof(voltis18::C)*voltis18::N*voltis18::H];
}
