// ----------------------------------------------------------------------- //
//
// MODULE  : p5_ragdoll.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-22: ragdolls.
//
//           A body that has just been made leaves its death animation at the
//           pose it starts from.  Fourteen points of its skeleton (hips,
//           waist, shoulders, neck, head, elbows, hands, knees, feet) fall
//           from there, pushed by what killed it, kept at their distances
//           (the bones) and within what joints allow, and stopped by the
//           world.  The engine asks for each node's matrix as it poses the
//           model (ModelNodeControl); the bones' nodes get theirs from the
//           points, the rest (fingers, jaw) follow as ever.
//
//           The server says what the push was and hears where the body is
//           (native/plat's plat_Ragdoll*), so that it can be found and
//           searched there.  A body from a saved game lies as the death
//           animation leaves it.
//
//           M-P5-33: what kills him takes him apart.  A limb that is hit comes
//           off where it was hit and flies on its own, a head loses pieces or
//           bursts, a trunk is torn; so does what lies there and is shot at.
//           The renderer cuts the model (render/mr_gibs.h) by what it is told
//           through src/modern/gibs.h.
//
//           M-P8-04: in a headset hands take hold of it and throw it
//           (p8_fist.cpp).
//
//           M-P5-43: who is kicked over is one too, for as long as he lies
//           there: then he gets up out of it, as he lies, into the animation
//           for that.  And whoever becomes one does so as he was last seen,
//           moving as he did (P5Ragdoll_Seen): what a pose has that a ragdoll
//           may not, knees together, a foot in the floor, gives way by and by
//           instead of throwing him about.
//
//           The native port only (NOLF_NATIVE), and single player.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_ragdoll.h"
#include "cshell/p5_bullettime.h"
#include "cshell/p5_blood.h"
#include "cshell/p8_fist.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "SFXMsgIds.h"
#include "VarTrack.h"
#include "CMoveMgr.h"
#include "SFXMgr.h"
#include "ClientSoundMgr.h"
#include "SurfaceMgr.h"
#include "SurfaceFunctions.h"
#include "cshell/p2_bighead.h"
#include "gibs.h"

extern CGameClientShell*	g_pGameClientShell;

// native/plat/nolfplat_system.cpp
extern "C" int  plat_RagdollTake(const float* pPos, float* pPush, char* pNode, int nNode, int bRest);			// its number, or 0
extern "C" void plat_RagdollParts(int nDoll, const float* pParts, int nParts);
extern "C" int  plat_RagdollLies(int nDoll, float* pLies, int bAsk);
extern "C" void plat_RagdollMoved(int nDoll, const float* pPos, int bDone);

namespace
{
	VarTrack	s_vtRagdolls;
	VarTrack	s_vtForce;
	VarTrack	s_vtHeard, s_vtBruises;	// M-P8-38
	VarTrack	s_vtKick;				// M-P5-49
	VarTrack	s_vtWeight;
	VarTrack	s_vtMuscles;
	VarTrack	s_vtLegs;
	VarTrack	s_vtSpine;
	VarTrack	s_vtGibs;
	VarTrack	s_vtCatch;				// M-P5-41

	CP5Ragdoll*	s_pFirst;				// all there are
	const LTVector* s_pNetPush;			// M-P5-46: what the server told of the one that begins
	const char*	s_pNetNode;
	LTVector	s_vFeet, s_vFeetSpeed;	// the player's

	const float c_fGravity	= 1300.0f;
	const float c_fRadius	= 4.5f;
	const float c_fMaxSpeed	= 1400.0f;
	const float c_fAge		= 9.0f;		// seconds, at most
	const float c_fSettles	= 0.45f;	// M-P5-43: until a pose is all that a ragdoll's has to be
	const float c_fRises	= 0.5f;		// and until he is in the animation again

	enum
	{
		P_HIPL, P_HIPR, P_WAIST, P_SHL, P_SHR, P_NECK, P_HEAD, P_ELL, P_ELR, P_HANDL, P_HANDR,
		P_KNEEL, P_KNEER, P_FOOTL, P_FOOTR, NUM_P
	};

	enum
	{
		N_PELVIS, N_LEGPL, N_LEGPR, N_CHEST, N_CLAVL, N_CLAVR, N_NECK, N_HEAD,
		N_ARMUL, N_ARMLL, N_ARMUR, N_ARMLR, N_LEGUL, N_LEGLL, N_LEGUR, N_LEGLR, N_HANDL, N_HANDR, N_FOOTL, N_FOOTR, NUM_N
	};

	const char* const s_aNodes[NUM_N] =
	{
		"Torso_node", "Left_legu_pelvis_node", "Right_legu_pelvis_node", "Torso_u_node",
		"Left_armu_shoulder_node", "Right_armu_shoulder_node", "Neck_node", "Head_node",
		"Left_armu_node", "Left_arml_node", "Right_armu_node", "Right_arml_node",
		"Left_legu_node", "Left_legl_node", "Right_legu_node", "Right_legl_node",
		"Left_arml_hand_node", "Right_arml_hand_node", "Left_legl_foot_node", "Right_legl_foot_node"
	};

	const int c_nTrunk = P_NECK + 1;		// the first points are the trunk's

	// the node each point is
	const int s_aPointNode[NUM_P] =
	{
		N_LEGUL, N_LEGUR, N_CHEST, N_ARMUL, N_ARMUR, N_NECK, N_HEAD, N_ARMLL, N_ARMLR, N_HANDL, N_HANDR,
		N_LEGLL, N_LEGLR, N_FOOTL, N_FOOTR
	};

	// what each point weighs, the other way round: the trunk leads, the limbs follow
	const float s_aLight[NUM_P] = { 0.5f, 0.5f, 0.45f, 0.5f, 0.5f, 0.5f, 0.8f, 1.1f, 1.1f, 1.4f, 1.4f, 0.8f, 0.8f, 1.1f, 1.1f };

	// M-P5-49: how fast a kick in the stomach sends each point back and up, and
	// what folds him over it at first
	const struct { float fBack, fUp, fFold; } s_aGut[NUM_P] =
	{
		{ 245, 140, 200 }, { 245, 140, 200 }, { 275, 150, 500 }, { 225, 135, 0 }, { 225, 135, 0 }, { 215, 130, -100 }, { 165, 120, -400 },
		{ 160, 110, -200 }, { 160, 110, -200 }, { 100, 100, -400 }, { 100, 100, -400 },
		{ 180, 125, 0 }, { 180, 125, 0 }, { 110, 110, -300 }, { 110, 110, -300 }
	};

	// the parts of a body a bullet meets, and the node each is
	const struct { int a, b, nNode; float fRadius; } s_aParts[] =
	{
		{ P_NECK, P_HEAD, N_HEAD, 6.5f }, { P_WAIST, P_NECK, N_CHEST, 9.5f }, { P_SHL, P_SHR, N_CHEST, 7.0f },
		{ P_HIPL, P_WAIST, N_PELVIS, 7.5f }, { P_HIPR, P_WAIST, N_PELVIS, 7.5f },
		{ P_SHL, P_ELL, N_ARMUL, 4.0f }, { P_ELL, P_HANDL, N_ARMLL, 4.0f }, { P_SHR, P_ELR, N_ARMUR, 4.0f }, { P_ELR, P_HANDR, N_ARMLR, 4.0f },
		{ P_HIPL, P_KNEEL, N_LEGUL, 5.5f }, { P_KNEEL, P_FOOTL, N_LEGLL, 4.5f }, { P_HIPR, P_KNEER, N_LEGUR, 5.5f }, { P_KNEER, P_FOOTR, N_LEGLR, 4.5f }
	};
	const int c_nParts = sizeof(s_aParts) / sizeof(s_aParts[0]);

	// M-P5-33: what can come off, at which node; the points from the joint on
	// (the last is -1 where there are but two), what is left of it hangs at
	// the first; and the nodes that go with it, by the bone they are on
	enum { C_ARML, C_FOREL, C_ARMR, C_FORER, C_LEGL, C_SHINL, C_LEGR, C_SHINR, C_HEAD, NUM_C };
	const struct { int nNode, aPoints[3], aNodes[3], aBone[3], nBody; } s_aCuts[NUM_C] =
	{
		{ N_ARMUL, { P_SHL, P_ELL, P_HANDL },	{ N_ARMUL, N_ARMLL, N_HANDL },	{ 0, 1, 1 }, N_CLAVL },
		{ N_ARMLL, { P_ELL, P_HANDL, -1 },		{ N_ARMLL, N_HANDL, -1 },		{ 0, 0, 0 }, N_ARMUL },
		{ N_ARMUR, { P_SHR, P_ELR, P_HANDR },	{ N_ARMUR, N_ARMLR, N_HANDR },	{ 0, 1, 1 }, N_CLAVR },
		{ N_ARMLR, { P_ELR, P_HANDR, -1 },		{ N_ARMLR, N_HANDR, -1 },		{ 0, 0, 0 }, N_ARMUR },
		{ N_LEGUL, { P_HIPL, P_KNEEL, P_FOOTL },{ N_LEGUL, N_LEGLL, N_FOOTL },	{ 0, 1, 1 }, N_LEGPL },
		{ N_LEGLL, { P_KNEEL, P_FOOTL, -1 },	{ N_LEGLL, N_FOOTL, -1 },		{ 0, 0, 0 }, N_LEGUL },
		{ N_LEGUR, { P_HIPR, P_KNEER, P_FOOTR },{ N_LEGUR, N_LEGLR, N_FOOTR },	{ 0, 1, 1 }, N_LEGPR },
		{ N_LEGLR, { P_KNEER, P_FOOTR, -1 },	{ N_LEGLR, N_FOOTR, -1 },		{ 0, 0, 0 }, N_LEGUR },
		{ N_HEAD,  { P_NECK, P_HEAD, -1 },		{ N_HEAD, -1, -1 },				{ 0, 0, 0 }, N_NECK }
	};

	struct Mat3
	{
		LTVector x, y, z;		// columns

		LTVector Mul(const LTVector& v) const { return x * v.x + y * v.y + z * v.z; }
		Mat3 Mul(const Mat3& m) const { Mat3 r; r.x = Mul(m.x); r.y = Mul(m.y); r.z = Mul(m.z); return r; }
		Mat3 Transposed() const
		{
			Mat3 r;
			r.x = LTVector(x.x, y.x, z.x); r.y = LTVector(x.y, y.y, z.y); r.z = LTVector(x.z, y.z, z.z);
			return r;
		}
	};

	bool Net() { return g_pGameClientShell->GetGameType() != SINGLE; }

	float Dot(const LTVector& a, const LTVector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	LTVector Cross(const LTVector& a, const LTVector& b)
	{
		return LTVector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
	}
	float Len(const LTVector& a) { return (float)sqrt(Dot(a, a)); }
	LTVector Unit(const LTVector& a, const LTVector& vElse)
	{
		float f = Len(a);
		return f > 0.0001f ? a * (1.0f / f) : vElse;
	}

	// right (roughly) and up (exactly)
	Mat3 Frame(const LTVector& vRight, const LTVector& vUp)
	{
		Mat3 m;
		m.y = Unit(vUp, LTVector(0, 1, 0));
		m.x = Unit(vRight - m.y * Dot(vRight, m.y), LTVector(1, 0, 0));
		m.z = Cross(m.x, m.y);
		return m;
	}

	// the least turn that takes the unit vector a to b
	Mat3 Align(const LTVector& a, const LTVector& b)
	{
		Mat3  m;
		float c = Dot(a, b);
		LTVector v = Cross(a, b);

		if (c < -0.9999f)
		{
			v = Unit(Cross(a, fabs(a.x) < 0.8f ? LTVector(1, 0, 0) : LTVector(0, 1, 0)), LTVector(0, 0, 1));
			m.x = v * (2 * v.x) - LTVector(1, 0, 0);
			m.y = v * (2 * v.y) - LTVector(0, 1, 0);
			m.z = v * (2 * v.z) - LTVector(0, 0, 1);
			return m;
		}

		float k = 1.0f / (1.0f + c);
		m.x = LTVector(v.x * v.x * k + c, v.x * v.y * k + v.z, v.x * v.z * k - v.y);
		m.y = LTVector(v.y * v.x * k - v.z, v.y * v.y * k + c, v.y * v.z * k + v.x);
		m.z = LTVector(v.z * v.x * k + v.y, v.z * v.y * k - v.x, v.z * v.z * k + c);
		return m;
	}

	LTBOOL WorldOnly(HOBJECT hObj, void*)
	{
		uint32 nType = g_pLTClient->GetObjectType(hObj);
		return nType != OT_MODEL && nType != OT_CONTAINER && nType != OT_SPRITE;
	}

	bool Ray(const LTVector& vFrom, const LTVector& vTo, LTVector* pNormal, LTVector* pPoint)
	{
		ClientIntersectQuery query;
		ClientIntersectInfo  info;

		query.m_From     = vFrom;
		query.m_To       = vTo;
		query.m_Flags    = INTERSECT_OBJECTS | IGNORE_NONSOLID;
		query.m_FilterFn = WorldOnly;

		if (!g_pLTClient->IntersectSegment(&query, &info))
			return false;

		*pNormal = info.m_Plane.m_Normal;
		*pPoint = info.m_Point;
		if (Dot(*pNormal, vTo - vFrom) > 0)
			*pNormal = *pNormal * -1.0f;
		return true;
	}
}

// M-P8-38: how bodies sound
static void BodyHeard(const char* pName, const LTVector& vAt, float fRadius, float fVolume, float fPitch)
{
	LTVector v = vAt;
	fVolume *= s_vtHeard.IsInitted() ? s_vtHeard.GetFloat() : 1.0f;
	if (fVolume < 3.0f || !pName || !pName[0])
		return;
	g_pClientSoundMgr->PlaySoundFromPos(v, (char*)pName, fRadius, SOUNDPRIORITY_MISC_MEDIUM, PLAYSOUND_CTRL_PITCH,
		(uint8)(fVolume > 100.0f ? 100.0f : fVolume), fPitch);
}

static void MarksGo(HOBJECT hFrom, HOBJECT hTo);	// M-P8-37: hTo: LTNULL: they are no more

class CP5Ragdoll
{
public:
	void Joints(LTVector* pPos, Mat3* pRot, int* pIs) const
	{
		for (int i = 0; i < NUM_N; i++)
			pPos[i] = m_aNodePos[i], pRot[i] = m_aNodeRot[i], pIs[i] = m_aNodeIs[i];
	}
	HOBJECT Body() const { return m_hBody; }
	bool Start(HOBJECT hBody, int nBodyState, bool bRest, int nDown = 0, const LTVector* pPush = LTNULL);	// nDown: he lives
	bool Lives() const { return m_bLives; }
	bool Of(HOBJECT hObj) const { return m_hBody == hObj; }
	void Brings();
	void Rise() { if (m_fRise < 0.0f) m_fRise = 0.0f; }
	bool Rises(float fTime) { if (m_fRise >= 0.0f) m_fRise += fTime / c_fRises; return m_fRise < 1.0f; }
	bool IsRising() const { return m_fRise >= 0.0f; }
	void Tether(float fTime);
	void Look(LTVector* pPos, Mat3* pRot, LTVector* pVel) const;	// all of its nodes, all of its points' speeds
	void Blast(const LTVector& vAt, float fRadius);
	float Foot(const LTVector& vFrom, const LTVector& vDir);
	void Boot(const LTVector& vFrom, const LTVector& vDir);
	void Kick(float fTime);
	bool Awake() const { return !m_bDone; }
		float Reach(const LTVector& vFrom, const LTVector& vTo, int* pPart, float* pAlong) const;
	void Punch(const LTVector& vAt, const LTVector& vDir, float fHow);
	void Tug(int nPart, float t, const LTVector& vBy, float fTime);
	void Held();
	void Thrown(const LTVector& vVel, float fHow);
	bool Has(int nPart) const { return Whole(s_aParts[nPart].a) && Whole(s_aParts[nPart].b); }
	LTVector Point(int nPart, float t) const { return m_aPos[s_aParts[nPart].a] * (1.0f - t) + m_aPos[s_aParts[nPart].b] * t; }
	void Update(float fTime);
	void Shot(const LTVector& vFrom, const LTVector& vDir, float fRange, float fDamage, bool bLight);
	CP5Ragdoll* m_pNext;
	void End() { if (!m_bLives) MarksGo(m_hBody, LTNULL); plat_GibsSet((unsigned)(uintptr_t)m_hBody, LTNULL); g_pLTClient->ModelNodeControl(m_hBody, LTNULL, LTNULL); plat_RagdollMoved(m_nDoll, &m_aPos[P_WAIST].x, 1); }

private:
	struct Bone { short a, b; float fMin, fMax, fWas; };	// fWas: in the pose it started from

	static void NodeFn(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat, void* pUser)
	{
		((CP5Ragdoll*)pUser)->Node(hObj, hNode, pMat);
	}

	void Node(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat);
	float Ease() const { float f = m_fSince / c_fSettles; return f >= 1.0f ? 1.0f : f * f * (3.0f - 2.0f * f); }
	float Rad(int i) const { return m_aRad[i] + (c_fRadius - m_aRad[i]) * Ease(); }
	void Tame(float fTime);
	void Add(int a, int b, float fMin, float fMax)
	{
		Bone& bone = m_aBones[m_nBones++];
		bone.a = a; bone.b = b; bone.fMin = fMin; bone.fMax = fMax; bone.fWas = Dist(a, b);
	}
	float Dist(int a, int b) const { return Len(m_aPos0[a] - m_aPos0[b]); }	// a bone's length
	void Rigid(int a, int b) { float f = Dist(a, b); Add(a, b, f, f); }
	void Step(float fTime);
	void Solve();
	void Hang();
	bool IsHeld() const;
	void Knee(int nHip, int nKnee, int nFoot, const LTVector& vRight);
	void Collide(int i, const LTVector& vWas);
	void Rub(int i, const LTVector& vWas, const LTVector& vNormal, float fDepth);
	void Untangle(int i);
	void Pose();
	void Hit(int nNode, const LTVector& vAt, const LTVector& vPush, bool bFirst);
	void Muscles(float fTime);
	void Catch(float fTime);
	bool Handhold(int nSide, const LTVector& vGoing, LTVector* pAt, LTVector* pOut, bool* pLedge) const;
	void Reach(int nHand, const LTVector& vTo, float fHow, float fFast, float fTime);
	void LetGo() { m_aHold[0].eIs = m_aHold[1].eIs = H_SPENT; }
	void Wound(int nNode, const LTVector& vAt, const LTVector& vOut, bool bStump = false);
	void Bleed(float fTime);
	void Feet(float fTime);
	void Stiffen(float fTime);
	bool Motion(int nPoints, LTVector* pMid, LTVector* pVel, LTVector* pTurn) const;
	void Spine();
	bool Limit(const Mat3& p, const Mat3& c, float fMore, Mat3* pTo) const;
	void HoldTrunk(float fTime);
	bool Pelvis(LTVector* pRight, LTVector* pUp, LTVector* pFront) const;
	void HoldLegs(float fTime);
	void Wake(float fLoose);
	void Tell(int bDone);
	void LimitLegs();
	bool Floor(const LTVector& vAt, float* pY);
	LTVector Middle(const LTVector* p) const { return (p[P_HIPL] + p[P_HIPR]) * 0.5f; }

	HOBJECT		m_hBody;
	int			m_nDoll;
	LTVector	m_aPos[NUM_P], m_aVel[NUM_P];
	bool		m_aGround[NUM_P], m_aTouch[NUM_P];	// lies on something, touches something
	Bone		m_aBones[48];
	int			m_nBones;
	int			m_nNext;				// whose turn it is in Untangle
	signed char	m_aTangled[NUM_P];
	float		m_fAge, m_fStill;
	bool		m_bDone;
	bool		m_bNet;					// M-P5-46: a multiplayer game's: this player's own
	float		m_fKnee;				// which way knees bend about the hips' axis
	LTVector	m_vObject;

	// M-P5-23: what life is left in him
	float		m_fStand, m_fStandAll;	// seconds he still stands, of how many
	float		m_fHold;				// seconds he still holds the wound
	int			m_nHand;				// with which hand, or -1
	int			m_nWound;				// the node it is on, and where on it
	LTVector	m_vWound;
	LTVector	m_vRight;				// which way his hips face
	LTVector	m_vWay;					// where the shots push him
	bool		m_bGut;					// M-P5-49: her foot, in his stomach
	float		m_fTall, m_fAnkle;		// his hips above his feet, his feet above the floor
	LTVector	m_aFoot[2], m_vStepFrom, m_vStepTo;
	int			m_nStep, m_nSteps;		// the foot in the air, or -1; how many steps he has made
	float		m_fStep;
	float		m_fFall;				// seconds since his legs gave
	float		m_aThigh[2], m_aShin[2];
	float		m_fLoose;				// M-P5-26: seconds it still flies more easily, having been moved
	float		m_fSince;				// how long it has been a ragdoll
	float		m_fSpine;				// M-P5-31: how long it has moved as one
	LTVector	m_vPool, m_vSmear;		// where it lay when it bled, where it last left a trace
	LTVector	m_aGood[NUM_P];			// the last pose that was one
	// M-P5-45: when a frame is too short for a step, as in bullet time: the pose before
	// the last step, the one after it, what is seen between them, and the time left over
	LTVector	m_aStep0[NUM_P], m_aStep1[NUM_P], m_aSeen[NUM_P];
	float		m_fLeft;
	bool		m_bBetween;
	LTVector	m_vHeld;				// how what holds him moves

	// M-P5-41: he catches himself.  For each hand: what it does, where, away
	// from what; how long it still holds, of how long
	enum HoldIs { H_FREE, H_REACHES, H_HOLDS, H_SPENT };
	struct Hold
	{
		HoldIs   eIs;
		bool     bLedge, bWet;
		LTVector vAt, vOut;
		float    fFor, fAll, fLook, fWent;
	};
	Hold		m_aHold[2];
	float		m_fHope;				// how much he fights it, 0.6 to 1.2
	float		m_fBrace;				// seconds his arms still take his fall
	bool		m_bBoth, m_bLent;		// both hands go to the wound; a hold gave him time already
	LTVector	m_vNear;				// a wall that is near, on the way to it
	float		m_fNear;

	// M-P5-33: what is off him, and where it is
	struct Off
	{
		bool     bOff, bLies;
		int      nKnots;
		LTVector aPos[3], aVel[3];
		float    aLong[2], fStill, fAge, fSpin, fBleed;
		LTVector aWas[2];			// which way each bone lay
		Mat3     aTurn[2];			// how it has turned since it came off
		Mat3     aRot[3];			// the nodes then
		LTVector aAt[3];
	};
	void Gib(int nNode, const LTVector& vAt, const LTVector& vDir, float fDamage, bool bKill, bool bLight = false);
	bool Cut(int nCut, const LTVector& vPush, bool bGone);
	void Bite(int nNode, const LTVector& vAt, const LTVector& vDir, float fRadius);
	void MoveOff(float fTime);
	void PoseOff();
	void ShotOff(const LTVector& vFrom, const LTVector& vDir, float fRange, float fDamage, bool bLight);
	void Gather();					// what is off hangs at the joint, for the rest's sums
	bool Whole(int nPoint) const { return m_aAnchor[nPoint] < 0; }
	void ShowGibs();
	Off			m_aOff[NUM_C];
	signed char	m_aAnchor[NUM_P];		// the point one that is off hangs at, or -1
	int			m_aNodeIs[NUM_N];		// N_* -> the model's node
	float		m_aHurt[NUM_C];			// what each has taken since he died
	Gibs		m_Gibs;
	int			m_nBite;

	// M-P5-24: where he bleeds
	// M-P8-38: the hardest it has met the world with, since that was last heard
	void Bumps(int i, const LTVector& vPoint, const LTVector& vNormal)
	{
		float f = -Dot(m_aVel[i], vNormal);
		if (f > m_fBump)
			m_fBump = f, m_nBump = i, m_vBump = vPoint, m_vBumpOut = vNormal;
	}
	void Bump(float fTime);
	float		m_fBump, m_fBumpWait, m_fQuiet;
	int			m_nBump;
	LTVector	m_vBump, m_vBumpOut;

	enum { c_nWounds = 8 };
	struct { int nNode, nPatch; LTVector vAt, vOut; float fAge; } m_aWounds[c_nWounds];
	int			m_nWounds;
	float		m_fDrip;
	bool		m_bPool;

	// the pose it started from, and as it is
	signed char	m_aIndex[128];			// the model's node -> N_*
	LTVector	m_aNodePos0[NUM_N], m_aNodePos[NUM_N];
	Mat3		m_aNodeRot0[NUM_N], m_aNodeRot[NUM_N];
	LTVector	m_aPos0[NUM_P];
	Mat3		m_mPelvis0, m_mChest0;	// transposed

