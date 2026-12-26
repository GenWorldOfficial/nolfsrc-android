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

void P6Bots_Tell(float fTime)
{
	static float s_fSince;
	static int   s_nTold = -1;

	if (!g_pGameClientShell->IsHosting())
	{
		s_nTold = -1;
		return;
	}

	// (again every second, for the server may be another one)
	int nBots = GetConsoleInt("NetBots", 0);
	s_fSince += fTime;
	if (nBots == s_nTold && s_fSince < 1.0f)
		return;

	char sLine[40];
	sprintf(sLine, "serv NetBots %d", nBots);
	g_pLTClient->RunConsoleString(sLine);
	s_nTold = nBots;
	s_fSince = 0.0f;
}

#endif // NOLF_NATIVE
