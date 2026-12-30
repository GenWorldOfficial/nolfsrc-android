// ----------------------------------------------------------------------- //
//
// MODULE  : p5_kickleg.cpp
//
// PURPOSE : Package P5 (MODERN.md), M-P5-28: the leg of the kick (M-P5-27).
//
//           The game has no such animation, so this is one: the player's own
//           model, in what she wears in this mission, with its left leg
//           posed from here and everything else of it drawn together in the
//           hip.  The knee comes up, the foot goes out and comes back.
//
//           It is drawn as the weapon is, in the camera's own space and
//           before everything else.  In a headset it is in the world, below
//           her head and level, however she holds that.
//
//           Native port only (NOLF_NATIVE).
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "cshell/p5_kick.h"

#ifdef NOLF_NATIVE

#include "GameClientShell.h"
#include "cshell/p8_vr.h"

extern CGameClientShell*	g_pGameClientShell;

namespace
{
	enum { HIP, KNEE, ANKLE, JOINTS };

	const char* const s_aNames[JOINTS] = { "Left_legu_node", "Left_legl_node", "Left_legl_foot_node" };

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

	// Seen from her eyes: right, up, ahead.  The foot's flex is in degrees,
	// more of it bringing the toes to the shin.
	struct Key { float fTime; LTVector vHip, vAnkle; float fFoot; };

	const Key s_aKeys[] =
	{
		{ 0.00f, LTVector(-7, -38, -4), LTVector(-8, -82,  -2),   0 },
		{ 0.08f, LTVector(-6, -27,  7), LTVector(-5, -34,  30), -10 },		// the knee up
		{ 0.13f, LTVector(-5, -27,  9), LTVector(-2, -13,  60),  14 },		// out
		{ 0.21f, LTVector(-5, -27,  9), LTVector(-2, -14,  59),  14 },
		{ 0.33f, LTVector(-6, -28,  6), LTVector(-5, -37,  30),  -5 },		// back
		{ 0.48f, LTVector(-7, -38, -4), LTVector(-8, -82,  -2),   0 }
	};
	const int c_nKeys = sizeof(s_aKeys) / sizeof(s_aKeys[0]);

	char		s_szModel[256], s_aszSkins[2][256];		// what she wears
	HLOCALOBJ	s_hLeg;
	bool		s_bWorld;								// in the world, not the camera's space
	float		s_fStart;

	HMODELNODE	s_aNode[JOINTS];
	LTVector	s_aPos0[JOINTS], s_aPos[JOINTS];		// as the model has them, and posed
	Mat3		s_aRot0[JOINTS], s_aRot[JOINTS];
	Mat3		s_mThigh0, s_mShin0;					// transposed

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

	// a bone along vDir that bends about vHinge
	Mat3 Frame(const LTVector& vHinge, const LTVector& vDir)
	{
		Mat3 m;
		m.y = Unit(vDir, LTVector(0, -1, 0));
		m.x = Unit(vHinge - m.y * Dot(vHinge, m.y), LTVector(1, 0, 0));
		m.z = Cross(m.x, m.y);
		return m;
	}

	void NodeFn(HOBJECT, HMODELNODE hNode, LTMatrix* pMat, void*)
	{
		if (!pMat)
			return;

		int i = 0;
		while (i < JOINTS && s_aNode[i] != hNode)
			i++;

		Mat3     r;
		LTVector p = s_aPos[i < JOINTS ? i : HIP];
		if (i < JOINTS)
			r = s_aRot[i];
		else
			r.x = r.y = r.z = LTVector(0, 0, 0);		// the rest of her is a point

		pMat->m[0][0] = r.x.x; pMat->m[0][1] = r.y.x; pMat->m[0][2] = r.z.x; pMat->m[0][3] = p.x;
		pMat->m[1][0] = r.x.y; pMat->m[1][1] = r.y.y; pMat->m[1][2] = r.z.y; pMat->m[1][3] = p.y;
		pMat->m[2][0] = r.x.z; pMat->m[2][1] = r.y.z; pMat->m[2][2] = r.z.z; pMat->m[2][3] = p.z;
	}