	// M-P5-43
	bool		m_bCarried;				// M-P8-20: a hand had him
	bool		m_bLives;				// he was kicked over, and gets up again
	bool		m_bLimp;
	float		m_fRise;				// how far he is with that, or -1
	Mat3		m_aBackRot[NUM_N];		// from a node as it is drawn meanwhile to where the animation has it
	LTVector	m_aBackPos[NUM_N];
	float		m_aRad[NUM_P];			// how near to the floor each point was at first
	LTVector	m_aLag[NUM_P];			// and how far from where it has to be
	float		m_fLaunch, m_fLaunchUp;	// how fast it all started
	bool		m_bFree;				// (something else has moved it since)
};

namespace
{
	// M-P5-43: how everybody was last seen: his nodes, and how fast his points went
	struct Seen
	{
		HOBJECT		hObj;
		float		fAt;
		LTVector	vAt, aPos[NUM_N], aLast[NUM_P], aVel[NUM_P];
		Mat3		aRot[NUM_N];
	};
	Seen		s_aSeen[32];

	bool Nodes(HOBJECT hObj, LTVector* pPos, Mat3* pRot, int* pIs)
	{
		LTVector vScale(1, 1, 1);
		g_pLTClient->GetObjectScale(hObj, &vScale);
		for (int i = 0; i < NUM_N; i++)
		{
			HMODELNODE hNode;
			LTransform tf;
			LTVector   vRight, vUp, vForward;
			if (g_pModelLT->GetNode(hObj, (char*)s_aNodes[i], hNode) != LT_OK || g_pModelLT->GetNodeTransform(hObj, hNode, tf, LTTRUE) != LT_OK)
				return false;
			g_pMathLT->GetRotationVectors(tf.m_Rot, vRight, vUp, vForward);
			if (pIs)
				pIs[i] = (int)(uint32)hNode;
			pPos[i] = tf.m_Pos;
			pRot[i].x = vRight * vScale.x;
			pRot[i].y = vUp * vScale.y;
			pRot[i].z = vForward * vScale.z;
		}
		return true;
	}

