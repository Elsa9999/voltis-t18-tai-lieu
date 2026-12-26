// Kiểm thử · Đối chiếu   /   s3.cpp
// Mục đích · Cung cấp điểm gọi bộ nhận dạng C++ cho ESP32-S3. Phía gọi cấp vùng nhớ được căn chỉnh và
// chịu trách nhiệm đưa mẫu vào.
// Đầu vào · Mẫu và các hàm được biên dịch cho bộ xử lý trên bo.
// Đầu ra · Giá trị hoặc thời gian cần thu để so giữa môi trường máy tính và vi điều khiển.
// Đọc điều kiện ban đầu, đầu ra mong đợi và phép so sánh. Phát lại là dùng lại dữ liệu đã có.
// This translation unit has no peripherals or USB control. No flash operation.
// The caller supplies suitable, aligned storage (prefer PSRAM for workspace).
#include "t18.hpp"
#include "trained.hpp"
#include <new>
namespace voltis18 {
size_t monitorBytes(){return sizeof(Monitor);}
size_t workBytes(){return sizeof(Work);}
size_t coefficientBytes(){return sizeof(trained);}
// Khởi tạo initMonitor trước khi bắt đầu chuỗi thao tác. Bước sau sử dụng các tài nguyên và trạng thái
// được chuẩn bị tại đây.
Monitor* initMonitor(void* mem){return mem?new(mem) Monitor(trained):nullptr;}
// Khởi tạo initWork trước khi bắt đầu chuỗi thao tác. Bước sau sử dụng các tài nguyên và trạng thái được
// chuẩn bị tại đây.
Work* initWork(void* mem){return mem?new(mem) Work:nullptr;}
// Khởi tạo beginEpisode trước khi bắt đầu chuỗi thao tác. Bước sau sử dụng các tài nguyên và trạng thái
// được chuẩn bị tại đây.
void beginEpisode(Monitor* m){if(m)m->reset();}
bool runT18(Monitor* m,Work* work,const Sample* frame,size_t count,Decision* d){
    if(!m||!work||!d)return false;
    return m->push(frame,count,*work,*d);
}
}
