#include "../ZamanPhase.h"
#include "ext/libretro.h"

#include "Log.h"
#include "AppConfig.h"
#include "PS2VM.h"
#include "ui_shared/BootableUtils.h"

#include "PS2VM_Preferences.h"
#include "GSH_OpenGL_Libretro.h"
#include "SH_LibreAudio.h"
#include "PH_Libretro_Input.h"

#include "PathUtils.h"
#include "PtrStream.h"
#include "MemStream.h"

#include "filesystem_def.h"
#include "DefaultAppConfig.h"

#include <vector>
#include <cstdlib>
#include <chrono>
#include <cstdarg>
#include <cstdio>

#define LOG_NAME "LIBRETRO"

static CPS2VM* m_virtualMachine = nullptr;
static bool first_run = false;

bool libretro_supports_bitmasks = false;
retro_video_refresh_t g_video_cb;
retro_environment_t g_environ_cb;
retro_input_poll_t g_input_poll_cb;
retro_input_state_t g_input_state_cb;
retro_audio_sample_batch_t g_set_audio_sample_batch_cb;

std::map<int, int> g_ds2_to_retro_btn_map;
struct retro_hw_render_callback g_hw_render
{
};

int g_res_factor = 1;
CGSHandler::PRESENTATION_MODE g_presentation_mode = CGSHandler::PRESENTATION_MODE::PRESENTATION_MODE_FIT;
bool g_forceBilinearTextures = false;
bool g_gs_threaded = false;

static std::vector<struct retro_variable> m_vars =
    {
        {"play_res_multi", "Resolution Multiplier; 1x|2x|4x|8x"},
        {"play_presentation_mode", "Presentation Mode; Fit Screen|Fill Screen|Original Size"},
        {"play_bilinear_filtering", "Force Bilinear Filtering; false|true"},
        {"play_ee_speed", "EE Speed (Zaman); Auto|100%|85%|70%|55%|40%"},
        {"play_audio_queue", "Audio Buffer (Zaman); enabled|disabled"},
        {"play_bounded_wait", "Bounded GS Wait (Zaman); enabled|disabled"},
        {"play_gs_threaded", "GS Threading (Zaman); false|true"},
        {NULL, NULL},
};

enum class BootType
{
	CD,
	ELF
};

struct LastOpenCommand
{
	LastOpenCommand() = default;
	LastOpenCommand(BootType type, fs::path path)
	    : type(type)
	    , path(path)
	{
	}
	BootType type = BootType::CD;
	fs::path path;
};

LastOpenCommand m_bootCommand;

unsigned retro_api_version()
{
	return RETRO_API_VERSION;
}

void SetupVideoHandler()
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	auto gsHandler = m_virtualMachine->GetGSHandler();
	if(!gsHandler)
	{
		m_virtualMachine->CreateGSHandler(CGSH_OpenGL_Libretro::GetFactoryFunction());
	}
	else
	{
		auto retro_gs = static_cast<CGSH_OpenGL_Libretro*>(gsHandler);
		retro_gs->Reset();
	}
}

static void retro_context_destroy()
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);
}

static void retro_context_reset()
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	if(m_virtualMachine)
	{
		SetupVideoHandler();
	}
}

void SetupSoundHandler()
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	if(m_virtualMachine)
	{
		m_virtualMachine->CreateSoundHandler(&CSH_LibreAudio::HandlerFactory);
	}
}

void SetupInputHandler()
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	if(!m_virtualMachine->GetPadHandler())
	{
		static struct retro_input_descriptor descDS2[] =
		    {
		        {0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X, "Left Stick X"},
		        {0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y, "Left Stick Y"},
		        {0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X, "Right Stick X"},
		        {0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y, "Right Stick Y"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP, "Up"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_DOWN, "Down"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT, "Left"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_RIGHT, "Right"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_SELECT, "Select"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_START, "Start"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_Y, "Square"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_X, "Triangle"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A, "Circle"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B, "Cross"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_L, "L1"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_L2, "L2"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_L3, "L3"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_R, "R1"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_R2, "R2"},
		        {0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_R3, "R3"},
		        {0},
		    };

		g_environ_cb(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS, descDS2);

		static const struct retro_controller_description controllers[] = {
		    {"PS2 DualShock2", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, 0)},
		};

		static const struct retro_controller_info ports[] = {
		    {controllers, 1},
		    {NULL, 0},
		};

		g_environ_cb(RETRO_ENVIRONMENT_SET_CONTROLLER_INFO, (void*)ports);

		for(unsigned int i = 0; i < PS2::CControllerInfo::MAX_BUTTONS; i++)
		{
			auto ds2_button = static_cast<PS2::CControllerInfo::BUTTON>(i);
			auto retro_button = descDS2[i].id;
			g_ds2_to_retro_btn_map[ds2_button] = retro_button;
		}

		m_virtualMachine->CreatePadHandler(CPH_Libretro_Input::GetFactoryFunction());
	}
}

