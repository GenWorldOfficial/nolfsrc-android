// ----------------------------------------------------------------------- //
//
// MODULE  : p6_tactical.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-18: tactical multiplayer, the
//           client's side.  Third person for everybody, with what single
//           player has: prone, slide, dive, leaning and the kick.
//
//           The player's client sends how he holds himself (CP_BODY) when it
//           changes.  The dead of a round look on, at one who lives; Fire
//           goes to the next.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "ClientUtilities.h"
#include "MsgIDs.h"
#include "cshell/p5_third.h"
#include "cshell/p5_stance.h"
#include "cshell/p6_tactical.h"
#include "cshell/p8_vr.h"

extern CGameClientShell* g_pGameClientShell;

namespace
{
	int      s_nMode;
	uint8    s_nSent;
	int8     s_nLean;
	uint8    s_nHead;
	float    s_fSince;
	int      s_nWatched;			// which of those who live
	LTVector s_vAt;
	bool     s_bAt;
	int      s_aWins[2];

	int Between(int n, int nLow, int nHigh) { return n < nLow ? nLow : n > nHigh ? nHigh : n; }
}

void P6Tac_SetMode(int nMode)
{
	s_nMode = nMode;
	s_nSent = 0;
	s_nLean = 0;
	s_bAt = false;
	s_aWins[0] = s_aWins[1] = 0;
}

bool P6Tac_On()
{
	return g_pGameClientShell && g_pGameClientShell->GetGameType() != SINGLE && P6Mode_Tactical(s_nMode);
}

bool P6Tac_TeamRounds() { return P6Tac_On() && s_nMode == P6MODE_TAC_TEAMS; }

void P6Tac_Wins(int nTeam1, int nTeam2)
{
	if (!P6Tac_TeamRounds() || (nTeam1 == s_aWins[0] && nTeam2 == s_aWins[1]))
		return;
	s_aWins[0] = nTeam1;
	s_aWins[1] = nTeam2;
	g_pInterfaceMgr->GetClientInfoMgr()->SetScores(nTeam1, nTeam2);
	g_pInterfaceMgr->GetClientInfoMgr()->UpdateFragDisplay();
}

bool P6Tac_Moves()
{
	return g_pGameClientShell && (g_pGameClientShell->GetGameType() == SINGLE ||
		(P6Mode_Tactical(s_nMode) && g_pGameClientShell->GetPlayerState() == PS_ALIVE));
}

// M-P8-36: a game for headsets has [VR] before its name (P6Tac_Hosted), which
// every client is told. Not known yet: as it is there
bool P6Tac_Outside()
{
	if (!P8VR_On() || !P6Tac_On() || GetConsoleInt("VRTacticalThird", 1) == 0)
		return false;
	const char* pName = g_pGameClientShell->GetServerName();
	return pName && pName[0] && strncmp(pName, "[VR]", 4) != 0;
}

bool P6Tac_Watches() { return P6Tac_On() && g_pGameClientShell->GetPlayerState() == PS_GHOST; }
void P6Tac_NextOne() { s_nWatched++; }

void P6Tac_Send(int nWay, bool bRun, float fLean, float fHead, float fTime)
{
	uint8 n = (uint8)((int)P5Stance_Is() | (nWay & 3) << 2 | (bRun ? P6BODY_RUN : 0));
	int8  nLean = (int8)(fLean * 100.0f);
	int   nMoved = nLean > s_nLean ? nLean - s_nLean : s_nLean - nLean;
	uint8 nHead = P6BODY_STANCE(n) ? (uint8)(int)floor(fHead * (256.0f / MATH_CIRCLE) + 0.5f) : s_nHead;

	s_fSince += fTime;
	if (n == s_nSent && nHead == s_nHead && (nMoved == 0 || (nMoved < 12 && nLean != 0 && nLean != 100 && nLean != -100)))
		return;
	if (P6BODY_STANCE(n) == P6BODY_STANCE(s_nSent) && s_fSince < 0.06f)
		return;

	HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
	g_pLTClient->WriteToMessageByte(hMessage, CP_BODY);
	g_pLTClient->WriteToMessageByte(hMessage, n);
	g_pLTClient->WriteToMessageByte(hMessage, (uint8)nLean);
	g_pLTClient->WriteToMessageByte(hMessage, nHead);
	g_pLTClient->EndMessage(hMessage);
	s_nSent = n;
	s_nLean = nLean;
	s_nHead = nHead;
	s_fSince = 0.0f;
}

