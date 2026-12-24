// p5_bullettime.h -- M-P5-21 (MODERN.md): bullet time. See p5_bullettime.cpp.
// Native port only (NOLF_NATIVE); elsewhere these are nothing.

#ifndef __P5_BULLETTIME_H__
#define __P5_BULLETTIME_H__

#ifdef NOLF_NATIVE
void  P5Bullet_Init();					// console variables and the action
void  P5Bullet_Command();				// BulletTime pressed
void  P5Bullet_Update();				// once a frame
void  P5Bullet_Reset();					// a new level: full speed, full meter
float P5Bullet_RealTime(float fTime);	// game seconds as the player's own: aiming is not slowed
void  P5Bullet_Draw(HSURFACE hScreen, float fScale);	// the meter, over the health bars
#else
inline void  P5Bullet_Init() {}
inline void  P5Bullet_Command() {}
inline void  P5Bullet_Update() {}
inline void  P5Bullet_Reset() {}
inline float P5Bullet_RealTime(float fTime) { return fTime; }
inline void  P5Bullet_Draw(HSURFACE, float) {}
#endif

#endif // __P5_BULLETTIME_H__