void retro_get_system_info(struct retro_system_info* info)
{
	*info = {};
	info->library_name = "Play!";
	info->library_version = PLAY_VERSION;
	info->need_fullpath = true;
	info->valid_extensions = "elf|iso|cso|isz|cue|chd";
}

void retro_get_system_av_info(struct retro_system_av_info* info)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	*info = {};
	info->timing.fps = 60.0;
	info->timing.sample_rate = 44100;
	info->geometry.base_width = 640;
	info->geometry.base_height = 448;
	info->geometry.max_width = 640 * 8;
	info->geometry.max_height = 448 * 8;
	info->geometry.aspect_ratio = 4.0 / 3.0;
}

void retro_set_video_refresh(retro_video_refresh_t cb)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);
	g_video_cb = cb;
}

void retro_set_environment(retro_environment_t cb)
{
	g_environ_cb = cb;
}

void retro_set_input_poll(retro_input_poll_t cb)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);
	g_input_poll_cb = cb;
}

void retro_set_input_state(retro_input_state_t cb)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);
	g_input_state_cb = cb;
}

void retro_set_controller_port_device(unsigned port, unsigned device)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);
}

void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);
	g_set_audio_sample_batch_cb = cb;
}

void retro_set_audio_sample(retro_audio_sample_t)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);
}

unsigned retro_get_region(void)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	return RETRO_REGION_NTSC;
}

size_t retro_serialize_size(void)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	return 40 * 1024 * 1024;
}

bool retro_serialize(void* data, size_t size)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	try
	{
		Framework::CMemStream stateStream;
		Framework::CZipArchiveWriter archive;

		m_virtualMachine->m_ee->SaveState(archive);
		m_virtualMachine->m_iop->SaveState(archive);
		m_virtualMachine->m_ee->m_gs->SaveState(archive);

		archive.Write(stateStream);
		stateStream.Seek(0, Framework::STREAM_SEEK_DIRECTION::STREAM_SEEK_SET);
		stateStream.Read(data, size);
	}
	catch(...)
	{
		return false;
	}

	return true;
}

bool retro_unserialize(const void* data, size_t size)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	try
	{
		Framework::CPtrStream stateStream(data, size);
		Framework::CZipArchiveReader archive(stateStream);

		try
		{
			m_virtualMachine->m_ee->LoadState(archive);
			m_virtualMachine->m_iop->LoadState(archive);
			m_virtualMachine->m_ee->m_gs->LoadState(archive);
		}
		catch(...)
		{
			//Any error that occurs in the previous block is critical
			throw;
		}
	}
	catch(...)
	{
		return false;
	}

	m_virtualMachine->OnMachineStateChange();
	return true;
}

void* retro_get_memory_data(unsigned id)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	if(id == RETRO_MEMORY_SYSTEM_RAM)
	{
		return m_virtualMachine->m_ee->m_ram;
	}
	return NULL;
}

size_t retro_get_memory_size(unsigned id)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	if(id == RETRO_MEMORY_SYSTEM_RAM)
	{
		return PS2::EE_RAM_SIZE;
	}
	return 0;
}

void retro_cheat_reset(void)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);
}

void retro_cheat_set(unsigned index, bool enabled, const char* code)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	(void)index;
	(void)enabled;
	(void)code;
}

// ---- Zaman patch: EE speed scale, manual or automatic (lowers emulated EE cycles per frame when the host cannot keep up) ----
static const uint32 g_eeLevels[] = {100, 85, 70, 55, 40};
static int g_eeLevel = 0;          // index in g_eeLevels
static bool g_eeAuto = false;
static retro_log_printf_t g_logCb = nullptr;
extern "C" int zaman_ee_scale_pct() { return static_cast<int>(g_eeLevels[g_eeLevel]); }

