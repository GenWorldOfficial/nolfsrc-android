// nolfplat_vr.h -- the headset (nolfplat_vr.cpp): OpenXR for the renderer's
// device (gles_device.cpp), the pads (nolfplat_pad.cpp) and the game
// (src/modern/cshell/p8_vr.cpp).
#ifndef NOLFPLAT_VR_H
#define NOLFPLAT_VR_H

#include <stdint.h>

void vr_Want(bool b);
bool vr_Wanted();                       // the program was started for it (-vr)
// Before the window: whether there is a runtime and a headset. What is wrong, for the player, or NULL.
const char* vr_Probe();

// With the device: the session. nWidth x nHeight: the flat picture's size
bool vr_Start(int nWidth, int nHeight);
void vr_Stop();
void vr_Leave();                        // the program ends
bool vr_Running();                      // frames go to the headset
void vr_EyeSize(int* w, int* h);
bool vr_NewEyes();                      // between frames: they have another size now (M-P1-28)

// A frame: vr_BeginFrame waits for the headset, and reads the head and hands.
void vr_BeginFrame();
void vr_EndFrame();
// The images to draw into: 0 and 1 the eyes, 2 the flat picture
unsigned vr_Acquire(int nChain);
void vr_Release(int nChain);
int  vr_Mips(int nChain);                 // how many sizes of it there are

// Where the eyes are, for a scene the game asked for (plat_VRScene), once:
// 12 floats of the head and 16 of each eye: place, rows of the rotation
// (columns right, up, forward), and an eye's tangents left, right, up, down.
bool  vr_Room(float* pScreen);          // none was asked for: it is the room around a flat picture (5 floats)
bool  vr_TakeScene(float* p);
void  vr_Tip(const float* p);           // where the right hand's finger ends, in the world: 3 floats
bool  vr_Gun(void* p);                  // the weapon in the hand (src/modern/vrgun.h), or false
float vr_Fade();                        // how dark the scene is to be

// The controllers as a pad; false: none
struct VRPad { unsigned nButtons; float lt, rt, lx, ly, rx, ry; };
bool vr_ReadPad(VRPad* p, bool bInPlay);
void vr_Rumble(int nHeavy, int nLight, int nMs);    // 0..1000, as the pads' motors
// M-P8-10: the panel over the watch. In a scene: its middle, and from there to
// its right edge and its upper one, in the world; or as a picture of its own (3)
bool vr_Panel(float* p);
bool vr_PanelFlat();
bool vr_PanelCursor(float* pX, float* pY, bool* pDown);     // pixels from the upper left
void vr_Menu();                         // a menu shows: the hand points at it

#endif
