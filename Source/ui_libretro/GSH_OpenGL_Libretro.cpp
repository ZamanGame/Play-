#include "../ZamanPhase.h"
#include "GSH_OpenGL_Libretro.h"
#include "ext/libretro.h"
#include "Log.h"
#include <EGL/egl.h>
#include <string.h>
#include <chrono>

#define LOG_NAME "LIBRETRO"

extern int g_res_factor;
extern CGSHandler::PRESENTATION_MODE g_presentation_mode;
extern retro_video_refresh_t g_video_cb;
extern struct retro_hw_render_callback g_hw_render;


// ---- GPU frame time through EXT_disjoint_timer_query (cn_v16). Everything here is optional: no extension, any odd result or a slow call
// turns it off for the rest of the session and the phase_v1 CPU counters carry on unchanged. Results are never waited for.
namespace
{
	typedef void (*PFN_GenQ)(GLsizei, GLuint*);
	typedef void (*PFN_DelQ)(GLsizei, const GLuint*);
	typedef void (*PFN_BegQ)(GLenum, GLuint);
	typedef void (*PFN_EndQ)(GLenum);
	typedef void (*PFN_GetQ64)(GLuint, GLenum, unsigned long long*);
	typedef void (*PFN_GetQ)(GLuint, GLenum, GLuint*);
	const GLenum kTimeElapsed = 0x88BF, kGpuDisjoint = 0x8FBB, kResultAvail = 0x8867, kResult = 0x8866;
	PFN_GenQ qGen; PFN_DelQ qDel; PFN_BegQ qBeg; PFN_EndQ qEnd; PFN_GetQ64 qGet64; PFN_GetQ qGet;
	GLuint qId = 0; bool qActive = false, qInflight = false; unsigned qFrame = 0, qWait = 0;

	void GpuTimerOff()
	{
		ZamanPhase::gpuState.store(2, std::memory_order_relaxed);
		if(qActive && qEnd) qEnd(kTimeElapsed);
		qActive = false; qInflight = false;
	}

	void GpuTimerInit()
	{
		static bool tried = false; if(tried) return; tried = true;
		const char* ext = (const char*)glGetString(GL_EXTENSIONS);
		if(!ext || !strstr(ext, "GL_EXT_disjoint_timer_query")) { ZamanPhase::gpuState.store(0); return; }
		qGen = (PFN_GenQ)eglGetProcAddress("glGenQueriesEXT"); qDel = (PFN_DelQ)eglGetProcAddress("glDeleteQueriesEXT");
		qBeg = (PFN_BegQ)eglGetProcAddress("glBeginQueryEXT"); qEnd = (PFN_EndQ)eglGetProcAddress("glEndQueryEXT");
		qGet64 = (PFN_GetQ64)eglGetProcAddress("glGetQueryObjectui64vEXT"); qGet = (PFN_GetQ)eglGetProcAddress("glGetQueryObjectuivEXT");
		if(!qGen || !qBeg || !qEnd || !qGet64 || !qGet) return;
		GLint dj = 0; glGetIntegerv(kGpuDisjoint, &dj);   // clears the flag
		qGen(1, &qId);
		ZamanPhase::gpuState.store(qId ? 1 : 0);
	}

	// Start of the frame interval (called after the flip work). One sample in 8 frames, one query in flight at a time.
	void GpuTimerBegin()
	{
		if(ZamanPhase::gpuState.load(std::memory_order_relaxed) != 1 || qInflight || qActive) return;
		if((qFrame++ & 7) != 0) return;
		auto t0 = std::chrono::steady_clock::now();
		qBeg(kTimeElapsed, qId); qActive = true;
		if(std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(2)) GpuTimerOff();
	}

	// End of the frame interval (called when the frame is presented).
	void GpuTimerEnd()
	{
		if(!qActive) return;
		qEnd(kTimeElapsed); qActive = false; qInflight = true; qWait = 0;
	}

