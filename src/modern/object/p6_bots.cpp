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
//           NetBots says how many there are, and may change at any time; so
//           may who each of them is (p6_botwho.h).  With NetBotsMakeRoom,
//           each guest takes the place of one.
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
#include "CommonUtilities.h"
#include "p6_botwho.h"
#include "figure.h"
#include "object/p6_bots.h"
#include "object/p6_tactical.h"
#include "object/p6_botmove.h"
#include "object/p6_botfight.h"
#include "object/p6_botstance.h"
#include "object/p6_botteam.h"
#include "object/p6_botwits.h"

extern CGameServerShell* g_pGameServerShell;
extern CVarTrack g_NetUseSpawnLimit;
extern CVarTrack g_NetSpawnLimit;

namespace
{
	enum { c_nMost = P6BOTS_MOST };

	CVarTrack s_NetBots, s_Respawn, s_MakeRoom, s_Runner;
	HCLIENT   s_aBots[c_nMost];			// each one's, or LTNULL

	// Who he is to be (p6_botwho.h)...
	struct Who
	{
		char sName[MAX_PLAYER_NAME], sFigure[64];
		int  nTeam;
	};
	struct WhoVars
	{
		char      aNames[4][20];			// (a CVarTrack keeps the pointer)
		CVarTrack name, figure, team, weapon;
	};
	WhoVars s_aVars[c_nMost];
	Who     s_aWho[c_nMost];			// ..and who he is, being here

	void InitVars()
	{
		s_NetBots.Init(g_pLTServer, "NetBots", LTNULL, 0.0f);
		s_Runner.Init(g_pLTServer, FIGURE_KEY, LTNULL, 0.0f);
		s_Respawn.Init(g_pLTServer, "NetBotRespawn", LTNULL, 3.0f);
		s_MakeRoom.Init(g_pLTServer, "NetBotsMakeRoom", LTNULL, 0.0f);
		for (int i = 0; i < c_nMost; i++)
		{
			WhoVars& v = s_aVars[i];
			sprintf(v.aNames[0], "NetBot%dName", i + 1);
			sprintf(v.aNames[1], "NetBot%dFigure", i + 1);
			sprintf(v.aNames[2], "NetBot%dTeam", i + 1);
			sprintf(v.aNames[3], "NetBot%dWeapon", i + 1);
			v.name.Init(g_pLTServer, v.aNames[0], (char*)c_aP6BotNames[i], 0.0f);
			v.figure.Init(g_pLTServer, v.aNames[1], (char*)c_aP6BotFigures[i], 0.0f);
			v.team.Init(g_pLTServer, v.aNames[2], LTNULL, 0.0f);
			v.weapon.Init(g_pLTServer, v.aNames[3], P6BOTS_ANYWEAPON, 0.0f);
		}
	}

	bool FigureIs(const char* pFigure)
	{
		if (Figure_Is(pFigure))		// M-P6-20, M-P6-23
			return s_Runner.GetFloat() != 0.0f;
		char szTag[64];
		SAFE_STRCPY(szTag, pFigure);
		char* pComma = strchr(szTag, ',');
		if (!pComma)
			return false;
		*pComma = '_';
		_strlwr(szTag);
		return g_pModelButeMgr->GetButeMgr()->Exist(szTag) != 0;
	}

	void WhoIs(int i, Who* pWho)
	{
		memset(pWho, 0, sizeof(*pWho));
		SAFE_STRCPY(pWho->sName, s_aVars[i].name.GetStr(""));
		FilterFormatChars(pWho->sName);
		if (!pWho->sName[0])
			SAFE_STRCPY(pWho->sName, c_aP6BotNames[i]);
		SAFE_STRCPY(pWho->sFigure, s_aVars[i].figure.GetStr(""));
		if (!FigureIs(pWho->sFigure))
			SAFE_STRCPY(pWho->sFigure, c_aP6BotFigures[i]);
		int nTeam = (int)s_aVars[i].team.GetFloat();
		pWho->nTeam = nTeam == TEAM_1 || nTeam == TEAM_2 ? nTeam : TEAM_AUTO;
	}

	// The people who have joined the host
	int Guests()
	{
		int n = 0;
		for (HCLIENT h = g_pLTServer->GetNextClient(LTNULL); h; h = g_pLTServer->GetNextClient(h))
		{
			if (!P6Bots_Is(h))
				n++;
		}
		return n > 0 ? n - 1 : 0;
	}

	void ComesIn(int i, CPlayerObj* pPlayer)
	{
		WEAPON* pWeapon = P6Bots_Weapon(i);
		if (pWeapon)
			pPlayer->P6BotWeapon(pWeapon->szName);
		P6BotMove_Spawned(i);
		P6BotFight_Spawned(i);
		P6BotTeam_Spawned(i);
	}
}

// The one weapon he is to have, or LTNULL
WEAPON* P6Bots_Weapon(int nBot)
{
	char* pName = s_aVars[nBot].weapon.IsInitted() ? s_aVars[nBot].weapon.GetStr("") : LTNULL;
	return pName && pName[0] ? g_pWeaponMgr->GetWeapon(pName) : LTNULL;
}

void P6Bots_Update()
{
	if (!s_NetBots.IsInitted())
		InitVars();

	BotEngine* pEngine = (BotEngine*)plat_BotEngine();
	if (!pEngine)
		return;

	int   nWanted = (int)s_NetBots.GetFloat();
	if (nWanted > 0 && s_MakeRoom.GetFloat() > 0.0f)
		nWanted -= Guests();
	float fTime = g_pLTServer->GetFrameTime();
	if (P6Bots_Any())
		P6BotWits_Update();
	for (int i = 0; i < c_nMost; i++)
	{
		if (i < nWanted && !s_aBots[i])
		{
			NetClientData data;
			memset(&data, 0, sizeof(data));
			WhoIs(i, &s_aWho[i]);
			SAFE_STRCPY(data.m_sName, s_aWho[i].sName);
			data.m_dwTeam = s_aWho[i].nTeam;
			s_aBots[i] = (HCLIENT)pEngine->Add(&data, sizeof(data));
			if (s_aBots[i])
				g_pLTServer->CPrint("Bot %s comes (client %d)", s_aWho[i].sName, (int)g_pLTServer->GetClientID(s_aBots[i]));
		}
		else if (s_aBots[i])
		{
			// (he has become somebody else: he comes in again as that one)
			Who who;
			WhoIs(i, &who);
			if (i >= nWanted || memcmp(&who, &s_aWho[i], sizeof(who)) != 0)
			{
				g_pLTServer->CPrint("Bot %s goes", s_aWho[i].sName);
				pEngine->Remove(s_aBots[i]);		// (and P6Bots_Gone)
			}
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
			if (pPlayer->P6BotInit(s_aWho[i].sName, s_aWho[i].sFigure))
			{
				g_pGameServerShell->SendPlayerInfoMsgToClients(LTNULL, pPlayer, LTTRUE);
				pPlayer->Respawn();
				ComesIn(i, pPlayer);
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
			ComesIn(i, pPlayer);
		}
		else if (g_pGameServerShell->P6LevelOver())
			pPlayer->P6BotStop();
		else if (pPlayer->GetState() == PS_ALIVE && !pPlayer->IsDead())
		{
			BotWish wish;
			memset(&wish, 0, sizeof(wish));
			P6BotFight_Update(i, pPlayer, wish, fTime);
			P6BotTeam_Update(i, pPlayer, wish, fTime);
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
