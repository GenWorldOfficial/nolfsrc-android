// ----------------------------------------------------------------------- //
//
// MODULE  : p6_tactical.cpp
//
// PURPOSE : Package P6 (MODERN.md), M-P6-18: tactical multiplayer, the
//           server's side.
//
//           Each player's client says how he holds himself (CP_BODY: lying,
//           sliding, diving; which way his legs go; how far he leans).  The
//           server makes him as low as that, and tells everybody, ten times
//           a second, with which way he looks up or down (MID_P6_BODIES):
//           the clients pose him by it (cshell/p5_third.cpp).
//
//           Two of the modes go by rounds.  In one everybody has one life;
//           who is dead watches.  It ends when one is left (or one team), or
//           after NetRoundTime seconds with nobody's win; then all start
//           again.  The level ends when somebody has won NetRounds of them,
//           or its time is up.
//
//           The native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"

#ifdef NOLF_NATIVE

#include "PlayerObj.h"
#include "GameServerShell.h"
#include "ServerUtilities.h"
#include "TeamMgr.h"
#include "MsgIDs.h"
#include "object/p6_tactical.h"
#include "object/p6_bots.h"
#include "p6_shape.h"

extern CGameServerShell* g_pGameServerShell;
extern CVarTrack g_NetEndTime;

namespace
{
	const float c_fEvery = 0.1f;			// seconds between two MID_P6_BODIES
	const float c_fWatch = 3.0f;			// ..until the dead begin to watch
	const float c_fOver  = 5.0f;			// ..between two rounds

	enum { R_WAITING, R_ON, R_OVER };

	int   s_nRounds, s_nTime;
	int   s_nMode;
	float s_fSent;
	int   s_eRound;
	int   s_nRound;
	float s_fSince;							// server time
	int   s_aWins[NUM_TEAMS + 1];
	bool  s_bWon;							// somebody has all he needs

	float Now() { return g_pLTServer->GetTime(); }

	void Say(const char* pText)
	{
		HMESSAGEWRITE hMessage = g_pLTServer->StartMessage(LTNULL, MID_PLAYER_MESSAGE);
		g_pLTServer->WriteToMessageString(hMessage, (char*)pText);
		g_pLTServer->EndMessage(hMessage);
	}

	int Needed()
	{
		return s_nRounds < 1 ? 1 : s_nRounds > 50 ? 50 : s_nRounds;
	}

	bool Lives(CPlayerObj* p) { return p->GetState() == PS_ALIVE && !p->IsDead(); }

	// How many sides there are, and how many of them live; and one who does.
	int Sides(int* pAlive, CPlayerObj** ppLast)
	{
		int  nAll = 0, nAlive = 0;
		bool aAll[NUM_TEAMS + 1] = { false }, aAlive[NUM_TEAMS + 1] = { false };

		*ppLast = LTNULL;
		for (CPlayerObj* p = g_pGameServerShell->GetFirstNetPlayer(); p; p = g_pGameServerShell->GetNextNetPlayer())
		{
			if (!p->HasDoneHandshake())
				continue;
			bool bLives = Lives(p);
			if (bLives)
				*ppLast = p;
			if (s_nMode == P6MODE_TAC_TEAMS)
			{
				uint32 nTeam = p->GetTeamID();
				if (nTeam >= 1 && nTeam <= NUM_TEAMS)
				{
					aAll[nTeam] = true;
					aAlive[nTeam] |= bLives;
				}
			}
			else
			{
				nAll++;
				nAlive += bLives;
			}
		}
		for (int i = 1; i <= NUM_TEAMS; i++)
		{
			nAll += aAll[i];
			nAlive += aAlive[i];
		}
		*pAlive = nAlive;
		return nAll;
	}

	void Round(int e)
	{
		s_eRound = e;
		s_fSince = Now();
	}

	// M-P6-19: bots are there at once, and would begin while the only person
	// still reads his briefing
	bool SomebodyIsThere()
	{
		if (!P6Bots_Any())
			return true;
		for (CPlayerObj* p = g_pGameServerShell->GetFirstNetPlayer(); p; p = g_pGameServerShell->GetNextNetPlayer())
			if (!P6Bots_Is(p->GetClient()) && p->P6HasCome() && (p->GetState() == PS_ALIVE || p->GetState() == PS_GHOST))
				return true;
		return false;
	}

	void EverybodyAgain()
	{
		CPlayerObj* apAll[MAX_CLIENTS];
		int         n = 0;

		// (respawning looks for players itself)
		for (CPlayerObj* p = g_pGameServerShell->GetFirstNetPlayer(); p && n < MAX_CLIENTS; p = g_pGameServerShell->GetNextNetPlayer())
			if (p->HasDoneHandshake() && p->GetClient() && p->GetState() != PS_UNKNOWN && p->P6HasCome())
				apAll[n++] = p;
		for (int i = 0; i < n; i++)
			apAll[i]->Respawn();
	}

