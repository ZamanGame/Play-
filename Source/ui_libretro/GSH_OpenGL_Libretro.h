#pragma once

#include <string>

#include "gs/GSH_OpenGL/GSH_OpenGL.h"

class CGSH_OpenGL_Libretro : public CGSH_OpenGL
{
public:
	explicit CGSH_OpenGL_Libretro(bool gsThreaded = false);
	virtual ~CGSH_OpenGL_Libretro();

	static FactoryFunction GetFactoryFunction();

	void InitializeImpl() override;
	void FlipImpl(const DISPLAY_INFO&) override;
	void Reset();
	void Release();
	void PresentBackbuffer() override;
	void UpdatePresentation();
	void FlushMailBox();

private:
	void UpdatePresentationImpl();
	void FrameCaptureMaybe();

	bool m_capChecked = false;
	bool m_capEnabled = false;
	int m_capFrame = 0;
	int m_fpStart = 300;
	int m_fpCount = 0;
	int m_fpEvery = 60;
	int m_fpWritten = 0;
	int m_dumpStart = 0;
	int m_dumpCount = 0;
	int m_dumpEvery = 1;
	int m_dumpWritten = 0;
	std::string m_dumpDir;
};
