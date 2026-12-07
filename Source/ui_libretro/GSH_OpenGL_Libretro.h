#pragma once

#include <string>

#include "gs/GSH_OpenGL/GSH_OpenGL.h"

class CGSH_OpenGL_Libretro : public CGSH_OpenGL
{
public:
	CGSH_OpenGL_Libretro();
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
	void FrameDumpMaybe();

	bool m_dumpChecked = false;
	bool m_dumpEnabled = false;
	int m_dumpStart = 0;
	int m_dumpCount = 0;
	int m_dumpEvery = 1;
	int m_dumpFrame = 0;
	int m_dumpWritten = 0;
	std::string m_dumpDir;
};
