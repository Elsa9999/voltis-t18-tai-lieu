// Kiểm thử · Dữ liệu và đánh giá   /   Bộ T18   /   s3.cpp
// Cung cấp điểm gọi bộ nhận dạng C++ cho ESP32-S3. Phía gọi cấp vùng nhớ được căn chỉnh và chịu trách nhiệm đưa mẫu vào.
// Kiểm tra điều kiện đầu vào và tiêu chí đạt. Kết quả chỉ có ý nghĩa trong phạm vi mẫu và cấu hình đã dùng.
// This translation unit has no peripherals or USB control. No flash operation.
// The caller supplies suitable, aligned storage (prefer PSRAM for workspace).
#include "t18.hpp"
#include "trained.hpp"
#include <new>
namespace voltis18 {
size_t monitorBytes(){return sizeof(Monitor);}
size_t workBytes(){return sizeof(Work);}
size_t coefficientBytes(){return sizeof(trained);}
Monitor* initMonitor(void* mem){return mem?new(mem) Monitor(trained):nullptr;}
Work* initWork(void* mem){return mem?new(mem) Work:nullptr;}
void beginEpisode(Monitor* m){if(m)m->reset();}
bool runT18(Monitor* m,Work* work,const Sample* frame,size_t count,Decision* d){
    if(!m||!work||!d)return false;
    return m->push(frame,count,*work,*d);
}
}
