// p6_secret.cpp -- M-P6-23 (MODERN.md): the code for the Cassette Runner, and the
// fanfare for whoever finds it.  See p6_secret.h.
//
// A pad's or a headset's: both triggers held, the d-pad or the left stick.  On a
// keyboard Ctrl and Shift are held, with the arrow keys.  The last eight count, so
// that a slip at the beginning is no harm.
//
// What is heard with the fanfare is native/media/growl.wav, where there was one when
// this was built (native/plat/nolfplat_system.cpp): a growl that comes again and again.

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "InterfaceMgr.h"
#include "FolderMgr.h"
#include "cshell/p3_ui.h"
#include "cshell/p6_secret.h"
#include "engine/p7_padread.h"
#include "figure.h"
#include "sounds.h"
#include "../cres/p6.h"

#include <math.h>

namespace
{
	const int c_aCode[8] = { VK_UP, VK_UP, VK_DOWN, VK_DOWN, VK_LEFT, VK_RIGHT, VK_LEFT, VK_RIGHT };
	int  s_aLast[8];
	int  s_nWas;				// the way that is pressed
	bool s_bHeld, s_bFound;

	bool InMainMenu()
	{
		if (!g_pInterfaceMgr || g_pInterfaceMgr->GetGameState() != GS_FOLDER)
			return false;
		const int n = g_pInterfaceMgr->GetCurrentFolder();
		return n == FOLDER_ID_MAIN || n == FOLDER_ID_MAIN_CASUAL || n == FOLDER_ID_MAIN_WINTER;
	}

	bool Key(int nKey) { return (GetAsyncKeyState(nKey) & 0x8000) != 0; }
	bool Keys() { return Key(VK_CONTROL) && Key(VK_SHIFT) && GetForegroundWindow() != LTNULL; }

	int Way(const P7PadState& pad)
	{
		if (pad.wButtons & P7PAD_DPAD_UP)		return VK_UP;
		if (pad.wButtons & P7PAD_DPAD_DOWN)		return VK_DOWN;
		if (pad.wButtons & P7PAD_DPAD_LEFT)		return VK_LEFT;
		if (pad.wButtons & P7PAD_DPAD_RIGHT)	return VK_RIGHT;

		// (pressed far, and let go of well: a thumb that trembles does it once)
		const float x = pad.sThumbLX / 32767.0f, y = pad.sThumbLY / 32767.0f;
		if ((float)sqrt(x * x + y * y) > (s_nWas ? 0.35f : 0.6f))
			return fabs(y) >= fabs(x) ? (y > 0.0f ? VK_UP : VK_DOWN) : (x > 0.0f ? VK_RIGHT : VK_LEFT);

		if (Keys())
			for (int i = 0; i < 8; i++)
				if (Key(c_aCode[i]))
					return c_aCode[i];
		return 0;
	}

	// ---- what is heard ----------------------------------------------------

	const int   c_nRate = 32000;
	const float c_f2Pi = 6.2831853f;

	struct Wave
	{
		float* p;
		int    n;
		Wave(int nLong) : p(new float[nLong]), n(nLong) { memset(p, 0, n * sizeof(float)); }
		~Wave() { delete[] p; }
		float& operator[](int i) { return p[i]; }
	private:
		Wave(const Wave&);
		void operator=(const Wave&);
	};

	void Say(Wave& a, float fPitch, float fLoud)
	{
		if (!GetConsoleInt("SoundEnable", 1))
			return;
		float fMost = 0.01f;
		for (int i = 0; i < a.n; i++)
			if (fabs(a[i]) > fMost)
				fMost = (float)fabs(a[i]);
		const uint32 nData = (uint32)a.n * 2;
		unsigned char* w = new unsigned char[44 + nData];
		const uint32 aHead[11] = { 0x46464952, 36 + nData, 0x45564157, 0x20746d66, 16, 1 | 1 << 16, (uint32)c_nRate, (uint32)c_nRate * 2,
			2 | 16 << 16, 0x61746164, nData };
		memcpy(&w[0], aHead, 44);
		for (int i = 0; i < a.n; i++)
		{
			const short n = (short)(a[i] / fMost * 30000.0f);
			memcpy(&w[44 + i * 2], &n, 2);
		}
		SoundPiece p = { 0, 0, 0, fLoud * GetConsoleInt("SoundVolume", 100) * 0.01f, fPitch, 0.0f };
		plat_SoundPiece(w, (int)(44 + nData), &p);
		delete[] w;
	}