// M-P6-21: a headset's player: where his hands are in the world, and which way
// what is in the right one points
void P6Tac_Hands(const LTVector& vRight, const LTVector& vLeft, const LTVector& vWay)
{
	static float s_fSent;
	float    fNow = g_pLTClient->GetTime(), fYaw = g_pGameClientShell->GetYaw(), c = (float)cos(fYaw), s = (float)sin(fYaw);
	HOBJECT  hBody = g_pGameClientShell->GetMoveMgr()->GetObject();
	LTVector vPos;

	if (!P6Tac_On() || !hBody || (fNow >= s_fSent && fNow - s_fSent < 0.07f))
		return;
	s_fSent = fNow;
	g_pLTClient->GetObjectPos(hBody, &vPos);
	int a[P6HANDS_BYTES];
	for (int i = 0; i < 2; i++)
	{
		LTVector v = (i ? vLeft : vRight) - vPos;
		a[i * 3] = (int)((v.x * c - v.z * s) * c_fP6Hand);
		a[i * 3 + 1] = (int)(v.y * c_fP6Hand);
		a[i * 3 + 2] = (int)((v.x * s + v.z * c) * c_fP6Hand);
	}
	float x = vWay.x * c - vWay.z * s, z = vWay.x * s + vWay.z * c, y = vWay.y > 1.0f ? 1.0f : vWay.y < -1.0f ? -1.0f : vWay.y;
	a[6] = (int)(atan2(x, z) * 127.0f / MATH_PI);
	a[7] = (int)(asin(y) * 127.0f / MATH_HALFPI);

	HMESSAGEWRITE hMessage = g_pLTClient->StartMessage(MID_PLAYER_CLIENTMSG);
	g_pLTClient->WriteToMessageByte(hMessage, CP_VRHANDS);
	for (int i = 0; i < P6HANDS_BYTES; i++)
		g_pLTClient->WriteToMessageByte(hMessage, (uint8)(int8)Between(a[i], -127, 127));
	g_pLTClient->EndMessage2(hMessage, 0);		// (the next one makes up for one that is lost)
}

void P6Tac_Watch(HLOCALOBJ hCamera)
{
	LTVector   vAt, vUp, vRight, vForward;
	LTRotation rRot;

	if (!hCamera || !P5Others_Where(s_nWatched, vAt))
		return;

	// (after him evenly, and at once to another one)
	float fTime = g_pGameClientShell->GetFrameTime();
	vAt.y += 34.0f;
	LTVector vWay = vAt - s_vAt;
	if (!s_bAt || vWay.Mag() > 160.0f)
		s_vAt = vAt;
	else
		s_vAt = s_vAt + vWay * (1.0f - (float)exp(-12.0f * fTime));
	s_bAt = true;

	g_pLTClient->SetupEuler(&rRot, g_pGameClientShell->GetPitch(), g_pGameClientShell->GetYaw(), 0.0f);
	g_pLTClient->GetRotationVectors(&rRot, &vUp, &vRight, &vForward);

	ClientIntersectQuery query;
	ClientIntersectInfo  info;
	LTVector vPos = s_vAt - vForward * 120.0f;
	query.m_From  = s_vAt;
	query.m_To    = vPos;
	query.m_Flags = IGNORE_NONSOLID;
	if (g_pLTClient->IntersectSegment(&query, &info))
		vPos = info.m_Point + vForward * 6.0f;
	g_pLTClient->SetObjectPos(hCamera, &vPos);
	g_pLTClient->SetObjectRotation(hCamera, &rRot);
}

