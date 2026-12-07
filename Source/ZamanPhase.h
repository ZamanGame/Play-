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
// v111 flush-source split. Sites: 0 ctx,1 depth,2 prim,3 h2l,4 l2h,5 l2l-copy,6 l2l-readback,7 clut,8 newframe,9 flip. Causes (multi, not additive): 0 shader,1 prim,2 alpha,3 test,4 zbuf,5 fb,6 tex,7 fog.
// Nested: flush inside ctx/transfer timers, shader inside flush. Do not sum.
inline std::atomic<uint64_t> flushSiteUs[10], flushSiteN[10], flushCause[8], xferUs[4], xferN[4], ctxUs{0}, ctxN{0};
// v113 SetRenderingContext split (nested inside ctx, flush site 0 is NOT inside them): 0 caps+compare, 1 blend/test/depth/fog setup, 2 SetupTexture, 3 SetupFramebuffer. fbSkip = SetupFramebuffer calls that took the skip path.
inline std::atomic<uint64_t> setupUs[4], setupN[4], fbSkip{0};
// v114 SetupTexture split (nested inside su_us[2]): 0 SearchTextureFramebuffer, 1 texture cache search/insert, 2 dirty page upload, 3 PreparePalette. txNeg = framebuffer searches answered by the memo.
inline std::atomic<uint64_t> texUs[4], texN[4], txNeg{0};
// v115 DoRenderPass split (nested inside flush): 0 uniform buffer uploads, 1 GL state (viewport/scissor/blend/depth/mask/framebuffer), 2 texture bind + params, 3 vertex upload + VAO + buffer bases, 4 glDrawArrays. uboUp/uboSkip = uniform buffer uploads done / skipped because bytes were identical.
inline std::atomic<uint64_t> dpUs[5], dpN[5], uboUp{0}, uboSkip{0};
// v115 SetupFramebuffer miss reasons (first failing condition): 0 no cache, 1 render state invalid, 2 GL framebuffer bit cleared, 3 base/width/psm/zbuf changed, 4 dirty pages. Counts and microseconds of the full path.
inline std::atomic<uint64_t> fbMissN[5], fbMissUs[5];
// v118 GS thread time in nanoseconds (nested, do not sum): 0 SubmitWriteBufferImpl total, 1 all register writes (sampled 1 in 64, scaled), 2 vertex-kick writes (sampled), 3 other register writes (sampled), 4 every mailbox call total, 5 FeedImageDataImpl, 6 register writes processed (exact count), 7 sampled-write timer cost estimate unused (0). Other mailbox calls = 4 minus 0.
inline std::atomic<uint64_t> gsNs[8];
inline uint64_t Ns(Clock::duration d) { return std::chrono::duration_cast<std::chrono::nanoseconds>(d).count(); }
struct NsTimer { std::atomic<uint64_t>& ns; Clock::time_point start=Clock::now(); explicit NsTimer(std::atomic<uint64_t>& n):ns(n){} ~NsTimer(){ns.fetch_add(Ns(Clock::now()-start),std::memory_order_relaxed);} };
// v117 merge feasibility (counts only): 0 flushes, 1 same render target+depth+scissor+prim class as previous flush, 2 also same blend+test regs, 3 also same texture (tex0), 4 target changed.
inline std::atomic<uint64_t> mergeN[5];
// v119 SetupFramebuffer full path split in ns (nested in su_us[3]): 0 FindDepthbuffer(draw-to-depth check)+FindFramebuffer/create, 1 CommitFramebufferDirtyPages, 2 FindDepthbuffer/create for zbuf, 3 GL calls (bind, depth attach, draw buffers). fbAtt: 0 depth attaches done, 1 depth attaches skipped, 2 glDrawBuffers done, 3 glDrawBuffers skipped.
inline std::atomic<uint64_t> fbPhNs[4], fbAtt[4];
// v120 (counters only): fbBindNs 0 glBindFramebuffer, 1 glFramebufferRenderbuffer, 2 glDrawBuffers (ns, in SetupFramebuffer full path); fbBindN 0 binds to the FBO already bound with the GL framebuffer state valid, 1 binds to the same FBO handle but GL state flagged not valid, 2 binds to a different FBO. texUpNs/N/Px: glTexSubImage2D calls in the dirty page upload (ns, count, texels); CPU swizzle = tx_us[2] minus this.
inline std::atomic<uint64_t> fbBindNs[3], fbBindN[3], texUp[3];
// v129 (counters only) render-target switch traffic. Every SetupFramebuffer miss whose reason is a real target change (fbm_n[3]) adds the GL byte size of the target it binds: color at its psm plus a 4 byte depth buffer, at the allocated size (FRAMEBUFFER_HEIGHT, scaled). fbSwBytes/fbSwN = bytes and switches in the window, fbSwMax/fbSwW/fbSwH the biggest target seen. Bytes per frame x2 approximates the tile store+restore traffic; read it against flips.
inline std::atomic<uint64_t> fbSwBytes{0}, fbSwN{0}, fbSwMax{0}, fbSwW{0}, fbSwH{0};
// v120: which CPU core the GS thread ran on, one sample per SubmitWriteBufferImpl call (cpu0-7). On this SoC cpu0-5 are slow cores, cpu6-7 are the two fast ones.
inline std::atomic<uint64_t> gsCpu[8];
// v122 (counters only) EE thread split. eeVuNs (sampled 1 in 16 calls and scaled, except where noted; nested in ee_vu_us, do not sum with it blindly): 0 m_ee->ExecuteCpu, 1 vpu0 Execute (only while running), 2 vpu1 Execute (only while running; includes microprograms started by ExecuteMicroProgram), 3 vpu1 XGKICK GIF packet processing (sampled 1 in 8, scaled; nested in 2), 4 EE idle ticks, 5 EE total ticks (exact), 6 microprogram starts vpu0, 7 microprogram starts vpu1 (exact counts).
// eeVuN (exact counts): 0 ExecuteCpu calls, 1 vpu1 running Execute calls, 2 XGKICKs, 3 PC samples dropped (table full).
inline std::atomic<uint64_t> eeVuNs[8], eeVuN[4];
// v122 sampled EE guest PC histogram: after every 4th ExecuteCpu the nPC (64-byte aligned) is added weighted by executed cycles. Two tables, the logger flips pcEpoch and reads the old one. key = (pc>>6)+1, 0 = empty.
inline constexpr unsigned PC_SLOTS = 1024;
inline std::atomic<uint32_t> pcKey[2][PC_SLOTS];
inline std::atomic<uint64_t> pcCyc[2][PC_SLOTS];
inline std::atomic<uint32_t> pcEpoch{0};
inline void PcSample(uint32_t pc, uint64_t cyc) {
 const unsigned t = pcEpoch.load(std::memory_order_relaxed) & 1;
 const uint32_t key = (pc >> 6) + 1; unsigned h = (key * 2654435761u) >> 22;
 for(unsigned i = 0; i < 8; i++) { unsigned j = (h + i) & (PC_SLOTS - 1); uint32_t k = pcKey[t][j].load(std::memory_order_relaxed);
  if(k == key) { pcCyc[t][j].fetch_add(cyc, std::memory_order_relaxed); return; }
  if(k == 0) { uint32_t e = 0; if(pcKey[t][j].compare_exchange_strong(e, key, std::memory_order_relaxed) || e == key) { pcCyc[t][j].fetch_add(cyc, std::memory_order_relaxed); return; } } }
 eeVuN[3].fetch_add(1, std::memory_order_relaxed);
}
// v128 (counters only) EE exit reasons, one bucket per ExecuteCpu return: 0 quota done, 1 syscall, 2 TLB, 3 VU callMs, 4 idle, 5 check pending int, 6 return from exception, 7 other.
inline std::atomic<uint64_t> exitReason[8];
// v128 (counters only) per-block shape flags, filled at compile time and keyed by block start address >> 6. bit0 = block branches back to its own start, bit1 = block contains at least one store. Advisory only: IOP/VU blocks share the table, so read it only for EE hot blocks.
inline std::atomic<uint32_t> blkFlagKey[1024];
inline std::atomic<uint32_t> blkFlagVal[1024];
inline void BlkFlag(uint32_t addr, uint32_t val) {
 const uint32_t key = (addr >> 6) + 1; unsigned h = (key * 2654435761u) >> 22;
 for(unsigned i = 0; i < 8; i++) { unsigned j = (h + i) & (1023); uint32_t k = blkFlagKey[j].load(std::memory_order_relaxed);
  if(k == key) { blkFlagVal[j].store(val, std::memory_order_relaxed); return; }
  if(k == 0) { uint32_t e = 0; if(blkFlagKey[j].compare_exchange_strong(e, key, std::memory_order_relaxed) || e == key) { blkFlagVal[j].store(val, std::memory_order_relaxed); return; } } }
}
inline uint32_t BlkFlagGet(uint32_t addr) {
 const uint32_t key = (addr >> 6) + 1; unsigned h = (key * 2654435761u) >> 22;
 for(unsigned i = 0; i < 8; i++) { unsigned j = (h + i) & (1023); uint32_t k = blkFlagKey[j].load(std::memory_order_relaxed);
  if(k == key) return blkFlagVal[j].load(std::memory_order_relaxed);
  if(k == 0) return 0; }
 return 0;
}
// v129 (counters only) EE dispatch pressure and code-page traps.
// unlinkedExit: incremented on the EE thread from the block trampolines. A block whose successor could not be
// linked ends with a jump to a trampoline, which returns to the executor loop for a table lookup. Comparing this
// against ee_n (ExecuteCpu calls) and ee_ns[5] (guest ticks) tells whether block dispatch or guest work dominates.
// mcTrap: access faults raised by the code-page protection (a write into a page that holds translated code).
inline thread_local uint64_t unlinkedExit{0};
// The EE runs on its own thread, so the per-exit counter is published from there in batches (PS2VM::UpdateEe)
// and read by the logger from the libretro thread.
inline std::atomic<uint64_t> blkExits{0};
inline std::atomic<uint64_t> mcTrap{0};
inline std::atomic<bool> boundedWait{true};
inline std::atomic<uint64_t> yields{0};
inline std::atomic<uint64_t> audioIn{0}, audioOut{0}, audioDrop{0};
// v16 GPU time (EXT_disjoint_timer_query), sampled 1 frame in 8, only when the extension exists. gpuState: 0 unsupported/not started, 1 measuring, 2 disabled at run time (disjoint, slow call or result never ready). Results are read only when already available, never waited for.
inline std::atomic<uint64_t> gpuState{0}, gpuNsSum{0}, gpuN{0}, gpuMaxNs{0}, gpuDisjoint{0};
inline void Reset() {
 shaderUs=0; shaderCount=0; flushUs=0; flushCount=0; gsMaxUs=0; gsCalls=0; yields=0; audioIn=0; audioOut=0; audioDrop=0; eeNs=0; vblanks=0; mcTrap=0; unlinkedExit=0; blkExits=0; gsUs=0; waitUs=0; flips=0; dirtyFlips=0; presents=0;
 for(auto& a:flushSiteUs)a=0; for(auto& a:flushSiteN)a=0; for(auto& a:flushCause)a=0; for(auto& a:xferUs)a=0; for(auto& a:xferN)a=0; ctxUs=0; ctxN=0; for(auto& a:setupUs)a=0; for(auto& a:setupN)a=0; fbSkip=0; for(auto& a:texUs)a=0; for(auto& a:texN)a=0; txNeg=0; for(auto& a:dpUs)a=0; for(auto& a:dpN)a=0; uboUp=0; uboSkip=0; for(auto& a:fbMissN)a=0; for(auto& a:fbMissUs)a=0; for(auto& a:gsNs)a=0; for(auto& a:fbPhNs)a=0; for(auto& a:fbAtt)a=0; for(auto& a:fbBindNs)a=0; for(auto& a:fbBindN)a=0; for(auto& a:texUp)a=0; fbSwBytes=0; fbSwN=0; fbSwMax=0; fbSwW=0; fbSwH=0; for(auto& a:gsCpu)a=0; for(auto& a:mergeN)a=0; for(auto& a:eeVuNs)a=0; for(auto& a:eeVuN)a=0; for(auto& a:pcKey[0])a=0; for(auto& a:pcKey[1])a=0; for(auto& a:pcCyc[0])a=0; for(auto& a:pcCyc[1])a=0;
}
}
