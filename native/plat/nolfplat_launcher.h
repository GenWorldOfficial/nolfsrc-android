// nolfplat_launcher.h -- see nolfplat_launcher.cpp
#pragma once
#include <string>
enum LauncherChoice { LAUNCH_FLAT, LAUNCH_VR, LAUNCH_QUIT };
// Shows it. pArgs: what the engine is to be told about the picture, for LAUNCH_FLAT
LauncherChoice plat_Launcher(std::string* pArgs, const char* pVersion);