	// Collect a finished result, if there is one. Never blocks: not ready means look again next frame.
	void GpuTimerCollect()
	{
		if(!qInflight) return;
		auto t0 = std::chrono::steady_clock::now();
		GLuint ready = 0; qGet(qId, kResultAvail, &ready);
		if(!ready) { if(++qWait > 120) GpuTimerOff(); return; }   // not ready for 120 frames: stop using it
		GLint dj = 0; glGetIntegerv(kGpuDisjoint, &dj);
		unsigned long long ns = 0; qGet64(qId, kResult, &ns);
		qInflight = false;
		if(dj) { ZamanPhase::gpuDisjoint.fetch_add(1, std::memory_order_relaxed); }
		else if(ns > 0 && ns < 2000000000ULL)
		{
			ZamanPhase::gpuNsSum.fetch_add(ns, std::memory_order_relaxed); ZamanPhase::gpuN.fetch_add(1, std::memory_order_relaxed);
			uint64_t m = ZamanPhase::gpuMaxNs.load(std::memory_order_relaxed); while(ns > m && !ZamanPhase::gpuMaxNs.compare_exchange_weak(m, ns)) { }
		}
		if(std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(2)) GpuTimerOff();
	}
}

CGSH_OpenGL_Libretro::CGSH_OpenGL_Libretro()
    : CGSH_OpenGL(false)
{
}

CGSH_OpenGL_Libretro::~CGSH_OpenGL_Libretro()
{
}

CGSH_OpenGL::FactoryFunction CGSH_OpenGL_Libretro::GetFactoryFunction()
{
	return []() { return new CGSH_OpenGL_Libretro(); };
}

void CGSH_OpenGL_Libretro::InitializeImpl()
{
	fprintf(stderr, "%s\n", __FUNCTION__);

#if defined(USE_GLEW)
	glewExperimental = GL_TRUE;
	auto result = glewInit();
	CLog::GetInstance().Warn(LOG_NAME, "glewInit %d\n", result == GLEW_OK);
	assert(result == GLEW_OK);
	if(result != GLEW_OK)
	{
		fprintf(stderr, "Error: %s\n", glewGetErrorString(result));
		CLog::GetInstance().Warn(LOG_NAME, "Error: %s\n", glewGetErrorString(result));
		return;
	}

#endif

	if(g_hw_render.get_current_framebuffer)
		m_presentFramebuffer = g_hw_render.get_current_framebuffer();

	UpdatePresentationImpl();

	CGSH_OpenGL::InitializeImpl();
}

void CGSH_OpenGL_Libretro::UpdatePresentation()
{
	SendGSCall([this]() { UpdatePresentationImpl(); });
}

void CGSH_OpenGL_Libretro::UpdatePresentationImpl()
{
	PRESENTATION_PARAMS presentationParams;
	presentationParams.mode = g_presentation_mode;
	presentationParams.windowWidth = GetCrtWidth() * g_res_factor;
	presentationParams.windowHeight = GetCrtHeight() * g_res_factor;

	SetPresentationParams(presentationParams);
	NotifyPreferencesChanged();
}

void CGSH_OpenGL_Libretro::FlushMailBox()
{
	bool isFlushed = false;
	SendGSCall([&]() {
		isFlushed = true;
		m_flipped = true;
	},
	           true);
	while(!isFlushed)
	{
		// Wait for flush to complete
		ProcessSingleFrame();
	}
}

void CGSH_OpenGL_Libretro::Reset()
{
	FlushMailBox();
	ResetBase();
	CGSH_OpenGL::ReleaseImpl();
	InitializeImpl();
}

void CGSH_OpenGL_Libretro::Release()
{
	FlushMailBox();
	ResetBase();
	CGSH_OpenGL::ReleaseImpl();
}

void CGSH_OpenGL_Libretro::FlipImpl(const DISPLAY_INFO& dispInfo)
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	if(g_hw_render.get_current_framebuffer)
		m_presentFramebuffer = g_hw_render.get_current_framebuffer();
	else
		return;

	GpuTimerInit();
	GpuTimerCollect();
	CGSH_OpenGL::FlipImpl(dispInfo);
	GpuTimerBegin();
}

void CGSH_OpenGL_Libretro::PresentBackbuffer()
{
	CLog::GetInstance().Print(LOG_NAME, "%s\n", __FUNCTION__);

	GpuTimerEnd();
	if(g_video_cb)
    {
        ZamanPhase::presents.fetch_add(1, std::memory_order_relaxed);
		g_video_cb(RETRO_HW_FRAME_BUFFER_VALID, GetCrtWidth() * g_res_factor, GetCrtHeight() * g_res_factor, 0);
    }
}