	// ---- what is seen -----------------------------------------------------

	float Hash(int n)
	{
		unsigned u = (unsigned)n * 2654435761u;
		u = (u ^ (u >> 15)) * 2246822519u;
		return ((u ^ (u >> 13)) & 0xffff) / 65535.0f;
	}

	void Box(HSURFACE hDest, float x0, float y0, float x1, float y1, HLTCOLOR hColor)
	{
		// (on the page only, not on the black beside it)
		x0 = x0 < 0.0f ? 0.0f : x0;  x1 = x1 > 640.0f ? 640.0f : x1;
		y0 = y0 < 0.0f ? 0.0f : y0;  y1 = y1 > 480.0f ? 480.0f : y1;
		if (x1 <= x0 || y1 <= y0)
			return;
		const int nWide = g_pInterfaceResMgr->GetScreenWidth(), nHigh = g_pInterfaceResMgr->GetScreenHeight();
		LTRect r(P3_MenuX((int)x0), P3_MenuY((int)y0), P3_MenuX((int)x1), P3_MenuY((int)y1));
		if (r.left < 0) r.left = 0;
		if (r.top < 0) r.top = 0;
		if (r.right > nWide) r.right = nWide;
		if (r.bottom > nHigh) r.bottom = nHigh;
		if (r.right > r.left && r.bottom > r.top)
			g_pLTClient->FillRect(hDest, &r, hColor);
	}

	void Text(HSURFACE hDest, CLTGUIFont* pFont, int nID, int x, int y, HLTCOLOR hColor)
	{
		HSTRING h = g_pLTClient->FormatString(nID);
		pFont->Draw(h, hDest, P3_MenuX(x), P3_MenuY(y), LTF_JUSTIFY_CENTER, hColor);
		g_pLTClient->FreeString(h);
	}
}

// (a headset has settings of its own beside the flat screen's: found in one of them
// it is found in both)
static const char* const c_pMark = "runner.cfg";

bool P6Secret_Open()
{
	static bool s_bLooked;
	if (!s_bLooked)
	{
		s_bLooked = true;
		if (FILE* f = fopen(c_pMark, "r"))
		{
			fclose(f);
			WriteConsoleInt(FIGURE_KEY, 1);
		}
	}
	return GetConsoleInt(FIGURE_KEY, 0) != 0;
}

bool P6Secret_Holding()
{
	return InMainMenu() && Keys();
}

bool P6Secret_Found()
{
	const bool b = s_bFound;
	s_bFound = false;
	return b;
}

bool P6Secret_Update(const P7PadState& pad)
{
	P6Secret_Open();
	if (!InMainMenu() || plat_FigureRead(LTNULL, 0, 0) == 0)
	{
		s_bHeld = false;
		s_nWas = 0;
		return false;
	}

	const int  nLeft = pad.bLeftTrigger, nRight = pad.bRightTrigger;
	const bool bBoth = (nLeft > 110 && nRight > 110) || Keys();
	const bool bNone = nLeft < 60 && nRight < 60 && !Key(VK_CONTROL) && !Key(VK_SHIFT);

	if (!s_bHeld)
	{
		if (!bBoth)
			return false;
		s_bHeld = true;
		memset(s_aLast, 0, sizeof(s_aLast));
		s_nWas = Way(pad);			// (what was pressed before does not count)
		return true;
	}

	if (bNone)
	{
		s_bHeld = false;
		s_nWas = 0;
		if (memcmp(s_aLast, c_aCode, sizeof(c_aCode)) == 0)
		{
			WriteConsoleInt(FIGURE_KEY, 1);
			g_pLTClient->WriteConfigFile("autoexec.cfg");
			if (FILE* f = fopen(c_pMark, "w"))
			{
				fputs("// the Cassette Runner was found\n", f);
				fclose(f);
			}
			s_bFound = true;
		}
		return true;
	}

	const int nWay = Way(pad);
	if (bBoth && nWay && nWay != s_nWas)
	{
		memmove(s_aLast, s_aLast + 1, sizeof(s_aLast) - sizeof(s_aLast[0]));
		s_aLast[7] = nWay;

		// (a tick for each, so that one knows it was taken)
		Wave a(c_nRate / 14);
		for (int i = 0; i < a.n; i++)
			a[i] = (float)sin(c_f2Pi * 660.0f * i / c_nRate) * (float)exp(-(float)i * 60.0f / c_nRate);
		Say(a, nWay == VK_UP ? 1.5f : nWay == VK_DOWN ? 0.75f : nWay == VK_LEFT ? 1.0f : 1.25f, 0.35f);
	}
	s_nWas = nWay;
	return true;
}

