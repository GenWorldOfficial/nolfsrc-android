// arms.h -- M-P8-21 (MODERN.md): weapons drawn with a shape of this project's
// own. To the game nothing changes: which weapon it is, how it is held, what
// moves on it, its hands and its sounds are the player's copy's. Only the
// weapon's own surface is another's: "Service Pistol" by Mateusz Sadek (Poly
// Haven, CC0) for the Walther P38. native/arms/p38.gun, which native/arms/p38.py
// makes, is in the program (native/plat/nolfplat_system.cpp). M-P8-29: and that
// of the Hampton MPL, made from nothing by native/arms/mpl.py: mpl.gun.

#ifndef __ARMS_H__
#define __ARMS_H__

#ifdef NOLF_NATIVE

#define ARMS_VAR	"NewGuns"			// console variable: 0 draws the game's own

// So many bytes of it from nAt on, to pTo; LTNULL: how many there are (0: this program has none).
// M-P8-25: from ARMS_KNIFE on, the knife (native/arms/knife.gun, which knife.py makes).
#define ARMS_KNIFE	0x40000000u
#define ARMS_MPL	0x20000000u			// M-P8-29
extern "C" unsigned plat_ArmsRead(void* pTo, unsigned nAt, unsigned nBytes);

#endif // NOLF_NATIVE

#endif // __ARMS_H__
