// p7_rumble.h -- M-P7-16 (MODERN.md): the controller's rumble, and the
// handheld's own. See p7_rumble.cpp. Native port only (NOLF_NATIVE).

#ifndef __P7_RUMBLE_H__
#define __P7_RUMBLE_H__

#ifdef NOLF_NATIVE

struct WEAPON;
struct AMMO;

enum P7ReloadStep { P7RELOAD_START, P7RELOAD_CLICK, P7RELOAD_DONE };

void  P7Rumble_Init();											// the console variable (P7Pad_InitVars)
void  P7Rumble_Shot(WEAPON* pWeapon, AMMO* pAmmo, bool bSilenced);
void  P7Rumble_Reload(P7ReloadStep eStep);						// clicks as the weapon's own sounds do
void  P7Rumble_Kick(bool bMet);									// the foot is there: at something, or in the air
void  P7Rumble_Hurt(float fShare, bool bArmor);					// how much of the full health it took
void  P7Rumble_Jump();
void  P7Rumble_Hand(int nHand, float f, int nMs);				// a headset's controllers: 0 the left, 1 the right (M-P8-06)
void  P7Rumble_Land(float fFell, float fHurts);					// how far, and from where on it hurts

#endif

#endif // __P7_RUMBLE_H__