	struct Quat { float x, y, z, w; };
	Quat ToQuat(const Mat3& m)
	{
		Quat  q;
		float t = m.x.x + m.y.y + m.z.z;
		if (t > 0.0f)
		{
			float s = (float)sqrt(t + 1.0f) * 2.0f;
			q.w = 0.25f * s; q.x = (m.y.z - m.z.y) / s; q.y = (m.z.x - m.x.z) / s; q.z = (m.x.y - m.y.x) / s;
		}
		else if (m.x.x > m.y.y && m.x.x > m.z.z)
		{
			float s = (float)sqrt(1.0f + m.x.x - m.y.y - m.z.z) * 2.0f;
			q.w = (m.y.z - m.z.y) / s; q.x = 0.25f * s; q.y = (m.y.x + m.x.y) / s; q.z = (m.z.x + m.x.z) / s;
		}
		else if (m.y.y > m.z.z)
		{
			float s = (float)sqrt(1.0f + m.y.y - m.x.x - m.z.z) * 2.0f;
			q.w = (m.z.x - m.x.z) / s; q.x = (m.y.x + m.x.y) / s; q.y = 0.25f * s; q.z = (m.z.y + m.y.z) / s;
		}
		else
		{
			float s = (float)sqrt(1.0f + m.z.z - m.x.x - m.y.y) * 2.0f;
			q.w = (m.x.y - m.y.x) / s; q.x = (m.z.x + m.x.z) / s; q.y = (m.z.y + m.y.z) / s; q.z = 0.25f * s;
		}
		return q;
	}
	// from the one to the other, f of the way; each may be larger than life
	Mat3 Between(const Mat3& a, const Mat3& b, float f)
	{
		float fA = Len(a.x), fB = Len(b.x), fScale = fA + (fB - fA) * f;
		Mat3  ua = a, ub = b;
		if (fA < 0.0001f || fB < 0.0001f)
			return b;
		ua.x = a.x * (1.0f / fA); ua.y = a.y * (1.0f / fA); ua.z = a.z * (1.0f / fA);
		ub.x = b.x * (1.0f / fB); ub.y = b.y * (1.0f / fB); ub.z = b.z * (1.0f / fB);
		Quat  p = ToQuat(ua), q = ToQuat(ub);
		float c = p.x * q.x + p.y * q.y + p.z * q.z + p.w * q.w, s0 = 1.0f - f, s1 = f;
		if (c < 0.0f)
		{
			q.x = -q.x; q.y = -q.y; q.z = -q.z; q.w = -q.w;
			c = -c;
		}
		if (c < 0.9995f)
		{
			float o = (float)acos(c), s = (float)sin(o);
			s0 = (float)sin(s0 * o) / s;
			s1 = (float)sin(s1 * o) / s;
		}
		float x = p.x * s0 + q.x * s1, y = p.y * s0 + q.y * s1, z = p.z * s0 + q.z * s1, w = p.w * s0 + q.w * s1;
		float n = 2.0f / (x * x + y * y + z * z + w * w);
		Mat3  r;
		r.x = LTVector(1.0f - n * (y * y + z * z), n * (x * y + w * z), n * (x * z - w * y)) * fScale;
		r.y = LTVector(n * (x * y - w * z), 1.0f - n * (x * x + z * z), n * (y * z + w * x)) * fScale;
		r.z = LTVector(n * (x * z + w * y), n * (y * z - w * x), 1.0f - n * (x * x + y * y)) * fScale;
		return r;
	}
}

bool CP5Ragdoll::Start(HOBJECT hBody, int nBodyState, bool bRest, int nDown, const LTVector* pPush)
{
	LTVector   vPush(0, 0, 0);
	int        i;

	m_hBody = hBody;
	m_bLives = nDown != 0;
	m_bCarried = false;
	m_fRise = m_fLaunch = -1.0f;
	m_fLeft = 0.0f;
	m_bBetween = false;
	m_vHeld = LTVector(0, 0, 0);
	m_fLaunchUp = 0.0f;
	m_bFree = bRest;
	m_nBones = 0;
	m_nNext = 0;
	memset(m_aTangled, 0, sizeof(m_aTangled));
	m_fAge = m_fStill = 0.0f;
	m_bDone = false;
	m_bNet = Net();
	memset(m_aIndex, -1, sizeof(m_aIndex));
	memset(m_aAnchor, -1, sizeof(m_aAnchor));
	memset(m_aHurt, 0, sizeof(m_aHurt));
	memset(m_aHold, 0, sizeof(m_aHold));
	m_fHope = GetRandom(0.6f, 1.2f);
	m_fBrace = GetRandom(0.25f, 0.5f);
	m_bBoth = GetRandom(0.0f, 1.0f) < 0.5f;
	m_bLent = false;
	m_vNear = LTVector(0, 0, 0);
	m_fNear = 0.0f;
	memset(&m_Gibs, 0, sizeof(m_Gibs));
	m_nBite = 0;
	m_fBump = m_fBumpWait = 0.0f;
	m_nBump = 0;
	m_fQuiet = bRest ? 1.2f : 0.05f;		// (what lay there already lies down unheard)
	for (i = 0; i < NUM_C; i++)
		m_aOff[i].bOff = false;

	if (!Nodes(hBody, m_aNodePos0, m_aNodeRot0, m_aNodeIs))
		return false;
	for (i = 0; i < NUM_N; i++)
	{
		if (m_aNodeIs[i] < 0 || m_aNodeIs[i] >= (int)sizeof(m_aIndex))
			return false;
		m_aIndex[m_aNodeIs[i]] = (signed char)i;
	}

	// M-P5-43: as he was last seen, and not as his death's animation begins
	const Seen* pSeen = LTNULL;
	if (!bRest)
	{
		LTVector vIs;
		float    fNow = g_pLTClient->GetTime(), fBest = 30.0f;
		float    fShank = Len(m_aNodePos0[N_LEGLL] - m_aNodePos0[N_LEGUL]), fArmIs = Len(m_aNodePos0[N_ARMLL] - m_aNodePos0[N_ARMUL]);
		g_pLTClient->GetObjectPos(hBody, &vIs);
		for (i = 0; i < (int)(sizeof(s_aSeen) / sizeof(s_aSeen[0])); i++)
		{
			const Seen& s = s_aSeen[i];
			float f = Len(s.vAt - vIs);
			if (!s.hObj || (m_bLives && s.hObj != hBody) || fNow < s.fAt || fNow - s.fAt > 0.35f || f >= fBest ||
				fabs(Len(s.aPos[N_LEGLL] - s.aPos[N_LEGUL]) - fShank) > fShank * 0.04f || fabs(Len(s.aPos[N_ARMLL] - s.aPos[N_ARMUL]) - fArmIs) > fArmIs * 0.04f)
				continue;
			fBest = f;
			pSeen = &s;
		}
		if (pSeen)
		{
			if (!m_bLives)
				MarksGo(pSeen->hObj, hBody);
			memcpy(m_aNodePos0, pSeen->aPos, sizeof(m_aNodePos0));
			memcpy(m_aNodeRot0, pSeen->aRot, sizeof(m_aNodeRot0));
		}
	}

	for (i = 0; i < NUM_P; i++)
	{
		m_aPos[i] = m_aNodePos0[s_aPointNode[i]];
		m_aGround[i] = m_aTouch[i] = false;
		m_aRad[i] = c_fRadius;
		m_aLag[i] = LTVector(0, 0, 0);
	}

	// (the bones are as they were, whatever comes out of a wall below)
	for (i = 0; i < NUM_P; i++)
		m_aPos0[i] = m_aPos[i];
	m_aPos0[P_HEAD] = m_aPos[P_HEAD] + Unit(m_aPos[P_HEAD] - m_aPos[P_NECK], LTVector(0, 1, 0)) * 4.0f;

	// one that is inside a wall as he dies comes out of it
	LTVector vMiddle, vNormal, vPoint;
	g_pLTClient->GetObjectPos(hBody, &vMiddle);
	for (i = 0; i < NUM_P; i++)
	{
		// (M-P5-43: at once in truth, by and by to the eye; and a foot that is
		// nearer to the floor than it may be stays so for a moment)
		if (Ray(vMiddle, m_aPos[i], &vNormal, &vPoint))
		{
			LTVector vTo = vPoint + vNormal * (bRest ? c_fRadius : 1.0f);
			m_aLag[i] = m_aPos[i] - vTo;
			m_aPos[i] = vTo;
			m_aRad[i] = bRest ? c_fRadius : 1.0f;
		}
		else if (!bRest && Ray(m_aPos[i], m_aPos[i] - LTVector(0, c_fRadius * 1.5f, 0), &vNormal, &vPoint))
		{
			float f = Dot(m_aPos[i] - vPoint, vNormal);
			m_aRad[i] = f < 0.5f ? 0.5f : f > c_fRadius ? c_fRadius : f;
		}
	}

	// the head's point is in its middle
	m_aPos[P_HEAD] = m_aPos[P_HEAD] + Unit(m_aPos0[P_HEAD] - m_aPos0[P_NECK], LTVector(0, 1, 0)) * 4.0f;

	if (Dist(P_HIPL, P_HIPR) < 1.0f || Dist(P_SHL, P_SHR) < 1.0f || Dist(P_HIPL, P_KNEEL) < 4.0f)
		return false;

	LTVector vHips = (m_aPos0[P_HIPL] + m_aPos0[P_HIPR]) * 0.5f;
	m_mPelvis0 = Frame(m_aPos0[P_HIPR] - m_aPos0[P_HIPL], m_aPos0[P_WAIST] - vHips).Transposed();
	m_mChest0 = Frame(m_aPos0[P_SHR] - m_aPos0[P_SHL], m_aPos0[P_NECK] - m_aPos0[P_WAIST]).Transposed();

	// which way is forward
	LTRotation rRot;
	LTVector   vRight, vUp, vForward;
	g_pLTClient->GetObjectRotation(hBody, &rRot);
	g_pMathLT->GetRotationVectors(rRot, vRight, vUp, vForward);
	if (bRest)			// (lying, only the object says which side is which)
		m_fKnee = Dot(Cross(vRight, vUp * -1.0f), vForward) >= 0 ? 1.0f : -1.0f;
	else
	m_fKnee = Dot(Cross(m_aPos0[P_HIPR] - m_aPos0[P_HIPL], LTVector(0, -1, 0)), vForward) >= 0 ? 1.0f : -1.0f;

	// the bones
	static const int s_aRigid[][2] =
	{
		{ P_HIPL, P_HIPR }, { P_HIPL, P_WAIST }, { P_HIPR, P_WAIST }, { P_WAIST, P_SHL }, { P_WAIST, P_SHR },
		{ P_WAIST, P_NECK }, { P_SHL, P_SHR }, { P_SHL, P_NECK }, { P_SHR, P_NECK }, { P_NECK, P_HEAD },
		{ P_SHL, P_ELL }, { P_SHR, P_ELR }, { P_ELL, P_HANDL }, { P_ELR, P_HANDR },
		{ P_HIPL, P_KNEEL }, { P_HIPR, P_KNEER }, { P_KNEEL, P_FOOTL }, { P_KNEER, P_FOOTR }
	};
	for (i = 0; i < (int)(sizeof(s_aRigid) / sizeof(s_aRigid[0])); i++)
		Rigid(s_aRigid[i][0], s_aRigid[i][1]);

	// what the joints allow
	float fArm = Dist(P_SHL, P_ELL) + Dist(P_ELL, P_HANDL), fLeg = Dist(P_HIPL, P_KNEEL) + Dist(P_KNEEL, P_FOOTL);
	float fBack = Dist(P_NECK, P_WAIST) + Dist(P_WAIST, P_HIPL), fThigh = Dist(P_HIPL, P_KNEEL);
	float fSide = Dist(P_SHL, P_SHR), fNeck = Dist(P_NECK, P_HEAD), fHalf = Dist(P_SHL, P_NECK);
	const float fFar = 100000.0f;

	Add(P_NECK, P_HIPL, fBack * 0.78f, fFar);		Add(P_NECK, P_HIPR, fBack * 0.78f, fFar);
	Add(P_SHL, P_HIPL, fBack * 0.70f, fFar);		Add(P_SHR, P_HIPR, fBack * 0.70f, fFar);
	Add(P_SHL, P_HIPR, fBack * 0.76f, fFar);		Add(P_SHR, P_HIPL, fBack * 0.76f, fFar);
	Add(P_HEAD, P_WAIST, (Dist(P_NECK, P_WAIST) + fNeck) * 0.86f, fFar);
	Add(P_HEAD, P_SHL, fHalf * 0.95f, fFar);		Add(P_HEAD, P_SHR, fHalf * 0.95f, fFar);
	Add(P_SHL, P_HANDL, fArm * 0.40f, fFar);		Add(P_SHR, P_HANDR, fArm * 0.40f, fFar);
	Add(P_HIPL, P_FOOTL, fLeg * 0.45f, fFar);		Add(P_HIPR, P_FOOTR, fLeg * 0.45f, fFar);
	Add(P_KNEEL, P_KNEER, 8.0f, fThigh * 1.25f);	Add(P_FOOTL, P_FOOTR, 7.0f, fLeg * 1.1f);
	Add(P_KNEEL, P_WAIST, fThigh * 0.72f, fFar);	Add(P_KNEER, P_WAIST, fThigh * 0.72f, fFar);
	Add(P_ELL, P_WAIST, fSide * 0.42f, fFar);		Add(P_ELR, P_WAIST, fSide * 0.42f, fFar);
	Add(P_HANDL, P_WAIST, 9.0f, fFar);				Add(P_HANDR, P_WAIST, 9.0f, fFar);
	Add(P_ELL, P_SHR, fSide * 0.8f, fFar);			Add(P_ELR, P_SHL, fSide * 0.8f, fFar);
	Add(P_ELL, P_NECK, fHalf * 1.15f, fFar);		Add(P_ELR, P_NECK, fHalf * 1.15f, fFar);

	// the push: most of it at the chest, a little of it a turn
	char szNode[40] = "";
	g_pLTClient->GetObjectPos(hBody, &m_vObject);
	if (m_bLives)
	{
		m_nDoll = nDown;
		vPush = *pPush;
	}
	else
	if (m_bNet)
	{
		m_nDoll = 0;
		if (s_pNetPush && !bRest)
		{
			vPush = *s_pNetPush;
			strncpy(szNode, s_pNetNode ? s_pNetNode : "", sizeof(szNode) - 1);
		}
	}
	else
	m_nDoll = plat_RagdollTake(&m_vObject.x, &vPush.x, szNode, sizeof(szNode), bRest);
	m_bGut = !bRest && (m_bLives ? vPush.y > 0.5f : !_stricmp(szNode, "boot"));
	if (m_bLives)
		vPush.y = 0.0f;
	m_fLoose = m_fSince = m_fSpine = 0.0f;
	m_vPool = m_vSmear = m_vObject;

	bool  bExplode = nBodyState == eBodyStateExplode;
	float fForce = (bExplode ? 260.0f : 135.0f) * s_vtForce.GetFloat();
	float fSpin = bExplode ? GetRandom(-0.25f, 0.25f) : 0.0f;

	if (!(Dot(vPush, vPush) < (m_bLives ? 400.0f * 400.0f : 100.0f)))		// (a NaN too)
		vPush = LTVector(0, 0, 0);
	if (!m_bLives)
	vPush = vPush * fForce;
	if (nBodyState == eBodyStateExplode)
		vPush.y = vPush.y > 0 ? vPush.y + 220.0f : 220.0f;
	else if (vPush.y > 60.0f)
		vPush.y = 60.0f;

	for (i = 0; i < NUM_P; i++)
	{
		float f = i == P_HEAD || i == P_NECK || i == P_SHL || i == P_SHR ? 1.0f :
			i == P_WAIST || i == P_ELL || i == P_ELR || i == P_HANDL || i == P_HANDR ? 0.8f :
			i == P_HIPL || i == P_HIPR ? 0.55f : nBodyState == eBodyStateExplode ? 0.8f : 0.1f;

		if (i == P_SHL || i == P_ELL || i == P_HANDL) f += fSpin;
		if (i == P_SHR || i == P_ELR || i == P_HANDR) f -= fSpin;
		m_aVel[i] = vPush * f + (pSeen ? pSeen->aVel[i] : LTVector(0, 0, 0));
	}

	Pose();

	if (bRest)
	{
		for (i = 0; i < NUM_P; i++)
			m_aVel[i] = LTVector(0, 0, 0);
		m_nWounds = 0;
		m_fDrip = 0.0f;
		m_fStand = m_fStandAll = m_fHold = m_fStep = 0.0f;
		m_nHand = m_nStep = -1;
		m_nSteps = 0;
		m_nWound = N_CHEST;
		m_vWound = m_vRight = m_vWay = LTVector(0, 0, 0);
		m_aThigh[0] = Dist(P_HIPL, P_KNEEL);	m_aThigh[1] = Dist(P_HIPR, P_KNEER);
		m_aShin[0] = Dist(P_KNEEL, P_FOOTL);	m_aShin[1] = Dist(P_KNEER, P_FOOTR);
		m_fFall = 10.0f;
		m_fAge = 1.0f;
		m_fStill = 0.0f;		// (the server's body comes to it first; it is not to go after that)
		m_bDone = m_bPool = true;
		Tell(1);
		return g_pLTClient->ModelNodeControl(hBody, NodeFn, this) == LT_OK;
	}

	// M-P5-23: how long he has
	int   nHit = N_CHEST;
	float fHard = 0.0f;
	bool  bLight = false;					// a pistol's
	if (char* pHard = strchr(szNode, ' '))		// M-P5-33
	{
		fHard = (float)atof(pHard);
		bLight = strstr(pHard, " p") != LTNULL && GetConsoleInt("PistolGore", 0) == 0;
		*pHard = '\0';
	}
	for (i = 0; i < NUM_N; i++)
		if (!_stricmp(szNode, s_aNodes[i]))
			nHit = i;

	m_nWounds = 0;
	m_fDrip = 0.0f;
	m_bPool = false;
	m_fStand = m_fStandAll = m_fHold = m_fStep = m_fFall = 0.0f;
	m_aThigh[0] = Dist(P_HIPL, P_KNEEL);	m_aThigh[1] = Dist(P_HIPR, P_KNEER);
	m_aShin[0] = Dist(P_KNEEL, P_FOOTL);	m_aShin[1] = Dist(P_KNEER, P_FOOTR);
	m_nHand = m_nStep = -1;
	m_nSteps = 0;
	m_nWound = nHit;
	m_vRight = m_aPos[P_HIPR] - m_aPos[P_HIPL];
	m_vRight.y = 0.0f;
	m_vRight = Unit(m_vRight, vRight);
	m_aFoot[0] = m_aPos[P_FOOTL];
	m_aFoot[1] = m_aPos[P_FOOTR];
	m_fTall = Middle(m_aPos).y - (m_aFoot[0].y + m_aFoot[1].y) * 0.5f;
	m_vWay = LTVector(vPush.x, 0, vPush.z);
	m_vWay = Unit(m_vWay, vForward * -1.0f);

	// M-P5-49: a kick in the stomach: that goes first, off his feet and back,
	// and head, arms and legs come after it.  Dead or alive
	if (m_bGut)
	{
		float fHow = s_vtKick.GetFloat();
		fHow = !(fHow > 0.0f) ? 0.0f : fHow > 3.0f ? 3.0f : fHow;
		m_bLimp = false;
		for (i = 0; i < NUM_P; i++)
		{
			float fBack = s_aGut[i].fBack * fHow, fUp = s_aGut[i].fUp * (0.5f + 0.5f * fHow);
			m_aVel[i] = (pSeen ? pSeen->aVel[i] * 0.4f : LTVector(0, 0, 0)) + m_vWay * fBack + LTVector(0, fUp, 0);
		}
		if (m_bLives)
		{
			m_bPool = true;
			Tell(0);
		}
		return g_pLTClient->ModelNodeControl(hBody, NodeFn, this) == LT_OK;
	}

	// M-P5-43: he lives: off his feet and back a little, and down
	if (m_bLives)
	{
		m_bLimp = Len(vPush) < 10.0f;		// M-P8-20: (taken hold of, and not kicked)
		for (i = 0; i < NUM_P; i++)
		{
			bool bTrunk = i <= P_HEAD, bLeg = i >= P_KNEEL;
			m_aVel[i] = (pSeen ? pSeen->aVel[i] * 0.5f : LTVector(0, 0, 0)) + vPush * (i == P_HIPL || i == P_HIPR ? 0.9f : i == P_WAIST ? 1.05f : bTrunk ? 1.25f : i >= P_FOOTL ? 0.3f : bLeg ? 0.55f : 0.9f) * 0.62f +
				LTVector(0, m_bLimp ? 0.0f : bTrunk ? 85.0f : bLeg ? 60.0f : 70.0f, 0);
		}
		m_bPool = true;			// (nobody bleeds from that)
		Tell(0);
		return g_pLTClient->ModelNodeControl(hBody, NodeFn, this) == LT_OK;
	}

	// M-P5-27: a kick makes no wounds, and he goes over the way it sent him
	if (!_stricmp(szNode, "kick"))
	{
		for (i = 0; i < NUM_P; i++)
			m_aVel[i] = m_aVel[i] + m_vWay * (i >= P_HIPL && i <= P_HEAD ? 142.0f : 47.0f);
		return g_pLTClient->ModelNodeControl(hBody, NodeFn, this) == LT_OK;
	}

	bool bHead = nHit == N_HEAD || nHit == N_NECK;

	// M-P5-24: where the bullet went in, and where it came out; what an
	// explosion does is all over him
	if (bExplode)
	{
		static const int s_aTorn[3] = { N_CHEST, N_PELVIS, N_LEGUL };
		for (i = 0; i < 3; i++)
		{
			LTVector vOut = Unit(LTVector(GetRandom(-1.0f, 1.0f), 0.3f, GetRandom(-1.0f, 1.0f)), LTVector(0, 1, 0));
			Wound(s_aTorn[i], m_aNodePos[s_aTorn[i]] + vOut * 6.0f, vOut);
			P5Blood_Hit(m_aNodePos[s_aTorn[i]], vOut, true, 80.0f);
		}
		Gib(-1, m_aPos[P_WAIST], Unit(vPush, LTVector(0, 1, 0)), 100.0f, true);
	}
	else
	{
		LTVector vMid = m_aNodePos[nHit];
		float    fDeep = 3.0f;
		for (i = c_nParts - 1; i >= 0; i--)
			if (s_aParts[i].nNode == nHit)
			{
				vMid = (m_aPos[s_aParts[i].a] + m_aPos[s_aParts[i].b]) * 0.5f;
				fDeep = s_aParts[i].fRadius * 0.75f;
			}
		Wound(nHit, vMid - m_vWay * fDeep, m_vWay * -1.0f);
		Wound(nHit, vMid + m_vWay * fDeep, m_vWay);
		if (bHead)			// M-P5-32: (the bullet's own blood is there already)
			P5Blood_Hit(vMid, m_vWay, true, bLight ? 20.0f : 60.0f, !bLight, bLight);
	}
	if (!bExplode && s_vtMuscles.GetFloat() > 0.0f)
	{
		bool  bLeg = nHit >= N_LEGUL && nHit <= N_LEGLR || nHit == N_FOOTL || nHit == N_FOOTR || nHit == N_LEGPL || nHit == N_LEGPR;
		float fFloorL, fFloorR;

		// where on him it is: the side it came in by, or his front if that was his back
		LTVector vAt = m_aNodePos[nHit], vOut = m_vWay * -1.0f;
		for (i = c_nParts - 1; i >= 0; i--)
			if (s_aParts[i].nNode == nHit)
				vAt = (m_aPos[s_aParts[i].a] + m_aPos[s_aParts[i].b]) * 0.5f;
		if (Dot(m_vWay, vForward) > 0.3f)
			vOut = m_vWay;
		if (nHit != N_HEAD)
			Hit(nHit, vAt + vOut * (nHit <= N_CLAVR ? 7.0f : 3.0f), vPush, true);

		// one hit in the head, or who does not stand to begin with, just drops
		// (M-P5-41: one in the throat takes hold of it)
		if (nHit != N_HEAD && m_fTall > fLeg * 0.7f && Floor(m_aFoot[0], &fFloorL) && Floor(m_aFoot[1], &fFloorR))
		{
			m_fAnkle = (m_aFoot[0].y - fFloorL + m_aFoot[1].y - fFloorR) * 0.5f;
			if (m_fAnkle < c_fRadius) m_fAnkle = c_fRadius;
			if (m_fAnkle > 14.0f) m_fAnkle = 14.0f;
			m_fStandAll = bLeg ? GetRandom(0.4f, 0.8f) : nHit == N_NECK ? GetRandom(0.9f, 1.6f) : GetRandom(1.1f, 2.2f);
			m_fStandAll *= s_vtMuscles.GetFloat() > 3.0f ? 3.0f : s_vtMuscles.GetFloat();
			m_fStand = m_fStandAll;
		}
		m_fHold = nHit == N_HEAD ? 0.0f : m_fStand + GetRandom(1.5f, 2.8f);
	}
	if (fHard > 0.0f && !bExplode)
	{
		LTVector vMid = m_aNodePos[nHit];
		for (i = c_nParts - 1; i >= 0; i--)
			if (s_aParts[i].nNode == nHit)
				vMid = (m_aPos[s_aParts[i].a] + m_aPos[s_aParts[i].b]) * 0.5f;
		Gib(nHit, vMid, m_vWay, fHard, true, bLight);
	}

	return g_pLTClient->ModelNodeControl(hBody, NodeFn, this) == LT_OK;
}

// M-P8-04: what the hands have hold of
namespace
{
	struct Grab
	{
		CP5Ragdoll* pDoll;
		int         nPart;
		float       fAlong;			// between that part's two points
		LTVector    vTo, vAt;		// where the hand is; where it is held to in this step
		float       fSlips, fSeen;
		LTVector    vOff;			// he comes to the hand by and by
	};
	Grab	s_aGrabs[2];
}

bool CP5Ragdoll::IsHeld() const { return s_aGrabs[0].pDoll == this || s_aGrabs[1].pDoll == this; }

// How far the nearest part is from a line, less its thickness
float CP5Ragdoll::Reach(const LTVector& vFrom, const LTVector& vTo, int* pPart, float* pAlong) const
{
	float fBest = 10000.0f;

	for (int i = 0; i < c_nParts; i++)
	{
		if (!Whole(s_aParts[i].a) || !Whole(s_aParts[i].b) || s_aParts[i].nNode == N_HEAD && m_aOff[C_HEAD].bOff)
			continue;
		// (along the line in a few places: it is short)
		for (int k = 0; k <= 4; k++)
		{
			LTVector p = vFrom + (vTo - vFrom) * (k * 0.25f), a = m_aPos[s_aParts[i].a], u = m_aPos[s_aParts[i].b] - a;
			float    uu = Dot(u, u), t = uu > 0.001f ? Dot(p - a, u) / uu : 0.0f;
			t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
			float    f = Len(p - a - u * t) - s_aParts[i].fRadius;
			if (f < fBest)
			{
				fBest = f;
				*pPart = i;
				*pAlong = t;
			}
		}
	}
	return fBest;
}

void CP5Ragdoll::Punch(const LTVector& vAt, const LTVector& vDir, float fHow)
{
	LTVector vPush = vDir * (90.0f + 170.0f * fHow);

	for (int i = 0; i < NUM_P; i++)
	{
		float f = Len(m_aPos[i] - vAt) / 18.0f;
		f = (float)exp(-f * f);
		m_aVel[i] = m_aVel[i] + vPush * (i < c_nTrunk && f < 0.3f ? 0.3f : f);
	}
	if (m_fStand > 0.0f)
	{
		m_vWay = Unit(LTVector(vDir.x, 0, vDir.z), m_vWay);
		m_fStand -= 0.3f + 0.7f * fHow;
	}
	Wake(0.25f);
}

// M-P8-38: something that is stuck in him is pulled at: that part goes along, as well as
// flesh can, the rest hangs on it, and what is too heavy stays
void CP5Ragdoll::Tug(int nPart, float t, const LTVector& vBy, float fTime)
{
	float f = Len(vBy);
	if (f < 0.8f || !Has(nPart))
		return;
	LTVector    vWant = vBy * (13.0f * (f > 30.0f ? 30.0f / f : 1.0f)), vAt = Point(nPart, t);
	const float fMost = c_fGravity * 6.0f * fTime;
	for (int i = 0; i < NUM_P; i++)
	{
		// (what is near it comes too)
		float    w = Len(m_aPos[i] - vAt) / 17.0f;
		w = i == s_aParts[nPart].a || i == s_aParts[nPart].b ? 0.9f : (float)exp(-w * w);
		if (w < 0.05f || !Whole(i))
			continue;
		LTVector v = vWant - m_aVel[i];
		float    g = Len(v);
		m_aVel[i] = m_aVel[i] + v * (w * (g > fMost ? fMost / g : 1.0f));
	}
	Wake(0.05f);
}

// How it falls: a trunk as the floor there has it, an arm lighter; as loud as it was fast
void CP5Ragdoll::Bump(float fTime)
{
	static float s_fAny = -1.0f;
	const float  f = m_fBump, fNow = g_pLTClient->GetTime();
	const bool   bTrunk = m_nBump < c_nTrunk, bHead = m_nBump == P_HEAD;

	m_fBump = 0.0f;
	m_fQuiet -= fTime;
	m_fBumpWait -= fTime;
	if (f < (bTrunk ? 75.0f : 115.0f) || m_fQuiet > 0.0f || m_fBumpWait > 0.0f || (fNow >= s_fAny && fNow - s_fAny < 0.03f))
		return;
	ClientIntersectQuery query;
	ClientIntersectInfo  info;
	const char*          pName = LTNULL;
	float                fRadius = 800.0f;
	query.m_From     = m_vBump + m_vBumpOut * 4.0f;
	query.m_To       = m_vBump - m_vBumpOut * 4.0f;
	query.m_Flags    = INTERSECT_OBJECTS | IGNORE_NONSOLID | INTERSECT_HPOLY;
	query.m_FilterFn = WorldOnly;
	if (g_pLTClient->IntersectSegment(&query, &info))
	{
		SURFACE* pSurf = g_pSurfaceMgr ? g_pSurfaceMgr->GetSurface(GetSurfaceType(info)) : LTNULL;
		if (pSurf && pSurf->szBodyFallSnd[0])
		{
			pName = pSurf->szBodyFallSnd;
			fRadius = pSurf->fBodyFallSndRadius > 100.0f ? pSurf->fBodyFallSndRadius : 800.0f;
		}
	}
	if (!pName)
		pName = "Surface\\Snd\\BodyFall\\Hard.wav";
	const float fVolume = (bTrunk ? 40.0f : bHead ? 34.0f : 22.0f) + (f - 75.0f) * (bTrunk ? 0.16f : 0.09f);
	BodyHeard(pName, m_vBump, fRadius, fVolume, GetRandom(0.93f, 1.07f) * (bTrunk ? 1.0f : bHead ? 1.12f : 1.25f));
	m_fBumpWait = bTrunk ? 0.20f : 0.13f;
	s_fAny = fNow;
}

// He is in her hands: what strength was left goes
void CP5Ragdoll::Held()
{
	m_fStand = m_fHold = 0.0f;
	m_bCarried = true;
	LetGo();
	Wake(0.2f);
}

void CP5Ragdoll::Thrown(const LTVector& vVel, float fHow)
{
	for (int i = 0; i < NUM_P; i++)
		m_aVel[i] = m_aVel[i] + (vVel - m_aVel[i]) * fHow;
	Wake(0.4f);
}

// The part that is held stays in the hand; the rest hangs on it
void CP5Ragdoll::Hang()
{
	for (int i = 0; i < 2; i++)
	{
		const Grab& g = s_aGrabs[i];
		if (g.pDoll != this)
			continue;
		float    a = 1.0f - g.fAlong, b = g.fAlong, k = 1.0f / (a * a + b * b);
		LTVector v = (g.vAt - Point(g.nPart, g.fAlong)) * k;
		m_aPos[s_aParts[g.nPart].a] = m_aPos[s_aParts[g.nPart].a] + v * a;
		m_aPos[s_aParts[g.nPart].b] = m_aPos[s_aParts[g.nPart].b] + v * b;
	}
}

void CP5Ragdoll::Update(float fTime)
{
	LTVector vObject;
	int      i, nSteps;

	g_pLTClient->GetObjectPos(m_hBody, &vObject);
	Bleed(fTime);
	m_fSince += fTime;
	MoveOff(fTime > 0.1f ? 0.1f : fTime);
	if (IsHeld())
		Held();
	else
		Kick(fTime);
	if (m_bDone)
	{
		// (the server's body comes to where it lies first)
		m_fStill += fTime;
		if (m_fStill < 2.5f || m_bLives)
		{
			m_vObject = vObject;
			return;
		}

		// what it lies on may carry it
		LTVector vMoved = vObject - m_vObject;
		if (m_bNet)					// (there it is put where the ragdoll is)
			vMoved = LTVector(0, 0, 0);
		if (Dot(vMoved, vMoved) > 0.0001f)
		{
			for (i = 0; i < NUM_P; i++)
				m_aPos[i] = m_aPos[i] + vMoved;
			Pose();
			Tell(1);
		}
		m_vObject = vObject;
		return;
	}

	if (fTime <= 0.0001f)
		return;
	if (fTime > 0.1f)
		fTime = 0.1f;

	memcpy(m_aGood, m_aPos, sizeof(m_aGood));
	// (many at once are each looked at less often)
	int nAwake = 0;
	for (CP5Ragdoll* p = s_pFirst; p; p = p->m_pNext)
		nAwake += p->Awake();
	nSteps = (int)(fTime * (nAwake > 10 ? 30.0f : nAwake > 5 ? 45.0f : 75.0f)) + 1;
	m_fLoose -= fTime;

	// M-P5-45: what a step puts right, a joint, a foot in the floor, becomes speed, the
	// more the shorter the step is.  In bullet time, or at very many frames a second, a
	// body thrashed.  Then steps are as long as they always were, and he is seen on his
	// way from the one to the next
	float fStep = fTime / nSteps;
	if (m_bBetween)
		for (i = 0; i < NUM_P; i++)
		{
			LTVector v = m_aPos[i] - m_aSeen[i];		// (whatever else has moved him since)
			m_aPos[i] = m_aStep1[i] + v;
			m_aStep0[i] = m_aStep0[i] + v;
		}
	if (fStep < 0.0065f)
	{
		if (!m_bBetween)
		{
			memcpy(m_aStep0, m_aPos, sizeof(m_aStep0));
			m_fLeft = 0.0f;
		}
		m_bBetween = true;
		m_fLeft += fTime;
		fStep = 0.01f;
		nSteps = (int)(m_fLeft / fStep);
		m_fLeft -= nSteps * fStep;
	}
	else
		m_bBetween = false;
	for (i = 0; i < nSteps; i++)
	{
		memcpy(m_aStep0, m_aPos, sizeof(m_aStep0));
		Step(fStep);
		if (m_fHold > 0.0f)
			Pose();			// (the wound is where the body is)
	}
	if (m_bBetween)
	{
		memcpy(m_aStep1, m_aPos, sizeof(m_aStep1));
		for (i = 0; i < NUM_P; i++)
			m_aSeen[i] = m_aPos[i] = m_aStep0[i] + (m_aStep1[i] - m_aStep0[i]) * (m_fLeft / fStep);
	}
	Pose();

	// whatever may go wrong in there, a body stays a body
	for (i = 0; i < NUM_P; i++)
	{
		LTVector v = m_aPos[i] - m_aGood[i];
		if (Dot(v, v) < 400.0f * 400.0f)
			continue;
		memcpy(m_aPos, m_aGood, sizeof(m_aPos));
		m_bBetween = false;
		for (i = 0; i < NUM_P; i++)
			m_aVel[i] = LTVector(0, 0, 0);
		m_fStand = m_fHold = 0.0f;
		Pose();
		break;
	}

	Bump(fTime);

	float fFastest = 0.0f;
	for (i = 0; i < NUM_P; i++)
		if (Dot(m_aVel[i], m_aVel[i]) > fFastest)
			fFastest = Dot(m_aVel[i], m_aVel[i]);

	if (m_fHold <= 0.0f)
		m_fAge += fTime;
	m_fStill = fFastest < 15.0f * 15.0f && m_fHold <= 0.0f ? m_fStill + fTime : 0.0f;
	bool bTouch = false;
	for (i = 0; i < NUM_P; i++)
		bTouch = bTouch || m_aTouch[i];
	m_bDone = m_fStill > 0.7f || (m_fAge > c_fAge && bTouch) || m_fAge > c_fAge * 3.0f;
	if (m_bDone)
	{
		m_fStill = 0.0f;
		m_bBetween = false;
	}
	Tell(m_bDone);
	m_vObject = vObject;
}

// M-P5-43: what comes of the pose itself, as it is made to fit, is no speed:
// for that moment nothing goes faster than he was sent, and fell, and nothing up
void CP5Ragdoll::Tame(float fTime)
{
	int i;
	if (m_bFree || m_fSince >= c_fSettles)
		return;
	if (m_fLaunch < 0.0f)
		for (i = 0; i < NUM_P; i++)
		{
			float f = Len(m_aVel[i]);
			m_fLaunch = f > m_fLaunch ? f : m_fLaunch;
			m_fLaunchUp = m_aVel[i].y > m_fLaunchUp ? m_aVel[i].y : m_fLaunchUp;
		}
	float fMost = m_fLaunch + 60.0f + c_fGravity * m_fSince, fUp = m_fLaunchUp + 25.0f + 60.0f * Ease();
	for (i = 0; i < NUM_P; i++)
	{
		float f = Len(m_aVel[i]);
		if (f > fMost)
			m_aVel[i] = m_aVel[i] * (fMost / f);
		if (m_aVel[i].y > fUp)
			m_aVel[i].y = fUp;
	}
}

// Not farther from where the server has him than he can get up from
void CP5Ragdoll::Tether(float fTime)
{
	LTVector v;
	if (m_bCarried)			// (M-P8-20: then he comes after it)
		return;
	g_pLTClient->GetObjectPos(m_hBody, &v);
	v = m_aPos[P_WAIST] - v;
	v.y = 0.0f;
	float f = Len(v);
	if (f < 45.0f)
		return;
	v = v * (1.0f / f);
	for (int i = 0; i < NUM_P; i++)
	{
		float fOut = Dot(m_aVel[i], v), fMay = (45.0f - f) * 4.0f;
		if (fOut > fMay)
			m_aVel[i] = m_aVel[i] + v * ((fMay - fOut) * (1.0f - (float)exp(-12.0f * fTime)));
	}
	if (m_bDone && f > 60.0f)
		Wake(0.0f);
}

void CP5Ragdoll::Look(LTVector* pPos, Mat3* pRot, LTVector* pVel) const
{
	memcpy(pPos, m_aNodePos, sizeof(m_aNodePos));
	memcpy(pRot, m_aNodeRot, sizeof(m_aNodeRot));
	memcpy(pVel, m_aVel, sizeof(m_aVel));
}

void CP5Ragdoll::Step(float fTime)
{
	LTVector aWas[NUM_P];
	int      i;

	Tame(fTime);
	// (who is kicked goes over that way, however he was bent: his shoulders before his feet)
	if (m_bGut && m_fSince < 0.5f)
		for (i = 0; i < NUM_P; i++)			// M-P5-49: folded over the foot, and then on his back
			m_aVel[i] = m_aVel[i] + m_vWay * ((m_fSince < 0.12f ? s_aGut[i].fFold : i >= P_SHL && i <= P_HEAD ? 1000.0f : i >= P_KNEEL ? -300.0f : 0.0f) * fTime);
	else if (m_bLives && !m_bLimp && !m_bGut && m_fSince < 0.4f)
		for (i = 0; i < NUM_P; i++)
		{
			float f = i == P_SHL || i == P_SHR || i == P_NECK || i == P_HEAD ? 950.0f : i == P_WAIST ? 450.0f : i >= P_KNEEL ? -350.0f : 0.0f;
			m_aVel[i] = m_aVel[i] + (m_vWay * f + LTVector(0, f > 500.0f ? 450.0f : 0.0f, 0)) * fTime;
		}

	// M-P8-04: an arm goes where the hand does, a whole man after it, and with
	// two hands sooner than with one
	if (IsHeld())
	{
		int nHands = (s_aGrabs[0].pDoll == this) + (s_aGrabs[1].pDoll == this), nAir = 0;
		for (i = 0; i < NUM_P; i++)
			nAir += !m_aGround[i];
		float fLifts = ((float)nAir / NUM_P - 0.4f) / 0.5f;
		fLifts = fLifts < 0.0f ? 0.0f : fLifts > 1.0f ? 1.0f : fLifts;
		// (and as fast as she goes: her arms are to hold him, not to keep up)
		float fMost = (900.0f + (nHands * 190.0f - 900.0f) * fLifts + Len(LTVector(s_vFeetSpeed.x, 0, s_vFeetSpeed.z)) * 1.1f) * fTime;
		LTVector vMoves(0, 0, 0);
		for (i = 0; i < 2; i++)
		{
			Grab& g = s_aGrabs[i];
			if (g.pDoll != this)
				continue;
			LTVector vIs = Point(g.nPart, g.fAlong), v = g.vTo - vIs;
			float    f = Len(v);
			LTVector vWas = g.vAt;
			g.vAt = f > fMost ? vIs + v * (fMost / f) : g.vTo;
			// (M-P5-45: a hand that is held still trembles)
			if (f <= fMost && Len(g.vTo - vWas) < 0.45f)
				g.vAt = vWas + (g.vTo - vWas) * (1.0f - (float)exp(-3.0f * fTime));
			vMoves = vMoves + (g.vAt - vWas) * (1.0f / (fTime * nHands));
		}
		float fMoves = Len(vMoves);
		if (fMoves > 600.0f)
			vMoves = vMoves * (600.0f / fMoves);
		m_vHeld = m_vHeld + (vMoves - m_vHeld) * (1.0f - (float)exp(-20.0f * fTime));
	}

	Muscles(fTime);
	HoldLegs(fTime);
	Stiffen(fTime);
	HoldTrunk(fTime);
	for (i = 0; i < NUM_P; i++)
	{
		aWas[i] = m_aPos[i];
		m_aVel[i].y -= c_fGravity * fTime;
		m_aVel[i] = m_aVel[i] * (1.0f - 0.35f * fTime);

		float f = Len(m_aVel[i]);
		if (f > c_fMaxSpeed)
			m_aVel[i] = m_aVel[i] * (c_fMaxSpeed / f);
		m_aPos[i] = m_aPos[i] + m_aVel[i] * fTime;
	}

	Feet(fTime);
	Gather();
	for (i = 0; i < 10; i++)
		Solve();
	for (i = 0; i < NUM_P; i++)
		if (Whole(i))
			Collide(i, aWas[i]);
	for (i = 0; i < 3; i++)
		Solve();
	for (i = 0; i < NUM_P; i++)
		if (Whole(i))
			Collide(i, aWas[i]);

	// two of them a step
	for (i = 0; i < 2; i++)
	{
		int nPoint = m_nNext;
		m_nNext = (m_nNext + 1) % NUM_P;
		LTVector vWas = m_aPos[nPoint];
		if (Whole(nPoint))
			Untangle(nPoint);
		aWas[nPoint] = aWas[nPoint] + (m_aPos[nPoint] - vWas);		// (no speed from it)
	}

	// M-P5-45: nor does he creep round the hand, as the joints' limits would have him do:
	// a slow turn about what he hangs from is none
	if (IsHeld())
	{
		LTVector vHook(0, 0, 0);
		float    fRound = 0.0f, fFar = 1.0f;
		int      n = 0;
		for (i = 0; i < 2; i++)
			if (s_aGrabs[i].pDoll == this)
			{
				vHook = vHook + s_aGrabs[i].vAt;
				n++;
			}
		vHook = vHook * (1.0f / n);
		for (i = 0; i < NUM_P; i++)
		{
			LTVector r = m_aPos[i] - vHook, d = m_aPos[i] - aWas[i] - m_vHeld * fTime;
			fRound += r.z * d.x - r.x * d.z;
			fFar += r.x * r.x + r.z * r.z;
		}
		fRound /= fFar;
		float fKeeps = ((float)fabs(fRound) / fTime - 0.5f) / 3.0f;		// (radians a second)
		fKeeps = fKeeps < 0.0f ? 0.0f : fKeeps > 1.0f ? 1.0f : fKeeps;
		fRound *= 1.0f - fKeeps;
		for (i = 0; i < NUM_P; i++)
		{
			LTVector r = m_aPos[i] - vHook;
			m_aPos[i].x -= r.z * fRound;
			m_aPos[i].z += r.x * fRound;
		}
	}

	// wedged somewhere it would twitch on: what touches something tires in time
	float fCalm = m_fAge < 1.5f ? 1.0f : 1.0f - (m_fAge - 1.5f) * 4.0f * fTime;
	if (fCalm < 0.5f)
		fCalm = 0.5f;

	for (i = 0; i < NUM_P; i++)
	{
		m_aVel[i] = (m_aPos[i] - aWas[i]) * (1.0f / fTime);
		if (m_aGround[i])
		{
			// it rubs along
			float f = 1.0f - (m_fLoose > 0.0f ? 2.0f : 9.0f) * fTime;
			if (f < 0.0f) f = 0.0f;
			m_aVel[i].x *= f;
			m_aVel[i].z *= f;
			if (m_aVel[i].y > 0.0f)
				m_aVel[i].y *= 0.5f;
		}
		if (m_aTouch[i])
			m_aVel[i] = m_aVel[i] * fCalm;
	}
	// M-P5-45: who hangs from a hand swings out, and does not turn about it for ever: his
	// speed comes to the hand's, by the player's own time
	if (IsHeld())
	{
		float f = (float)exp(-3.2f * P5Bullet_RealTime(fTime));
		for (i = 0; i < NUM_P; i++)
			m_aVel[i] = m_vHeld + (m_aVel[i] - m_vHeld) * f;
	}
	Tame(fTime);
	Gather();
}

void CP5Ragdoll::Solve()
{
	Spine();
	const float fEase = Ease();
	for (int i = 0; i < m_nBones; i++)
	{
		const Bone& bone = m_aBones[i];
		if (!Whole(bone.a) || !Whole(bone.b))
			continue;
		LTVector    v = m_aPos[bone.b] - m_aPos[bone.a];
		float       f = Len(v);
		// (M-P5-43: what the pose had is let go of by and by)
		float       fMin = bone.fWas < bone.fMin ? bone.fWas + (bone.fMin - bone.fWas) * fEase : bone.fMin;
		float       fMax = bone.fWas > bone.fMax ? bone.fWas + (bone.fMax - bone.fWas) * fEase : bone.fMax;
		float       fWant = f < fMin ? fMin : f > fMax ? fMax : f;

		if (f == fWant || f < 0.001f)
			continue;

		// a foot he stands on does not give
		float fA = m_fStand > 0.0f && bone.a >= P_FOOTL ? 0.03f : s_aLight[bone.a];
		float fB = m_fStand > 0.0f && bone.b >= P_FOOTL ? 0.03f : s_aLight[bone.b];

		v = v * ((f - fWant) / f / (fA + fB));
		m_aPos[bone.a] = m_aPos[bone.a] + v * fA;
		m_aPos[bone.b] = m_aPos[bone.b] - v * fB;
	}

	LTVector vRight = Unit(m_aPos[P_HIPR] - m_aPos[P_HIPL], LTVector(1, 0, 0));
	if (Whole(P_FOOTL))
		Knee(P_HIPL, P_KNEEL, P_FOOTL, vRight);
	if (Whole(P_FOOTR))
		Knee(P_HIPR, P_KNEER, P_FOOTR, vRight);
	LimitLegs();
	Hang();

	// M-P5-41: a hand that holds on stays there, and the arm hangs on it
	for (int h = 0; h < 2; h++)
		if (m_aHold[h].eIs == H_HOLDS && Whole(P_HANDL + h))
			m_aPos[P_HANDL + h] = m_aHold[h].vAt;
}

// ----------------------------------------------------------------------- //
//
//	M-P5-23: he does not just drop.  For a second or two after a shot that
//	is not to the head there is some strength left: his trunk is held over
//	his feet, he steps after his balance where the shot pushes him, a hand
//	goes to the wound.  Then the legs give, and he holds on a while, lying.
//
// ----------------------------------------------------------------------- //

bool CP5Ragdoll::Floor(const LTVector& vAt, float* pY)
{
	LTVector vNormal, vPoint;

	if (!Ray(vAt + LTVector(0, 26.0f, 0), vAt - LTVector(0, 34.0f, 0), &vNormal, &vPoint) || vNormal.y < 0.6f)
		return false;
	*pY = vPoint.y;
	return true;
}

// He is hit at vAt, on nNode: pushed there most, and that is what he holds.
void CP5Ragdoll::Hit(int nNode, const LTVector& vAt, const LTVector& vPush, bool bFirst)
{
	int i;

	// M-P5-31: the trunk takes a hit as one, wherever it is, and swings little
	// about it: as hard as ever, but not the hips from under the chest
	float aHow[NUM_P], fTrunk = 0.0f, fHeavy = 0.0f;
	for (i = 0; i < NUM_P; i++)
	{
		float f = Len(m_aPos[i] - vAt) / 20.0f;
		aHow[i] = (bFirst ? 0.5f : 1.0f) * (float)exp(-f * f);
		if (i < c_nTrunk)
		{
			fTrunk += aHow[i] / s_aLight[i];
			fHeavy += 1.0f / s_aLight[i];
		}
	}
	float fOne = s_vtSpine.GetFloat() * 0.8f;
	fOne = fOne < 0.0f ? 0.0f : fOne > 0.95f ? 0.95f : fOne;
	for (i = 0; i < NUM_P; i++)
	{
		if (i < c_nTrunk)
			aHow[i] += (fTrunk / fHeavy - aHow[i]) * fOne;
		m_aVel[i] = m_aVel[i] + vPush * aHow[i];
	}

	LTVector vIn = vAt - m_aNodePos[nNode];
	const Mat3& r = m_aNodeRot[nNode];
	float fScale = Dot(r.x, r.x);
	m_nWound = nNode;
	m_vWound = fScale > 0.0001f ? r.Transposed().Mul(vIn) * (1.0f / fScale) : LTVector(0, 0, 0);

	// the hand that is free (the right one has the gun), unless it is its own arm
	m_nHand = nNode == N_ARMUL || nNode == N_ARMLL || nNode == N_HANDL || nNode == N_CLAVL ? P_HANDR : P_HANDL;
	if (nNode == N_LEGLL || nNode == N_LEGLR || nNode == N_FOOTL || nNode == N_FOOTR || nNode == N_HEAD)
		m_nHand = -1;		// (out of reach)
	if (m_nHand >= 0 && !Whole(m_nHand))
		m_nHand = -1;
}

// M-P5-24: another place he bleeds from; the oldest dries when there are too many
void CP5Ragdoll::Wound(int nNode, const LTVector& vAt, const LTVector& vOut, bool bStump)
{
	const Mat3& r = m_aNodeRot[nNode];
	float       fScale = Dot(r.x, r.x);
	int         n = m_nWounds % c_nWounds;

	if (fScale < 0.0001f)
		return;
	m_nWounds++;
	m_aWounds[n].nNode = nNode;
	m_aWounds[n].nPatch = bStump ? -1 : P5Blood_NewPatch();
	m_aWounds[n].vAt = r.Transposed().Mul(vAt - m_aNodePos[nNode]) * (1.0f / fScale);
	m_aWounds[n].vOut = r.Transposed().Mul(vOut) * (1.0f / fScale);
	m_aWounds[n].fAge = 0.0f;
}

void CP5Ragdoll::Bleed(float fTime)
{
	if (P5Blood_Amount() <= 0.0f)
		return;

	m_fDrip -= fTime;
	for (int i = 0; i < m_nWounds && i < c_nWounds; i++)
	{
		const Mat3& r = m_aNodeRot[m_aWounds[i].nNode];
		LTVector    vAt = m_aNodePos[m_aWounds[i].nNode] + r.Mul(m_aWounds[i].vAt);
		float       fWas = m_aWounds[i].fAge, fAge = m_aWounds[i].fAge += fTime;

		// the cloth soaks, for as long as he can be seen to lie there
		bool bStump = m_aWounds[i].nPatch < 0;
		if (!bStump)
			P5Blood_Patch(m_aWounds[i].nPatch, vAt, 1.0f + 2.2f * (fAge < 2.5f ? fAge / 2.5f : 1.0f));

		// it comes with the heart's beat, weaker each time
		const float c_fBleeds = bStump ? 7.0f : 4.5f;
		if (fAge < c_fBleeds && (int)(fWas * 28.0f) != (int)(fAge * 28.0f))
		{
			float fBeat = (float)sin(fAge * 11.0f + i * 1.3f);
			if (fBeat > 0.0f)
				P5Blood_Spurt(vAt, Unit(r.Mul(m_aWounds[i].vOut), LTVector(0, 1, 0)), fBeat * (1.0f - fAge / c_fBleeds) * (bStump ? 2.6f : 1.0f));
		}
		if (m_fDrip <= 0.0f && fAge < c_fBleeds)
		{
			P5Blood_Drip(vAt);
			m_fDrip = GetRandom(0.12f, 0.3f);
		}
	}

	// M-P5-32: dragged, thrown or rolling, it leaves a trail
	if (!m_bDone && m_nWounds && m_fStand <= 0.0f && Len(m_aPos[P_WAIST] - m_vSmear) > 15.0f)
	{
		m_vSmear = m_aPos[P_WAIST];
		P5Blood_Smear(m_aNodePos[m_aWounds[0].nNode]);
	}

	if (m_bDone && m_bPool && m_nWounds && Len(m_aPos[P_WAIST] - m_vPool) > 60.0f)
		m_bPool = false;		// (it bleeds where it lies now)
	if (m_bDone && !m_bPool && m_nWounds)
	{
		m_bPool = true;
		m_vPool = m_aPos[P_WAIST];
		P5Blood_Pool(m_aNodePos[m_aWounds[0].nNode]);
	}
}

// M-P5-41: a hand, on its way.  No faster than a man's
void CP5Ragdoll::Reach(int nHand, const LTVector& vTo, float fHow, float fFast, float fTime)
{
	LTVector vWant = (vTo - m_aPos[nHand]) * 14.0f;
	float    f = Len(vWant);

	if (f > fFast)
		vWant = vWant * (fFast / f);
	vWant = vWant + m_aVel[P_WAIST];
	f = 18.0f * fTime * fHow;
	m_aVel[nHand] = m_aVel[nHand] + (vWant - m_aVel[nHand]) * (f < 1.0f ? f : 1.0f);
	m_aVel[nHand].y += c_fGravity * fTime * fHow;
	m_aVel[nHand - 2].y += c_fGravity * 0.6f * fTime * fHow;
}

// What that hand could take hold of: a wall within the arm's reach, or better
// the edge or the top of something as high as his hips to his shoulders
bool CP5Ragdoll::Handhold(int nSide, const LTVector& vGoing, LTVector* pAt, LTVector* pOut, bool* pLedge) const
{
	LTVector vShoulder = m_aPos[P_SHL + nSide], vNormal, vPoint, vSide = m_aPos[P_SHR] - m_aPos[P_SHL];
	float    fArm = Dist(P_SHL, P_ELL) + Dist(P_ELL, P_HANDL), fBest = 1000.0f;

	vSide.y = 0.0f;
	vSide = Unit(vSide, m_vRight) * (nSide ? 1.0f : -1.0f);
	LTVector vFront = Cross(m_vRight, LTVector(0, -1, 0)) * m_fKnee;
	LTVector aDirs[6] = { vGoing, vGoing + vSide * 0.7f, vSide, vSide + vFront * 0.8f, vFront + vSide * 0.3f, vSide - vFront * 0.5f };

	for (int i = 0; i < 6; i++)
	{
		LTVector vDir = Unit(aDirs[i], vSide);
		// (across his own body it does not go)
		if (Dot(vDir, vSide) < -0.55f)
			continue;
		float fToo = 6.0f * i;				// how much he would rather another

		LTVector vOver = vShoulder + vDir * (fArm * 0.72f) + LTVector(0, 3.0f, 0);
		if (!Ray(vShoulder, vOver, &vNormal, &vPoint) &&
			Ray(vOver, vOver - LTVector(0, fArm * 1.0f, 0), &vNormal, &vPoint) && vNormal.y > 0.7f)
		{
			// (the floor he stands on is none; one he falls past is)
			LTVector vAt = vPoint + vNormal * c_fRadius;
			float    f = Len(vAt - vShoulder) * 0.4f + fToo - 12.0f;
			if (f < fBest && vAt.y > (m_aPos[P_FOOTL].y < m_aPos[P_FOOTR].y ? m_aPos[P_FOOTL].y : m_aPos[P_FOOTR].y) + 22.0f && Len(vAt - vShoulder) < fArm)
			{
				fBest = f;
				*pAt = vAt;
				*pOut = vNormal;
				*pLedge = true;
			}
		}
		for (int k = 0; k < 2; k++)
			if (Ray(vShoulder, vShoulder + vDir * (fArm * 1.05f) + LTVector(0, k ? -fArm * 0.35f : fArm * 0.12f, 0), &vNormal, &vPoint) && fabs(vNormal.y) < 0.5f)
			{
				LTVector vAt = vPoint + vNormal * c_fRadius;
				float    f = Len(vAt - vShoulder) * 0.5f + fToo + (k ? 3.0f : 0.0f);
				if (f < fBest && Len(vAt - vShoulder) < fArm)
				{
					fBest = f;
					*pAt = vAt;
					*pOut = vNormal;
					*pLedge = false;
				}
			}
	}
	return fBest < 1000.0f;
}

// ----------------------------------------------------------------------- //
//
//	M-P5-41: he does not want to go down.  Staggering he makes for a wall
//	that is near, and puts a hand to it or to whatever stands there; it holds
//	him up a little longer, slides down as he weakens, and lets go.  When the
//	legs give he snatches at anything within reach once more, an edge he goes
//	over too; and where there is nothing his arms go out for balance, and then
//	to the floor before him, and take some of the fall.  No more than a man's
//	arms do: what pulls harder tears them loose.
//
// ----------------------------------------------------------------------- //

void CP5Ragdoll::Catch(float fTime)
{
	float fHow = s_vtCatch.IsInitted() ? s_vtCatch.GetFloat() : 1.0f;
	bool  bUp = m_fStand > 0.0f, bFalls = !bUp && m_fFall < 1.3f;
	int   i, h;

	if (!(fHow > 0.0f) || m_fStandAll <= 0.0f && !bFalls)
	{
		LetGo();
		return;
	}
	if (fHow > 3.0f)
		fHow = 3.0f;

	LTVector vVel(0, 0, 0);
	for (i = 0; i < c_nTrunk; i++)
		vVel = vVel + m_aVel[i] * (1.0f / c_nTrunk);
	LTVector vGoing(vVel.x, 0, vVel.z);
	vGoing = Len(vGoing) > 14.0f ? Unit(vGoing, m_vWay) : m_vWay;
	float fArm = Dist(P_SHL, P_ELL) + Dist(P_ELL, P_HANDL);
	int   nHolds = 0;

	// a wall he could get to: one or two steps
	if (bUp)
	{
		m_fNear -= fTime;
		if (m_fNear <= 0.0f)
		{
			float fBest = fArm * 2.6f;
			m_fNear = 0.16f;
			m_vNear = LTVector(0, 0, 0);
			for (i = 0; i < 8; i++)
			{
				LTVector vNormal, vPoint, vDir((float)cos(i * 0.785398f), 0, (float)sin(i * 0.785398f));
				if (Dot(vDir, vGoing) > -0.4f && Ray(m_aPos[P_NECK], m_aPos[P_NECK] + vDir * fBest, &vNormal, &vPoint) && fabs(vNormal.y) < 0.5f)
				{
					fBest = Len(vPoint - m_aPos[P_NECK]);
					m_vNear = Unit(LTVector(-vNormal.x, 0, -vNormal.z), vDir);
				}
			}
			if (fBest < fArm * 0.8f)
				m_vNear = LTVector(0, 0, 0);		// (near enough)
		}
	}

	for (h = 0; h < 2; h++)
	{
		Hold& hold = m_aHold[h];
		int   nHand = P_HANDL + h, nShoulder = P_SHL + h;

		if (!Whole(nHand) || !bUp && !bFalls && hold.eIs != H_HOLDS)
		{
			hold.eIs = H_SPENT;
			continue;
		}
		if (hold.eIs == H_HOLDS)
		{
			// it weakens, and slides, faster and faster
			LTVector vNormal, vPoint;
			hold.fFor -= fTime * (bUp ? 1.0f : 1.3f);
			// (what he has left in that arm is for when the legs give)
			if (bUp && hold.fFor < 0.75f)
				hold.fFor = hold.fAll < 0.75f ? hold.fAll : 0.75f;
			float fWeak = 1.0f - hold.fFor / hold.fAll;
			float fSlides = hold.bLedge ? 0.0f : ((bUp ? 5.0f : 30.0f) + 95.0f * fWeak * fWeak) * fTime;
			// down with him, when the arm is as long as it gets
			if (!hold.bLedge && hold.vAt.y > m_aPos[nShoulder].y && Len(hold.vAt - m_aPos[nShoulder]) > fArm * 0.96f)
				fSlides += 150.0f * fTime;
			hold.vAt.y -= fSlides;
			hold.fWent += fSlides;
			bool bThere = Ray(hold.vAt + hold.vOut * 5.0f, hold.vAt - hold.vOut * 9.0f, &vNormal, &vPoint);
			if (bThere)
				hold.vAt = vPoint + vNormal * c_fRadius;
			if (hold.bWet && hold.fWent > 3.5f)
			{
				hold.fWent = 0.0f;
				P5Blood_Hand(hold.vAt, hold.vOut);
			}
			if (!bThere || hold.fFor <= 0.0f || Len(hold.vAt - m_aPos[nShoulder]) > fArm * 1.12f || m_aGround[nShoulder])
			{
				hold.eIs = H_SPENT;
				continue;
			}
			nHolds++;

			// what it does for him: it steadies him, and carries some of his weight
			float s = hold.fFor / hold.fAll * 1.6f;
			s = (s > 1.0f ? 1.0f : s) * m_fHope;
			for (i = 0; i < c_nTrunk; i++)
			{
				float f = 1.0f - 2.6f * s * fTime;
				m_aVel[i].x *= f;
				m_aVel[i].z *= f;
				if (!bUp && m_aVel[i].y < 0.0f)
					m_aVel[i].y += c_fGravity * 0.5f * s * fTime;
			}
			continue;
		}
		if (hold.eIs == H_REACHES)
		{
			hold.fFor -= fTime;
			if (hold.fFor <= 0.0f || Len(hold.vAt - m_aPos[nShoulder]) > fArm * 1.15f)
			{
				hold.eIs = H_FREE;
				hold.fLook = 0.1f;
				continue;
			}
			// (he moves, and with him what is near)
			hold.fLook -= fTime;
			if (hold.fLook <= 0.0f)
			{
				hold.fLook = 0.07f;
				Handhold(h, vGoing, &hold.vAt, &hold.vOut, &hold.bLedge);
			}
			Reach(nHand, hold.vAt, 1.0f, 430.0f, fTime);
			if (Len(hold.vAt - m_aPos[nHand]) < (bUp ? 6.5f : 8.5f))
			{
				hold.eIs = H_HOLDS;
				hold.fFor = hold.fAll = GetRandom(1.0f, 2.1f) * m_fHope * fHow * (bUp ? 1.0f : 0.8f);
				hold.fWent = 3.6f;			// (a print where it first is)
				if (bUp && !m_bLent)
				{
					// there is a moment more in him
					float fMore = hold.fAll * 0.7f;
					m_bLent = true;
					m_fStand += fMore;
					m_fStandAll = m_fStand > m_fStandAll ? m_fStand : m_fStandAll;
					m_fHold += fMore;
					m_nSteps = m_nSteps > 3 ? 3 : m_nSteps;
				}
				if (m_fHold < hold.fAll + 0.7f)
					m_fHold = hold.fAll + 0.7f;
			}
			continue;
		}

		// the hand on the wound stays there while the other has hold of something; else it may let go of it
		bool bWound = nHand == m_nHand && (bUp || m_bBoth);
		hold.fLook -= fTime;
		bool bOther = m_aHold[1 - h].eIs == H_REACHES || m_aHold[1 - h].eIs == H_HOLDS;
		if (hold.eIs == H_FREE && (!bWound || !bOther && m_fSince > 0.45f) && hold.fLook <= 0.0f && (!bUp || m_fStandAll - m_fStand > 0.1f))
		{
			hold.fLook = 0.07f;
			if (Handhold(h, vGoing, &hold.vAt, &hold.vOut, &hold.bLedge))
			{
				hold.eIs = H_REACHES;
				hold.fFor = 0.45f;
				continue;
			}
		}
		if (hold.eIs == H_SPENT || bWound)
			continue;

		LTVector vSide = Unit(LTVector(m_aPos[P_SHR].x - m_aPos[P_SHL].x, 0, m_aPos[P_SHR].z - m_aPos[P_SHL].z), m_vRight) * (h ? 1.0f : -1.0f);
		if (bUp)
		{
			// nothing there: the arm goes out for balance (or to the wound: Muscles)
			if (!m_bBoth && m_nWound != N_NECK)
				Reach(nHand, m_aPos[nShoulder] + vSide * (fArm * 0.66f) + vGoing * (fArm * 0.25f) +
					  LTVector(0, (float)sin(m_fSince * 8.0f + h * 2.0f) * 7.0f - 5.0f, 0), 0.45f, 260.0f, fTime);
			continue;
		}

		// to the floor before him, and what the arm can take of the fall
		LTVector vTo = m_aPos[nShoulder] + vGoing * (fArm * 0.55f) + vSide * 4.0f, vNormal, vPoint;
		if (m_aGround[P_NECK] || m_fBrace <= 0.0f || !Ray(vTo, vTo - LTVector(0, fArm * 2.2f, 0), &vNormal, &vPoint))
			continue;
		Reach(nHand, vPoint + LTVector(0, c_fRadius, 0), 0.8f, 380.0f, fTime);
		if (m_aGround[nHand] && m_aVel[nShoulder].y < 0.0f)
		{
			m_fBrace -= fTime * 0.5f;
			m_aVel[nShoulder].y += c_fGravity * 0.8f * m_fHope * fTime;
			m_aVel[P_NECK].y += c_fGravity * 0.45f * m_fHope * fTime;
		}
	}

	// towards that wall, till a hand is on it
	if (bUp && !nHolds)
		for (i = 0; i < c_nTrunk; i++)
			m_aVel[i] = m_aVel[i] + m_vNear * (120.0f * fTime);
}

void CP5Ragdoll::Muscles(float fTime)
{
	int i;

	if (m_fHold <= 0.0f)
	{
		LetGo();
		return;
	}
	m_fHold -= fTime;
	Catch(fTime);

	// the hand to the wound; both, some of them, if the other finds nothing
	for (int k = 0; k < 2; k++)
	{
		int nHand = k ? P_HANDL + P_HANDR - m_nHand : m_nHand;
		if (m_nHand < 0 || !Whole(nHand) || m_aHold[nHand - P_HANDL].eIs == H_REACHES || m_aHold[nHand - P_HANDL].eIs == H_HOLDS)
			continue;
		if (k && (!m_bBoth && m_nWound != N_NECK || m_nWound != N_CHEST && m_nWound != N_PELVIS && m_nWound != N_NECK))
			continue;
		LTVector vTo = m_aNodePos[m_nWound] + m_aNodeRot[m_nWound].Mul(m_vWound) - m_aPos[nHand];
		if (k)
			vTo = vTo + LTVector(0, m_nWound == N_NECK ? 1.0f : -3.5f, 0);
		if (Len(vTo) < 7.0f)
			m_aHold[nHand - P_HANDL].bWet = true;
		LTVector vWant = vTo * 14.0f;
		float    f = Len(vWant), fGrip = m_fHold > 0.8f ? 1.0f : m_fHold / 0.8f;

		if (f > 330.0f)
			vWant = vWant * (330.0f / f);
		vWant = vWant + m_aVel[P_WAIST];
		f = 16.0f * fTime * fGrip;
		m_aVel[nHand] = m_aVel[nHand] + (vWant - m_aVel[nHand]) * (f < 1.0f ? f : 1.0f);
		m_aVel[nHand].y += c_fGravity * fTime * fGrip;
		m_aVel[nHand - 2].y += c_fGravity * 0.6f * fTime * fGrip;
	}

	if (m_fStand <= 0.0f)
	{
		// lying, he draws up a knee and lets it go
		int   nKnee = m_nWound == N_LEGUR || m_nWound == N_LEGLR ? P_KNEER : P_KNEEL;
		float f = (float)sin(m_fHold * 3.5f) * (m_fHold > 1.0f ? 1.0f : m_fHold);

		if (f > 0.0f && m_aGround[P_HIPL] && m_aGround[P_HIPR])
			m_aVel[nKnee] = m_aVel[nKnee] + Unit(m_aPos[P_WAIST] - m_aPos[nKnee], LTVector(0, 1, 0)) * (f * 900.0f * fTime);
		return;
	}

	static const int s_aTrunk[7] = { P_HIPL, P_HIPR, P_WAIST, P_SHL, P_SHR, P_NECK, P_HEAD };
	LTVector vHips = Middle(m_aPos), vVel(0, 0, 0), vFeet;

	m_fStand -= fTime;
	for (i = 0; i < 5; i++)
		vVel = vVel + m_aVel[s_aTrunk[i]] * 0.2f;

	// what he stands on, and where his weight is going
	vFeet = m_nStep < 0 ? (m_aFoot[0] + m_aFoot[1]) * 0.5f : m_aFoot[1 - m_nStep];
	LTVector vGoing = vHips + vVel * 0.25f - vFeet;
	vGoing.y = 0.0f;
	float fOff = Len(vGoing), fTall = vHips.y - vFeet.y;

	if (m_nStep < 0 && fOff > 9.0f)
	{
		// the foot that is behind goes there
		int      n = Dot(m_aFoot[0] - m_aFoot[1], vGoing) < 0.0f ? 0 : 1;
		LTVector vSide = m_vRight * ((n ? 0.6f : -0.6f) * Dist(P_HIPL, P_HIPR));
		LTVector vTo = vHips + vVel * 0.38f + vSide, vStep, vNormal, vPoint;
		float    fFloor;

		vTo.y = m_aFoot[n].y;
		vStep = vTo - m_aFoot[n];
		fOff = Len(vStep);
		if (fOff > 46.0f)
			vTo = m_aFoot[n] + vStep * (46.0f / fOff);
		if (Ray(vHips, LTVector(vTo.x, vHips.y - 12.0f, vTo.z), &vNormal, &vPoint))
			vTo = LTVector(vPoint.x + vNormal.x * 9.0f, vTo.y, vPoint.z + vNormal.z * 9.0f);

		if (++m_nSteps > 6 || !Floor(vTo, &fFloor))
			m_fStand = 0.0f;			// (nothing to step on)
		else
		{
			m_nStep = n;
			m_fStep = 0.0f;
			m_vStepFrom = m_aFoot[n];
			m_vStepTo = LTVector(vTo.x, fFloor + m_fAnkle, vTo.z);
		}
	}

	if (m_fStand <= 0.0f || fTall < m_fTall * 0.5f || fTall > m_fTall * 1.4f)
	{
		// the legs give, and over he goes
		m_fStand = 0.0f;
		for (i = 0; i < 7; i++)
			m_aVel[s_aTrunk[i]] = m_aVel[s_aTrunk[i]] + m_vWay * (s_aTrunk[i] < P_SHL ? 15.0f : 45.0f);
		return;
	}

	// his strength goes in the second half
	float s = m_fStand / m_fStandAll * 2.0f;
	if (s > 1.0f) s = 1.0f;

	// his feet push against where his weight goes, as far as they reach
	LTVector vPress = vHips + vVel * 0.25f - vFeet;
	vPress.y = 0.0f;
	vPress = vPress * 2.0f;
	fOff = Len(vPress);
	if (fOff > 9.0f)
		vPress = vPress * (9.0f / fOff);

	LTVector vPull = vHips - vFeet - vPress;
	vPull = vPull * 16.0f - vVel * 1.5f;
	vPull.y = c_fGravity + ((m_fTall * (0.72f + 0.25f * s) - fTall) * 170.0f - vVel.y * 22.0f) * (0.4f + 0.6f * s);
	for (i = 0; i < 7; i++)
		m_aVel[s_aTrunk[i]] = m_aVel[s_aTrunk[i]] + vPull * fTime;

	// upright, bent over the wound a little, more as he weakens
	LTVector vFront = Cross(m_vRight, LTVector(0, -1, 0)) * m_fKnee;
	LTVector vUp = Unit(LTVector(0, 1, 0) + vFront * ((m_nWound == N_PELVIS ? 0.32f : 0.18f) + 0.35f * (1.0f - s)), LTVector(0, 1, 0));
	LTVector vBack = (vHips + LTVector(0, 1, 0) * Len(m_aPos[P_WAIST] - vHips) - m_aPos[P_WAIST]) * 150.0f - (m_aVel[P_WAIST] - Middle(m_aVel)) * 14.0f;
	LTVector vNeck = (m_aPos[P_WAIST] + vUp * Dist(P_WAIST, P_NECK) - m_aPos[P_NECK]) * 110.0f - (m_aVel[P_NECK] - m_aVel[P_WAIST]) * 11.0f;
	LTVector vHead = (m_aPos[P_NECK] + vUp * Dist(P_NECK, P_HEAD) - m_aPos[P_HEAD]) * 110.0f - (m_aVel[P_HEAD] - m_aVel[P_NECK]) * 11.0f;

	m_aVel[P_WAIST] = m_aVel[P_WAIST] + vBack * (fTime * s);
	m_aVel[P_NECK] = m_aVel[P_NECK] + vNeck * (fTime * s);
	m_aVel[P_SHL] = m_aVel[P_SHL] + vNeck * (fTime * s);
	m_aVel[P_SHR] = m_aVel[P_SHR] + vNeck * (fTime * s);
	m_aVel[P_HEAD] = m_aVel[P_HEAD] + (vHead + vNeck) * (fTime * s);

	// (that is his own doing and moves him nowhere; the shot does)
	LTVector vNone = (vBack + vNeck * 4.0f + vHead) * (s / 7.0f) - m_vWay * 50.0f;
	vNone.y = 0.0f;
	for (i = 0; i < 7; i++)
		m_aVel[s_aTrunk[i]] = m_aVel[s_aTrunk[i]] - vNone * fTime;

	// facing as he did, the shoulders less so
	static const int s_aPair[2][2] = { { P_HIPL, P_HIPR }, { P_SHL, P_SHR } };
	for (i = 0; i < 2; i++)
	{
		int      a = s_aPair[i][0], b = s_aPair[i][1];
		LTVector v = (m_vRight * Dist(a, b) - (m_aPos[b] - m_aPos[a])) * (i ? 45.0f : 90.0f) - (m_aVel[b] - m_aVel[a]) * (i ? 6.0f : 9.0f);

		v = v * (0.5f * fTime * s);
		m_aVel[a] = m_aVel[a] - v;
		m_aVel[b] = m_aVel[b] + v;
	}
}

// the feet, while he stands: where they were put, or on their way
void CP5Ragdoll::Feet(float fTime)
{
	if (m_fStand <= 0.0f)
		return;

	if (m_nStep >= 0)
	{
		m_fStep += fTime / 0.24f;
		if (m_fStep >= 1.0f)
		{
			m_aFoot[m_nStep] = m_vStepTo;
			m_nStep = -1;
		}
		else
		{
			float f = m_fStep * m_fStep * (3.0f - 2.0f * m_fStep);
			m_aFoot[m_nStep] = m_vStepFrom + (m_vStepTo - m_vStepFrom) * f + LTVector(0, (float)sin(m_fStep * 3.14159f) * 8.0f, 0);
		}
	}
	m_aPos[P_FOOTL] = m_aFoot[0];
	m_aPos[P_FOOTR] = m_aFoot[1];
}

// The pelvis's own right, up and front.
bool CP5Ragdoll::Pelvis(LTVector* pRight, LTVector* pUp, LTVector* pFront) const
{
	LTVector vNone(0, 0, 0);

	*pRight = Unit(m_aPos[P_HIPR] - m_aPos[P_HIPL], vNone);
	*pUp = m_aPos[P_WAIST] - Middle(m_aPos);
	*pUp = Unit(*pUp - *pRight * Dot(*pUp, *pRight), vNone);
	*pFront = Cross(*pRight, *pUp * -1.0f) * m_fKnee;
	return Dot(*pFront, *pFront) > 0.5f;
}

// M-P5-25: as he goes down there is some strength in his legs yet: they stay
// beside each other, a little bent, and do not fly about.  It leaves him in
// two seconds, and what one leg is pulled by, the hips are pulled back by.
void CP5Ragdoll::HoldLegs(float fTime)
{
	LTVector vRight, vUp, vFront;
	float    fLegs = s_vtLegs.GetFloat();

	if (m_fStand > 0.0f)
	{
		m_fFall = 0.0f;
		return;
	}
	m_fFall += fTime;

	// M-P5-41: legs do not stay up a wall that he came down by; they tip over, to one side
	if (m_fFall > 0.5f && m_fFall < 3.0f && m_aGround[P_NECK] + m_aGround[P_WAIST] + m_aGround[P_HIPL] + m_aGround[P_HIPR] + m_aGround[P_SHL] + m_aGround[P_SHR] > 0)
	{
		LTVector vTip = m_aPos[P_HIPR] - m_aPos[P_HIPL];
		float    fUp = (m_aPos[P_FOOTL].y + m_aPos[P_FOOTR].y - m_aPos[P_HIPL].y - m_aPos[P_HIPR].y) * 0.5f;

		vTip.y = 0.0f;
		vTip = Unit(vTip, m_vRight) * (m_fHope > 0.9f ? 1.0f : -1.0f);
		if (fUp > 12.0f)
			for (int k = P_KNEEL; k <= P_FOOTR; k++)
				if (Whole(k))
					m_aVel[k] = m_aVel[k] + vTip * ((k < P_FOOTL ? 330.0f : 660.0f) * fTime);
	}

	float f = (1.0f - m_fFall / 2.2f) * (fLegs > 3.0f ? 3.0f : fLegs);
	if (f <= 0.0f || !Pelvis(&vRight, &vUp, &vFront))
		return;

	LTVector vHips = Middle(m_aVel);
	float    fAll = f;
	for (int i = 0; i < 2; i++)
	{
		int      nHip = P_HIPL + i, nKnee = P_KNEEL + i, nFoot = P_FOOTL + i;
		if (!Whole(nKnee))
			continue;
		// (going over backwards he does not kick them up, M-P5-41)
		float fHigh = m_aPos[nFoot].y - m_aPos[nHip].y;
		f = fAll * (fHigh > 0.0f ? 0.1f : fHigh < -20.0f ? 1.0f : 0.1f - fHigh * 0.045f);
		for (int j = nKnee; j <= nFoot; j += nFoot - nKnee)
		{
			LTVector v = m_aVel[j] - vHips;
			float    fMost = j == nKnee ? 190.0f : 280.0f, fIs = Len(v);
			if (v.y > 0.0f && fIs > fMost)
				m_aVel[j] = vHips + v * (fMost / fIs);
		}
		LTVector vSide = vRight * (i ? 0.09f : -0.09f);
		LTVector vThigh = m_aPos[nHip] + Unit(vFront * 0.36f - vUp * 0.93f + vSide, vUp) * m_aThigh[i];
		LTVector vShin = m_aPos[nKnee] + Unit(vFront * -0.12f - vUp * 0.99f + vSide * 0.5f, vUp) * m_aShin[i];
		LTVector a = ((vThigh - m_aPos[nKnee]) * 85.0f - (m_aVel[nKnee] - vHips) * 9.0f) * (f * fTime);
		LTVector b = ((vShin - m_aPos[nFoot]) * 60.0f - (m_aVel[nFoot] - m_aVel[nKnee]) * 7.0f) * (f * fTime);

		m_aVel[nKnee] = m_aVel[nKnee] + a - b * (s_aLight[nKnee] / s_aLight[nFoot] * 0.5f);
		m_aVel[nFoot] = m_aVel[nFoot] + b;
		for (int k = P_HIPL; k <= P_HIPR; k++)
			m_aVel[k] = m_aVel[k] - (a * (1.0f / s_aLight[nKnee]) + b * (0.5f / s_aLight[nFoot])) * (s_aLight[k] * 0.5f);
	}
}

// How far hips and knees go at all: a thigh little to the side or back, far to
// the front; a shin in line with it, folded back.  It takes hold over a third
// of a second, since a step may have left the legs further apart.
void CP5Ragdoll::LimitLegs()
{
	const float c_fDeg = 3.14159265f / 180.0f;
	LTVector    vRight, vUp, vFront;
	float       fHow = m_fFall / 0.35f;

	if (m_fStand > 0.0f || s_vtLegs.GetFloat() <= 0.0f || !Pelvis(&vRight, &vUp, &vFront))
		return;
	fHow = 0.4f * (fHow > 1.0f ? 1.0f : fHow);

	for (int i = 0; i < 2; i++)
	{
		int   nHip = P_HIPL + i, nKnee = P_KNEEL + i, nFoot = P_FOOTL + i;
		if (!Whole(nKnee))
			continue;
		float fSide = i ? 1.0f : -1.0f;

		// the thigh: how far out, and how far forward of straight down
		LTVector v = Unit(m_aPos[nKnee] - m_aPos[nHip], vUp * -1.0f);
		float    fOut = Dot(v, vRight) * fSide, fAngle = (float)atan2(Dot(v, vFront), -Dot(v, vUp));
		float    fOutTo = fOut < -0.14f ? -0.14f : fOut > 0.36f ? 0.36f : fOut;
		float    fTo = fAngle;

		if (fAngle < -100.0f * c_fDeg)	fTo = 100.0f * c_fDeg;		// (over the top: from the front)
		else if (fAngle < -14.0f * c_fDeg)	fTo = -14.0f * c_fDeg;
		else if (fAngle > 100.0f * c_fDeg)	fTo = 100.0f * c_fDeg;

		float    fFlat = (float)sqrt(1.0f - fOutTo * fOutTo);
		LTVector vTo = vRight * (fOutTo * fSide) + (vFront * (float)sin(fTo) - vUp * (float)cos(fTo)) * fFlat;
		if (fOutTo != fOut || fTo != fAngle)
		{
			LTVector vMove = (m_aPos[nHip] + vTo * m_aThigh[i] - m_aPos[nKnee]) * fHow;

			m_aPos[nKnee] = m_aPos[nKnee] + vMove * 0.75f;
			m_aPos[nFoot] = m_aPos[nFoot] + vMove * 0.5f;
			m_aPos[nHip] = m_aPos[nHip] - vMove * 0.2f;
		}

		if (!Whole(nFoot))
			continue;

		// the shin: in the thigh's plane, folded back by up to 115 degrees
		LTVector w = Unit(m_aPos[nFoot] - m_aPos[nKnee], vTo);
		float    fOut2 = Dot(w, vRight) * fSide, fAngle2 = (float)atan2(Dot(w, vFront), -Dot(w, vUp));
		float    fOut2To = fOut2 < fOutTo - 0.12f ? fOutTo - 0.12f : fOut2 > fOutTo + 0.12f ? fOutTo + 0.12f : fOut2;
		float    fFold = fTo - fAngle2;

		while (fFold > 3.14159265f)	 fFold -= 2.0f * 3.14159265f;
		while (fFold < -3.14159265f) fFold += 2.0f * 3.14159265f;
		float fFoldTo = fFold < -120.0f * c_fDeg ? 115.0f * c_fDeg : fFold < 0.0f ? 0.0f : fFold > 115.0f * c_fDeg ? 115.0f * c_fDeg : fFold;

		if (fOut2To != fOut2 || fFoldTo != fFold)
		{
			float    fA = fTo - fFoldTo, fF = (float)sqrt(1.0f - fOut2To * fOut2To);
			LTVector vShin = vRight * (fOut2To * fSide) + (vFront * (float)sin(fA) - vUp * (float)cos(fA)) * fF;
			LTVector vMove = (m_aPos[nKnee] + vShin * m_aShin[i] - m_aPos[nFoot]) * fHow;

			m_aPos[nFoot] = m_aPos[nFoot] + vMove * 0.75f;
			m_aPos[nKnee] = m_aPos[nKnee] - vMove * 0.2f;
		}
	}
}

// How the first nPoints go and turn as a whole.
bool CP5Ragdoll::Motion(int nPoints, LTVector* pMid, LTVector* pVel, LTVector* pTurn) const
{
	LTVector vMid(0, 0, 0), vVel(0, 0, 0), vTurn(0, 0, 0);
	float    fAll = 0.0f, xx = 0, yy = 0, zz = 0, xy = 0, xz = 0, yz = 0;
	int      i;

	for (i = 0; i < nPoints; i++)
	{
		float m = 1.0f / s_aLight[i];
		vMid = vMid + m_aPos[i] * m;
		vVel = vVel + m_aVel[i] * m;
		fAll += m;
	}
	vMid = vMid * (1.0f / fAll);
	vVel = vVel * (1.0f / fAll);

	for (i = 0; i < nPoints; i++)
	{
		float    m = 1.0f / s_aLight[i];
		LTVector r = m_aPos[i] - vMid;
		vTurn = vTurn + Cross(r, m_aVel[i] - vVel) * m;
		xx += m * (r.y * r.y + r.z * r.z); yy += m * (r.x * r.x + r.z * r.z); zz += m * (r.x * r.x + r.y * r.y);
		xy -= m * r.x * r.y; xz -= m * r.x * r.z; yz -= m * r.y * r.z;
	}

	LTVector a(xx, xy, xz), b(xy, yy, yz), c(xz, yz, zz);
	float    fDet = Dot(a, Cross(b, c));
	if (fDet < 1.0f)
		return false;
	*pMid = vMid;
	*pVel = vVel;
	*pTurn = (Cross(b, c) * vTurn.x + Cross(c, a) * vTurn.y + Cross(a, b) * vTurn.z) * (1.0f / fDet);
	return true;
}

// M-P5-31: hips and chest are each one piece, and between them is a spine, not
// a string: it bends forward some, back and sideways little, and hardly turns.
// Past that the two take each other along, about the waist, each by as much as
// the other is the heavier; where the trunk as a whole is stays as it is.
void CP5Ragdoll::Spine()
{
	float fHow = m_fSpine / 0.15f;
	Mat3  p = Frame(m_aPos[P_HIPR] - m_aPos[P_HIPL], m_aPos[P_WAIST] - Middle(m_aPos));
	Mat3  c = Frame(m_aPos[P_SHR] - m_aPos[P_SHL], m_aPos[P_NECK] - m_aPos[P_WAIST]), to;

	if (!Limit(p, c, 1.0f + 6.0f * (1.0f - Ease()), &to))
		return;

	Mat3 turn = to.Mul(c.Transposed()), back = turn.Transposed();
	fHow = 0.6f * (fHow > 1.0f ? 1.0f : fHow);

	LTVector vWaist = m_aPos[P_WAIST], vAll(0, 0, 0);
	float    fAll = 0.0f;
	int      i;

	for (i = 0; i <= P_HEAD; i++)
	{
		float m = 1.0f / s_aLight[i];
		fAll += m;
		if (i == P_WAIST)
			continue;

		bool     bHips = i < P_WAIST;
		LTVector vMove = (vWaist + (bHips ? back : turn).Mul(m_aPos[i] - vWaist) - m_aPos[i]) * (fHow * (bHips ? 0.6f : 0.4f));
		m_aPos[i] = m_aPos[i] + vMove;
		vAll = vAll + vMove * m;
	}
	vAll = vAll * (1.0f / fAll);
	for (i = 0; i <= P_HEAD; i++)
		m_aPos[i] = m_aPos[i] - vAll;
}

// Whether the chest c is further from the pelvis p than it goes, and where it
// may be then.
bool CP5Ragdoll::Limit(const Mat3& p, const Mat3& c, float fMore, Mat3* pTo) const
{
	const float c_fDeg = 3.14159265f / 180.0f;
	float       fStiff = s_vtSpine.GetFloat();

	if (!(fStiff > 0.0f))
		return false;

	float    fWide = fMore * c_fDeg / (fStiff < 0.25f ? 0.25f : fStiff > 3.0f ? 3.0f : fStiff);
	LTVector vFront = p.z * -m_fKnee;
	float    fOut = Dot(c.y, p.x), fBend = (float)atan2(Dot(c.y, vFront), Dot(c.y, p.y));
	fOut = (float)asin(fOut < -1.0f ? -1.0f : fOut > 1.0f ? 1.0f : fOut);

	float fSide = 9.0f * fWide, fFore = 26.0f * fWide, fBack = 9.0f * fWide, fTurn = 11.0f * fWide;
	float fOutTo = fOut < -fSide ? -fSide : fOut > fSide ? fSide : fOut;
	float fBendTo = fBend < -fBack ? -fBack : fBend > fFore ? fFore : fBend;

	LTVector vUp = p.x * (float)sin(fOutTo) + (vFront * (float)sin(fBendTo) + p.y * (float)cos(fBendTo)) * (float)cos(fOutTo);
	LTVector vRight = Align(p.y, vUp).Mul(p.x), vIs = Align(c.y, vUp).Mul(c.x);
	float    fTwist = (float)atan2(Dot(Cross(vRight, vIs), vUp), Dot(vRight, vIs));
	float    fTwistTo = fTwist < -fTurn ? -fTurn : fTwist > fTurn ? fTurn : fTwist;

	if (fOutTo == fOut && fBendTo == fBend && fTwistTo == fTwist)
		return false;
	*pTo = Frame(vRight * (float)cos(fTwistTo) + Cross(vUp, vRight) * (float)sin(fTwistTo), vUp);
	return true;
}

// and what hips and chest do against each other dies down at once
void CP5Ragdoll::HoldTrunk(float fTime)
{
	LTVector vMid, vVel, vTurn;
	float    f = s_vtSpine.GetFloat();

	m_fSpine += fTime;
	if (!(f > 0.0f) || !Motion(c_nTrunk, &vMid, &vVel, &vTurn))
		return;

	f = 1.0f - (float)exp(-28.0f * (f > 3.0f ? 3.0f : f) * fTime);
	for (int i = 0; i < c_nTrunk; i++)
		m_aVel[i] = m_aVel[i] + (vVel + Cross(vTurn, m_aPos[i] - vMid) - m_aVel[i]) * f;
}

// The body moves as one, and what its parts do besides dies down: heavy flesh,
// not a string of beads.  How it goes and turns as a whole stays as it is.
void CP5Ragdoll::Stiffen(float fTime)
{
	LTVector vMid, vVel, vTurn;
	int      i;

	if (!Motion(NUM_P, &vMid, &vVel, &vTurn))
		return;

	float f = 6.0f * s_vtWeight.GetFloat() * (m_fStand > 0.0f ? 0.4f : 1.0f) * fTime;
	if (f > 0.6f) f = 0.6f;
	if (f < 0.0f) f = 0.0f;

	// once down it lies: the more of it touches the ground, the less it rolls on
	float fDown = 0.0f;
	if (m_fStand <= 0.0f)
	{
		for (i = 0; i < NUM_P; i++)
			if (m_aGround[i])
				fDown += (m_fLoose > 0.0f ? 0.1f : 1.6f) * s_vtWeight.GetFloat() * fTime;
		if (fDown > 0.4f) fDown = 0.4f;
		if (fDown < 0.0f) fDown = 0.0f;
	}
	LTVector vSlow(vVel.x * fDown, vVel.y > 0.0f ? vVel.y * fDown : 0.0f, vVel.z * fDown);

	for (i = 0; i < NUM_P; i++)
	{
		LTVector vRoll = Cross(vTurn, m_aPos[i] - vMid);
		m_aVel[i] = m_aVel[i] + (vVel + vRoll - m_aVel[i]) * f - vRoll * fDown - vSlow;
	}
}

// The player's bullet: the engine's own idea of where the body is does not
// know the ragdoll, so what it meets is looked for here.
void CP5Ragdoll::Shot(const LTVector& vFrom, const LTVector& vDir, float fRange, float fDamage, bool bLight)
{
	LTVector vAt, vNormal, vPoint;
	float    fBest = fRange;
	int      i, nBest = -1;

	ShotOff(vFrom, vDir, fRange, fDamage, bLight);
	for (i = 0; i < c_nParts; i++)
	{
		if (!Whole(s_aParts[i].b) || s_aParts[i].nNode == N_HEAD && m_aOff[C_HEAD].bOff)
			continue;

		// the nearest the line and the bone come to each other
		LTVector a = m_aPos[s_aParts[i].a], u = m_aPos[s_aParts[i].b] - a, w = a - vFrom;
		float    uu = Dot(u, u), ud = Dot(u, vDir), uw = Dot(u, w), dw = Dot(vDir, w), k = uu - ud * ud;
		float    t = k > 0.001f ? (ud * dw - uw) / k : 0.0f;

		t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
		LTVector p = a + u * t;
		float    d = Dot(p - vFrom, vDir);
		if (d > 0.0f && d < fBest && Len(vFrom + vDir * d - p) < s_aParts[i].fRadius)
		{
			fBest = d;
			nBest = i;
			vAt = p;
		}
	}
	if (nBest < 0 || Ray(vFrom, vAt, &vNormal, &vPoint))
		return;
	{
		// (what is shot at once, as from a shotgun, is one)
		static float s_fHeard = -1.0f;
		float fNow = g_pLTClient->GetTime();
		if (fNow < s_fHeard || fNow - s_fHeard > 0.04f)
			BodyHeard(GetRandom(0, 1) ? "Guns\\Snd\\impacts\\flesh\\impact1.wav" : "Guns\\Snd\\impacts\\flesh\\impact2.wav", vAt, 700.0f, 75.0f, GetRandom(0.92f, 1.08f));
		s_fHeard = fNow;
	}

	float f = fDamage / 40.0f;
	f = (f < 0.6f ? 0.6f : f > 2.0f ? 2.0f : f) * 170.0f * s_vtForce.GetFloat();

	bool bStood = m_fStand > 0.0f, bHeld = m_fHold > 0.0f;
	LTVector vPush = vDir * f;
	int  nLies = 0;

	// M-P5-26: one that lies there is thrown up and along, not into the floor
	for (i = 0; i < NUM_P; i++)
		nLies += m_aGround[i] || m_bDone;
	if (!bStood && nLies > 4)
	{
		LTVector vAlong = Unit(LTVector(vDir.x, 0, vDir.z), LTVector(0, 1, 0));
		vPush = (vAlong * 0.9f + LTVector(0, 0.75f, 0)) * (f * 1.05f);
		for (i = 0; i < NUM_P; i++)
			m_aVel[i] = m_aVel[i] + vPush * 0.28f;
		Wake(0.45f);
	}
	int  nWound = m_nWound, nHand = m_nHand, nNode = s_aParts[nBest].nNode;
	LTVector vWound = m_vWound;

	Hit(nNode, vAt - vDir * (s_aParts[nBest].fRadius * 0.7f), vPush, false);
	Wound(nNode, vAt - vDir * (s_aParts[nBest].fRadius * 0.75f), vDir * -1.0f);
	P5Blood_Hit(vAt, vDir, true, fDamage, nNode == N_HEAD && !bLight, bLight);
	Gib(nNode, vFrom + vDir * fBest, vDir, fDamage, false, bLight);		// M-P5-33
	bStood = bStood && m_fStand > 0.0f;
	if (bStood)
	{
		// each takes from what he has left, one in the head all of it
		for (i = P_HIPL; i <= P_HEAD; i++)
			m_aVel[i] = m_aVel[i] + LTVector(vDir.x, 0, vDir.z) * (f * 0.3f);
		m_vWay = Unit(LTVector(vDir.x, 0, vDir.z), m_vWay);
		m_fStand -= 0.25f;
		if (nNode == N_HEAD || m_fStand <= 0.0f)
			m_fStand = 0.0f;
		if (nNode == N_HEAD)
			m_fHold = 0.0f;
	}
	if (!bHeld || m_nHand < 0)
	{
		m_nWound = nWound;
		m_nHand = nHand >= 0 && Whole(nHand) ? nHand : -1;
		m_vWound = vWound;
	}

	Wake(0.0f);
}

// M-P5-26: what lay still moves again, for fLoose seconds more easily.
void CP5Ragdoll::Tell(int bDone)
{
	LTVector aParts[NUM_P + c_nParts];
	int      i;

	for (i = 0; i < NUM_P; i++)
		aParts[i] = m_aPos[i];
	for (i = 0; i < c_nParts; i++)
		aParts[NUM_P + i] = (m_aPos[s_aParts[i].a] + m_aPos[s_aParts[i].b]) * 0.5f;
	plat_RagdollParts(m_nDoll, &aParts[0].x, NUM_P + c_nParts);
	if (m_bLives)
	{
		// (as Limit has his front)
		Mat3     c = Frame(m_aPos[P_SHR] - m_aPos[P_SHL], m_aPos[P_NECK] - m_aPos[P_WAIST]);
		LTVector v = m_aPos[P_NECK] - Middle(m_aPos);
		v.y = 0.0f;
		v = Unit(v, LTVector(0, 0, 0));
		float aLies[3] = { v.x, v.z, c.z.y * -m_fKnee };
		plat_RagdollLies(m_nDoll, aLies, 0);
	}
	plat_RagdollMoved(m_nDoll, &m_aPos[P_WAIST].x, bDone);
}

// M-P5-46: in a multiplayer game the server knows nothing of this player's ragdoll.  What
// there is of the body on this machine goes with it: it is drawn, and lit, where that is
void CP5Ragdoll::Brings()
{
	if (!m_bNet)
		return;
	LTVector v;
	g_pLTClient->GetObjectPos(m_hBody, &v);
	LTVector d = m_aPos[P_WAIST] - v;
	if (Dot(d, d) > 1.0f)
		g_pLTClient->SetObjectPos(m_hBody, &m_aPos[P_WAIST]);
}

void CP5Ragdoll::Wake(float fLoose)
{
	if (m_bDone)
		g_pLTClient->GetObjectPos(m_hBody, &m_vObject);
	m_bDone = false;
	m_bFree = true;
	m_fStill = 0.0f;
	if (m_fAge > 1.0f)
		m_fAge = 1.0f;
	if (fLoose > m_fLoose)
		m_fLoose = fLoose;
}

void CP5Ragdoll::Blast(const LTVector& vAt, float fRadius)
{
	LTVector vNormal, vPoint, vFrom = vAt + LTVector(0, 12, 0);
	float    fFar = Len(m_aPos[P_WAIST] - vAt);

	// (one that this very explosion killed has had his push)
	if (fRadius < 1.0f || fFar > fRadius || m_fSince < 0.2f && m_fStand <= 0.0f || Ray(vFrom, m_aPos[P_WAIST], &vNormal, &vPoint))
		return;

	float f = (1.0f - fFar / fRadius) * 430.0f + 110.0f;
	for (int i = 0; i < NUM_P; i++)
	{
		LTVector v = Unit(m_aPos[i] - vAt, LTVector(0, 1, 0));
		v.y = (v.y > 0.0f ? v.y : 0.0f) + 0.6f;
		m_aVel[i] = m_aVel[i] + v * (f * s_vtForce.GetFloat() * GetRandom(0.8f, 1.1f));
	}
	m_fStand = m_fHold = 0.0f;
	if (fFar < fRadius * 0.45f)
		Gib(-1, m_aPos[P_WAIST], Unit(m_aPos[P_WAIST] - vAt, LTVector(0, 1, 0)), 100.0f, false);		// M-P5-33
	Wake(0.8f);
}

// M-P5-27: how far he is from her who kicks that way, or -1: out of reach
float CP5Ragdoll::Foot(const LTVector& vFrom, const LTVector& vDir)
{
	LTVector vNormal, vPoint, vFlat = Unit(LTVector(vDir.x, 0, vDir.z), LTVector(0, 0, 1));
	float    fBest = -1.0f;

	for (int i = 0; i < NUM_P; i++)
	{
		LTVector v = m_aPos[i] - vFrom;
		// (M-P5-53: or in a cone about where she looks)
		float fAll = Len(v);
		bool  bCone = fAll < 160.0f && Dot(v, vDir) > fAll * 0.77f;
		if (!bCone && (v.y < -150.0f || v.y > 40.0f))
			continue;
		v.y = 0.0f;
		float f = Len(v);
		if (bCone && (fBest < 0.0f || f < fBest))
			fBest = f;
		if (f < 85.0f && (f < 12.0f || Dot(v, vFlat) > f * 0.7f) && (fBest < 0.0f || f < fBest))
			fBest = f;
	}
	return fBest >= 0.0f && Ray(vFrom, m_aPos[P_WAIST], &vNormal, &vPoint) ? -1.0f : fBest;
}

// A shove, no more: who is dying on his feet goes down, who lies there rolls over.
void CP5Ragdoll::Boot(const LTVector& vFrom, const LTVector& vDir)
{
	LTVector vFlat = Unit(LTVector(vDir.x, 0, vDir.z), LTVector(0, 0, 1));
	bool     bStood = m_fStand > 0.0f;

	for (int i = 0; i < NUM_P; i++)
	{
		LTVector v = m_aPos[i] - vFrom;
		v.y = 0.0f;
		float f = 1.0f - Len(v) / 170.0f;
		f = f < 0.35f ? 0.35f : f;
		m_aVel[i] = m_aVel[i] + (vFlat * (bStood ? 126.0f : 157.5f) + LTVector(0, bStood ? 0.0f : 89.0f, 0)) * f;
	}
	m_vWay = vFlat;
	m_fStand = m_fHold = 0.0f;
	Wake(0.25f);
}

// The player's feet shove what they walk into.
void CP5Ragdoll::Kick(float fTime)
{
	if (m_fStand > 0.0f || fTime <= 0.0001f || s_vFeetSpeed.x * s_vFeetSpeed.x + s_vFeetSpeed.z * s_vFeetSpeed.z < 40.0f * 40.0f)
		return;

	LTVector vFar = m_aPos[P_WAIST] - s_vFeet;
	if (Dot(vFar, vFar) > 90.0f * 90.0f)
		return;

	bool bHit = false;
	for (int i = 0; i < NUM_P; i++)
	{
		LTVector v = m_aPos[i] - s_vFeet;
		if (v.y < -8.0f || v.y > 40.0f)
			continue;
		v.y = 0.0f;
		float f = Len(v);
		if (f > 17.0f || Dot(v, s_vFeetSpeed) < 0.0f)
			continue;

		// as fast as the foot, and out of its way
		LTVector vWant = s_vFeetSpeed * 0.75f + Unit(v, s_vFeetSpeed) * 45.0f;
		vWant.y = 25.0f;
		m_aVel[i] = m_aVel[i] + (vWant - m_aVel[i]) * 0.5f;
		bHit = true;
	}
	if (bHit)
		Wake(0.12f);
}

// a knee bends one way only
void CP5Ragdoll::Knee(int nHip, int nKnee, int nFoot, const LTVector& vRight)
{
	LTVector vLeg = Unit(m_aPos[nFoot] - m_aPos[nHip], LTVector(0, -1, 0));
	LTVector vFront = Cross(vRight, vLeg) * m_fKnee;
	float    fLen = Len(vFront);

	if (fLen < 0.3f)
		return;

	vFront = vFront * (1.0f / fLen);
	float f = Dot(m_aPos[nKnee] - m_aPos[nHip], vFront);
	if (f < 0.0f)
	{
		m_aPos[nKnee] = m_aPos[nKnee] - vFront * (f * 0.5f);
		m_aPos[nHip]  = m_aPos[nHip] + vFront * (f * 0.25f);
		m_aPos[nFoot] = m_aPos[nFoot] + vFront * (f * 0.25f);
	}
}

// it goes along what it is pressed on by as much less as it is pressed: a body
// stays on a slope
void CP5Ragdoll::Rub(int i, const LTVector& vWas, const LTVector& vNormal, float fDepth)
{
	LTVector vAlong = m_aPos[i] - vWas;
	vAlong = vAlong - vNormal * Dot(vAlong, vNormal);

	float f = Len(vAlong), fLess = fDepth * (m_fLoose > 0.0f ? 0.2f : 0.6f);
	if (f > 0.0001f)
		m_aPos[i] = m_aPos[i] - vAlong * (fLess < f ? fLess / f : 1.0f);
}

void CP5Ragdoll::Collide(int i, const LTVector& vWas)
{
	LTVector vNormal, vPoint;
	int      nPass;
	const float fRad = Rad(i);

	m_aGround[i] = m_aTouch[i] = false;
	for (nPass = 0; nPass < 3; nPass++)
	{
		LTVector vMove = m_aPos[i] - vWas;
		float    f = Len(vMove);

		if (f < 0.001f)
			break;
		if (!Ray(vWas, m_aPos[i] + vMove * (fRad / f), &vNormal, &vPoint))
			break;

		float fDepth = fRad - Dot(m_aPos[i] - vPoint, vNormal);
		if (fDepth <= 0.0f)
			break;
		m_aTouch[i] = true;
		Bumps(i, vPoint, vNormal);
		if (nPass == 2)
		{
			m_aPos[i] = vWas;
			break;
		}
		m_aPos[i] = m_aPos[i] + vNormal * fDepth;
		Rub(i, vWas, vNormal, fDepth);
		if (vNormal.y > 0.5f)
			m_aGround[i] = true;
	}

	// what is under it, however slowly it sinks
	if (Ray(m_aPos[i] + LTVector(0, 3.0f, 0), m_aPos[i] - LTVector(0, fRad, 0), &vNormal, &vPoint) && vNormal.y > 0.3f)
	{
		float fDepth = fRad - Dot(m_aPos[i] - vPoint, vNormal);
		if (fDepth > 0.0f)
		{
			Bumps(i, vPoint, vNormal);
			m_aPos[i] = m_aPos[i] + vNormal * fDepth;
			Rub(i, vWas, vNormal, fDepth);
		}
		m_aGround[i] = m_aTouch[i] = true;
	}
}

// The points are solid, the bones between them are not: a foot may hold on to
// a ledge that the leg has gone through.  One that the world parts from the
// next point towards the waist, twice in turn, comes to that one's side.
void CP5Ragdoll::Untangle(int i)
{
	static const signed char s_aNext[NUM_P] =
	{
		P_WAIST, P_WAIST, -1, P_NECK, P_NECK, P_WAIST, P_NECK, P_SHL, P_SHR, P_ELL, P_ELR, P_HIPL, P_HIPR, P_KNEEL, P_KNEER
	};
	LTVector vNormal, vPoint;

	if (s_aNext[i] < 0)
		return;
	if (!Ray(m_aPos[s_aNext[i]], m_aPos[i], &vNormal, &vPoint))
	{
		m_aTangled[i] = 0;
		return;
	}
	if (++m_aTangled[i] < 2)
		return;

	m_aTangled[i] = 0;
	m_aPos[i] = vPoint + vNormal * c_fRadius;
}

// the nodes' matrices from the points
void CP5Ragdoll::Pose()
{
	LTVector aTrue[NUM_P];
	const bool bLags = !m_bFree && m_fSince < c_fSettles;
	if (bLags)
	{
		memcpy(aTrue, m_aPos, sizeof(aTrue));
		for (int k = 0; k < NUM_P; k++)
			m_aPos[k] = m_aPos[k] + m_aLag[k] * (1.0f - Ease());
	}

	LTVector vHips = (m_aPos[P_HIPL] + m_aPos[P_HIPR]) * 0.5f, vHips0 = (m_aPos0[P_HIPL] + m_aPos0[P_HIPR]) * 0.5f;
	Mat3     mPelvis = Frame(m_aPos[P_HIPR] - m_aPos[P_HIPL], m_aPos[P_WAIST] - vHips);
	Mat3     mChest = Frame(m_aPos[P_SHR] - m_aPos[P_SHL], m_aPos[P_NECK] - m_aPos[P_WAIST]), mTo;
	int      i;

	// (wedged in somewhere a point may be off for a moment: that is not shown)
	if (m_fSpine > 0.15f && Limit(mPelvis, mChest, 1.5f + 6.0f * (1.0f - Ease()), &mTo))
		mChest = mTo;
	mPelvis = mPelvis.Mul(m_mPelvis0);
	mChest = mChest.Mul(m_mChest0);

	static const int s_aBody[][2] = { { N_PELVIS, 0 }, { N_LEGPL, 0 }, { N_LEGPR, 0 }, { N_CHEST, 1 }, { N_CLAVL, 1 }, { N_CLAVR, 1 } };
	for (i = 0; i < 6; i++)
	{
		int n = s_aBody[i][0];
		const Mat3& m = s_aBody[i][1] ? mChest : mPelvis;

		m_aNodeRot[n] = m.Mul(m_aNodeRot0[n]);
		m_aNodePos[n] = s_aBody[i][1] ? m_aPos[P_WAIST] + m.Mul(m_aNodePos0[n] - m_aPos0[P_WAIST]) :
			vHips + m.Mul(m_aNodePos0[n] - vHips0);
	}

	// each turns as its parent did, and then the least that brings it to its next point
	static const struct { int nNode, nFrom, nTo, nParent; } s_aLimbs[] =
	{
		{ N_NECK, P_NECK, P_HEAD, -1 }, { N_HEAD, P_NECK, P_HEAD, 0 },
		{ N_ARMUL, P_SHL, P_ELL, -1 }, { N_ARMLL, P_ELL, P_HANDL, 2 }, { N_ARMUR, P_SHR, P_ELR, -1 }, { N_ARMLR, P_ELR, P_HANDR, 4 },
		{ N_LEGUL, P_HIPL, P_KNEEL, -2 }, { N_LEGLL, P_KNEEL, P_FOOTL, 6 }, { N_LEGUR, P_HIPR, P_KNEER, -2 }, { N_LEGLR, P_KNEER, P_FOOTR, 8 }
	};
	Mat3 aTurn[10];

	for (i = 0; i < 10; i++)
	{
		int         n = s_aLimbs[i].nNode, a = s_aLimbs[i].nFrom, b = s_aLimbs[i].nTo;
		const Mat3& mParent = s_aLimbs[i].nParent == -1 ? mChest : s_aLimbs[i].nParent == -2 ? mPelvis : aTurn[s_aLimbs[i].nParent];
		LTVector    vWas = mParent.Mul(Unit(m_aPos0[b] - m_aPos0[a], LTVector(0, 1, 0)));

		aTurn[i] = Align(vWas, Unit(m_aPos[b] - m_aPos[a], vWas)).Mul(mParent);
		m_aNodeRot[n] = aTurn[i].Mul(m_aNodeRot0[n]);
		m_aNodePos[n] = m_aPos[a] + aTurn[i].Mul(m_aNodePos0[n] - m_aPos0[a]);
	}

	// hands and feet as they were on the limb
	static const int s_aEnds[4][3] = { { N_HANDL, 3, P_HANDL }, { N_HANDR, 5, P_HANDR }, { N_FOOTL, 7, P_FOOTL }, { N_FOOTR, 9, P_FOOTR } };
	for (i = 0; i < 4; i++)
	{
		m_aNodeRot[s_aEnds[i][0]] = aTurn[s_aEnds[i][1]].Mul(m_aNodeRot0[s_aEnds[i][0]]);
		m_aNodePos[s_aEnds[i][0]] = m_aPos[s_aEnds[i][2]];
	}
	if (bLags)
		memcpy(m_aPos, aTrue, sizeof(aTrue));
	PoseOff();
}

// ----------------------------------------------------------------------- //
//
//	M-P5-33: what comes off him.
//
// ----------------------------------------------------------------------- //

// What a shot, or an explosion (nNode -1), at vAt along vDir does to him.
void CP5Ragdoll::Gib(int nNode, const LTVector& vAt, const LTVector& vDir, float fDamage, bool bKill, bool bLight)
{
	float fHow = s_vtGibs.IsInitted() ? s_vtGibs.GetFloat() : 1.0f;
	int   i;

	if (!(fHow > 0.0f) || P5Blood_Amount() <= 0.0f)
		return;
	if (fHow > 3.0f)
		fHow = 3.0f;

	if (nNode < 0)
	{
		int nOff = 0;
		for (i = C_ARML; i < C_HEAD; i += 2)
			if (GetRandom(0.0f, 1.0f) < 0.6f * fHow || (i == C_LEGR && !nOff && bKill))
			{
				LTVector vOut = Unit(LTVector(GetRandom(-1.0f, 1.0f), GetRandom(0.5f, 1.4f), GetRandom(-1.0f, 1.0f)) + vDir, LTVector(0, 1, 0));
				nOff += Cut(i + (GetRandom(0, 2) == 0), vOut * GetRandom(200.0f, 420.0f), false);
			}
		if (GetRandom(0.0f, 1.0f) < 0.3f * fHow)
			Cut(C_HEAD, LTVector(vDir.x * 90.0f, 330.0f, vDir.z * 90.0f), true);
		for (i = 0; i < 2; i++)
			Bite(N_CHEST, m_aPos[P_WAIST] + (m_aPos[P_NECK] - m_aPos[P_WAIST]) * GetRandom(0.3f, 0.8f),
				 Unit(LTVector(GetRandom(-1.0f, 1.0f), GetRandom(-0.3f, 0.3f), GetRandom(-1.0f, 1.0f)), LTVector(1, 0, 0)), GetRandom(3.5f, 5.0f));
		return;
	}

	// a pistol's takes nothing off him and bursts nothing: a small hole where it
	// went in, one hardly wider where it came out
	if (bLight)
	{
		bool     bHead = nNode == N_HEAD || nNode == N_NECK;
		LTVector vIn = vAt;

		if (bHead && m_aOff[C_HEAD].bOff)
			return;
		if (bHead)
		{
			LTVector vHead = m_aNodePos[N_HEAD] + (m_aPos[P_HEAD] - m_aPos[P_NECK]) * 0.25f, d = bKill ?
				LTVector(GetRandom(-1.0f, 1.0f), GetRandom(-1.2f, 1.0f), GetRandom(-1.0f, 1.0f)) : vAt - vHead;
			vIn = vHead + Unit(d, LTVector(0, 1, 0)) * (Len(d) > 3.0f ? 3.0f : Len(d));
			nNode = N_HEAD;
		}
		Bite(nNode, vIn, vDir, GetRandom(0.75f, 1.0f));
		Bite(nNode, vIn, vDir * -1.0f, GetRandom(1.0f, 1.35f));
		return;
	}

	LTVector vPush = vDir * (150.0f + (fDamage > 100.0f ? 100.0f : fDamage) * 1.5f) + LTVector(0, GetRandom(60.0f, 170.0f), 0);
	int      nLimb = -1;

	switch (nNode)
	{
		case N_ARMUL: case N_CLAVL:	 nLimb = C_ARML; break;
		case N_ARMLL: case N_HANDL:	 nLimb = C_FOREL; break;
		case N_ARMUR: case N_CLAVR:	 nLimb = C_ARMR; break;
		case N_ARMLR: case N_HANDR:	 nLimb = C_FORER; break;
		case N_LEGUL: case N_LEGPL:	 nLimb = C_LEGL; break;
		case N_LEGLL: case N_FOOTL:	 nLimb = C_SHINL; break;
		case N_LEGUR: case N_LEGPR:	 nLimb = C_LEGR; break;
		case N_LEGLR: case N_FOOTR:	 nLimb = C_SHINR; break;
	}

	if (nLimb >= 0)
	{
		// the shot that kills takes it; what is dead already takes a few more
		m_aHurt[nLimb] += fDamage;
		if (bKill || m_aHurt[nLimb] * fHow >= 45.0f)
			Cut(nLimb, vPush, false);
		return;
	}

	if (nNode == N_HEAD || nNode == N_NECK)
	{
		if (m_aOff[C_HEAD].bOff)
			return;

		// pieces out of it, more on the far side; or all of it
		float fBurst = fDamage / 600.0f;
		fBurst = (fBurst < 0.2f ? 0.2f : fBurst > 0.8f ? 0.8f : fBurst) * fHow;
		m_aHurt[C_HEAD] += fDamage;
		if (bKill ? GetRandom(0.0f, 1.0f) < fBurst : m_aHurt[C_HEAD] * fHow >= 130.0f)
		{
			Cut(C_HEAD, vDir * 110.0f + LTVector(0, 280.0f, 0), true);
			return;
		}
		LTVector vHead = m_aNodePos[N_HEAD] + (m_aPos[P_HEAD] - m_aPos[P_NECK]) * 0.25f;
		LTVector vOn = bKill ? vHead + LTVector(GetRandom(-1.3f, 1.3f), GetRandom(-1.5f, 1.2f), GetRandom(-1.3f, 1.3f)) : vAt;
		vOn = vHead + Unit(vOn - vHead, LTVector(0, 1, 0)) * (Len(vOn - vHead) > 3.0f ? 3.0f : Len(vOn - vHead));
		Bite(N_HEAD, vOn, vDir, GetRandom(1.7f, 2.4f));
		Bite(N_HEAD, vOn + LTVector(GetRandom(-0.8f, 0.8f), GetRandom(-0.6f, 0.8f), GetRandom(-0.8f, 0.8f)), vDir * -1.0f, GetRandom(3.0f, 3.9f));
		P5Blood_Gib(vHead + vDir * 5.0f, vDir, 0.5f);
		return;
	}

	// the trunk: a hole, a wider one behind; and what is by it may go too
	float fWide = fDamage / 60.0f;
	fWide = fWide < 0.6f ? 0.6f : fWide > 1.4f ? 1.4f : fWide;
	Bite(nNode, vAt, vDir, GetRandom(1.5f, 2.0f) * fWide);
	Bite(nNode, vAt, vDir * -1.0f, GetRandom(2.7f, 3.6f) * fWide);
	float fTear = 0.35f + fDamage / 250.0f;
	if (bKill && GetRandom(0.0f, 1.0f) < (fTear > 0.75f ? 0.75f : fTear) * fHow)
	{
		bool bLow = nNode == N_PELVIS;
		Cut((bLow ? C_LEGL : C_ARML) + GetRandom(0, 1) * 2 + (GetRandom(0, 2) == 0), vPush, false);
	}
}

// It comes off at the joint; bGone: nothing of it is left to see, only what
// he wore on it.
bool CP5Ragdoll::Cut(int nCut, const LTVector& vPush, bool bGone)
{
	const int* aPoints = s_aCuts[nCut].aPoints;
	Off&       o = m_aOff[nCut];
	int        i, nLast = aPoints[2] >= 0 ? 2 : 1, nBody = s_aCuts[nCut].nBody;

	if (o.bOff || m_Gibs.nCuts >= 9 || (nCut != C_HEAD && !Whole(aPoints[1])))
		return false;

	// a leg whose shin went before is only the thigh
	bool bShort = nLast == 2 && m_aOff[nCut + 1].bOff;
	o.nKnots = bShort ? 2 : nLast + 1;
	o.bOff = true;
	o.bLies = false;
	o.fStill = o.fAge = o.fBleed = 0.0f;
	o.fSpin = GetRandom(-9.0f, 9.0f);
	LTVector vJoint = m_aPos[aPoints[0]], vOut = Unit(m_aPos[aPoints[1]] - vJoint, LTVector(0, -1, 0));
	for (i = 0; i < o.nKnots; i++)
	{
		o.aPos[i] = m_aPos[aPoints[i]];
		// the far end is flung the most: it tumbles
		o.aVel[i] = m_aVel[aPoints[i]] * 0.6f + vPush * (0.6f + 0.35f * i) + LTVector(GetRandom(-45.0f, 45.0f), GetRandom(0.0f, 60.0f), GetRandom(-45.0f, 45.0f));
	}
	for (i = 0; i < 2; i++)
	{
		o.aTurn[i].x = LTVector(1, 0, 0); o.aTurn[i].y = LTVector(0, 1, 0); o.aTurn[i].z = LTVector(0, 0, 1);
		o.aLong[i] = i + 1 < o.nKnots ? Dist(aPoints[i], aPoints[i + 1]) : 0.0f;
		o.aWas[i] = i + 1 < o.nKnots ? Unit(o.aPos[i + 1] - o.aPos[i], vOut) : vOut;
	}
	for (i = 0; i < 3; i++)
	{
		int n = s_aCuts[nCut].aNodes[i];
		if (n < 0 || (bShort && i))
			continue;
		o.aRot[i] = m_aNodeRot[n];
		o.aAt[i] = m_aNodePos[n] - o.aPos[s_aCuts[nCut].aBone[i]];
	}

	if (nCut != C_HEAD)
	{
		for (i = 1; i <= nLast; i++)
			if (Whole(aPoints[i]))
				m_aAnchor[aPoints[i]] = (signed char)aPoints[0];
		if (nLast == 2)
			m_aAnchor[aPoints[2]] = (signed char)aPoints[0];
	}
	// no hand for a wound that has none, no standing on what is not there
	if (m_nHand >= 0 && !Whole(m_nHand))
		m_nHand = -1;
	if (nCut >= C_LEGL)
		m_fStand = 0.0f;
	if (nCut == C_HEAD)
		m_fHold = 0.0f;

	GibCut& cut = m_Gibs.aCuts[m_Gibs.nCuts++];
	cut.nNode = m_aNodeIs[s_aCuts[nCut].nNode];
	cut.bGone = bGone;
	ShowGibs();

	Wound(nBody, vJoint, vOut, true);
	P5Blood_Gib(vJoint, Unit(vPush, vOut), nCut == C_HEAD ? 1.6f : 1.0f);
	Gather();
	Wake(0.0f);
	return true;
}

void CP5Ragdoll::Bite(int nNode, const LTVector& vAt, const LTVector& vDir, float fRadius)
{
	const Mat3& r = m_aNodeRot[nNode];
	float       fScale = Dot(r.x, r.x);

	if (fScale < 0.0001f)
		return;

	// (past the middle a little, so that the near side is all that is hollowed)
	GibBite&  b = m_Gibs.aBites[m_nBite++ % 10];
	LTVector vIn = r.Transposed().Mul(vAt - m_aNodePos[nNode]) * (1.0f / fScale), vTo = r.Transposed().Mul(vDir) * (1.0f / fScale);
	b.nNode = m_aNodeIs[nNode];
	b.aAt[0] = vIn.x;  b.aAt[1] = vIn.y;  b.aAt[2] = vIn.z;
	b.aDir[0] = vTo.x; b.aDir[1] = vTo.y; b.aDir[2] = vTo.z;
	b.fRadius = fRadius;
	m_Gibs.nBites = m_nBite < 10 ? m_nBite : 10;
	ShowGibs();
}

void CP5Ragdoll::ShowGibs()
{
	static const int s_aRoots[5] = { N_ARMUL, N_ARMUR, N_LEGUL, N_LEGUR, N_HEAD };
	int i, k;

	m_Gibs.nRoots = 5;
	for (i = 0; i < 5; i++)
		m_Gibs.aRoots[i] = m_aNodeIs[s_aRoots[i]];
	m_Gibs.fReach = 20.0f;
	for (i = 0; i < NUM_C; i++)
		for (k = 0; m_aOff[i].bOff && k < m_aOff[i].nKnots; k++)
		{
			float f = Len(m_aOff[i].aPos[k] - m_aPos[P_WAIST]);
			if (f > m_Gibs.fReach)
				m_Gibs.fReach = f;
		}
	plat_GibsSet((unsigned)(uintptr_t)m_hBody, &m_Gibs);
}

void CP5Ragdoll::Gather()
{
	for (int i = 0; i < NUM_P; i++)
		if (!Whole(i))
		{
			int a = m_aAnchor[i];
			if (!Whole(a))
				a = m_aAnchor[a];
			m_aPos[i] = m_aPos[a];
			m_aVel[i] = m_aVel[a];
			m_aGround[i] = m_aGround[a];
			m_aTouch[i] = m_aTouch[a];
		}
}

// Two or three points in a row, that is all a limb is by itself.
void CP5Ragdoll::MoveOff(float fTime)
{
	const float c_fThick = 2.6f;
	bool        bMoved = false;

	if (fTime <= 0.0001f)
		return;
	for (int c = 0; c < NUM_C; c++)
	{
		Off& o = m_aOff[c];
		if (!o.bOff || o.bLies)
			continue;

		int   nSteps = (int)(fTime * 60.0f) + 1, i, k;
		float f = fTime / nSteps, fFastest = 0.0f;
		bool  bDown = false;

		bMoved = true;
		o.fAge += fTime;
		for (int s = 0; s < nSteps; s++)
		{
			LTVector aWas[3];
			for (i = 0; i < o.nKnots; i++)
			{
				aWas[i] = o.aPos[i];
				o.aVel[i].y -= c_fGravity * 0.75f * f;
				float v = Len(o.aVel[i]);
				if (v > 900.0f)
					o.aVel[i] = o.aVel[i] * (900.0f / v);
				o.aPos[i] = o.aPos[i] + o.aVel[i] * f;
			}
			for (k = 0; k < 6; k++)
			{
				for (i = 0; i + 1 < o.nKnots; i++)
				{
					LTVector v = o.aPos[i + 1] - o.aPos[i];
					float    l = Len(v);
					if (l > 0.001f)
					{
						v = v * ((l - o.aLong[i]) / l * 0.5f);
						o.aPos[i] = o.aPos[i] + v;
						o.aPos[i + 1] = o.aPos[i + 1] - v;
					}
				}
				if (o.nKnots == 3)			// (it does not fold up)
				{
					LTVector v = o.aPos[2] - o.aPos[0];
					float    l = Len(v), fMin = (o.aLong[0] + o.aLong[1]) * 0.78f;
					if (l < fMin && l > 0.001f)
					{
						v = v * ((l - fMin) / l * 0.5f);
						o.aPos[0] = o.aPos[0] + v;
						o.aPos[2] = o.aPos[2] - v;
					}
				}
			}
			for (i = 0; i < o.nKnots; i++)
			{
				LTVector vNormal, vPoint, vMove = o.aPos[i] - aWas[i];
				float    l = Len(vMove);
				bool     bHit = false;

				if (l > 0.001f && Ray(aWas[i], o.aPos[i] + vMove * (c_fThick / l), &vNormal, &vPoint))
				{
					float d = c_fThick - Dot(o.aPos[i] - vPoint, vNormal);
					if (d > 0.0f)
					{
						o.aPos[i] = o.aPos[i] + vNormal * d;
						bHit = true;
					}
				}
				if (Ray(o.aPos[i] + LTVector(0, 2.0f, 0), o.aPos[i] - LTVector(0, c_fThick, 0), &vNormal, &vPoint) && vNormal.y > 0.3f)
				{
					float d = c_fThick - Dot(o.aPos[i] - vPoint, vNormal);
					if (d > 0.0f)
						o.aPos[i] = o.aPos[i] + vNormal * d;
					bHit = bDown = true;
				}
				// (nothing gets to the other side of a wall by way of the next point)
				if (Ray(i ? o.aPos[i - 1] : aWas[i], o.aPos[i], &vNormal, &vPoint))
					o.aPos[i] = vPoint + vNormal * c_fThick;

				float fHard = -Dot(o.aVel[i], LTVector(0, 1, 0));
				o.aVel[i] = (o.aPos[i] - aWas[i]) * (1.0f / f);
				if (bHit)
				{
					float fRub = 1.0f - 6.0f * f;
					o.aVel[i].x *= fRub;
					o.aVel[i].z *= fRub;
					o.fSpin *= 1.0f - 5.0f * f;
					if (fHard > 160.0f)
					{
						o.aVel[i].y = fHard * 0.22f;
						P5Blood_Drip(o.aPos[i]);
						if (fHard > 260.0f && i == 0)
							P5Blood_Smear(o.aPos[i]);
					}
				}
			}
		}

		for (i = 0; i + 1 < o.nKnots; i++)
		{
			LTVector d = Unit(o.aPos[i + 1] - o.aPos[i], o.aWas[i]);
			Mat3     spin;
			float    a = o.fSpin * fTime, sn = (float)sin(a), cs = (float)cos(a);

			o.aTurn[i] = Align(o.aWas[i], d).Mul(o.aTurn[i]);
			o.aWas[i] = d;
			spin.x = o.aTurn[i].x * cs + Cross(d, o.aTurn[i].x) * sn + d * (Dot(d, o.aTurn[i].x) * (1.0f - cs));
			spin.y = o.aTurn[i].y * cs + Cross(d, o.aTurn[i].y) * sn + d * (Dot(d, o.aTurn[i].y) * (1.0f - cs));
			spin.y = Unit(spin.y, LTVector(0, 1, 0));
			spin.x = Unit(spin.x - spin.y * Dot(spin.x, spin.y), LTVector(1, 0, 0));
			spin.z = Cross(spin.x, spin.y);
			o.aTurn[i] = spin;
		}

		for (i = 0; i < o.nKnots; i++)
			if (Len(o.aVel[i]) > fFastest)
				fFastest = Len(o.aVel[i]);
		o.fStill = fFastest < 22.0f && bDown ? o.fStill + fTime : 0.0f;
		if (o.fStill > 0.4f || o.fAge > 8.0f)
		{
			o.bLies = true;
			if (c != C_HEAD)
				P5Blood_Pool(o.aPos[0]);
		}

		// it leaves a trail in the air
		o.fBleed -= fTime;
		if (c != C_HEAD && o.fAge < 2.5f && o.fBleed <= 0.0f)
		{
			o.fBleed = 0.03f;
			P5Blood_Spurt(o.aPos[0], Unit(o.aPos[0] - o.aPos[1], LTVector(0, 1, 0)), 0.8f * (1.0f - o.fAge / 2.5f));
		}
	}
	if (bMoved)
	{
		PoseOff();
		ShowGibs();
	}
}

void CP5Ragdoll::PoseOff()
{
	// (what is off a limb that then came off itself has the last word)
	for (int k = 0; k < 2; k++)
		for (int c = k; c < NUM_C; c += 2)
		{
			const Off& o = m_aOff[c];
			for (int i = 0; o.bOff && i < 3; i++)
			{
				int n = s_aCuts[c].aNodes[i], b = s_aCuts[c].aBone[i];
				if (n < 0 || b + 1 >= o.nKnots)
					continue;
				m_aNodeRot[n] = o.aTurn[b].Mul(o.aRot[i]);
				m_aNodePos[n] = o.aPos[b] + o.aTurn[b].Mul(o.aAt[i]);
			}
		}
}

// What lies about is hit too.
void CP5Ragdoll::ShotOff(const LTVector& vFrom, const LTVector& vDir, float fRange, float fDamage, bool bLight)
{
	for (int c = 0; c < C_HEAD; c++)
	{
		Off& o = m_aOff[c];
		for (int i = 0; o.bOff && i + 1 < o.nKnots; i++)
		{
			LTVector vMid = (o.aPos[i] + o.aPos[i + 1]) * 0.5f, vNormal, vPoint;
			float    d = Dot(vMid - vFrom, vDir);

			if (d < 0.0f || d > fRange || Len(vFrom + vDir * d - vMid) > 6.5f || Ray(vFrom, vMid, &vNormal, &vPoint))
				continue;
			for (int k = 0; k < o.nKnots; k++)
				o.aVel[k] = o.aVel[k] + vDir * GetRandom(110.0f, 200.0f) + LTVector(GetRandom(-50.0f, 50.0f), GetRandom(120.0f, 240.0f), GetRandom(-50.0f, 50.0f));
			o.fSpin = GetRandom(-9.0f, 9.0f);
			o.bLies = false;
			o.fStill = o.fAge = 0.0f;
			P5Blood_Hit(vMid, vDir, true, fDamage, false, bLight);
			break;
		}
	}
}

void CP5Ragdoll::Node(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat)
{
	int i = (uint32)hNode < sizeof(m_aIndex) ? m_aIndex[(uint32)hNode] : -1;

	if (i >= 0 && pMat)
	{
		Mat3     r = m_aNodeRot[i];
		LTVector p = m_aNodePos[i];

		if (m_fRise >= 0.0f)
		{
			// M-P5-43: what comes hangs on the parent as that was made; where the
			// animation has it is that much farther
			static const signed char s_aUp[NUM_N] =
			{
				-1, N_PELVIS, N_PELVIS, N_PELVIS, N_CHEST, N_CHEST, N_CHEST, N_NECK,
				N_CLAVL, N_ARMUL, N_CLAVR, N_ARMUR, N_LEGPL, N_LEGUL, N_LEGPR, N_LEGUR, N_ARMLL, N_ARMLR, N_LEGLL, N_LEGLR
			};
			Mat3     t;
			LTVector v(pMat->m[0][3], pMat->m[1][3], pMat->m[2][3]);
			t.x = LTVector(pMat->m[0][0], pMat->m[1][0], pMat->m[2][0]);
			t.y = LTVector(pMat->m[0][1], pMat->m[1][1], pMat->m[2][1]);
			t.z = LTVector(pMat->m[0][2], pMat->m[1][2], pMat->m[2][2]);
			if (s_aUp[i] >= 0)
			{
				const Mat3& b = m_aBackRot[s_aUp[i]];
				t = b.Mul(t);
				v = b.Mul(v) + m_aBackPos[s_aUp[i]];
			}
			float f = m_fRise > 1.0f ? 1.0f : m_fRise;
			f = f * f * (3.0f - 2.0f * f);
			r = Between(r, t, f);
			p = p + (v - p) * f;
			float    fOne = Dot(r.x, r.x);
			Mat3     back = r.Transposed();
			if (fOne > 0.0001f)
			{
				back.x = back.x * (1.0f / fOne); back.y = back.y * (1.0f / fOne); back.z = back.z * (1.0f / fOne);
			}
			m_aBackRot[i] = t.Mul(back);
			m_aBackPos[i] = v - m_aBackRot[i].Mul(p);
		}

		pMat->m[0][0] = r.x.x; pMat->m[0][1] = r.y.x; pMat->m[0][2] = r.z.x; pMat->m[0][3] = p.x;
		pMat->m[1][0] = r.x.y; pMat->m[1][1] = r.y.y; pMat->m[1][2] = r.z.y; pMat->m[1][3] = p.y;
		pMat->m[2][0] = r.x.z; pMat->m[2][1] = r.y.z; pMat->m[2][2] = r.z.z; pMat->m[2][3] = p.z;
	}
	P2BigHead_ScaleNode(hObj, hNode, pMat);		// M-P2-10
}

void P5Ragdoll_Init()
{
	s_vtRagdolls.Init(g_pLTClient, "Ragdolls", LTNULL, 1.0f);
	s_vtHeard.Init(g_pLTClient, "BodySounds", LTNULL, 1.0f);
	s_vtBruises.Init(g_pLTClient, "Bruises", LTNULL, 1.0f);
	s_vtForce.Init(g_pLTClient, "RagdollForce", LTNULL, 1.0f);
	s_vtKick.Init(g_pLTClient, "KickForce", LTNULL, 1.0f);
	s_vtWeight.Init(g_pLTClient, "RagdollWeight", LTNULL, 1.0f);
	s_vtMuscles.Init(g_pLTClient, "RagdollMuscles", LTNULL, 1.0f);
	s_vtLegs.Init(g_pLTClient, "RagdollLegs", LTNULL, 1.0f);
	s_vtSpine.Init(g_pLTClient, "RagdollSpine", LTNULL, 1.0f);
	s_vtGibs.Init(g_pLTClient, "Gibs", LTNULL, 1.0f);
	s_vtCatch.Init(g_pLTClient, "RagdollCatch", LTNULL, 1.0f);
}

CP5Ragdoll* P5Ragdoll_Start(HOBJECT hBody, int nBodyState, const LTVector* pPush, const char* pNode)
{
	LTAnimTracker* pTracker = LTNULL;
	uint32         nTime = 0;

	if (!s_vtRagdolls.IsInitted() || s_vtRagdolls.GetFloat() == 0.0f || !hBody || !g_pGameClientShell)
		return LTNULL;
	// (scenes play as they were made)
	if (!Net() && g_pGameClientShell->IsUsingExternalCamera())
		return LTNULL;
	if (nBodyState != eBodyStateNormal && nBodyState != eBodyStateExplode && nBodyState != eBodyStateStairs)
		return LTNULL;

	// one that has just died: not one from a saved game, or that lay there from the start
	if (g_pModelLT->GetMainTracker(hBody, pTracker) != LT_OK || !pTracker ||
		g_pModelLT->GetCurAnimTime(pTracker, nTime) != LT_OK || nTime > (Net() ? 900u : 400u))
		return LTNULL;

	s_pNetPush = pPush;
	s_pNetNode = pNode;
	CP5Ragdoll* pDoll = debug_new(CP5Ragdoll);
	if (pDoll && !pDoll->Start(hBody, nBodyState, false))
	{
		debug_delete(pDoll);
		pDoll = LTNULL;
	}
	s_pNetPush = LTNULL;
	s_pNetNode = LTNULL;
	if (pDoll)
	{
		pDoll->m_pNext = s_pFirst;
		s_pFirst = pDoll;
	}
	return pDoll;
}

CP5Ragdoll* P5Ragdoll_Rest(HOBJECT hBody, int nBodyState)
{
	LTAnimTracker* pTracker = LTNULL;
	uint32         nTime = 0, nLength = 0;

	if (!s_vtRagdolls.IsInitted() || s_vtRagdolls.GetFloat() == 0.0f || !hBody || !g_pGameClientShell ||
		(!Net() && g_pGameClientShell->IsUsingExternalCamera()))
		return LTNULL;
	// (what vanishes, what is nailed to a wall, what floats)
	if (nBodyState == eBodyStateLaser || nBodyState == eBodyStateDecay || nBodyState == eBodyStateFade ||
		nBodyState == eBodyStateStuck || nBodyState == eBodyStateArrow || nBodyState == eBodyStateUnderwater)
		return LTNULL;
	if (g_pModelLT->GetMainTracker(hBody, pTracker) != LT_OK || !pTracker || g_pModelLT->GetLooping(pTracker) == LT_YES ||
		g_pModelLT->GetCurAnimTime(pTracker, nTime) != LT_OK || g_pModelLT->GetCurAnimLength(pTracker, nLength) != LT_OK ||
		nTime + 40 < nLength)
		return LTNULL;

	CP5Ragdoll* pDoll = debug_new(CP5Ragdoll);
	if (pDoll && !pDoll->Start(hBody, nBodyState, true))
	{
		debug_delete(pDoll);
		pDoll = LTNULL;
	}
	if (pDoll)
	{
		pDoll->m_pNext = s_pFirst;
		s_pFirst = pDoll;
	}
	return pDoll;
}

void P5Ragdoll_Update(CP5Ragdoll* pDoll)
{
	static float s_fSeen = -1.0f;
	float        fTime = g_pGameClientShell->GetFrameTime(), fNow = g_pLTClient->GetTime();

	if (!pDoll)
		return;

	// where the player's feet are and go, once a frame
	if (fNow != s_fSeen)
	{
		HOBJECT  hPlayer = g_pGameClientShell->GetMoveMgr()->GetObject();
		LTVector vPos(0, 0, 0), vDims(0, 0, 0);

		if (hPlayer)
		{
			g_pLTClient->GetObjectPos(hPlayer, &vPos);
			g_pLTClient->Physics()->GetObjectDims(hPlayer, &vDims);
			vPos.y -= vDims.y;
		}
		s_vFeetSpeed = fNow - s_fSeen < 0.3f && fNow > s_fSeen ? (vPos - s_vFeet) * (1.0f / (fNow - s_fSeen)) : LTVector(0, 0, 0);
		if (Dot(s_vFeetSpeed, s_vFeetSpeed) > 900.0f * 900.0f)
			s_vFeetSpeed = LTVector(0, 0, 0);		// (put somewhere else)
		s_vFeet = vPos;
		s_fSeen = fNow;
	}
	// (a hand that is not there any more holds nothing)
	for (int i = 0; i < 2; i++)
		if (s_aGrabs[i].pDoll == pDoll && (fNow < s_aGrabs[i].fSeen || fNow - s_aGrabs[i].fSeen > 0.3f))
			s_aGrabs[i].pDoll = LTNULL;
	pDoll->Update(fTime);
	pDoll->Brings();
	}

// M-P5-43: every frame, whoever may be one the next
void P5Ragdoll_Seen(HOBJECT hObj)
{
	LTVector vAt, vCam;
	float    fNow = g_pLTClient->GetTime();

	if (!s_vtRagdolls.IsInitted() || s_vtRagdolls.GetFloat() == 0.0f || !hObj || !g_pGameClientShell)
		return;
	g_pLTClient->GetObjectPos(hObj, &vAt);
	g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vCam);
	if (Len(vAt - vCam) > 3000.0f)
		return;