void P6Secret_Play()
{
	int         nBytes = 0;
	const void* pWave = plat_RunnerSound(&nBytes);
	if (!pWave || !GetConsoleInt("SoundEnable", 1))
		return;
	SoundPiece p = { 0, 0, 0, 0.9f * GetConsoleInt("SoundVolume", 100) * 0.01f, 1.0f, 0.0f };
	plat_SoundPiece(pWave, nBytes, &p);
}

void P6Secret_Draw(HSURFACE hDest, float fTime)
{
	static const HLTCOLOR c_aColors[6] = { SETRGB(255, 120, 20), SETRGB(240, 40, 120), SETRGB(255, 214, 40), SETRGB(30, 200, 200),
		SETRGB(255, 255, 255), SETRGB(120, 210, 60) };

	// confetti: out of both lower corners, with the growl and as it comes again
	for (int i = 0; i < 260; i++)
	{
		const float fFrom = i < 90 ? 0.08f : P6SECRET_HIT, t = fTime - fFrom - Hash(i * 7 + 1) * 0.25f;
		if (t <= 0.0f)
			continue;
		const bool  bLeft = (i & 1) != 0;
		const float fSlow = (1.0f - (float)exp(-1.6f * t)) / 1.6f;		// (paper: the air soon stops it)
		const float vx = (90.0f + 640.0f * Hash(i * 7 + 2)) * (bLeft ? 1.0f : -1.0f), vy = -(520.0f + 560.0f * Hash(i * 7 + 3));
		const float fFall = 62.0f + 50.0f * Hash(i * 7 + 4);
		const float x = (bLeft ? -20.0f : 660.0f) + vx * fSlow + 9.0f * (float)sin(t * (2.0f + 2.0f * Hash(i * 7 + 5)) + i);
		const float y = 490.0f + vy * fSlow + fFall * t;
		if (y > 490.0f)
			continue;
		const float w = 1.0f + 3.5f * (float)fabs(cos(t * (4.0f + 5.0f * Hash(i * 7 + 6)) + i)), h = 2.0f + 2.5f * (float)fabs(sin(t * 5.0f + i * 2));
		Box(hDest, x - w, y - h, x + w + 1, y + h + 1, c_aColors[i % 6]);
	}

	// the banner opens as the growl comes again, and shuts at the end
	float f = (fTime - P6SECRET_HIT) / 0.28f, g = (P6SECRET_LONG - fTime) / 0.3f;
	f = f < g ? f : g;
	if (f <= 0.0f)
		return;
	f = f > 1.0f ? 1.0f : 1.0f - (1.0f - f) * (1.0f - f);
	const float fHalf = 330.0f * f;
	Box(hDest, 320 - fHalf, 372, 320 + fHalf, 472, SETRGB(255, 214, 40));
	Box(hDest, 320 - fHalf, 375, 320 + fHalf, 469, SETRGB(20, 16, 40));
	if (f < 1.0f)
		return;
	const int n = (int)(55.0f * (0.5f + 0.5f * (float)sin(fTime * 7.0f)));
	Text(hDest, g_pInterfaceResMgr->GetTitleFont(), IDS_P6_SECRET, 320, 382, SETRGB(255, 190 + n, 40 + 2 * n));
	Text(hDest, g_pInterfaceResMgr->GetMediumFont(), IDS_P6_SECRET_2, 320, 414, SETRGB(255, 255, 255));
	Text(hDest, g_pInterfaceResMgr->GetHelpFont(), IDS_P6_SECRET_3, 320, 446, SETRGB(90, 220, 220));
}

#endif // NOLF_NATIVE
