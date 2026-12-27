// nolfplat_panel.cpp -- the second screen of a handheld that has one
//
// What it shows is made by the game (src/modern/cshell/p7_panel.cpp, which
// says how the text reads) and drawn by the app (native/android: Panel.java).
// Here the one's state goes to the other, when it has changed, and what was
// touched comes back.
//
// On a PC, for tests: with NOLF_PANEL=<folder> the state is written to
// <folder>/state (and each picture's name and size to <folder>/pictures),
// and every line put in <folder>/touch is something touched.

#include <SDL.h>
#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __ANDROID__
#include <jni.h>
#else
#include "nolfplat_vr.h"
#include "nolfplat_watch.h"
bool plat_InPlay();                     // nolfplat_pad.cpp
#endif

static std::mutex s_Lock;
static std::deque<std::string> s_Touched;
static std::atomic<int> s_nScreen;      // 0: none; another number for each new one
static std::string s_State;             // the last one passed on
static std::atomic<bool> s_bOver;       // it is over the game, on the one screen

#ifdef __ANDROID__

static void Call(const char* pName, const char* pSig, void (*pfn)(JNIEnv*, jobject, jmethodID, const void*), const void* p)
{
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    if (!env)
        return;
    env->PushLocalFrame(8);
    jobject obj = (jobject)SDL_AndroidGetActivity();
    jmethodID id = obj ? env->GetMethodID(env->GetObjectClass(obj), pName, pSig) : NULL;
    if (id)
        pfn(env, obj, id, p);
    if (env->ExceptionCheck())
        env->ExceptionClear();
    env->PopLocalFrame(NULL);
}

// A level is played, or not: the app's button for a device with one screen.
void plat_PanelPlay(bool bOn)
{
    Call("panelPlay", "(Z)V", [](JNIEnv* env, jobject obj, jmethodID id, const void* p) {
        env->CallVoidMethod(obj, id, (jboolean)*(const bool*)p);
    }, &bOn);
}

// Something is to be typed: whether the panel is there to do it on. (Over the
// game it is hidden while there is a menu.)
bool plat_PanelTyping(bool bOn, bool bInPlay)
{
    if (!s_nScreen || (s_bOver && !bInPlay))
        return false;
    Call("panelTyping", "(Z)V", [](JNIEnv* env, jobject obj, jmethodID id, const void* p) {
        env->CallVoidMethod(obj, id, (jboolean)*(const bool*)p);
    }, &bOn);
    return true;
}

// nolfplat_pad.cpp's rumble
void plat_AppRumble(int nHeavy, int nLight, int nMs)
{
    const jint v[3] = { nHeavy, nLight, nMs };
    Call("rumble", "(III)V", [](JNIEnv* env, jobject obj, jmethodID id, const void* p) {
        const jint* v = (const jint*)p;
        env->CallVoidMethod(obj, id, v[0], v[1], v[2]);
    }, v);
}

extern "C" JNIEXPORT void JNICALL Java_org_nolf_game_NolfActivity_nativePanelOver(JNIEnv*, jclass, jboolean bOver)
{
    s_bOver = bOver;
}

// The text is Latin-1, the game's: as bytes, since JNI's strings are not.
static jbyteArray Bytes(JNIEnv* env, const char* p)
{
    jsize n = (jsize)strlen(p);
    jbyteArray a = env->NewByteArray(n);
    if (a)
        env->SetByteArrayRegion(a, 0, n, (const jbyte*)p);
    return a;
}

extern "C" JNIEXPORT void JNICALL Java_org_nolf_game_NolfActivity_nativePanel(JNIEnv*, jclass, jboolean bOn)
{
    static int s_nLast;
    s_nScreen = bOn ? ++s_nLast : 0;
}

extern "C" JNIEXPORT void JNICALL Java_org_nolf_game_NolfActivity_nativePanelTouch(JNIEnv* env, jclass, jstring s)
{
    const char* p = env->GetStringUTFChars(s, NULL);
    {
        std::lock_guard<std::mutex> lock(s_Lock);
        if (s_Touched.size() < 16)
            s_Touched.push_back(p);
    }
    env->ReleaseStringUTFChars(s, p);
}