	Seen* p = &s_aSeen[0];
	for (int i = 0; i < (int)(sizeof(s_aSeen) / sizeof(s_aSeen[0])); i++)
	{
		if (s_aSeen[i].hObj == hObj)
		{
			p = &s_aSeen[i];
			break;
		}
		if (!s_aSeen[i].hObj || s_aSeen[i].fAt > fNow || s_aSeen[i].fAt < p->fAt)
			p = &s_aSeen[i];
	}
	float fTime = p->hObj == hObj ? fNow - p->fAt : -1.0f;
	if (fTime == 0.0f)
		return;
	const CP5Ragdoll* pDoll = s_pFirst;
	while (pDoll && !(pDoll->Lives() && pDoll->Of(hObj)))
		pDoll = pDoll->m_pNext;
	if (pDoll)
		pDoll->Look(p->aPos, p->aRot, p->aVel);
	else if (!Nodes(hObj, p->aPos, p->aRot, LTNULL))
	{
		p->hObj = LTNULL;
		return;
	}
	for (int k = 0; k < NUM_P; k++)
	{
		LTVector v = p->aPos[s_aPointNode[k]];
		if (!pDoll)
		{
			LTVector w = fTime > 0.0f && fTime < 0.2f ? (v - p->aLast[k]) * (1.0f / fTime) : LTVector(0, 0, 0);
			float    f = Len(w);
			if (f > 260.0f)
				w = w * (260.0f / f);
			p->aVel[k] = fTime > 0.0f && fTime < 0.2f ? p->aVel[k] + (w - p->aVel[k]) * 0.5f : w;
		}
		p->aLast[k] = v;
	}
	p->hObj = hObj;
	p->vAt = vAt;
	p->fAt = fNow;
}

