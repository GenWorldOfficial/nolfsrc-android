// bots.h -- M-P6-19 (MODERN.md): players without a person.  The engine keeps
// a client for each, who has no connection: what is sent to him goes nowhere
// (engine/server/smgr.cpp).  The game asks for them (object/p6_bots.cpp).
// native/plat/nolfplat_system.cpp keeps where the engine's functions are, for
// the two are modules of their own.  The native port only.

#ifndef __BOTS_H__
#define __BOTS_H__

struct BotEngine
{
	// He comes into the level as anybody does, by OnClientEnterWorld, with
	// this for his client data.
	void* (*Add)(const void* pData, unsigned nLen);		// an HCLIENT
	void  (*Remove)(void* hClient);
	void  (*Keys)(void* hClient, unsigned nDown);		// the commands 0 to 31, a bit each
};

extern "C" void  plat_BotEngineSet(void* pEngine);		// a BotEngine; the engine's
extern "C" void* plat_BotEngine();

#endif // __BOTS_H__
