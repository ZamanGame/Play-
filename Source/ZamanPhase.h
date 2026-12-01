#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
namespace ZamanPhase {
using Clock = std::chrono::steady_clock;
inline uint64_t Us(Clock::duration d) { return std::chrono::duration_cast<std::chrono::microseconds>(d).count(); }
inline std::atomic<uint64_t> eeNs{0}, vblanks{0};
// GS work includes driver calls and any blocking inside mailbox work. Not GPU time.
inline std::atomic<uint64_t> gsUs{0}, waitUs{0}, flips{0}, dirtyFlips{0}, presents{0};
inline std::atomic<uint64_t> audioIn{0}, audioOut{0}, audioDrop{0};
inline void Reset() {
 audioIn=0; audioOut=0; audioDrop=0; eeNs=0; vblanks=0; gsUs=0; waitUs=0; flips=0; dirtyFlips=0; presents=0;
}
}