// One who is kicked over; nDoll as the server knows him.  LTNULL: he falls as
// the animation has it
CP5Ragdoll* P5Ragdoll_Down(HOBJECT hObj, int nDoll, const LTVector& vPush)
{
	if (!s_vtRagdolls.IsInitted() || s_vtRagdolls.GetFloat() == 0.0f || !hObj || !nDoll || !g_pGameClientShell ||
		g_pGameClientShell->GetGameType() != SINGLE || g_pGameClientShell->IsUsingExternalCamera())
		return LTNULL;
	CP5Ragdoll* pDoll = debug_new(CP5Ragdoll);
	if (pDoll && !pDoll->Start(hObj, eBodyStateNormal, false, nDoll, &vPush))
	{
		debug_delete(pDoll);
		pDoll = LTNULL;
	}
	if (pDoll)
	{
		pDoll->m_pNext = s_pFirst;
		s_pFirst = pDoll;
	}
	return pDoll;
}

void P5Ragdoll_Rise(CP5Ragdoll* pDoll)
{
	if (pDoll)
		pDoll->Rise();
}

// false: he stands again, or nearly: the animation has him
bool P5Ragdoll_DownUpdate(CP5Ragdoll* pDoll)
{
	float fTime = g_pGameClientShell->GetFrameTime();
	if (!pDoll->Rises(fTime))
		return false;
	if (!pDoll->IsRising())
	{
		pDoll->Tether(fTime);
		P5Ragdoll_Update(pDoll);
	}
	return true;
}

