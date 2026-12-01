#pragma once

#include "sound/SoundHandler.h"

#include <deque>
#include <vector>
#include <mutex>

class CSH_LibreAudio : public CSoundHandler
{
public:
	CSH_LibreAudio() = default;

	static CSoundHandler* HandlerFactory();

	void Reset() override;
	void Write(int16*, unsigned int, unsigned int) override;
	bool HasFreeBuffers() override;
	void RecycleBuffers() override;

	void ProcessBuffer();
 void SetQueueEnabled(bool);

private:
	std::vector<int16> m_buffer;
 bool m_queueEnabled = true;
	std::mutex m_buffer_lock;
};
