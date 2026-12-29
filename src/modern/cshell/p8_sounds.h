// p8_sounds.h -- package P8 (MODERN.md), M-P8-28: what is done to a weapon by
// hand is heard.  See p8_sounds.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P8_SOUNDS_H__
#define __P8_SOUNDS_H__

#ifdef NOLF_NATIVE

struct WEAPON;

enum P8Heard
{
	P8S_RATTLE,			// it is taken up
	P8S_GRIP,			// a hand closes on it: the fore-end, the slide
	P8S_OUT,			// the catch lets go of the magazine
	P8S_LEAVES,			// ..which slides out
	P8S_POUCH,			// a new one is taken
	P8S_TOUCH,			// ..meets the well
	P8S_SEAT,			// ..and is home
	P8S_BACK,			// the slide or bolt, back
	P8S_HOME,			// ..and forward
	P8S_LIFT,			// a bolt's handle, up
	P8S_LOWER,			// ..and down
	P8S_OPEN,			// what opens
	P8S_SHUT,
	P8S_NUM
};

void P8Sound_Init();
// vAt: where, in the world.  nWait: milliseconds from now.  false: this weapon
// has none of that
bool P8Sound_Play(const WEAPON* pWeapon, P8Heard eWhat, const LTVector& vAt, float fLoud = 1.0f, int nWait = 0);
// From its holster, or off her back.  bSelect: with the weapon's own sound for
// that (which its model plays by itself when it is another than before)
void P8Sound_Draw(const WEAPON* pWeapon, const LTVector& vAt, bool bSelect);
void P8Sound_Away(const WEAPON* pWeapon, const LTVector& vAt);		// back there

#endif

#endif // __P8_SOUNDS_H__
