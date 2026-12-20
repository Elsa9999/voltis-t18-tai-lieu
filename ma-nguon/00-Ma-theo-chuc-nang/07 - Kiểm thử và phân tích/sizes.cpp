// Kiểm thử · Dữ liệu và đánh giá   /   Bộ T18   /   sizes.cpp
// Khai báo ký hiệu có kích thước bằng các kiểu dữ liệu cần đo. Chỉ biên dịch để đọc kích thước đối tượng, không cộng vùng này vào ứng dụng thực.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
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