static void zamanLog(const char* fmt, ...)
{
	char buf[2000];
	va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
	if(g_logCb) g_logCb(RETRO_LOG_INFO, "[zaman] %s\n", buf);
}

// ---- Zaman patch: let other translation units write into the same log the phase counters use ----
extern "C" void zaman_log_line(const char* s) { zamanLog("%s", s); }

static void applyEeLevel(int level, const char* why)
{
	if(level < 0) level = 0;
	if(level > 4) level = 4;
	if(level == g_eeLevel) return;
	g_eeLevel = level;
	if(m_virtualMachine) m_virtualMachine->SetEeFrequencyScale(g_eeLevels[level], 100);
	zamanLog("ee_speed=%u%% (%s)", g_eeLevels[level], why);
}

// called once per retro_run with the wall time that retro_run took
static double g_autoSum = 0;
static int g_autoN = 0, g_autoCalm = 0;
static auto g_autoStart = std::chrono::steady_clock::now();
static void resetAutoEe() { g_autoSum=0; g_autoN=0; g_autoCalm=0; g_autoStart=std::chrono::steady_clock::now(); }
static void zamanAutoEe(double ms)
{
 if(!g_eeAuto || !m_virtualMachine) return;
 auto& sum=g_autoSum; auto& n=g_autoN; auto& calm=g_autoCalm;
	if(std::chrono::steady_clock::now() - g_autoStart < std::chrono::seconds(15)) return; // wall time, not a frame-count guess
	sum += ms; n++;
	if(n < 120) return;
	double avg = sum / n; sum = 0; n = 0;
	double rate = 60.0;
	if(m_virtualMachine->m_ee && m_virtualMachine->m_ee->m_gs) rate = m_virtualMachine->m_ee->m_gs->GetCrtFrameRate();
	if(rate < 30) rate = 60;
	double budget = 1000.0 / rate;
	if(avg > budget * 1.12) { calm = 0; applyEeLevel(g_eeLevel + 1, "host slow"); }
	else if(avg < budget * 0.70) { if(++calm >= 5 && g_eeLevel > 0) { calm = 0; applyEeLevel(g_eeLevel - 1, "host has headroom"); } }
	else calm = 0;
}

void updateVars()
{
	for(int i = 0; i < m_vars.size() - 1; ++i)
	{
		auto item = m_vars[i];
		if(!item.key)
			continue;

		struct retro_variable var = {nullptr};
		var.key = item.key;
		if(g_environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE, &var) && var.value)
		{
			bool videoUpdate = false;
			switch(i)
			{
			case 0:
			{
				std::string val = var.value;
				auto res_factor = std::atoi(val.substr(0, -1).c_str());
				if(res_factor != g_res_factor)
				{
					g_res_factor = res_factor;
					CAppConfig::GetInstance().SetPreferenceInteger(PREF_CGSH_OPENGL_RESOLUTION_FACTOR, res_factor);
					videoUpdate = true;
				}
			}
			break;
			case 1:
			{
				CGSHandler::PRESENTATION_MODE presentation_mode = CGSHandler::PRESENTATION_MODE::PRESENTATION_MODE_FIT;

				std::string val(var.value);
				if(val == "Fill Screen")
					presentation_mode = CGSHandler::PRESENTATION_MODE::PRESENTATION_MODE_FILL;
				else if(val == "Original Size")
					presentation_mode = CGSHandler::PRESENTATION_MODE::PRESENTATION_MODE_ORIGINAL;

				if(presentation_mode != g_presentation_mode)
				{
					g_presentation_mode = presentation_mode;
					CAppConfig::GetInstance().SetPreferenceInteger(PREF_CGSHANDLER_PRESENTATION_MODE, presentation_mode);
					videoUpdate = true;
				}
			}
			break;
			case 2:
			{
				bool forceBilinearTextures = (std::string(var.value) == "true");
				if(forceBilinearTextures != g_forceBilinearTextures)
				{
					g_forceBilinearTextures = forceBilinearTextures;
					CAppConfig::GetInstance().SetPreferenceBoolean(PREF_CGSH_OPENGL_FORCEBILINEARTEXTURES, forceBilinearTextures);
					videoUpdate = true;
				}
			}
			break;
			case 3:
			{
				std::string val(var.value);
				if(val == "Auto") { if(!g_eeAuto) resetAutoEe(); g_eeAuto = true; }
				else
				{
					g_eeAuto = false;
					int pct = std::atoi(val.c_str());
					for(int k = 0; k < 5; ++k) if(static_cast<int>(g_eeLevels[k]) == pct) applyEeLevel(k, "manual");
				}
			}
			break;
			}

            if(i == 5) ZamanPhase::boundedWait.store(std::string(var.value) != "disabled");
            if(i == 6) g_gs_threaded = (std::string(var.value) == "true");
            if(i == 4 && m_virtualMachine && m_virtualMachine->GetSoundHandler())
                static_cast<CSH_LibreAudio*>(m_virtualMachine->GetSoundHandler())->SetQueueEnabled(std::string(var.value) != "disabled");
			if(videoUpdate)
			{
				if(m_virtualMachine)
					if(m_virtualMachine->GetGSHandler())
						static_cast<CGSH_OpenGL_Libretro*>(m_virtualMachine->GetGSHandler())->UpdatePresentation();
			}
		}
	}
}

