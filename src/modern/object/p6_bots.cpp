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
#include "object/p6_tactical.h"
#include "object/p6_botmove.h"
#include "object/p6_botfight.h"
#include "object/p6_botstance.h"
#include "object/p6_botwits.h"

extern CGameServerShell* g_pGameServerShell;
extern CVarTrack g_NetUseSpawnLimit;
extern CVarTrack g_NetSpawnLimit;

namespace
{
	enum { c_nMost = 15 };

	const char* const c_aNames[c_nMost] =		// (shorter than MAX_PLAYER_NAME)
	{
		"Avery", "Blake", "Casey", "Drew", "Ellis", "Finley", "Gray", "Harper",
		"Indigo", "Jules", "Kit", "Lane", "Morgan", "Noel", "Quinn"
	};

	const char* const c_aFigures[c_nMost] =		// (chars/models/multi)
	{
		"HARMGUARD,ACTION", "UNITYAGENT,ACTION", "BARONESS,ACTION", "WORKGUARD,ACTION", "COSMONAUT,ACTION",
		"HERO,WINTER", "SCOTSMAN,ACTION", "MAID,ACTION", "MENTOR,ACTION", "STASIGUARD,ACTION",
		"FEMALEBYSTANDER,ACTION", "OVERCOATAGENT,ACTION", "WINTERGUARD,ACTION", "MOROCCANAGENT,ACTION", "BUTLER,ACTION"
	};

	CVarTrack s_NetBots, s_Respawn;
	HCLIENT   s_aBots[c_nMost];			// each name's, or LTNULL
}

void P6Bots_Update()
{
	if (!s_NetBots.IsInitted())
		s_NetBots.Init(g_pLTServer, "NetBots", LTNULL, 0.0f);
	if (!s_Respawn.IsInitted())
		s_Respawn.Init(g_pLTServer, "NetBotRespawn", LTNULL, 3.0f);

	BotEngine* pEngine = (BotEngine*)plat_BotEngine();
	if (!pEngine)
		return;

	int   nWanted = (int)s_NetBots.GetFloat();
	float fTime = g_pLTServer->GetFrameTime();
	if (P6Bots_Any())
		P6BotWits_Update();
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

		CPlayerObj* pPlayer = s_aBots[i] ? (CPlayerObj*)g_pLTServer->GetClientUserData(s_aBots[i]) : LTNULL;
		if (!pPlayer)
			continue;

		// He is new in this level: what a client does by its handshake and
		// MID_PLAYER_MULTIPLAYER_INIT.
		if (!pPlayer->HasDoneHandshake())
		{
			pPlayer->FinishHandshake();
			P6BotMove_Level();
			if (pPlayer->P6BotInit(c_aNames[i], c_aFigures[i]))
			{
				g_pGameServerShell->SendPlayerInfoMsgToClients(LTNULL, pPlayer, LTTRUE);
				pPlayer->Respawn();
				P6BotMove_Spawned(i);
				P6BotFight_Spawned(i);
			}
		}

		// Dead: after a while he asks to come back, as a person does by a key
		// (MID_PLAYER_RESPAWN).  In a game by rounds he watches till the next.
		else if (pPlayer->GetState() == PS_DEAD && P6Tac_MayRespawn(pPlayer) &&
			g_pLTServer->GetTime() - pPlayer->m_fP6Died > s_Respawn.GetFloat())
		{
			bool bMay = true;
			if (g_pGameServerShell->GetGameType() == COOPERATIVE_ASSAULT && g_NetUseSpawnLimit.GetFloat() > 0.0f)
			{
				pPlayer->IncRespawnCount();
				bMay = pPlayer->GetRespawnCount() <= (int)g_NetSpawnLimit.GetFloat();
			}
			if (bMay)
				pPlayer->Respawn();
			else
				pPlayer->ChangeState(PS_GHOST);
			P6BotMove_Spawned(i);
			P6BotFight_Spawned(i);
		}
		else if (g_pGameServerShell->P6LevelOver())
			pPlayer->P6BotStop();
		else if (pPlayer->GetState() == PS_ALIVE && !pPlayer->IsDead())
		{
			BotWish wish;
			memset(&wish, 0, sizeof(wish));
			P6BotFight_Update(i, pPlayer, wish, fTime);
			P6BotMove_Update(i, pPlayer, wish, fTime);
		}

		// Nobody waits for him when a level has ended
		pPlayer->ReadyToExit(LTTRUE);
	}
}

bool P6Bots_Is(HCLIENT hClient)
{
	for (int i = 0; hClient && i < c_nMost; i++)
	{
		if (s_aBots[i] == hClient)
			return true;
	}
	return false;
}

void P6Bots_Keys(HCLIENT hClient, unsigned nDown)
{
	BotEngine* pEngine = (BotEngine*)plat_BotEngine();
	if (pEngine)
		pEngine->Keys(hClient, nDown);
}

bool P6Bots_Any()
{
	for (int i = 0; i < c_nMost; i++)
	{
		if (s_aBots[i])
			return true;
	}
	return false;
}

// Sixteen come in where a level has a dozen start points, and the original
// kills who stands on the one it picks.
void P6Bots_Place(CPlayerObj* pPlayer, LTVector* pPos)
{
	if (!P6Bots_Any() || !g_pGameServerShell->IsPositionOccupied(*pPos, pPlayer))
		return;

	for (int i = 0; i < 24; i++)
	{
		float    fAngle = (i % 8) * (MATH_CIRCLE / 8.0f);
		float    fFar = 80.0f + 70.0f * (i / 8);
		LTVector vDir((float)sin(fAngle), 0.0f, (float)cos(fAngle));
		LTVector vSide(vDir.z, 0.0f, -vDir.x);
		LTVector vTo = *pPos + vDir * fFar;

		// room for his width, and a floor near by
		if (P6BotMove_Hits(*pPos, vTo + vDir * 30.0f) || P6BotMove_Hits(vTo - vSide * 30.0f, vTo + vSide * 30.0f) ||
			!P6BotMove_Hits(vTo, vTo - LTVector(0.0f, 450.0f, 0.0f)))
			continue;
		if (!g_pGameServerShell->IsPositionOccupied(vTo, pPlayer))
		{
			*pPos = vTo;
			return;
		}
	}
}

bool P6Bots_Floor(LTVector* pPos)
{
	const float c_fHalf = 53.1f;		// (of a person, and a little)
	LTVector    vFloor;

	if (!P6BotMove_Hits(*pPos, *pPos - LTVector(0.0f, 10000.0f, 0.0f), &vFloor) || pPos->y - vFloor.y <= c_fHalf)
		return false;
	pPos->y = vFloor.y + c_fHalf;
	return true;
}

// MoveObjectToFloor takes people for floor, and his own hit box, which is still
// where he was. A person's client lets him fall, on who came in below by then;
// a bot has none.
void P6Bots_ToFloor(CPlayerObj* pPlayer)
{
	LTVector vPos;

	if (!P6Bots_Any())
		return;
	g_pLTServer->GetObjectPos(pPlayer->m_hObject, &vPos);
	if (P6Bots_Floor(&vPos))
		g_pLTServer->TeleportObject(pPlayer->m_hObject, &vPos);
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
