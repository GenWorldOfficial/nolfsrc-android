// ----------------------------------------------------------------------- //
//
// MODULE  : p6_bots.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: multiplayer bots, the client's
//           side.  They are the server's (object/p6_bots.cpp), which has
//           console variables of its own: here the host's NetBots is passed
//           on to it.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "ClientUtilities.h"
#include "cshell/p6_bots.h"

extern CGameClientShell* g_pGameClientShell;

namespace
{
	// what the host sets here, and his server goes by (with its defaults)
	struct Told { const char* pName; float fDefault, fWas; };
	Told s_aTold[] =
	{
		{ "NetBots", 0.0f }, { "NetBotRespawn", 3.0f }, { "NetBotShoot", 1.0f },
		{ "NetBotReaction", 0.5f }, { "NetBotSpread", 3.0f },
		{ "NetBotMoves", 1.0f }, { "NetBotHearing", 1.0f }
	};
}

void P6Bots_Tell(float fTime)
{
	static float s_fSince;
	static bool  s_bTold;

	if (!g_pGameClientShell->IsHosting())
	{
		s_bTold = false;
		return;
	}

	// (again every second, for the server may be another one)
	s_fSince += fTime;
	bool bAll = !s_bTold || s_fSince >= 1.0f;
	for (int i = 0; i < sizeof(s_aTold) / sizeof(s_aTold[0]); i++)
	{
		Told& t = s_aTold[i];
		float f = GetConsoleFloat((char*)t.pName, t.fDefault);
		if (!bAll && f == t.fWas)
			continue;

		char sLine[60];
		sprintf(sLine, "serv %s %g", t.pName, f);
		g_pLTClient->RunConsoleString(sLine);
		t.fWas = f;
	}
	if (bAll)
	{
		s_bTold = true;
		s_fSince = 0.0f;
	}
}

#endif // NOLF_NATIVE