	void UpdateRounds()
	{
		CPlayerObj* pLast;
		int         nAlive, nSides = Sides(&nAlive, &pLast);
		char        szText[128];

		switch (s_eRound)
		{
			case R_WAITING:
				if (nSides >= 2 && nAlive >= 2 && Now() - s_fSince > 2.0f && (s_nRound > 0 || SomebodyIsThere()))
				{
					if (s_nRound == 0)
					{
						EverybodyAgain();		// (who was here first has walked about)
						Say(s_nMode == P6MODE_TAC_TEAMS ? "One life each: the last team standing wins the round." :
							"One life each: the last one standing wins the round.");
					}
					sprintf(szText, "Round %d", ++s_nRound);
					Say(szText);
					Round(R_ON);
				}
				break;

			case R_ON:
			{
				bool bLate = s_nTime > 0 && Now() - s_fSince > (float)s_nTime;

				// who is dead watches
				for (CPlayerObj* p = g_pGameServerShell->GetFirstNetPlayer(); p; p = g_pGameServerShell->GetNextNetPlayer())
					if (p->GetState() == PS_DEAD && Now() - p->m_fP6Died > c_fWatch)
						p->ChangeState(PS_GHOST);

				if (nAlive >= 2 && !bLate)
					break;
				if (nAlive != 1 || !pLast)
					strcpy(szText, bLate ? "Time is up: nobody wins the round." : "Nobody is left: nobody wins the round.");
				else if (s_nMode == P6MODE_TAC_TEAMS)
				{
					int    nTeam = (int)pLast->GetTeamID();
					CTeam* pTeam = g_pGameServerShell->GetTeamMgr()->GetTeam(nTeam);
					if (pTeam)
						pTeam->AddScore(1);
					s_bWon |= ++s_aWins[nTeam] >= Needed();
					sprintf(szText, "%s wins the round. H.A.R.M. %d, UNITY %d.", nTeam == TEAM_1 ? "UNITY" : "H.A.R.M.",
						s_aWins[TEAM_2], s_aWins[TEAM_1]);
				}
				else
				{
					s_bWon |= ++pLast->m_nP6Wins >= Needed();
					sprintf(szText, "%.32s wins the round: %d of %d.", pLast->GetNetName(), pLast->m_nP6Wins, Needed());
				}
				Say(szText);
				Round(R_OVER);
				break;
			}

			case R_OVER:
				if (!s_bWon && Now() - s_fSince > c_fOver)
				{
					EverybodyAgain();
					s_eRound = R_WAITING;
					s_fSince = Now() - 1.5f;
				}
				break;
		}
	}

	void SendBodies()
	{
		CPlayerObj* apAll[MAX_CLIENTS];
		int         n = 0;

		for (CPlayerObj* p = g_pGameServerShell->GetFirstNetPlayer(); p && n < 32; p = g_pGameServerShell->GetNextNetPlayer())
			if (Lives(p))
				apAll[n++] = p;

		HMESSAGEWRITE hMessage = g_pLTServer->StartMessage(LTNULL, MID_P6_BODIES);
		g_pLTServer->WriteToMessageByte(hMessage, (uint8)n);
		for (int i = 0; i < n; i++)
		{
			bool bHands = Now() - apAll[i]->m_fP6Hands < 1.0f;		// M-P6-21
			g_pLTServer->WriteToMessageObject(hMessage, apAll[i]->m_hObject);
			g_pLTServer->WriteToMessageByte(hMessage, (uint8)(apAll[i]->m_nP6Body | (Now() - apAll[i]->m_fP6Kick < 0.35f ? P6BODY_KICK : 0) |
				(bHands ? P6BODY_HANDS : 0)));
			g_pLTServer->WriteToMessageByte(hMessage, (uint8)apAll[i]->m_nP6Lean);
			g_pLTServer->WriteToMessageByte(hMessage, (uint8)apAll[i]->m_nP6Pitch);
			g_pLTServer->WriteToMessageByte(hMessage, apAll[i]->m_nP6Head);
			for (int k = 0; bHands && k < P6HANDS_BYTES; k++)
				g_pLTServer->WriteToMessageByte(hMessage, apAll[i]->m_aP6Hands[k]);
		}
		// (the client counts for itself, but knows no rounds)
		g_pLTServer->WriteToMessageByte(hMessage, (uint8)s_aWins[TEAM_1]);
		g_pLTServer->WriteToMessageByte(hMessage, (uint8)s_aWins[TEAM_2]);
		g_pLTServer->EndMessage2(hMessage, 0);		// (the next one makes up for one that is lost)
	}
}

int  P6Tac_Mode()   { return s_nMode; }
bool P6Tac_On()	    { return g_pGameServerShell && g_pGameServerShell->GetGameType() != SINGLE && P6Mode_Tactical(s_nMode); }
bool P6Tac_Rounds() { return P6Tac_On() && P6Mode_Rounds(s_nMode); }