	void Pose(float fTime)
	{
		int i = 1;
		while (i < c_nKeys - 1 && s_aKeys[i].fTime < fTime)
			i++;

		const Key &a = s_aKeys[i - 1], &b = s_aKeys[i];
		float f = (fTime - a.fTime) / (b.fTime - a.fTime);
		f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
		f = f * f * (3.0f - 2.0f * f);

		LTVector vHip = a.vHip + (b.vHip - a.vHip) * f, vAnkle = a.vAnkle + (b.vAnkle - a.vAnkle) * f;
		float    fFoot = DEG2RAD(a.fFoot + (b.fFoot - a.fFoot) * f);

		// the knee is where both bones reach
		float    fThigh = Len(s_aPos0[KNEE] - s_aPos0[HIP]), fShin = Len(s_aPos0[ANKLE] - s_aPos0[KNEE]);
		LTVector vWay = vAnkle - vHip, vDir = Unit(vWay, LTVector(0, -1, 0));
		float    fDist = Len(vWay), fMost = (fThigh + fShin) * 0.995f;
		if (fDist > fMost)
			fDist = fMost;
		if (fDist < fShin - fThigh + 1.0f)
			fDist = fShin - fThigh + 1.0f;

		float    fAlong = (fThigh * fThigh - fShin * fShin + fDist * fDist) / (2.0f * fDist);
		float    fOut = (float)sqrt(fThigh * fThigh > fAlong * fAlong ? fThigh * fThigh - fAlong * fAlong : 0.0f);
		LTVector vPole = LTVector(-0.12f, 0.8f, 0.6f);
		vPole = Unit(vPole - vDir * Dot(vPole, vDir), LTVector(0, 0, 1));
		LTVector vKnee = vHip + vDir * fAlong + vPole * fOut, vHinge = Cross(vPole, vDir);
		vAnkle = vHip + vDir * fDist;

		Mat3 mThigh = Frame(vHinge, vKnee - vHip).Mul(s_mThigh0), mShin = Frame(vHinge, vAnkle - vKnee).Mul(s_mShin0);
		s_aPos[HIP] = vHip;
		s_aPos[KNEE] = vKnee;
		s_aPos[ANKLE] = vAnkle;
		s_aRot[HIP] = mThigh.Mul(s_aRot0[HIP]);
		s_aRot[KNEE] = mShin.Mul(s_aRot0[KNEE]);

		// the foot goes with the shin, and turns about the ankle
		float c = (float)cos(fFoot), s = (float)sin(-fFoot);
		Mat3  mFoot = mShin.Mul(s_aRot0[ANKLE]);
		LTVector* p = &mFoot.x;
		for (i = 0; i < 3; i++)
			p[i] = p[i] * c + Cross(vHinge, p[i]) * s + vHinge * (Dot(vHinge, p[i]) * (1.0f - c));
		s_aRot[ANKLE] = mFoot;

		// in a headset: under her head, the way she faces
		if (s_bWorld)
		{
			LTVector vEyes = g_pGameClientShell->GetPlayerCamera()->GetPos();
			float    fYaw = g_pGameClientShell->GetYaw();
			Mat3     mYaw;

			g_pLTClient->GetObjectPos(g_pGameClientShell->GetCamera(), &vEyes);
			mYaw.x = LTVector((float)cos(fYaw), 0, -(float)sin(fYaw));
			mYaw.y = LTVector(0, 1, 0);
			mYaw.z = LTVector((float)sin(fYaw), 0, (float)cos(fYaw));
			for (i = 0; i < JOINTS; i++)
			{
				s_aPos[i] = vEyes + mYaw.Mul(s_aPos[i]);
				s_aRot[i] = mYaw.Mul(s_aRot[i]);
			}
			g_pLTClient->SetObjectPos(s_hLeg, &vEyes);
		}
	}

	// How the model has its leg
	bool Measure()
	{
		int i;

		for (i = 0; i < JOINTS; i++)
		{
			LTransform tf;
			LTVector   vRight, vUp, vForward;

			if (g_pModelLT->GetNode(s_hLeg, (char*)s_aNames[i], s_aNode[i]) != LT_OK ||
				g_pModelLT->GetNodeTransform(s_hLeg, s_aNode[i], tf, LTTRUE) != LT_OK)
				return false;
			g_pMathLT->GetRotationVectors(tf.m_Rot, vRight, vUp, vForward);
			s_aPos0[i] = tf.m_Pos;
			s_aRot0[i].x = vRight;
			s_aRot0[i].y = vUp;
			s_aRot0[i].z = vForward;
		}

		LTVector vThigh = s_aPos0[KNEE] - s_aPos0[HIP], vShin = s_aPos0[ANKLE] - s_aPos0[KNEE];
		if (Len(vThigh) < 4.0f || Len(vShin) < 4.0f)
			return false;

		// which way the knee bends; a straight one, about her own right
		LTVector vHinge = Cross(Unit(vThigh, vThigh), Unit(vShin, vShin));
		if (Len(vHinge) < 0.06f || vHinge.x < 0.0f)
			vHinge = LTVector(1, 0, 0);
		s_mThigh0 = Frame(vHinge, vThigh).Transposed();
		s_mShin0 = Frame(vHinge, vShin).Transposed();
		return true;
	}
}