static bool g_varsFirst = true;
void checkVarsUpdates()
{
	bool updates = g_varsFirst;
	if(!updates)
		g_environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &updates);

	if(updates)
	{
		updateVars();
	}
	g_varsFirst = false;
}

static auto g_phaseLast = ZamanPhase::Clock::now();
static uint64_t g_phaseRuns=0, g_phaseTotal=0;
static void zamanPhaseLog(uint64_t runUs)
{
 auto& last=g_phaseLast; auto& runs=g_phaseRuns; auto& total=g_phaseTotal;
 ++runs; total += runUs;
 auto now = ZamanPhase::Clock::now();
 auto wall = ZamanPhase::Us(now - last);
 if(wall < 5000000) return;
 // EE is on another thread and overlaps GS/wait. Do not sum these columns.
 char zgPh[4800];
 snprintf(zgPh,sizeof(zgPh),"phase_v1 wall_us=%llu runs=%llu run_us=%llu ee_vu_us=%llu gs_us=%llu wait_us=%llu vblank=%llu flips=%llu dirty=%llu present=%llu ain=%llu aout=%llu adrop=%llu yields=%llu gs_max_us=%llu gs_calls=%llu shader_us=%llu shaders=%llu flush_us=%llu flushes=%llu",
  (unsigned long long)wall, (unsigned long long)runs, (unsigned long long)total,
  (unsigned long long)(ZamanPhase::eeNs.exchange(0) / 1000),
  (unsigned long long)ZamanPhase::gsUs.exchange(0),
  (unsigned long long)ZamanPhase::waitUs.exchange(0),
  (unsigned long long)ZamanPhase::vblanks.exchange(0),
  (unsigned long long)ZamanPhase::flips.exchange(0),
  (unsigned long long)ZamanPhase::dirtyFlips.exchange(0),
  (unsigned long long)ZamanPhase::presents.exchange(0),
  (unsigned long long)ZamanPhase::audioIn.exchange(0),
  (unsigned long long)ZamanPhase::audioOut.exchange(0),
  (unsigned long long)ZamanPhase::audioDrop.exchange(0),
  (unsigned long long)ZamanPhase::yields.exchange(0),
  (unsigned long long)ZamanPhase::gsMaxUs.exchange(0),
  (unsigned long long)ZamanPhase::gsCalls.exchange(0),
  (unsigned long long)ZamanPhase::shaderUs.exchange(0),
  (unsigned long long)ZamanPhase::shaderCount.exchange(0),
  (unsigned long long)ZamanPhase::flushUs.exchange(0),
  (unsigned long long)ZamanPhase::flushCount.exchange(0));
 auto zgArr=[&](const char* k,std::atomic<uint64_t>* a,int n){ size_t l=strlen(zgPh); l+=snprintf(zgPh+l,sizeof(zgPh)-l," %s=",k); for(int i=0;i<n&&l<sizeof(zgPh);i++) l+=snprintf(zgPh+l,sizeof(zgPh)-l,i?",%llu":"%llu",(unsigned long long)a[i].exchange(0)); };
 zgArr("fs_n",ZamanPhase::flushSiteN,10); zgArr("fs_us",ZamanPhase::flushSiteUs,10); zgArr("cz_n",ZamanPhase::flushCause,8); zgArr("xf_n",ZamanPhase::xferN,4); zgArr("xf_us",ZamanPhase::xferUs,4);
 { size_t l=strlen(zgPh); snprintf(zgPh+l,sizeof(zgPh)-l," ctx_us=%llu ctx_n=%llu",(unsigned long long)ZamanPhase::ctxUs.exchange(0),(unsigned long long)ZamanPhase::ctxN.exchange(0)); }
 zgArr("su_n",ZamanPhase::setupN,4); zgArr("su_us",ZamanPhase::setupUs,4); zgArr("dp_n",ZamanPhase::dpN,5); zgArr("dp_us",ZamanPhase::dpUs,5); zgArr("fbm_n",ZamanPhase::fbMissN,5); zgArr("fbm_us",ZamanPhase::fbMissUs,5); zgArr("gs_ns",ZamanPhase::gsNs,8); zgArr("fbp_ns",ZamanPhase::fbPhNs,4); zgArr("fb_att",ZamanPhase::fbAtt,4); zgArr("fbb_ns",ZamanPhase::fbBindNs,3); zgArr("fbb_n",ZamanPhase::fbBindN,3); zgArr("tup",ZamanPhase::texUp,3); zgArr("gs_cpu",ZamanPhase::gsCpu,8); zgArr("mg_n",ZamanPhase::mergeN,5); { size_t l=strlen(zgPh); snprintf(zgPh+l,sizeof(zgPh)-l," ubo_up=%llu ubo_skip=%llu",(unsigned long long)ZamanPhase::uboUp.exchange(0),(unsigned long long)ZamanPhase::uboSkip.exchange(0)); } zgArr("tx_n",ZamanPhase::texN,4); zgArr("tx_us",ZamanPhase::texUs,4); { size_t l=strlen(zgPh); snprintf(zgPh+l,sizeof(zgPh)-l," tx_neg=%llu",(unsigned long long)ZamanPhase::txNeg.exchange(0)); } { size_t l=strlen(zgPh); snprintf(zgPh+l,sizeof(zgPh)-l," fb_skip=%llu",(unsigned long long)ZamanPhase::fbSkip.exchange(0)); } { size_t l=strlen(zgPh); snprintf(zgPh+l,sizeof(zgPh)-l," fb_sw=%llu,%llu,%llu,%llu,%llu",(unsigned long long)ZamanPhase::fbSwBytes.exchange(0),(unsigned long long)ZamanPhase::fbSwN.exchange(0),(unsigned long long)ZamanPhase::fbSwMax.exchange(0),(unsigned long long)ZamanPhase::fbSwW.exchange(0),(unsigned long long)ZamanPhase::fbSwH.exchange(0)); }
 zamanLog("%s",zgPh); snprintf(zgPh,sizeof(zgPh),"phase_v1b wall_us=%llu",(unsigned long long)wall);
 zgArr("ee_ns",ZamanPhase::eeVuNs,8); zgArr("ee_n",ZamanPhase::eeVuN,4); zgArr("ee_exit",ZamanPhase::exitReason,8); { size_t l=strlen(zgPh); uint64_t bx=ZamanPhase::blkExits.exchange(0); snprintf(zgPh+l,sizeof(zgPh)-l," blk_x=%llu mc_trap=%llu",(unsigned long long)bx,(unsigned long long)ZamanPhase::mcTrap.exchange(0)); } { size_t l=strlen(zgPh); const unsigned long long gn=ZamanPhase::gpuN.exchange(0), gs=ZamanPhase::gpuNsSum.exchange(0), gm=ZamanPhase::gpuMaxNs.exchange(0), gd=ZamanPhase::gpuDisjoint.exchange(0); snprintf(zgPh+l,sizeof(zgPh)-l," gpu_t=%llu gpu_n=%llu gpu_avg_us=%llu gpu_max_us=%llu gpu_disj=%llu",(unsigned long long)ZamanPhase::gpuState.load(),gn,gn?gs/gn/1000:0ULL,gm/1000,gd); }
 { // flip the PC table and print the top 12 of the window that just ended: addr(64B block):permille of sampled cycles
  const unsigned oldT = ZamanPhase::pcEpoch.fetch_add(1, std::memory_order_relaxed) & 1;
  struct E { uint32_t k; uint64_t c; } top[12] = {}; uint64_t tot = 0;
  for(unsigned i=0;i<ZamanPhase::PC_SLOTS;i++){ uint32_t k=ZamanPhase::pcKey[oldT][i].load(std::memory_order_relaxed); if(!k) continue; uint64_t c=ZamanPhase::pcCyc[oldT][i].exchange(0,std::memory_order_relaxed); ZamanPhase::pcKey[oldT][i].store(0,std::memory_order_relaxed); tot+=c;
   for(int j=0;j<12;j++){ if(c>top[j].c){ for(int m=11;m>j;m--) top[m]=top[m-1]; top[j]={k,c}; break; } } }
  size_t l=strlen(zgPh); l+=snprintf(zgPh+l,sizeof(zgPh)-l," ee_pc=");
  for(int j=0;j<12&&top[j].c&&l<sizeof(zgPh)-40;j++){ unsigned addr=(unsigned)((top[j].k-1)<<6); unsigned fl=ZamanPhase::BlkFlagGet(addr);
   l+=snprintf(zgPh+l,sizeof(zgPh)-l,"%s%X:%llu%s%s",j?",":"",addr,(unsigned long long)(tot?top[j].c*1000/tot:0),(fl&1)?"L":"",(fl&2)?"S":""); }
 }
 zamanLog("%s",zgPh);
 runs=0; total=0; last=now;
}
void retro_run()
{
	// CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	if(!g_logCb) { struct retro_log_callback lc; if(g_environ_cb(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &lc) && lc.log) g_logCb = lc.log; }
	auto zamanT0 = std::chrono::steady_clock::now();
	checkVarsUpdates();

	if(!first_run)
	{
		if(m_virtualMachine)
		{
			// m_virtualMachine->Pause();
			m_virtualMachine->Reset();
			if(m_bootCommand.type == BootType::CD)
			{
				m_virtualMachine->m_ee->m_os->BootFromCDROM();
			}
			else
			{
				m_virtualMachine->m_ee->m_os->BootFromFile(m_bootCommand.path);
			}
			m_virtualMachine->Resume();
			first_run = true;
			CLog::GetInstance().Print(LOG_NAME, "%s\n", "Start Game");
		}
	}

	if(m_virtualMachine)
	{
		auto pad = m_virtualMachine->GetPadHandler();
		if(pad)
			static_cast<CPH_Libretro_Input*>(pad)->UpdateInputState();

		if(m_virtualMachine->GetSoundHandler())
			static_cast<CSH_LibreAudio*>(m_virtualMachine->GetSoundHandler())->ProcessBuffer();

		if(m_virtualMachine->GetGSHandler())
			m_virtualMachine->GetGSHandler()->ProcessSingleFrame();
	}
	zamanAutoEe(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - zamanT0).count());
 zamanPhaseLog(ZamanPhase::Us(ZamanPhase::Clock::now() - zamanT0));
}

