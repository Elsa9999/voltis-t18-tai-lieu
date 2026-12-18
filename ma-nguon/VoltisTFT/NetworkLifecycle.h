#pragma once
#include <atomic>
#include <cstdint>
namespace nilmnet_lifecycle {
enum class State : uint8_t { Cold, Starting, Ready, PsramUnavailable, QueueFailed, TaskFailed };
struct Result { State state; bool owner; };
// A failed attempt is sticky until reboot. Repeated pause/config commands must
// never allocate another queue/task or regenerate the boot identity.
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
