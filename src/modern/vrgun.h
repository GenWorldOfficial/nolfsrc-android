// vrgun.h -- M-P8-02: the weapon in the player's hand, from the game
// (cshell/p8_vr.cpp) through the headset's layer (native/plat/nolfplat_vr.cpp)
// to the renderer (mr_scene.cpp, mr_models.cpp), once a frame.  Words of four
// bytes only: the game's side has 32-bit pointers, the program 64.
#ifndef __VRGUN_H__
#define __VRGUN_H__

// M-P8-16: a model with these user flags lies about, and only its joint of that
// number, with what hangs on it, is to be seen
#define VRGUN_LITTER 0x4D610000u
#define VRGUN_FOLLOWER 9
#define VRGUN_SOAK 1.25f         // M-P5-54: the third scale of a sprite that is a stain in snow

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
    // the middle, pointing and little finger; and of the right one
    int   nLeft[5], nRight[5];
    // The left hand's place: columns along the fingers, from the pointing to
    // the little finger, out of the palm; and the middle of the palm
    float Left[12];
    float fLeft;                // 1: there; 0: where the weapon's animation has it
    // The right one's, when it has let go of what the left one holds
    float Right[12];
    float fRight;               // 1: there; 0: on the weapon
    float fCuff;                // how much of the forearms is seen, 0 to 1
    float fPalm;                // from the wrist to the palm's middle, model units
    unsigned int hHead[8];      // what stays before the eyes: masks
    int   bEmpty;               // the weapon is let go of: only the hands are there
    int   nStill;               // 1 + the animation it stands still in, at its beginning; or 0
    // Joints that the player's hands moved, with what hangs on them: rows, in
    // the model's space
    int   nMoves;
    struct { int nNode; float M[12]; } Move[4];
    // The body of a speed loader, in the world: its front's middle, right, up,
    // forward
    int   bLoader;
    float Loader[12];
    // M-P8-14: cartridges, in the world: the middle of the base, which way the
    // bullet is (a unit long), how long all of it is, how much of that the
    // bullet, half as wide the case; the bullet's kind; whether it has a neck
    int   nRounds;
    // (M-P8-42: nTip VRGUN_FOLLOWER: the plate under them in a magazine: its middle, along
    // it, up; how long, how thick, half as wide)
    struct { float At[3], Along[3], fLong, fBullet, fWide; int nTip, bNeck; float Up[3]; } Round[80];
    // M-P8-16: speed loaders that lie about: as Loader
    int   nLitter;
    float Litter[16][12];
    int   bPort;                // an opening in the weapon's side, dark: its corners
    float Port[12];
    int   bDotHolds;            // M-P5-50: (a green one: the zip cord would hold there)
    int   bDot;                 // a dot in the world: where it points
    float Dot[3], fDot;         // its place, and half its width
    int   bTake;                // M-P8-12: a dot on what the left hand would take
    float Take[3], fTake;
    // M-P8-08: a scope that is looked through as a real one.  0: there is none
    // on it; 1: nobody looks through it, its glass is dark; 2: it has a picture
    int   bScope;
    float Lens[12], fLens;      // the eyepiece in the world: its middle, right, up, forward; half its width
    float fTube, fCup;          // ..half as wide the tube is where it ends, and how far before the glass
    float fParallax;            // 1: as a real one is looked through; 0: the picture hangs on the glass
    float From[12];             // the picture's camera: as much
    float fZoom;                // times
    float fField;               // the tangent of half of what is seen in it, zoomed
    int   bNight;               // it sees in the dark
    // M-P8-15: the left hand's own weapon, in the world, and its wrists: the
    // arms of that model are not drawn
    unsigned int hSecond;
    int   nSecond[2];
    // M-P8-32: ..but when it is held by its handle, the right one is, turned over
    // to a left one with the weapon: joints as nRight's; what the mirror goes
    // through, and which way it looks
    int   bHeld2, nHeld2[5];
    float MirrorAt[3], Mirror[3];
    // M-P8-39: it is in the real right hand: nothing is turned over
    int   bRight2;
    // M-P8-39: weapons that lie or fly about as they were in the hand, and their
    // wrists: the arms are not drawn
    unsigned int hBare[2];
    int   nBare[2][2];
    // M-P8-17: what she drives, in the world, and what of it is before her
    // already: joints that are not drawn, or -1
    unsigned int hRide;
    int   nRide[3];
    // What the right hand touches the panel with: 0 its finger's end; 1 this,
    // from the hand, in its axes, metres; 2 nothing that is near
    int   nTip;
    float Tip[3];
    // M-P8-19: the left hand holds the weapon: all of the above is the mirror's
    // image, left and right change places, and Hand turns it over
    int   bMirror;
    // M-P5-44: hands that have hold of a handlebar, which has its own to show: 1
    // the left one's bit, 2 the right one's (as nLeft and nRight are)
    int   nGone;
    // M-P8-24: the fingers of an empty hand, left and right (as nLeft and nRight
    // are): how far they are closed, 0 open, 1 a fist; and how much that counts,
    // 0 where the weapon's animation has them
    float fFist[2], fFingers[2];
    // M-P8-25: the knife (1) and its sheath (2), in the world: the middle of the
    // handle, its side, its edge, its blade; units a metre of it; blood on it, 0 to 1
    // M-P8-42: the left hand has a gun, this one or its own: its upper button is the
    // gun's, and not the menu's (1; -1: it has none; 0: not said); and the joint of its own one's magazine that is out, or -1
    int   bLeftGun, nSecondOut;
    int   nSecondSwing;         // ..or -1, and the one that has swung open: rows, in the world
    float SecondSwing[12];
    int   nKnife;
    float Knife[12], Sheath[12], fKnife, fKnifeBlood;
};

// Each hand, left first: whether it is known, its place in the room (metres),
// rows of how it points and of how it is held, the trigger, the grip
struct VRHands { struct { int bKnown; float Pos[3], Aim[9], Grip[9], fTrigger, fGrip; } h[2];
                 int bLeftUpper; };     // M-P8-42: the left one's upper button, while it has a gun

#endif