void P5Ragdoll_Blast(const LTVector& vAt, float fRadius)
{
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
		if (!pDoll->Lives())
		pDoll->Blast(vAt, fRadius);
}

void P5Ragdoll_Shot(const LTVector& vFrom, const LTVector& vDir, float fRange, float fDamage, bool bLight)
{
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
		if (!pDoll->Lives())
		pDoll->Shot(vFrom, vDir, fRange, fDamage, bLight);
}

// M-P5-27: only the nearest before her
bool P5Ragdoll_Kick(const LTVector& vFrom, const LTVector& vDir)
{
	bool bMet = false;

	// (M-P5-49: all of them, not only the nearest)
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
		if (pDoll->Foot(vFrom, vDir) >= 0.0f)
		{
			pDoll->Boot(vFrom, vDir);
			if (!bMet && pDoll->Has(1))
				P5Body_Struck(LTNULL, LTNULL, pDoll->Point(1, 0.5f), vDir, 0.8f, false, false, true);
			bMet = true;
		}
	return bMet;
}

bool P5Ragdoll_Punch(const LTVector& vFrom, const LTVector& vTo, const LTVector& vDir, float fHow)
{
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
	{
		int   nPart = 0;
		float fAlong = 0.0f;
		if (pDoll->Lives())
			continue;
		if (pDoll->Reach(vFrom, vTo, &nPart, &fAlong) < 5.0f)
		{
			pDoll->Punch(pDoll->Point(nPart, fAlong), vDir, fHow);
			return true;
		}
	}
	return false;
}

