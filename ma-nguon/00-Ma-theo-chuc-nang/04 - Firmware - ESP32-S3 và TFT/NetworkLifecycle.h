// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   NetworkLifecycle.h
// Quản lý vòng đời tác vụ mạng. Hạn chế khởi tạo lặp khi thiếu tài nguyên để một lỗi mạng không làm cạn bộ nhớ.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
#include <atomic>
#include <cstdint>
namespace nilmnet_lifecycle {
enum class State : uint8_t { Cold, Starting, Ready, PsramUnavailable, QueueFailed, TaskFailed };
// Các thành phần của Result dùng chung trạng thái khai báo trong khối này.
struct Result { State state; bool owner; };
// A failed attempt is sticky until reboot. Repeated pause/config commands must
// never allocate another queue/task or regenerate the boot identity.
// Các thao tác của StartOnce gồm state, begin.
class StartOnce {
 std::atomic<State> state_{State::Cold};
 public:
 State state() const { return state_.load(std::memory_order_acquire); }
 template<class Ops> Result begin(Ops& ops) {
  State expected=State::Cold;
  if(!state_.compare_exchange_strong(expected,State::Starting,std::memory_order_acq_rel))return {expected,false};
  State result;
  if(!ops.psramReady()) result=State::PsramUnavailable;
  else if(!ops.createQueue()) result=State::QueueFailed;
  else if(!ops.startWorker()) { ops.releaseQueue();result=State::TaskFailed; }
  else result=State::Ready;
  state_.store(result,std::memory_order_release);return {result,true};
 }
};
}
