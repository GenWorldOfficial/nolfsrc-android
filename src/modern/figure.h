// figure.h -- M-P6-20 (MODERN.md): a figure of this project's own for players:
// the Cassette Runner. To the game, to its server and to versions that do not
// know him he is a UNITY agent, with that one's moves and hit boxes; only the
// name of his skin has two backslashes, which finds the same file. The renderer
// (render/mr_figure.h) sees that name and draws him on the agent's joints.
// What he looks like is native/media/runner.fig, where there was one when this
// was built, and is in the program (native/plat/nolfplat_system.cpp). It is made
// from an avatar by Ready Player Me, changed: CC BY-NC-SA 4.0 (NOTICE.txt).

#ifndef __FIGURE_H__
#define __FIGURE_H__

#ifdef NOLF_NATIVE

#define FIGURE_NAME		"CASSETTE,RUNNER"						// in the lists and in NetPlayerModel, NetBot<i>Figure
#define FIGURE_KEY		"CassetteRunner"						// M-P6-23: 1: the code was entered (cshell/p6_secret.cpp)
#define FIGURE_BASE		"UNITYAGENT,ACTION"
#define FIGURE_SKIN		"chars\\skins\\\\unityagent_action.dtx"
#define FIGURE_HEAD		"chars\\skins\\unityagent_action_head.dtx"

// So many bytes of him from nAt on, to pTo; LTNULL: how many there are (0: this program has none).
extern "C" unsigned plat_FigureRead(void* pTo, unsigned nAt, unsigned nBytes);
inline bool Figure_Is(const char* pModel) { return pModel && stricmp(pModel, FIGURE_NAME) == 0; }
extern "C" unsigned plat_FigureClock(void);						// milliseconds, for what swings on him

#endif // NOLF_NATIVE

#endif // __FIGURE_H__
