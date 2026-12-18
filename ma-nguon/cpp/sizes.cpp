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
