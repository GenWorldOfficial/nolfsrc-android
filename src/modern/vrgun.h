// vrgun.h -- M-P8-02: the weapon in the player's hand, from the game
// (cshell/p8_vr.cpp) through the headset's layer (native/plat/nolfplat_vr.cpp)
// to the renderer (mr_scene.cpp, mr_models.cpp), once a frame.  Words of four
// bytes only: the game's side has 32-bit pointers, the program 64.
#ifndef __VRGUN_H__
#define __VRGUN_H__

struct VRGun {
    unsigned int hObj;          // the weapon's model
    unsigned int hOn[3];        // and what is mounted on it: other models there are effects
    int   bOn;
    // The camera's space, where the weapon and what is on it are, as a place
    // in the world: three rows; its columns right, up, forward and the origin
    float Hand[12];
    float fScale;               // units of the world to one of the model's
    float fFlash;               // how large effects on it are, times
    // The model's joints, or -1: the left arm, wrist, and the first joints of
    // the middle, pointing and little finger; the right forearm and wrist
    int   nLeft[5], nRight[2];
    // The left hand's place: columns along the fingers, from the pointing to
    // the little finger, out of the palm; and the middle of the palm
    float Left[12];
    float fLeft;                // 1: there; 0: where the weapon's animation has it
    float fCuff;                // how much of the forearms is seen, 0 to 1
    float fPalm;                // from the wrist to the palm's middle, model units
    unsigned int hHead[8];      // what stays before the eyes: masks
    int   bEmpty;               // the weapon is let go of: only the hands are there
    // Joints that the player's hands moved, with what hangs on them: rows, in
    // the model's space
    int   nMoves;
    struct { int nNode; float M[12]; } Move[3];
    int   bDot;                 // a dot in the world: where it points
    float Dot[3], fDot;         // its place, and half its width
};

// Each hand, left first: whether it is known, its place in the room (metres),
// rows of how it points and of how it is held, the trigger, the grip
struct VRHands { struct { int bKnown; float Pos[3], Aim[9], Grip[9], fTrigger, fGrip; } h[2]; };

#endif
