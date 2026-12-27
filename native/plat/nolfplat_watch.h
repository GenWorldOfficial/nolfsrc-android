// nolfplat_watch.h -- M-P8-10: the panel of a handheld's second screen
// (native/android: Panel.java), drawn here for the watch in a headset.
#ifndef NOLFPLAT_WATCH_H
#define NOLFPLAT_WATCH_H

enum { WATCH_W = 1240, WATCH_H = 1080 };

// From the game (nolfplat_panel.cpp): what it shows, as text; pictures
void watch_State(const char* pState);
void watch_Picture(const char* pName, int nWidth, int nHeight, const unsigned int* pPixels);
// What was touched, for the game (nolfplat_panel.cpp)
void plat_PanelTouched(const char* pWhat);

bool watch_IsOpen();
void watch_Open(bool bOpen);
void watch_Typing(bool bOn);                    // the game has a field to type in, or no longer
void watch_Update();                            // once a frame
void watch_Touch(int nWhat, float x, float y);  // 1: down, 0: moved, -1: up; pixels from the upper left
void watch_Scroll(float fBy);                   // pixels
bool watch_KeyDown(int nScancode);              // of its keyboard (nolfplat_window.cpp)
// The newest picture, if there is one since the last time: rows from the top,
// RGBA, colours times alpha
bool watch_Pixels(unsigned char* pOut);
void watch_Vitals(float* pHealth, float* pArmor);   // 0 to 1

#endif