bool P5Ragdoll_Pin(const LTVector& vFrom, const LTVector& vTo, float fMost, HOBJECT hObj, P5Pin* pPin, LTVector* pAt)
{
	pPin->pDoll = LTNULL;
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
	{
		int   nPart = 0;
		float fAlong = 0.0f;
		if (hObj ? !pDoll->Of(hObj) : pDoll->Lives())
			continue;
		float f = pDoll->Reach(vFrom, vTo, &nPart, &fAlong);
		if (f < fMost)
		{
			fMost = f;
			pPin->pDoll = pDoll;
			pPin->nPart = nPart;
			pPin->fAlong = fAlong;
		}
	}
	return pPin->pDoll && P5Ragdoll_PinAt(*pPin, pAt, LTNULL);
}

// ---- M-P8-37: cuts ---------------------------------------------------------

namespace
{
	struct Marked
	{
		HOBJECT   hObj;
		bool      bBody;
		float     fGone, fYoung, fDrip, fBled;
		int       nNext, anWhen[32], nNode;			// (one of ours: where he bleeds)
		LTVector  vDrip;
		BodyMarks m;
	};
	Marked s_aMarked[24];
	int    s_nMarked;

	void ShowMarks(const Marked& k) { plat_MarksSet((unsigned)(uintptr_t)k.hObj, &k.m); }

	bool JointsOf(HOBJECT hObj, const CP5Ragdoll* pOf, HOBJECT* pObj, LTVector* pPos, Mat3* pRot, int* pIs)
	{
		for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
			if (pOf ? pDoll == pOf : pDoll->Of(hObj))
			{
				pDoll->Joints(pPos, pRot, pIs);
				*pObj = pDoll->Body();
				return true;
			}
		*pObj = hObj;
		return !pOf && hObj && Nodes(hObj, pPos, pRot, pIs);
	}