// Two lists there are, of the levels for each of the original's kinds. The
// playlist takes from both, and changes the kind each time.
void P6Tac_Hosted(int nChoice, NetGame* pGame)
{
	static const char* const s_aDM[] = { "001ThePad_DM", "002Rebar_DM", "003ChillKill_DM", "004Lotsabrick_DM" };
	static const char* const s_aAM[] = { "01Constructionsite_AM", "02Blizzard_AM", "03Marrakech_AM", "04CityInRuins_AM", "05Beaujolais_AM", "06Storm_AM" };
	static const int s_aKinds[] = { P6MODE_TAC_DM, P6MODE_TAC_HVU, P6MODE_TAC_LAST, P6MODE_TAC_TEAMS };
	int i;
	const bool bVR = P6Mode_VR(nChoice);		// M-P6-21

	nChoice = P6Mode_Plays(nChoice);
	pGame->m_byType = (uint8)P6Mode_Type(nChoice);
	pGame->m_nP6Rounds = (uint8)Between(GetConsoleInt("NetRounds", 5), 1, 50);
	pGame->m_nP6RoundTime = (uint16)Between(GetConsoleInt("NetRoundTime", 180), 0, 6000);
	if (nChoice != P6MODE_TAC_ALL)
	{
		for (i = 0; i < pGame->m_byNumLevels; i++)
			pGame->m_aP6Modes[i] = (uint8)nChoice;
	}
	else
	{
		int nDM = GetConsoleInt("NetNumLevels", 0), nAM = GetConsoleInt("NetCANumLevels", 0);
		int nMost = 2 * (nDM > 0 ? nDM : 4), nMostAM = 2 * (nAM > 0 ? nAM : 6), nD = 0, nA = 0;
		if (nMostAM > nMost)
			nMost = nMostAM;
		nMost *= 2;
		if (nMost > 24)
			nMost = 24;
		for (i = 0; i < nMost; i++)
		{
			char szLabel[32], *pLevel = pGame->m_sLevels[i];
			bool bTeams = P6Mode_Type(s_aKinds[i & 3]) == COOPERATIVE_ASSAULT;

			pLevel[0] = '\0';
			if (bTeams ? nAM > 0 : nDM > 0)
			{
				sprintf(szLabel, bTeams ? "NetCALevel%d" : "NetLevel%d", bTeams ? nA % nAM : nD % nDM);
				GetConsoleString(szLabel, pLevel, "");
			}
			if (!pLevel[0])
				sprintf(pLevel, "Worlds\\Multi\\%s\\%s", bTeams ? "AssaultMap" : "DeathMatch", bTeams ? s_aAM[nA % 6] : s_aDM[nD % 4]);
			if (bTeams) nA++; else nD++;
			pGame->m_aP6Modes[i] = (uint8)s_aKinds[i & 3];
		}
		pGame->m_byNumLevels = (uint8)nMost;
		pGame->m_byType = (uint8)P6Mode_Type(pGame->m_aP6Modes[0]);
	}

	// so that it shows in a list of servers
	if (bVR)
	{
		char szName[MAX_SESSION_NAME + 8];
		if (strncmp(pGame->m_sSession, "[VR]", 4))
		{
			sprintf(szName, "[VR] %.*s", MAX_SESSION_NAME - 6, pGame->m_sSession);
			strcpy(pGame->m_sSession, szName);
		}
	}
	else if (P6Mode_Tactical(nChoice) && strncmp(pGame->m_sSession, "[TAC]", 5))
	{
		char szName[MAX_SESSION_NAME + 8];
		sprintf(szName, "[TAC] %.*s", MAX_SESSION_NAME - 7, pGame->m_sSession);
		strcpy(pGame->m_sSession, szName);
	}
}

#endif // NOLF_NATIVE
