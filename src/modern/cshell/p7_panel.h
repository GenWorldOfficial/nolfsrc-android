// ----------------------------------------------------------------------- //
//
// MODULE  : p7_panel.h
//
// PURPOSE : Package P7 (MODERN.md), M-P7-10: the second screen.  See
//           p7_panel.cpp.
//
//           Native port only (NOLF_NATIVE); elsewhere these are nothing.
//
// ----------------------------------------------------------------------- //

#ifndef __P7_PANEL_H__
#define __P7_PANEL_H__

enum P7PanelLine
{
	P7PANEL_SPOKEN,		// a subtitle, or what somebody says in a conversation
	P7PANEL_NOTE,		// the text of something picked up
	P7PANEL_MESSAGE		// a message at the top of the screen
};

#ifdef NOLF_NATIVE
void P7Panel_Update(float fFrameTime);						// once a frame (CGameClientShell::Update)
void P7Panel_AddLine(P7PanelLine eKind, const char* pText);
void P7Panel_SetTitle(const char* pText);						// the level's name, as the loading screen has it
void P7Panel_SetChoice(int nChoice, const char* pText);		// a conversation's answers, now shown, from 0 on
#else
inline void P7Panel_Update(float) {}
inline void P7Panel_AddLine(P7PanelLine, const char*) {}
inline void P7Panel_SetTitle(const char*) {}
inline void P7Panel_SetChoice(int, const char*) {}
#endif

#endif // __P7_PANEL_H__