void retro_reset(void)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	if(m_virtualMachine)
	{
		if(!m_virtualMachine->GetGSHandler())
			SetupVideoHandler();
		// m_virtualMachine->Pause();
		m_virtualMachine->Reset();
		m_virtualMachine->m_ee->m_os->BootFromCDROM();
		m_virtualMachine->Resume();
		CLog::GetInstance().Print(LOG_NAME, "%s\n", "Reset Game");
	}
	first_run = false;
}

bool retro_load_game(const retro_game_info* info)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

#if defined(IOS)
	bool can_jit = false;
	if(g_environ_cb(RETRO_ENVIRONMENT_GET_JIT_CAPABLE, &can_jit) && !can_jit)
	{
		// trying to run without the jit will cause a crash.
		retro_message retromsg;
		retromsg.msg = "Cannot run without JIT";
		retromsg.frames = 5000 / 17;
		g_environ_cb(RETRO_ENVIRONMENT_SET_MESSAGE, &retromsg);
		return false;
	}
#endif

	fs::path filePath = info->path;
	if(BootableUtils::IsBootableExecutablePath(filePath))
	{
		m_bootCommand = LastOpenCommand(BootType::ELF, filePath);
	}
	else if(BootableUtils::IsBootableDiscImagePath(filePath))
	{
		m_bootCommand = LastOpenCommand(BootType::CD, filePath);
		CAppConfig::GetInstance().SetPreferencePath(PREF_PS2_CDROM0_PATH, filePath);
		CAppConfig::GetInstance().Save();
	}
	first_run = false;

	auto rgb = RETRO_PIXEL_FORMAT_XRGB8888;
	g_environ_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &rgb);