void P5Leg_Model(const char* pModel, const char* pSkin1, const char* pSkin2)
{
	P5Leg_End();
	SAFE_STRCPY(s_szModel, pModel);
	SAFE_STRCPY(s_aszSkins[0], pSkin1);
	SAFE_STRCPY(s_aszSkins[1], pSkin2);
}

bool P5Leg_Wears(char* pModel, char* pSkin1, char* pSkin2)
{
	strncpy(pModel, s_szModel, MAX_CS_FILENAME_LEN - 1);
	pModel[MAX_CS_FILENAME_LEN - 1] = '\0';
	strncpy(pSkin1, s_aszSkins[0], MAX_CS_FILENAME_LEN - 1);
	pSkin1[MAX_CS_FILENAME_LEN - 1] = '\0';
	strncpy(pSkin2, s_aszSkins[1], MAX_CS_FILENAME_LEN - 1);
	pSkin2[MAX_CS_FILENAME_LEN - 1] = '\0';
	return s_szModel[0] != '\0';
}

void P5Leg_Start()
{
	P5Leg_End();
	if (!s_szModel[0])
		return;

	ObjectCreateStruct theStruct;
	INIT_OBJECTCREATESTRUCT(theStruct);

	s_bWorld = P8VR_On();
	theStruct.m_ObjectType = OT_MODEL;
	theStruct.m_Flags = s_bWorld ? FLAG_VISIBLE : FLAG_VISIBLE | FLAG_REALLYCLOSE;
	theStruct.m_Flags2 = FLAG2_PORTALINVISIBLE | FLAG2_DYNAMICDIRLIGHT;
	theStruct.m_Pos.Init();
	theStruct.m_Rotation.Init();
	SAFE_STRCPY(theStruct.m_Filename, s_szModel);
	SAFE_STRCPY(theStruct.m_SkinNames[0], s_aszSkins[0]);
	SAFE_STRCPY(theStruct.m_SkinNames[1], s_aszSkins[1]);

	s_hLeg = g_pLTClient->CreateObject(&theStruct);
	if (!s_hLeg)
		return;
	g_pLTClient->SetModelLooping(s_hLeg, LTFALSE);
	g_pLTClient->SetModelAnimation(s_hLeg, 0);
	s_fStart = g_pLTClient->GetTime();
	if (!Measure())
	{
		P5Leg_End();
		s_szModel[0] = '\0';			// (not a model with such a leg)
		return;
	}
	if (!s_bWorld)
	{
		// her coat or dress, whose hem would hang about: nobody sees where the
		// leg ends, but looking down in a headset
		static const char* const s_aCoats[] = { "Stitch69", "Stitch69_1", "Body" };
		for (int i = 0; i < 3; i++)
		{
			HMODELPIECE hPiece;
			if (g_pModelLT->GetPiece(s_hLeg, (char*)s_aCoats[i], hPiece) == LT_OK)
				g_pModelLT->SetPieceHideStatus(s_hLeg, hPiece, LTTRUE);
		}
	}
	Pose(0.0f);
	if (g_pLTClient->ModelNodeControl(s_hLeg, NodeFn, LTNULL) != LT_OK)
		P5Leg_End();
}

void P5Leg_Update()
{
	if (!s_hLeg)
		return;

	float fTime = g_pLTClient->GetTime() - s_fStart;
	if (fTime < 0.0f || fTime >= s_aKeys[c_nKeys - 1].fTime)
		P5Leg_End();
	else
		Pose(fTime);
}

void P5Leg_End()
{
	if (!s_hLeg)
		return;
	g_pLTClient->ModelNodeControl(s_hLeg, LTNULL, LTNULL);
	g_pLTClient->DeleteObject(s_hLeg);
	s_hLeg = LTNULL;
}

#endif // NOLF_NATIVE
