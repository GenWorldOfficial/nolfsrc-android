// p5_seat.h -- M-P5-48 (MODERN.md): what she rides, and her legs on it, for her own
// eyes.  See p5_seat.cpp.  Native port only (NOLF_NATIVE).

#ifndef __P5_SEAT_H__
#define __P5_SEAT_H__

#ifdef NOLF_NATIVE

bool P5Seat_Vehicle(HOBJECT hObj);		// this hangs on her, and is to be seen in first person
bool P5Seat_Is(HOBJECT hObj);			// a vehicle, of what hangs on her
void P5Seat_Update();					// before a frame is drawn, once the bars are where they are
bool P5Seat_On();						// she sees it
void P5Seat_Bars(float fPitch, float* pUp, float* pAhead);	// how far the bars go down to it, in their units
float P5Seat_Glance(float fPitch);		// with both hands on the bars: how far down she looks
void P5Seat_End();						// a world ends

#endif

#endif // __P5_SEAT_H__
