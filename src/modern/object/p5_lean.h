// ----------------------------------------------------------------------- //
//
// MODULE  : p5_lean.h
//
// PURPOSE : Package P5 (MODERN.md), M-P5-20: leaning around corners, the
//           server's half (the client's: cshell/p5_lean.cpp).
//
//           The player's object stays where it is while the player leans:
//           it is what walks, and it has to fit where it stands.  The
//           client says how far the head is out; from the feet up to it the
//           body is taken to be slanted.  Enemies look at and shoot at that
//           body, and their shots hit that body.
//
//           Compiled only with NOLFSRC_MODERN.
//
// ----------------------------------------------------------------------- //

#ifndef __P5_LEAN_OBJECT_H__
#define __P5_LEAN_OBJECT_H__

class CCharacterHitBox;

// How far the player hObj leans at a height above (or below) the middle of
// its body; nothing for one who does not lean, or is no player.
LTVector P5Lean_At(HOBJECT hObj, LTFLOAT fHeight);
LTBOOL   P5Lean_IsLeaning(HOBJECT hObj);

// The hit box holds the upright body and the slanted one: called when the
// lean has changed, and when a hit box may still have an old one.
void     P5Lean_SetHitBox(HOBJECT hObj, HOBJECT hHitBox, const LTVector& vLean);

// A shot has met that box: does it meet the slanted body in it?
LTBOOL   P5Lean_IsHit(HOBJECT hObj, const LTVector& vPoint, const LTVector& vDir);

// What a client may say.
LTBOOL   P5Lean_IsValid(const LTVector& vLean);

#endif // __P5_LEAN_OBJECT_H__
