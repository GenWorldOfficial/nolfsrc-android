// ----------------------------------------------------------------------- //
//
// MODULE  : p6_bots.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-19: multiplayer bots, the server's
//           side: who they are.
//
//           A bot is a client of the engine's like any other, but for his
//           connection: he has none (bots.h).  So he has an id, a name and
//           a CPlayerObj, and stays from one level to the next as people do.
//           NetBots says how many there are, and may change at any time.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "PlayerObj.h"
#include "GameServerShell.h"
#include "NetDefs.h"
#include "bots.h"
#include "object/p6_bots.h"

namespace
{
	enum { c_nMost = 15 };

	const char* const c_aNames[c_nMost] =		// (shorter than MAX_PLAYER_NAME)
	{
		"Avery", "Blake", "Casey", "Drew", "Ellis", "Finley", "Gray", "Harper",
		"Indigo", "Jules", "Kit", "Lane", "Morgan", "Noel", "Quinn"
	};

	CVarTrack s_NetBots;
	HCLIENT   s_aBots[c_nMost];			// each name's, or LTNULL
}

void P6Bots_Update()
{
	if (!s_NetBots.IsInitted())
		s_NetBots.Init(g_pLTServer, "NetBots", LTNULL, 0.0f);

	BotEngine* pEngine = (BotEngine*)plat_BotEngine();
	if (!pEngine)
		return;

	int nWanted = (int)s_NetBots.GetFloat();
	for (int i = 0; i < c_nMost; i++)
	{
		if (i < nWanted && !s_aBots[i])
		{
			NetClientData data;
			memset(&data, 0, sizeof(data));
			SAFE_STRCPY(data.m_sName, c_aNames[i]);
			data.m_dwTeam = TEAM_AUTO;
			s_aBots[i] = (HCLIENT)pEngine->Add(&data, sizeof(data));
			if (s_aBots[i])
				g_pLTServer->CPrint("Bot %s comes (client %d)", c_aNames[i], (int)g_pLTServer->GetClientID(s_aBots[i]));
		}
		else if (i >= nWanted && s_aBots[i])
		{
			g_pLTServer->CPrint("Bot %s goes", c_aNames[i]);
			pEngine->Remove(s_aBots[i]);		// (and P6Bots_Gone)
		}

		// Nobody waits for him when a level has ended
		if (s_aBots[i])
		{
			CPlayerObj* pPlayer = (CPlayerObj*)g_pLTServer->GetClientUserData(s_aBots[i]);
			if (pPlayer)
				pPlayer->ReadyToExit(LTTRUE);
		}
	}
}

void P6Bots_Gone(HCLIENT hClient)
{
	for (int i = 0; i < c_nMost; i++)
	{
		if (s_aBots[i] == hClient)
			s_aBots[i] = LTNULL;
	}
}

#endif // NOLF_NATIVE
