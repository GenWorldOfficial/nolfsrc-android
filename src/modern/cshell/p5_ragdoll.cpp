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
//           The native port only (NOLF_NATIVE), and single player.
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_ragdoll.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "SFXMsgIds.h"
#include "VarTrack.h"
#include "cshell/p2_bighead.h"

extern CGameClientShell*	g_pGameClientShell;

// native/plat/nolfplat_system.cpp
extern "C" int  plat_RagdollTake(const float* pPos, float* pPush);			// its number, or 0
extern "C" void plat_RagdollMoved(int nDoll, const float* pPos, int bDone);

namespace
{
	VarTrack	s_vtRagdolls;
	VarTrack	s_vtForce;

	const float c_fGravity	= 1100.0f;
	const float c_fRadius	= 4.5f;
	const float c_fMaxSpeed	= 1400.0f;
	const float c_fAge		= 9.0f;		// seconds, at most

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

	// the node each point is
	const int s_aPointNode[NUM_P] =
	{
		N_LEGUL, N_LEGUR, N_CHEST, N_ARMUL, N_ARMUR, N_NECK, N_HEAD, N_ARMLL, N_ARMLR, N_HANDL, N_HANDR,
		N_LEGLL, N_LEGLR, N_FOOTL, N_FOOTR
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

class CP5Ragdoll
{
public:
	bool Start(HOBJECT hBody, int nBodyState);
	void Update(float fTime);
	void End() { g_pLTClient->ModelNodeControl(m_hBody, LTNULL, LTNULL); plat_RagdollMoved(m_nDoll, &m_aPos[P_WAIST].x, 1); }

private:
	struct Bone { short a, b; float fMin, fMax; };

	static void NodeFn(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat, void* pUser)
	{
		((CP5Ragdoll*)pUser)->Node(hObj, hNode, pMat);
	}

	void Node(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat);
	void Add(int a, int b, float fMin, float fMax)
	{
		Bone& bone = m_aBones[m_nBones++];
		bone.a = a; bone.b = b; bone.fMin = fMin; bone.fMax = fMax;
	}
	float Dist(int a, int b) const { return Len(m_aPos0[a] - m_aPos0[b]); }	// a bone's length
	void Rigid(int a, int b) { float f = Dist(a, b); Add(a, b, f, f); }
	void Step(float fTime);
	void Solve();
	void Knee(int nHip, int nKnee, int nFoot, const LTVector& vRight);
	void Collide(int i, const LTVector& vWas);
	void Rub(int i, const LTVector& vWas, const LTVector& vNormal, float fDepth);
	void Untangle(int i);
	void Pose();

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
	float		m_fKnee;				// which way knees bend about the hips' axis
	LTVector	m_vObject;

	// the pose it started from, and as it is
	signed char	m_aIndex[128];			// the model's node -> N_*
	LTVector	m_aNodePos0[NUM_N], m_aNodePos[NUM_N];
	Mat3		m_aNodeRot0[NUM_N], m_aNodeRot[NUM_N];
	LTVector	m_aPos0[NUM_P];
	Mat3		m_mPelvis0, m_mChest0;	// transposed
};

bool CP5Ragdoll::Start(HOBJECT hBody, int nBodyState)
{
	HMODELNODE hNode;
	LTransform tf;
	LTVector   vPush(0, 0, 0), vScale(1, 1, 1);
	int        i;

	m_hBody = hBody;
	g_pLTClient->GetObjectScale(hBody, &vScale);
	m_nBones = 0;
	m_nNext = 0;
	memset(m_aTangled, 0, sizeof(m_aTangled));
	m_fAge = m_fStill = 0.0f;
	m_bDone = false;
	memset(m_aIndex, -1, sizeof(m_aIndex));

	for (i = 0; i < NUM_N; i++)
	{
		if (g_pModelLT->GetNode(hBody, (char*)s_aNodes[i], hNode) != LT_OK || (uint32)hNode >= sizeof(m_aIndex) ||
			g_pModelLT->GetNodeTransform(hBody, hNode, tf, LTTRUE) != LT_OK)
			return false;

		LTVector vRight, vUp, vForward;
		g_pMathLT->GetRotationVectors(tf.m_Rot, vRight, vUp, vForward);
		m_aIndex[(uint32)hNode] = (signed char)i;
		m_aNodePos0[i] = tf.m_Pos;
		m_aNodeRot0[i].x = vRight * vScale.x;
		m_aNodeRot0[i].y = vUp * vScale.y;
		m_aNodeRot0[i].z = vForward * vScale.z;
	}

	for (i = 0; i < NUM_P; i++)
	{
		m_aPos[i] = m_aNodePos0[s_aPointNode[i]];
		m_aGround[i] = m_aTouch[i] = false;
	}

	// (the bones are as they were, whatever comes out of a wall below)
	for (i = 0; i < NUM_P; i++)
		m_aPos0[i] = m_aPos[i];
	m_aPos0[P_HEAD] = m_aPos[P_HEAD] + Unit(m_aPos[P_HEAD] - m_aPos[P_NECK], LTVector(0, 1, 0)) * 4.0f;

	// one that is inside a wall as he dies comes out of it
	LTVector vMiddle, vNormal, vPoint;
	g_pLTClient->GetObjectPos(hBody, &vMiddle);
	for (i = 0; i < NUM_P; i++)
		if (Ray(vMiddle, m_aPos[i], &vNormal, &vPoint))
			m_aPos[i] = vPoint + vNormal * c_fRadius;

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
	g_pLTClient->GetObjectPos(hBody, &m_vObject);
	m_nDoll = plat_RagdollTake(&m_vObject.x, &vPush.x);

	float fForce = (nBodyState == eBodyStateExplode ? 260.0f : 150.0f) * s_vtForce.GetFloat();
	float fSpin = GetRandom(-0.25f, 0.25f);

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
		m_aVel[i] = vPush * f;
	}

	Pose();
	return g_pLTClient->ModelNodeControl(hBody, NodeFn, this) == LT_OK;
}

void CP5Ragdoll::Update(float fTime)
{
	LTVector vObject;
	int      i, nSteps;

	g_pLTClient->GetObjectPos(m_hBody, &vObject);
	if (m_bDone)
	{
		// (the server's body comes to where it lies first)
		m_fStill += fTime;
		if (m_fStill < 2.5f)
		{
			m_vObject = vObject;
			return;
		}

		// what it lies on may carry it
		LTVector vMoved = vObject - m_vObject;
		if (Dot(vMoved, vMoved) > 0.0001f)
		{
			for (i = 0; i < NUM_P; i++)
				m_aPos[i] = m_aPos[i] + vMoved;
			Pose();
		}
		m_vObject = vObject;
		return;
	}

	if (fTime <= 0.0001f)
		return;
	if (fTime > 0.1f)
		fTime = 0.1f;

	nSteps = (int)(fTime * 75.0f) + 1;
	for (i = 0; i < nSteps; i++)
		Step(fTime / nSteps);
	Pose();

	float fFastest = 0.0f;
	for (i = 0; i < NUM_P; i++)
		if (Dot(m_aVel[i], m_aVel[i]) > fFastest)
			fFastest = Dot(m_aVel[i], m_aVel[i]);

	m_fAge += fTime;
	m_fStill = fFastest < 15.0f * 15.0f ? m_fStill + fTime : 0.0f;
	bool bTouch = false;
	for (i = 0; i < NUM_P; i++)
		bTouch = bTouch || m_aTouch[i];
	m_bDone = m_fStill > 0.7f || (m_fAge > c_fAge && bTouch) || m_fAge > c_fAge * 3.0f;
	if (m_bDone)
		m_fStill = 0.0f;
	plat_RagdollMoved(m_nDoll, &m_aPos[P_WAIST].x, m_bDone);
	m_vObject = vObject;
}

void CP5Ragdoll::Step(float fTime)
{
	LTVector aWas[NUM_P];
	int      i;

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

	for (i = 0; i < 10; i++)
		Solve();
	for (i = 0; i < NUM_P; i++)
		Collide(i, aWas[i]);
	for (i = 0; i < 3; i++)
		Solve();
	for (i = 0; i < NUM_P; i++)
		Collide(i, aWas[i]);

	// two of them a step
	for (i = 0; i < 2; i++)
	{
		int nPoint = m_nNext;
		m_nNext = (m_nNext + 1) % NUM_P;
		LTVector vWas = m_aPos[nPoint];
		Untangle(nPoint);
		aWas[nPoint] = aWas[nPoint] + (m_aPos[nPoint] - vWas);		// (no speed from it)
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
			float f = 1.0f - 9.0f * fTime;
			if (f < 0.0f) f = 0.0f;
			m_aVel[i].x *= f;
			m_aVel[i].z *= f;
			if (m_aVel[i].y > 0.0f)
				m_aVel[i].y *= 0.5f;
		}
		if (m_aTouch[i])
			m_aVel[i] = m_aVel[i] * fCalm;
	}
}

