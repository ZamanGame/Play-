#include "../ZamanPhase.h"
#include "SH_LibreAudio.h"
#include "ext/libretro.h"
#include <algorithm>
#include <cstring>
extern retro_audio_sample_batch_t g_set_audio_sample_batch_cb;
CSoundHandler* CSH_LibreAudio::HandlerFactory() { return new CSH_LibreAudio(); }
void CSH_LibreAudio::SetQueueEnabled(bool enabled) {
 std::lock_guard<std::mutex> lock(m_buffer_lock);
 if(m_queueEnabled != enabled) { m_queueEnabled=enabled; m_buffer.clear(); }
}
void CSH_LibreAudio::Write(int16* buffer, unsigned int sampleCount, unsigned int sampleRate) {
 std::lock_guard<std::mutex> lock(m_buffer_lock);
 ZamanPhase::audioIn.fetch_add(sampleCount/2,std::memory_order_relaxed);
 if(!m_queueEnabled) { // Compatibility path, sample units kept correct.
  ZamanPhase::audioDrop.fetch_add(m_buffer.size()/2,std::memory_order_relaxed);
  m_buffer.assign(buffer,buffer+sampleCount); return;
 }
 // At most half a second of stereo audio. Bound memory and stale-audio lag.
 const size_t cap=static_cast<size_t>(sampleRate) & ~size_t(1);
 const size_t count=sampleCount & ~size_t(1);
 if(!cap || !count) return;
 if(count>=cap) { ZamanPhase::audioDrop.fetch_add((m_buffer.size()+count-cap)/2,std::memory_order_relaxed); m_buffer.assign(buffer+count-cap,buffer+count); return; }
 if(m_buffer.size()+count>cap) {
  const auto drop=(m_buffer.size()+count-cap+1)&~size_t(1);
  ZamanPhase::audioDrop.fetch_add(drop/2,std::memory_order_relaxed);
  m_buffer.erase(m_buffer.begin(),m_buffer.begin()+drop);
 }
 m_buffer.insert(m_buffer.end(),buffer,buffer+count);
}
void CSH_LibreAudio::ProcessBuffer() {
 std::vector<int16> batch;
 { std::lock_guard<std::mutex> lock(m_buffer_lock); batch.swap(m_buffer); }
 if(batch.empty()) return;
 size_t frames=batch.size()/2;
 size_t used=g_set_audio_sample_batch_cb ? g_set_audio_sample_batch_cb(batch.data(),frames) : frames;
 used=std::min(used,frames);
 ZamanPhase::audioOut.fetch_add(used,std::memory_order_relaxed);
 if(used<frames) {
  std::lock_guard<std::mutex> lock(m_buffer_lock);
  if(m_queueEnabled) {
   m_buffer.insert(m_buffer.begin(),batch.begin()+used*2,batch.end());
   constexpr size_t cap=48000;
   if(m_buffer.size()>cap) m_buffer.erase(m_buffer.begin(),m_buffer.end()-cap);
  }
 }
}
bool CSH_LibreAudio::HasFreeBuffers() { return false; }
void CSH_LibreAudio::Reset() { std::lock_guard<std::mutex> lock(m_buffer_lock); m_buffer.clear(); }
void CSH_LibreAudio::RecycleBuffers() {}