	int Lay(Marked& k, int nNode, const LTVector& vO, const Mat3& r, int nKind, const LTVector& vAt, const LTVector& vAlong, const LTVector& vAcross, const LTVector& vOut)
	{
		float fScale = Dot(r.x, r.x);
		if (fScale < 0.0001f)
			return -1;
		// a new one, or in the place of the oldest: bruises are ten at most
		int n = -1, nBruises = 0;
		for (int i = 0; nKind == MARK_BRUISE && i < k.m.nMarks; i++)
			if (k.m.a[i].nKind == MARK_BRUISE)
			{
				nBruises++;
				if (n < 0 || k.anWhen[i] < k.anWhen[n])
					n = i;
			}
		if (nBruises < 10)
		{
			n = k.m.nMarks < 32 ? k.m.nMarks++ : 0;
			for (int i = 0; k.m.nMarks == 32 && n == 0 && i < 32; i++)
				if (k.anWhen[i] < k.anWhen[n])
					n = i;
		}
		k.anWhen[n] = ++k.nNext;
		BodyMark& b = k.m.a[n];
		Mat3     t = r.Transposed();
		LTVector a[4] = { t.Mul(vAt - vO) * (1.0f / fScale), t.Mul(vAlong) * (1.0f / fScale), t.Mul(vAcross) * (1.0f / fScale), t.Mul(vOut) * (1.0f / fScale) };
		float*   p[4] = { b.aAt, b.aAlong, b.aAcross, b.aOut };
		for (int i = 0; i < 4; i++)
			p[i][0] = a[i].x, p[i][1] = a[i].y, p[i][2] = a[i].z;
		b.nNode = nNode;
		b.nKind = nKind;
		b.fAge = 0.0f;
		b.fHow = 1.0f;
		return n;
	}

	// the cut that grows: whose, which, and where it began
	Marked*  s_pGrows;
	int      s_nGrows, s_nGrowsWhen;
	LTVector s_vGrows, s_vGrowsOff;
}

static void MarksGo(HOBJECT hFrom, HOBJECT hTo)
{
	for (int i = 0; i < 24; i++)
		if (s_aMarked[i].hObj && s_aMarked[i].hObj == hFrom)
		{
			plat_MarksSet((unsigned)(uintptr_t)hFrom, LTNULL);
			s_aMarked[i].hObj = hTo;
			s_aMarked[i].bBody = true;
			if (hTo)
				ShowMarks(s_aMarked[i]);
		}
}

void P5Marks_Reset()
{
	s_pGrows = LTNULL;
	for (int i = 0; i < 24; i++)
		MarksGo(s_aMarked[i].hObj, LTNULL);
}

static int Mark(HOBJECT hOf, const P5Pin* pPin, const LTVector& vAt, const LTVector& vSquare, const LTVector* pOut,
				const LTVector& vHand, int nKind, float fHow, Marked** ppMarked)
{
	const bool bStab = nKind == MARK_STAB, bBruise = nKind == MARK_BRUISE;
	LTVector aPos[NUM_N];
	Mat3     aRot[NUM_N];
	int      aIs[NUM_N], i, nPart = -1;
	HOBJECT  hObj;
	float    fBest = 1.0e9f, fAlong = 0.0f;
	LTVector vMid(0, 0, 0);

	if (bBruise ? !P5Blood_Gore() || (s_vtBruises.IsInitted() && s_vtBruises.GetFloat() == 0.0f) : P5Blood_Amount() <= 0.0f)
		return -1;
	if (!JointsOf(hOf, pPin ? pPin->pDoll : LTNULL, &hObj, aPos, aRot, aIs))
		return -1;

	// which part of him, and the middle of that
	for (i = 0; i < c_nParts; i++)
	{
		LTVector a = aPos[s_aPointNode[s_aParts[i].a]], u = aPos[s_aPointNode[s_aParts[i].b]] - a, w = vAt - a;
		float    uu = Dot(u, u), t = uu > 0.001f ? Dot(w, u) / uu : 0.0f;
		t = t < 0.0f ? 0.0f : t > (i ? 1.0f : 1.5f) ? (i ? 1.0f : 1.5f) : t;
		float    f = Len(w - u * t) - s_aParts[i].fRadius;
		if (f < fBest)
			fBest = f, nPart = i, fAlong = t, vMid = a + u * t;
	}
	if (nPart < 0 || fBest > 12.0f)
		return -1;

	const int   n = nPart == 0 && fAlong < 0.5f ? N_NECK : s_aParts[nPart].nNode;
	const float fThick = nPart == 0 && fAlong < 0.5f ? 4.0f : s_aParts[nPart].fRadius;
	LTVector    vN = Unit(vSquare, LTVector(0, 1, 0)), vOut = pOut ? *pOut : vHand - vMid;
	vOut = Unit(vOut - vN * Dot(vOut, vN), Unit(Cross(vN, LTVector(0.3f, 0.2f, 1.0f)), LTVector(1, 0, 0)));
	LTVector    vAlong = Cross(vN, vOut), vOff = vAt - vMid;
	float       f = Dot(vOff, vAlong), fMost = fThick * 0.5f;
	f = f < -fMost ? -fMost : f > fMost ? fMost : f;
	float       fN = Dot(vOff, vN);
	if (bBruise)
		fN = fN < -fMost ? -fMost : fN > fMost ? fMost : fN;
	LTVector    vC = vMid + vAlong * f + vN * fN + vOut * fThick;

	Marked* p = LTNULL;
	for (i = 0; i < 24 && !p; i++)
		if (s_aMarked[i].hObj == hObj)
			p = &s_aMarked[i];
	for (i = 0; i < 24 && !p; i++)
		if (!s_aMarked[i].hObj)
			p = &s_aMarked[i], p->m.nMarks = p->nNext = 0, p->fBled = 99.0f;
	if (!p)
	{
		p = &s_aMarked[s_nMarked++ % 24];
		MarksGo(p->hObj, LTNULL);
		p->m.nMarks = p->nNext = 0;
		p->fBled = 99.0f;
	}
	p->hObj = hObj;
	p->bBody = pPin != LTNULL;
	p->fGone = p->fYoung = 0.0f;
	if (ppMarked)
		*ppMarked = p;
	if (bBruise)
	{
		// the same place again: it is a worse one
		const float fScale = Dot(aRot[n].x, aRot[n].x);
		LTVector    vIn = fScale > 0.0001f ? aRot[n].Transposed().Mul(vC - aPos[n]) * (1.0f / fScale) : LTVector(0, 0, 0);
		for (i = 0; i < p->m.nMarks; i++)
		{
			BodyMark& b = p->m.a[i];
			if (b.nKind != MARK_BRUISE || b.nNode != aIs[n] || Len(LTVector(b.aAt[0], b.aAt[1], b.aAt[2]) - vIn) * (float)sqrt(fScale) > 3.0f)
				continue;
			if (b.fHow < 1.0f)
				for (int k = 0; k < 3; k++)
					b.aAlong[k] *= 1.1f, b.aAcross[k] *= 1.1f;
			b.fHow = b.fHow + 0.25f + 0.3f * fHow > 1.0f ? 1.0f : b.fHow + 0.25f + 0.3f * fHow;
			b.fAge *= 0.3f;
			ShowMarks(*p);
			return i;
		}
		const float fB = (n == N_HEAD || n == N_NECK ? 4.2f : fThick > 6.0f ? 6.0f : fThick * 1.15f) * (0.8f + 0.4f * fHow), a = GetRandom(0.0f, 3.1f);
		i = Lay(*p, aIs[n], aPos[n], aRot[n], MARK_BRUISE, vC, (vAlong * (float)cos(a) + vN * (float)sin(a)) * fB,
			(vN * (float)cos(a) - vAlong * (float)sin(a)) * (fB * GetRandom(0.8f, 1.0f)), vOut * (fThick + 1.0f));
		if (i >= 0)
			p->m.a[i].fHow = 0.25f + 0.6f * fHow;
		ShowMarks(*p);
		return i;
	}
	p->fDrip = p->fBled = 0.0f;
	p->nNode = n;

	const float fBig = 0.6f + 0.4f * fHow, fLong = bStab ? 3.2f : (fThick > 6.0f ? 9.5f : fThick * 1.5f) * fBig * GetRandom(0.9f, 1.15f);
	const float fWide = bStab ? 3.2f : fLong * 0.45f + 0.6f;

	// what runs down from it, unless he lies on his back
	LTVector vDown = LTVector(0, -1, 0);
	vDown = vDown - vOut * Dot(vDown, vOut);
	if (Len(vDown) > 0.4f)
	{
		vDown = Unit(vDown, vAlong);
		LTVector vSide = Cross(vOut, vDown);
		Lay(*p, aIs[n], aPos[n], aRot[n], MARK_RUNS, vC - vDown * 1.2f, vDown * ((fThick > 6.0f ? 15.0f : 9.0f) * fBig),
			vSide * (bStab ? 2.6f : 2.0f + (float)fabs(Dot(vAlong, vSide)) * fLong * 0.65f), vOut * (fThick + 1.0f));
	}
	const int nMark = Lay(*p, aIs[n], aPos[n], aRot[n], nKind, vC, vAlong * fLong, vN * fWide, vOut * (fThick + 1.0f));
	{
		float fScale = Dot(aRot[n].x, aRot[n].x);
		p->vDrip = fScale > 0.0001f ? aRot[n].Transposed().Mul(vC - aPos[n]) * (1.0f / fScale) : LTVector(0, 0, 0);
	}
	ShowMarks(*p);
	return nMark;
}

void P5Marks_Add(HOBJECT hOf, const P5Pin* pPin, const LTVector& vAt, const LTVector& vSquare, const LTVector* pOut,
				 const LTVector& vHand, bool bStab, float fHow)
{
	Mark(hOf, pPin, vAt, vSquare, pOut, vHand, bStab ? MARK_STAB : MARK_SLASH, fHow, LTNULL);
}

void P5Marks_Grow(HOBJECT hOf, const P5Pin* pPin, const LTVector& vFrom, const LTVector& vTo, const LTVector& vOut, bool bNew)
{
	LTVector aPos[NUM_N];
	Mat3     aRot[NUM_N];
	int      aIs[NUM_N], n;
	HOBJECT  hObj;

	if (P5Blood_Amount() <= 0.0f || !JointsOf(hOf, pPin ? pPin->pDoll : LTNULL, &hObj, aPos, aRot, aIs))
		return;
	for (int nTry = 0; nTry < 2; nTry++)
	{
		bool bMade = false;
		if (bNew || !s_pGrows || s_pGrows->hObj != hObj || s_pGrows->anWhen[s_nGrows] != s_nGrowsWhen)
		{
			LTVector vDir = Unit(vTo - vFrom, LTVector(0, 1, 0));
			s_pGrows = LTNULL;
			s_nGrows = Mark(hOf, pPin, vFrom, Cross(vOut, vDir), &vOut, vFrom + vOut * 20.0f, MARK_SLASH, 0.35f, &s_pGrows);
			if (s_nGrows < 0 || !s_pGrows)
			{
				s_pGrows = LTNULL;
				return;
			}
			s_nGrowsWhen = s_pGrows->anWhen[s_nGrows];
			bMade = true;
		}
		BodyMark& b = s_pGrows->m.a[s_nGrows];
		for (n = 0; n < NUM_N && aIs[n] != b.nNode; n++)
			;
		if (n == NUM_N)
			return;
		const float fScale = Dot(aRot[n].x, aRot[n].x), fBig = (float)sqrt(fScale);
		if (fScale < 0.0001f)
			return;
		const Mat3     t = aRot[n].Transposed();
		const LTVector o(b.aOut[0], b.aOut[1], b.aOut[2]);
		LTVector vIn = t.Mul(vTo - aPos[n]) * (1.0f / fScale);
		if (bMade)
		{
			s_vGrows = LTVector(b.aAt[0], b.aAt[1], b.aAt[2]);
			s_vGrowsOff = s_vGrows - t.Mul(vFrom - aPos[n]) * (1.0f / fScale);
		}
		bNew = false;
		LTVector d = vIn + s_vGrowsOff - s_vGrows;
		d = d - o * (Dot(d, o) / Dot(o, o));
		const float fLong = Len(d) * fBig;
		if (fLong > 15.0f)
		{
			bNew = true;					// (he is round: from here on it is another one)
			continue;
		}
		LTVector u = fLong > 0.05f ? d * (1.0f / fLong) : LTVector(b.aAlong[0], b.aAlong[1], b.aAlong[2]);
		if (fLong <= 0.05f)
			u = u * (1.0f / (Len(u) * fBig));
		LTVector w = Cross(o, u), vAt = s_vGrows + d * 0.5f, vA = u * (fLong * 0.5f + 1.1f);
		w = w * ((fLong * 0.16f + 1.5f) / (Len(w) * fBig));
		for (int k = 0; k < 3; k++)
		{
			b.aAt[k] = (&vAt.x)[k];
			b.aAlong[k] = (&vA.x)[k];
			b.aAcross[k] = (&w.x)[k];
		}
		ShowMarks(*s_pGrows);
		return;
	}
}

void P5Body_Struck(HOBJECT hObj, const P5Pin* pPin, const LTVector& vAt, const LTVector& vDir, float fHow, bool bGun, bool bHead, bool bHeard)
{
	if (bHeard)
	{
		BodyHeard(GetRandom(0, 1) ? "Guns\\Snd\\impacts\\hand\\gen\\impact1.wav" : "Guns\\Snd\\impacts\\hand\\gen\\impact2.wav", vAt, 800.0f,
			58.0f + 42.0f * fHow, GetRandom(0.93f, 1.06f) * (bHead ? 1.08f : bGun ? 0.88f : 1.0f));
		if (bGun || fHow > 0.5f)
			BodyHeard("Guns\\Snd\\impacts\\flesh\\impact1.wav", vAt, 600.0f, 20.0f + 25.0f * fHow, GetRandom(0.8f, 0.9f));
	}
	if (!hObj && !pPin)
		return;
	LTVector vOut = vDir * -1.0f, vN = Cross(vDir, LTVector(0, 1, 0));
	Mark(hObj, pPin, vAt, Len(vN) > 0.2f ? vN : LTVector(1, 0, 0), &vOut, vAt, MARK_BRUISE, fHow, LTNULL);
}

void P5Marks_Update(float fTime)
{
	CSpecialFXList* pList = LTNULL;
	for (int i = 0; i < 24; i++)
	{
		Marked& k = s_aMarked[i];
		if (!k.hObj)
			continue;
		if (!k.bBody)
		{
			bool bThere = false;
			if (!pList)
				pList = g_pGameClientShell->GetSFXMgr()->GetFXList(SFX_CHARACTER_ID);
			for (int c = 0; pList && c < pList->GetSize() && !bThere; c++)
				bThere = (*pList)[c] && (*pList)[c]->GetServerObj() == k.hObj;
			if (!bThere)
			{
				// (his body may be about to be there)
				if (k.fGone == 0.0f)
					plat_MarksSet((unsigned)(uintptr_t)k.hObj, LTNULL);
				if ((k.fGone += fTime) > 1.0f)
					k.hObj = LTNULL;
				continue;
			}
		}
		if (k.fYoung > 9.0f)
			continue;
		k.fYoung += fTime;
		for (int m = 0; m < k.m.nMarks; m++)
			k.m.a[m].fAge += fTime;
		ShowMarks(k);
		k.fBled += fTime;
		if (k.fBled < 9.0f && (k.fDrip -= fTime) <= 0.0f)
		{
			LTVector aPos[NUM_N];
			Mat3     aRot[NUM_N];
			int      aIs[NUM_N];
			HOBJECT  h;
			k.fDrip = GetRandom(0.12f, 0.3f) * (1.0f + k.fBled * 0.4f);
			if (JointsOf(k.hObj, LTNULL, &h, aPos, aRot, aIs))
				P5Blood_Drip(aPos[k.nNode] + aRot[k.nNode].Mul(k.vDrip));
		}
	}
}

void P5Ragdoll_Tug(const P5Pin& pin, const LTVector& vBy, float fTime)
{
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
		if (pDoll == pin.pDoll)
			pDoll->Tug(pin.nPart, pin.fAlong, vBy, fTime);
}

void P5Ragdoll_PunchHim(HOBJECT hObj, const LTVector& vAt, const LTVector& vDir, float fHow)
{
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
		if (pDoll->Lives() && pDoll->Of(hObj) && !pDoll->IsRising())
			pDoll->Punch(vAt, vDir, fHow * 0.7f);
}

bool P5Ragdoll_PinAt(const P5Pin& pin, LTVector* pAt, LTVector* pAxes)
{
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
		if (pDoll == pin.pDoll)
		{
			if (!pDoll->Has(pin.nPart))
				return false;
			*pAt = pDoll->Point(pin.nPart, pin.fAlong);
			if (pAxes)
			{
				// (parts 1 and 2 are the chest, whose way across is the shoulders')
				LTVector vUp = pDoll->Point(pin.nPart, 1.0f) - pDoll->Point(pin.nPart, 0.0f);
				LTVector vAcross = pin.nPart == 2 ? pDoll->Point(1, 1.0f) - pDoll->Point(1, 0.0f) : pDoll->Point(2, 1.0f) - pDoll->Point(2, 0.0f);
				Mat3 m = Frame(vAcross, vUp);
				pAxes[0] = m.x;
				pAxes[1] = m.y;
				pAxes[2] = m.z;
			}
			return true;
		}
	return false;
}

static CP5Ragdoll* Nearest(const LTVector& vAt, int* pPart, float* pAlong)
{
	CP5Ragdoll* pBest = LTNULL;
	float       fBest = 9.0f;			// 15 cm from his skin

	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
	{
		int   nPart = 0;
		float fAlong = 0.0f, f = pDoll->Reach(vAt, vAt, &nPart, &fAlong);
		if (f < fBest && !pDoll->Lives())
		{
			fBest = f;
			pBest = pDoll;
			*pPart = nPart;
			*pAlong = fAlong;
		}
	}
	return pBest;
}

bool P5Ragdoll_Near(const LTVector& vAt)
{
	int   nPart;
	float fAlong;
	return Nearest(vAt, &nPart, &fAlong) != LTNULL;
}

bool P5Ragdoll_Grab(int nHand, const LTVector& vAt)
{
	Grab& g = s_aGrabs[nHand & 1];

	g.pDoll = Nearest(vAt, &g.nPart, &g.fAlong);
	g.vOff.Init();
	if (!g.pDoll)
		return false;
	g.vTo = vAt;
	g.vAt = g.pDoll->Point(g.nPart, g.fAlong);
	g.fSlips = 0.0f;
	g.fSeen = g_pLTClient->GetTime();
	g.pDoll->Held();
	return true;
}

bool P5Ragdoll_On()
{
	return s_vtRagdolls.IsInitted() && s_vtRagdolls.GetFloat() != 0.0f;
}

// M-P8-20: where he hangs or lies, and not where his animation has him
bool P5Ragdoll_Living(HOBJECT hObj, const LTVector& vFrom, const LTVector& vTo, float* pFar, LTVector* pAt, int* pWhere)
{
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
		if (pDoll->Lives() && pDoll->Of(hObj) && !pDoll->IsRising())
		{
			int   nPart = 0;
			float fAlong = 0.0f;
			*pFar = pDoll->Reach(vFrom, vTo, &nPart, &fAlong);
			if (pAt)
				*pAt = pDoll->Point(nPart, fAlong);
			if (pWhere)
				*pWhere = nPart == 0 ? (fAlong < 0.45f ? P8W_THROAT : P8W_HEAD) : nPart == 1 ? (fAlong > 0.93f ? P8W_THROAT : fAlong > 0.45f ? P8W_CHEST : P8W_BELLY) :
					nPart == 2 ? P8W_CHEST : nPart < 5 ? P8W_BELLY : nPart < 9 ? P8W_ARM : P8W_LEG;
			return true;
		}
	return false;
}

bool P5Ragdoll_Throat(HOBJECT hObj, LTVector* pFrom, LTVector* pTo)
{
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
		if (pDoll->Lives() && pDoll->Of(hObj) && !pDoll->IsRising())
		{
			*pFrom = pDoll->Point(0, -0.05f);
			*pTo = pDoll->Point(0, 0.55f);
			return true;
		}
	return false;
}

// M-P8-20: one who lives and is one meanwhile, by what is nearest of him
bool P5Ragdoll_Seize(int nHand, HOBJECT hObj, const LTVector& vAt)
{
	Grab& g = s_aGrabs[nHand & 1];

	g.pDoll = LTNULL;
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
		if (pDoll->Lives() && pDoll->Of(hObj) && !pDoll->IsRising())
		{
			g.pDoll = pDoll;
			pDoll->Reach(vAt, vAt, &g.nPart, &g.fAlong);
		}
	if (!g.pDoll)
		return false;
	g.vTo = g.vAt = g.pDoll->Point(g.nPart, g.fAlong);
	g.vOff = g.vTo - vAt;
	g.fSlips = 0.0f;
	g.fSeen = g_pLTClient->GetTime();
	g.pDoll->Held();
	return true;
}

bool P5Ragdoll_Keep(int nHand, const LTVector& vAt, int nLimb)
{
	if (nLimb < 0)
	{
		// (M-P8-20: he has died there: what is nearest of him, wherever that is by now)
		Grab& g = s_aGrabs[nHand & 1];
		float fBest = 45.0f;
		g.pDoll = LTNULL;
		for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
		{
			int   nPart = 0;
			float fAlong = 0.0f, f = pDoll->Reach(vAt, vAt, &nPart, &fAlong);
			if (pDoll->Lives() || f >= fBest)
				continue;
			fBest = f;
			g.pDoll = pDoll;
			g.nPart = nPart;
			g.fAlong = fAlong;
		}
		if (!g.pDoll)
			return false;
		g.vTo = g.vAt = g.pDoll->Point(g.nPart, g.fAlong);
		g.vOff = g.vTo - vAt;
		g.fSlips = 0.0f;
		g.fSeen = g_pLTClient->GetTime();
		g.pDoll->Held();
		return true;
	}
	static const int s_aLimbs[4] = { 6, 8, 10, 12 };	// (in s_aParts: forearms and shins)
	Grab& g = s_aGrabs[nHand & 1];
	float fBest = 80.0f;			// (his own pose has the arm elsewhere)

	g.pDoll = LTNULL;
	g.nPart = s_aLimbs[nLimb & 3];
	g.fAlong = 0.85f;
	for (CP5Ragdoll* pDoll = s_pFirst; pDoll; pDoll = pDoll->m_pNext)
	{
		float f = Len(pDoll->Point(g.nPart, g.fAlong) - vAt);
		if (f < fBest && pDoll->Has(g.nPart))
		{
			fBest = f;
			g.pDoll = pDoll;
		}
	}
	if (!g.pDoll)
		return false;
	g.vTo = g.vAt = g.pDoll->Point(g.nPart, g.fAlong);
	g.vOff = g.vTo - vAt;
	g.fSlips = 0.0f;
	g.fSeen = g_pLTClient->GetTime();
	g.pDoll->Held();
	return true;
}

bool P5Ragdoll_Pull(int nHand, const LTVector& vTo)
{
	Grab& g = s_aGrabs[nHand & 1];

	if (!g.pDoll)
		return false;
	g.vOff *= (float)exp(-4.0f * g_pGameClientShell->GetFrameTime());
	g.vTo = vTo + g.vOff;
	g.fSeen = g_pLTClient->GetTime();
	// what hangs too far behind, or behind a wall, slips out of the hand
	g.fSlips = Len(g.vTo - g.pDoll->Point(g.nPart, g.fAlong)) > 42.0f ? g.fSlips + g_pGameClientShell->GetFrameTime() : 0.0f;
	if (g.fSlips > 0.25f)
		g.pDoll = LTNULL;
	return g.pDoll != LTNULL;
}

void P5Ragdoll_Let(int nHand, const LTVector& vVel)
{
	Grab& g = s_aGrabs[nHand & 1];
	CP5Ragdoll* pDoll = g.pDoll;

	g.pDoll = LTNULL;
	float f = Len(vVel);
	if (!pDoll || f < 60.0f)
		return;
	// thrown: no farther than arms can
	pDoll->Thrown(vVel * (f > 380.0f ? 380.0f / f : 1.0f), s_aGrabs[!(nHand & 1)].pDoll == pDoll ? 0.6f : 0.4f);
}

void P5Ragdoll_End(CP5Ragdoll* pDoll)
{
	for (int i = 0; i < 2; i++)
		if (s_aGrabs[i].pDoll == pDoll)
			s_aGrabs[i].pDoll = LTNULL;
	if (pDoll)
	{
		CP5Ragdoll** ppDoll = &s_pFirst;
		while (*ppDoll && *ppDoll != pDoll)
			ppDoll = &(*ppDoll)->m_pNext;
		if (*ppDoll)
			*ppDoll = pDoll->m_pNext;
		pDoll->End();
		debug_delete(pDoll);
	}
}

#endif // NOLF_NATIVE
