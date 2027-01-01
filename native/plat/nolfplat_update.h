// nolfplat_update.h -- M-P1-43: a newer version, from this project's page
// (nolfplat_update.cpp). Android's is NolfActivity's neighbour, Updater.java.
#ifndef NOLFPLAT_UPDATE_H
#define NOLFPLAT_UPDATE_H

#include <stdint.h>
#include <string>

enum UpdateState { UPDATE_NONE, UPDATE_LOOKING, UPDATE_THERE, UPDATE_LOADING, UPDATE_READY, UPDATE_FAILED };
struct UpdateInfo
{
    std::string version, online, note, file, hash;      // online: the oldest that plays with others
    uint32_t    nSize = 0;
    bool        bNeeded = false;                        // this one is older than that
};

void        update_Look(const char* pVersion, bool bQuiet);   // on a thread; bQuiet: not if it was put off today
UpdateState update_State();
const UpdateInfo& update_Info();                        // once it is THERE
void        update_Load();                              // on a thread
int         update_Percent();
void        update_Stop();                              // the game begins: no more of it
void        update_Later();
std::string update_Why();                               // it FAILED
// READY: puts it in the place of this one. On Windows its installer waits for this one to end, and
// starts the new one if it is to; on Linux it is done then, and update_Restart does.
bool        update_Install(bool bStart);
void        update_Restart(const char* pArg);
// Asks the player, if there is one (nolfplat_launcher.cpp): true: this program is to end
bool        plat_UpdatePage(const char* pVersion, const char* pArg);
int         update_Now(const char* pVersion);           // nolf -update: all of it, without a window

#endif
