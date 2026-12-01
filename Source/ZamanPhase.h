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
inline std::atomic<uint64_t> shaderUs{0}, shaderCount{0}, flushUs{0}, flushCount{0};
struct Timer { std::atomic<uint64_t>& us; std::atomic<uint64_t>& count; Clock::time_point start=Clock::now(); Timer(std::atomic<uint64_t>& u,std::atomic<uint64_t>& c):us(u),count(c){} ~Timer(){us.fetch_add(Us(Clock::now()-start),std::memory_order_relaxed);count.fetch_add(1,std::memory_order_relaxed);} };
inline std::atomic<uint64_t> gsMaxUs{0}, gsCalls{0};
inline std::atomic<bool> boundedWait{true};
inline std::atomic<uint64_t> yields{0};
inline std::atomic<uint64_t> audioIn{0}, audioOut{0}, audioDrop{0};
inline void Reset() {
 shaderUs=0; shaderCount=0; flushUs=0; flushCount=0; gsMaxUs=0; gsCalls=0; yields=0; audioIn=0; audioOut=0; audioDrop=0; eeNs=0; vblanks=0; gsUs=0; waitUs=0; flips=0; dirtyFlips=0; presents=0;
}
}