#ifdef GLES_COMPATIBILITY
	g_hw_render.context_type = RETRO_HW_CONTEXT_OPENGLES3;
#else
	g_hw_render.context_type = RETRO_HW_CONTEXT_OPENGL_CORE;
#endif

	g_hw_render.version_major = 3;
	g_hw_render.version_minor = 2;
	g_hw_render.context_reset = retro_context_reset;
	g_hw_render.context_destroy = retro_context_destroy;
	g_hw_render.cache_context = false;
	g_hw_render.bottom_left_origin = true;
	g_hw_render.depth = true;
	g_environ_cb(RETRO_ENVIRONMENT_SET_HW_SHARED_CONTEXT, nullptr);

	g_environ_cb(RETRO_ENVIRONMENT_SET_HW_RENDER, &g_hw_render);

	g_environ_cb(RETRO_ENVIRONMENT_SET_HW_SHARED_CONTEXT, nullptr);

	g_environ_cb(RETRO_ENVIRONMENT_SET_VARIABLES, (void*)m_vars.data());

	return true;
}

void retro_unload_game(void)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);
}

bool retro_load_game_special(unsigned game_type, const struct retro_game_info* info, size_t num_info)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	return false;
}

void retro_init()
{
 ZamanPhase::Reset(); g_phaseLast=ZamanPhase::Clock::now(); g_phaseRuns=0; g_phaseTotal=0; g_varsFirst=true; g_eeLevel=0; g_eeAuto=false; resetAutoEe();
#ifdef __ANDROID__
	Framework::PathUtils::SetFilesDirPath(getenv("EXTERNAL_STORAGE"));
#endif
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	if(g_environ_cb(RETRO_ENVIRONMENT_GET_INPUT_BITMASKS, NULL))
		libretro_supports_bitmasks = true;

	CAppConfig::GetInstance().RegisterPreferenceInteger(PREF_AUDIO_SPUBLOCKCOUNT, 22);

	m_virtualMachine = new CPS2VM();
	m_virtualMachine->Initialize();

	//Disable frame limiter, RetroArch handles this on its own
	CAppConfig::GetInstance().SetPreferenceBoolean(PREF_PS2_LIMIT_FRAMERATE, false);
	m_virtualMachine->ReloadFrameRateLimit();

	SetupInputHandler();
	SetupSoundHandler();
	first_run = false;
}

