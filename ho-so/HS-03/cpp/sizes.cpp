// Kiểm thử · Đối chiếu   /   sizes.cpp
// Mục đích · Khai báo ký hiệu có kích thước bằng các kiểu dữ liệu cần đo. Chỉ biên dịch để đọc kích
// thước đối tượng, không cộng vùng này vào ứng dụng thực.
// Đầu vào · Kiểu dữ liệu và thiết lập biên dịch của chương trình.
// Đầu ra · Dung lượng theo byte để kiểm tra nhu cầu bộ nhớ của các cấu trúc.
// Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
// Compile only. Read the symbol sizes from this object, do not link into firmware.
#include "t18.hpp"
using namespace voltis18;
extern "C" {
char model_bytes[sizeof(Model)];
char decision_bytes[sizeof(Decision)];
char state_bytes[sizeof(Monitor)];
char work_bytes[sizeof(Work)];
char frame_bytes[sizeof(Sample)*N];
char ring_bytes[sizeof(Relay)];
}