static void Show(const char* pState)
{
    Call("panelState", "([B)V", [](JNIEnv* env, jobject obj, jmethodID id, const void* p) {
        env->CallVoidMethod(obj, id, Bytes(env, (const char*)p));
    }, pState);
}

static void ShowPicture(const char* pName, int nWidth, int nHeight, const unsigned int* pPixels)
{
    struct Pic { const char* pName; int w, h; const unsigned int* p; } pic = { pName, nWidth, nHeight, pPixels };
    Call("panelPicture", "([BII[I)V", [](JNIEnv* env, jobject obj, jmethodID id, const void* p) {
        const Pic& q = *(const Pic*)p;
        jintArray a = env->NewIntArray(q.w * q.h);
        if (!a)
            return;
        env->SetIntArrayRegion(a, 0, q.w * q.h, (const jint*)q.p);
        env->CallVoidMethod(obj, id, Bytes(env, q.pName), q.w, q.h, a);
    }, &pic);
}

#else

static const char* Folder()
{
    static const char* s_pFolder = getenv("NOLF_PANEL");
    return s_pFolder;
}

static void Write(const char* pFile, const char* pMode, const std::string& s)
{
    if (FILE* f = fopen((std::string(Folder()) + "/" + pFile).c_str(), pMode))
    {
        fwrite(s.data(), 1, s.size(), f);
        fclose(f);
    }
}

// M-P8-10: in a headset it is on the left hand (nolfplat_watch.cpp)
void plat_PanelTouched(const char* pWhat)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    if (s_Touched.size() < 16)
        s_Touched.push_back(pWhat);
}

static void Show(const char* pState)
{
    if (vr_Wanted())
        watch_State(pState);
    if (!Folder())
        return;
    Write("state.new", "w", pState);
    rename((std::string(Folder()) + "/state.new").c_str(), (std::string(Folder()) + "/state").c_str());
}

static void ShowPicture(const char* pName, int nWidth, int nHeight, const unsigned int* pPixels)
{
    if (vr_Wanted())
        watch_Picture(pName, nWidth, nHeight, pPixels);
    if (!Folder())
        return;
    char sz[300];
    snprintf(sz, sizeof(sz), "%s\t%d\t%d\n", pName, nWidth, nHeight);
    Write("pictures", "a", std::string(sz) + std::string((const char*)pPixels, (size_t)nWidth * nHeight * 4) + "\n");
}

#endif

// The game goes a little slower behind it (p5_bullettime.cpp).
extern "C" int plat_PanelOver()
{
#ifndef __ANDROID__
    if (vr_Running())
        return watch_IsOpen() && plat_InPlay();
#endif
    return s_bOver;
}

extern "C" int plat_PanelOn()
{
#ifndef __ANDROID__
    if ((Folder() || vr_Running()) && !s_nScreen)
        s_nScreen = 1;
    if (Folder())
        if (FILE* f = fopen((std::string(Folder()) + "/touch").c_str(), "r"))
        {
            char sz[100];
            std::lock_guard<std::mutex> lock(s_Lock);
            while (fgets(sz, sizeof(sz), f))
            {
                sz[strcspn(sz, "\n")] = 0;
                s_Touched.push_back(sz);
            }
            fclose(f);
            remove((std::string(Folder()) + "/touch").c_str());
        }
#endif
    static int s_nSeen;
    int n = s_nScreen;
    if (n != s_nSeen)
        s_State.clear();                // a new one knows nothing yet
    s_nSeen = n;
    return n;
}

extern "C" void plat_PanelState(const char* pState)
{
    if (s_State == pState)
        return;
    s_State = pState;
    Show(pState);
}

extern "C" void plat_PanelPicture(const char* pName, int nWidth, int nHeight, const unsigned int* pPixels)
{
    ShowPicture(pName, nWidth, nHeight, pPixels);
}

extern "C" int plat_PanelCommand(char* pBuf, int nSize)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    if (s_Touched.empty())
        return 0;
    snprintf(pBuf, nSize, "%s", s_Touched.front().c_str());
    s_Touched.pop_front();
    return 1;
}