#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>
#include <cstdio>
#include <cstring>
static void zgCrumb(const char* s) { const char* p = getenv("ZG_CRUMB"); if (!p || !*p) return; int fd = open(p, O_WRONLY | O_CREAT | O_APPEND, 0600); if (fd < 0) return; (void)!write(fd, s, strlen(s)); (void)!write(fd, "\n", 1); close(fd); }

void retro_deinit()
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	if(m_virtualMachine)
	{
		zgCrumb("core.deinit pause");
		m_virtualMachine->PauseAsync();
		auto gsHandler = static_cast<CGSH_OpenGL_Libretro*>(m_virtualMachine->GetGSHandler());
		if(gsHandler)
		{
			// Note: since we've forced GS into running on this/main/libretro thread
			// we need to clear its queue, to prevent it from locking up VM
			int zgN = 0;
			while(m_virtualMachine->GetStatus() != CVirtualMachine::PAUSED)
			{
				if(zgN < 3 || zgN % 10000 == 0) { char b[48]; snprintf(b, sizeof(b), "core.deinit wait paused n=%d", zgN); zgCrumb(b); } zgN++;
				std::this_thread::yield();
				gsHandler->Release();
			}
		}
		zgCrumb("core.deinit paused");
		m_virtualMachine->DestroyPadHandler();
		zgCrumb("core.deinit pad destroyed");
		m_virtualMachine->DestroyGSHandler();
		zgCrumb("core.deinit gs destroyed");
		m_virtualMachine->DestroySoundHandler();
		zgCrumb("core.deinit sound destroyed");
		m_virtualMachine->Destroy();
		zgCrumb("core.deinit vm destroyed");
		delete m_virtualMachine;
		zgCrumb("core.deinit vm deleted");
		m_virtualMachine = nullptr;
	}
	libretro_supports_bitmasks = false;
}