void CP5Ragdoll::Solve()
{
	for (int i = 0; i < m_nBones; i++)
	{
		const Bone& bone = m_aBones[i];
		LTVector    v = m_aPos[bone.b] - m_aPos[bone.a];
		float       f = Len(v);
		float       fWant = f < bone.fMin ? bone.fMin : f > bone.fMax ? bone.fMax : f;

		if (f == fWant || f < 0.001f)
			continue;

		v = v * ((f - fWant) / f * 0.5f);
		m_aPos[bone.a] = m_aPos[bone.a] + v;
		m_aPos[bone.b] = m_aPos[bone.b] - v;
	}

	LTVector vRight = Unit(m_aPos[P_HIPR] - m_aPos[P_HIPL], LTVector(1, 0, 0));
	Knee(P_HIPL, P_KNEEL, P_FOOTL, vRight);
	Knee(P_HIPR, P_KNEER, P_FOOTR, vRight);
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

	float f = Len(vAlong), fLess = fDepth * 0.6f;
	if (f > 0.0001f)
		m_aPos[i] = m_aPos[i] - vAlong * (fLess < f ? fLess / f : 1.0f);
}

void CP5Ragdoll::Collide(int i, const LTVector& vWas)
{
	LTVector vNormal, vPoint;
	int      nPass;

	m_aGround[i] = m_aTouch[i] = false;
	for (nPass = 0; nPass < 3; nPass++)
	{
		LTVector vMove = m_aPos[i] - vWas;
		float    f = Len(vMove);

		if (f < 0.001f)
			break;
		if (!Ray(vWas, m_aPos[i] + vMove * (c_fRadius / f), &vNormal, &vPoint))
			break;

		float fDepth = c_fRadius - Dot(m_aPos[i] - vPoint, vNormal);
		if (fDepth <= 0.0f)
			break;
		m_aTouch[i] = true;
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
	if (Ray(m_aPos[i] + LTVector(0, 3.0f, 0), m_aPos[i] - LTVector(0, c_fRadius, 0), &vNormal, &vPoint) && vNormal.y > 0.3f)
	{
		float fDepth = c_fRadius - Dot(m_aPos[i] - vPoint, vNormal);
		if (fDepth > 0.0f)
		{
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
	LTVector vHips = (m_aPos[P_HIPL] + m_aPos[P_HIPR]) * 0.5f, vHips0 = (m_aPos0[P_HIPL] + m_aPos0[P_HIPR]) * 0.5f;
	Mat3     mPelvis = Frame(m_aPos[P_HIPR] - m_aPos[P_HIPL], m_aPos[P_WAIST] - vHips).Mul(m_mPelvis0);
	Mat3     mChest = Frame(m_aPos[P_SHR] - m_aPos[P_SHL], m_aPos[P_NECK] - m_aPos[P_WAIST]).Mul(m_mChest0);
	int      i;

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
}

void CP5Ragdoll::Node(HOBJECT hObj, HMODELNODE hNode, LTMatrix* pMat)
{
	int i = (uint32)hNode < sizeof(m_aIndex) ? m_aIndex[(uint32)hNode] : -1;

	if (i >= 0 && pMat)
	{
		const Mat3&     r = m_aNodeRot[i];
		const LTVector& p = m_aNodePos[i];

		pMat->m[0][0] = r.x.x; pMat->m[0][1] = r.y.x; pMat->m[0][2] = r.z.x; pMat->m[0][3] = p.x;
		pMat->m[1][0] = r.x.y; pMat->m[1][1] = r.y.y; pMat->m[1][2] = r.z.y; pMat->m[1][3] = p.y;
		pMat->m[2][0] = r.x.z; pMat->m[2][1] = r.y.z; pMat->m[2][2] = r.z.z; pMat->m[2][3] = p.z;
	}
	P2BigHead_ScaleNode(hObj, hNode, pMat);		// M-P2-10
}

void P5Ragdoll_Init()
{
	s_vtRagdolls.Init(g_pLTClient, "Ragdolls", LTNULL, 1.0f);
	s_vtForce.Init(g_pLTClient, "RagdollForce", LTNULL, 1.0f);
}

CP5Ragdoll* P5Ragdoll_Start(HOBJECT hBody, int nBodyState)
{
	LTAnimTracker* pTracker = LTNULL;
	uint32         nTime = 0;

	if (!s_vtRagdolls.IsInitted() || s_vtRagdolls.GetFloat() == 0.0f || !hBody || !g_pGameClientShell ||
		g_pGameClientShell->GetGameType() != SINGLE)
		return LTNULL;
	// (scenes play as they were made)
	if (g_pGameClientShell->IsUsingExternalCamera())
		return LTNULL;
	if (nBodyState != eBodyStateNormal && nBodyState != eBodyStateExplode && nBodyState != eBodyStateStairs)
		return LTNULL;

	// one that has just died: not one from a saved game, or that lay there from the start
	if (g_pModelLT->GetMainTracker(hBody, pTracker) != LT_OK || !pTracker ||
		g_pModelLT->GetCurAnimTime(pTracker, nTime) != LT_OK || nTime > 400)
		return LTNULL;

	CP5Ragdoll* pDoll = debug_new(CP5Ragdoll);
	if (pDoll && !pDoll->Start(hBody, nBodyState))
	{
		debug_delete(pDoll);
		pDoll = LTNULL;
	}
	return pDoll;
}

void P5Ragdoll_Update(CP5Ragdoll* pDoll)
{
	if (pDoll)
		pDoll->Update(g_pGameClientShell->GetFrameTime());
}

void P5Ragdoll_End(CP5Ragdoll* pDoll)
{
	if (pDoll)
	{
		pDoll->End();
		debug_delete(pDoll);
	}
}

#endif // NOLF_NATIVE
