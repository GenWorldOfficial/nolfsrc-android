// p6_botwho.h -- M-P6-19 (MODERN.md): who the bots are when nobody has said
// otherwise: names and figures, for the server (object/p6_bots.cpp) and the
// menu (cshell/p6_botmenu.cpp).  Native port only (NOLF_NATIVE).
//
// Bot number i (from 1) is set by these console variables of the host's:
//   NetBot<i>Name, NetBot<i>Figure ("HERO,WINTER"), NetBot<i>Team (0 any,
//   1 UNITY, 2 H.A.R.M.) and NetBot<i>Weapon (its name in Weapons.txt, or
//   "Any").

#ifndef __P6_BOTWHO_H__
#define __P6_BOTWHO_H__

#ifdef NOLF_NATIVE

enum { P6BOTS_MOST = 15 };

#define P6BOTS_ANYWEAPON	"Any"

static const char* const c_aP6BotNames[P6BOTS_MOST] =		// (shorter than MAX_PLAYER_NAME)
{
	"Avery", "Blake", "Casey", "Drew", "Ellis", "Finley", "Gray", "Harper",
	"Indigo", "Jules", "Kit", "Lane", "Morgan", "Noel", "Quinn"
};

static const char* const c_aP6BotFigures[P6BOTS_MOST] =		// (chars/models/multi)
{
	"HARMGUARD,ACTION", "UNITYAGENT,ACTION", "BARONESS,ACTION", "WORKGUARD,ACTION", "COSMONAUT,ACTION",
	"HERO,WINTER", "SCOTSMAN,ACTION", "MAID,ACTION", "MENTOR,ACTION", "STASIGUARD,ACTION",
	"FEMALEBYSTANDER,ACTION", "OVERCOATAGENT,ACTION", "WINTERGUARD,ACTION", "MOROCCANAGENT,ACTION", "BUTLER,ACTION"
};

#endif // NOLF_NATIVE

#endif // __P6_BOTWHO_H__