// 40 % of its time has gone, but no less than 20 seconds and no more than 90
bool P6Tac_RoundIsLong()
{
	float f = s_nTime > 0 ? s_nTime * 0.4f : 90.0f;
	return P6Tac_Rounds() && s_eRound == R_ON && Now() - s_fSince > (f < 20.0f ? 20.0f : f > 90.0f ? 90.0f : f);
}

void P6Tac_Level(int nMode, int nRounds, int nRoundTime)
{
	s_nMode = nMode;
	s_nRounds = nRounds;
	s_nTime = nRoundTime;
	s_fSent = 0.0f;
	s_nRound = 0;
	s_bWon = false;
	memset(s_aWins, 0, sizeof(s_aWins));
	s_eRound = R_WAITING;
	s_fSince = 0.0f;
}

// What a client says of himself.
bool P6Tac_Body(CPlayerObj* pPlayer, uint8 nFlags, int8 nLean, uint8 nHead)
{
	if (!pPlayer || !P6Tac_On())
		return false;
	pPlayer->m_nP6Body = nFlags & 31;
	pPlayer->m_nP6Lean = nLean < -100 ? -100 : nLean > 100 ? 100 : nLean;
	pPlayer->m_nP6Head = nHead;
	return true;
}

void P6Tac_Update()
{
	if (!P6Tac_On())
		return;
	if (P6Tac_Rounds())
		UpdateRounds();
	if (Now() < s_fSent || Now() - s_fSent >= c_fEvery)
	{
		s_fSent = Now();
		SendBodies();
	}
}

bool P6Tac_MayRespawn(CPlayerObj* pPlayer)
{
	return !P6Tac_Rounds() || s_eRound == R_WAITING;
}

// The original looks for the nodes of the model, which on the server are those
// of somebody who stands or ducks, however he holds himself.
CPlayerObj* P6Tac_Shot(HOBJECT hBy, const LTVector& vFrom, const LTVector& vTo, HOBJECT* pNot, int nNot, float fMore, LTVector* pAt, int* pPart)
{
	CPlayerObj* pHit = LTNULL;
	LTVector    vDir = vTo - vFrom;
	float       fLen = vDir.Mag();

	if (fLen < 0.01f)
		return LTNULL;
	vDir *= 1.0f / fLen;
	for (CPlayerObj* p = g_pGameServerShell->GetFirstNetPlayer(); p; p = g_pGameServerShell->GetNextNetPlayer())
	{
		int  nPart, i;
		bool bNot = p->m_hObject == hBy || !Lives(p);

		for (i = 0; i < nNot; i++)
			bNot |= p->m_hObject == pNot[i];
		if (bNot)
			continue;

		P6Shape    s;
		LTVector   vDims, vUp, vRight, vForward;
		LTRotation rRot;
		g_pLTServer->GetObjectPos(p->m_hObject, &s.vPos);
		g_pLTServer->GetObjectDims(p->m_hObject, &vDims);
		g_pLTServer->GetObjectRotation(p->m_hObject, &rRot);
		g_pLTServer->GetRotationVectors(&rRot, &vUp, &vRight, &vForward);
		s.fYaw    = (float)atan2(vForward.x, vForward.z);
		s.fPitch  = p->m_nP6Pitch * 0.1f;
		s.fLean   = p->m_nP6Lean * 0.01f;
		s.nStance = P6BODY_STANCE(p->m_nP6Body);
		s.fHead   = p->m_nP6Head * (MATH_CIRCLE / 256.0f);
		s.bDucks  = vDims.y < 45.0f;

		float f = P6Shape_Meets(s, vFrom, vDir, fLen, fMore, &nPart);
		if (f >= 0.0f)
		{
			pHit = p;
			fLen = f;
			*pPart = nPart;
		}
	}
	*pAt = vFrom + vDir * fLen;
	return pHit;
}

const char* P6Tac_Node(int nPart, int nTry)
{
	static const char* const aNames[P6PART_COUNT][2] =
	{
		{ "Head_node", "Neck_node" }, { "Torso_u_node", "Torso_node" }, { "Torso_node", "_zN_LowerBody" },
		{ "Left_legl_node", "Left_legu_node" }, { "Right_legl_node", "Right_legu_node" }, { "Right_arml_node", "Right_armu_node" }
	};
	return nPart >= 0 && nPart < P6PART_COUNT && nTry >= 0 && nTry < 2 ? aNames[nPart][nTry] : LTNULL;
}

bool P6Tac_LevelOver(bool* pTime)
{
	*pTime = false;
	if (s_bWon && s_eRound == R_OVER && Now() - s_fSince > c_fOver)
		return true;
	// (not in the middle of one)
	if (s_eRound != R_ON && Now() >= g_NetEndTime.GetFloat() * 60.0f)
		return *pTime = true;
	return false;
}

#endif // NOLF_NATIVE
