// nolfplat_vr.cpp -- a VR headset, through OpenXR.
//
// The program started with -vr draws the player's own view once for each
// eye, from where the headset is, into images of the runtime's; everything
// flat (the HUD over that view; menus, movies, cut-scenes and scopes whole)
// is one more picture, which hangs before the player. The game's side is
// src/modern/cshell/p8_vr.cpp, the renderer's gles_device.cpp.
//
// The runtime (Virtual Desktop's, SteamVR, Meta's) is loaded here, without
// Khronos' loader and so without API layers: its file is what the system
// names as the active one.
//
// On the headset itself (NOLF_QUEST, native/android/build.sh quest) it is
// Khronos' loader that finds the runtime, and OpenGL ES that both draw with;
// the eyes are drawn right into the runtime's images (gles_device.cpp).
//
// OpenXR's space is right-handed, metres, -z ahead; the game's left-handed
// with +z ahead: z changes its sign here, and nothing outside sees the first.

#include "nolfplat.h"
#include "nolfplat_pad.h"
#include "nolfplat_vr.h"
#include "../../src/modern/vrgun.h"

#if !defined(NOLF_PHONE) && (defined(__LP64__) || defined(_WIN64))

#ifdef _WIN32
#include "../windows/winsys.h"
#else
#include <dlfcn.h>
#endif
#include <SDL.h>
#include <algorithm>
#include "nolfplat_watch.h"
#include <math.h>
#include <unistd.h>
#include <string>
#include <vector>

#ifdef _WIN32
extern "C" {                            // (the real Windows, which nolfplat.h stands in for)
void* win_LoadRuntime(const char* pPath);
void* win_RuntimeSymbol(void* h, const char* pName);
bool  win_ActiveRuntime(char* pBuf, size_t nBuf);
void  win_GLContext(void** ppDC, void** ppRC);
}
#endif

#ifdef NOLF_QUEST
#include <EGL/egl.h>
#include <jni.h>
#include <pthread.h>
#include <unistd.h>
#define XR_USE_PLATFORM_ANDROID
#define XR_USE_GRAPHICS_API_OPENGL_ES
#endif
#include <openxr/openxr.h>
#ifdef NOLF_QUEST
#include <openxr/openxr_platform.h>
#endif
#include <openxr/openxr_loader_negotiation.h>

// openxr_platform.h's, without the system headers it wants
#ifndef NOLF_QUEST
#define XR_KHR_opengl_enable_NAME "XR_KHR_opengl_enable"
#endif
struct VRBindingWin32 { XrStructureType type; const void* next; void* hDC; void* hGLRC; };
struct VRImageGL { XrStructureType type; void* next; uint32_t image; };
struct VRRequirementsGL { XrStructureType type; void* next; XrVersion nMin, nMax; };
typedef XrResult (XRAPI_PTR *VRGetRequirements)(XrInstance, XrSystemId, VRRequirementsGL*);

#define VR_FUNCTIONS(X) \
    X(DestroyInstance) X(GetInstanceProperties) X(GetSystem) X(GetSystemProperties) X(PollEvent) X(CreateSession) \
    X(DestroySession) X(BeginSession) X(EndSession) X(RequestExitSession) X(EnumerateViewConfigurationViews) \
    X(EnumerateSwapchainFormats) X(CreateSwapchain) X(DestroySwapchain) X(EnumerateSwapchainImages) \
    X(AcquireSwapchainImage) X(WaitSwapchainImage) X(ReleaseSwapchainImage) X(CreateReferenceSpace) X(DestroySpace) \
    X(LocateSpace) X(LocateViews) X(WaitFrame) X(BeginFrame) X(EndFrame) X(StringToPath) X(CreateActionSet) \
    X(CreateAction) X(SuggestInteractionProfileBindings) X(AttachSessionActionSets) X(SyncActions) \
    X(GetActionStateFloat) X(GetActionStateBoolean) X(GetActionStateVector2f) X(CreateActionSpace) \
    X(ApplyHapticFeedback)
#define X(n) static PFN_xr##n n##_;
VR_FUNCTIONS(X)
#undef X

static bool        s_bWanted;
static XrInstance  s_Instance;
static XrSystemId  s_System;
static XrSession   s_Session;
static XrSessionState s_eState;
static bool        s_bRunning, s_bFrame, s_bRender;
static XrSpace     s_Local, s_View;
static XrTime      s_nTime;
static PFN_xrGetInstanceProcAddr s_pGet;

enum { CHAINS = 4 };                    // the eyes, the flat picture, the panel
static struct { XrSwapchain h; int w, h_; std::vector<uint32_t> Images; bool bDrawn; int nMips; bool bHeld; uint32_t nHeld; } s_Chain[CHAINS];
static int64_t     s_nFormat;

static XrView      s_Eyes[2];           // what the eyes were drawn from
static bool        s_bScene;            // this frame has them
static XrPosef     s_Head;              // in s_Local, at the frame's beginning
static bool        s_bHead;

// what the game last asked for
static struct { bool bAsked; float At[3], From[3], fYaw, fScale; int nMenu; } s_Ask;   // (nMenu: plat_VRScene)
static float       s_fFade, s_fNextFade;    // (it is told after the scene is drawn: the next has it)
static bool        s_bRoom;             // M-P8-17: there is something around the flat picture
static Uint32      s_nLastScene;        // when there was a scene last
static bool        s_bLasting;          // that one is shown still

struct Hand { XrSpace Aim, Grip; XrPosef AimPose, GripPose; bool bAim, bGrip; };
static Hand        s_Hands[2];
static XrActionSet s_Set;
static bool        s_bVirtualDesktop;      // whose runtime it is
static XrAction    s_Trigger, s_Squeeze, s_Stick, s_Click, s_Lower, s_Upper, s_Menu, s_Aim, s_Hold, s_Buzz;
static VRGun       s_Gun;               // M-P8-02: this frame's
static int         s_nMain = 1;         // M-P8-19: the hand that has the weapon: 0 the left
static bool        s_bLetGo;            // ..or had it
static int         s_nHolds;            // the left grip is for the weapon in the other hand
static XrPath      s_Side[2];

void vr_Want(bool b) { s_bWanted = b; }
bool vr_Wanted() { return s_bWanted; }
bool vr_Running() { return s_Session && s_bRunning; }
void vr_EyeSize(int* w, int* h) { *w = s_Chain[0].w, *h = s_Chain[0].h_; }
float vr_Fade() { return s_fFade; }

static bool Ok(XrResult r, const char* pWhat)
{
    if (XR_SUCCEEDED(r))
        return true;
    static int s_nLeft = 60;
    if (s_nLeft-- > 0)
        plat_Log("nolf: VR: %s: error %d", pWhat, (int)r);
    return false;
}

// ---- the runtime ------------------------------------------------------------------------------------

static bool ReadText(const std::string& path, std::string* pOut)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    char b[4096];
    size_t n;
    while ((n = fread(b, 1, sizeof(b), f)) > 0)
        pOut->append(b, n);
    fclose(f);
    return true;
}

#ifdef NOLF_QUEST
static jobject s_hActivity;
static JavaVM* s_pVM;

// Khronos' loader, which is in the app
static bool LoadLoader()
{
    JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
    if (!env || env->GetJavaVM(&s_pVM) != 0)
        return false;
    if (!s_hActivity)
    {
        jobject o = (jobject)SDL_AndroidGetActivity();
        s_hActivity = o ? env->NewGlobalRef(o) : NULL;
        if (o)
            env->DeleteLocalRef(o);
    }
    if (getenv("XR_RUNTIME_JSON"))      // (tests: a runtime of theirs)
        return true;
    void* h = dlopen("libopenxr_loader.so", RTLD_NOW | RTLD_LOCAL);
    s_pGet = h ? (PFN_xrGetInstanceProcAddr)dlsym(h, "xrGetInstanceProcAddr") : NULL;
    PFN_xrInitializeLoaderKHR pInit = NULL;
    if (!s_pGet || XR_FAILED(s_pGet(XR_NULL_HANDLE, "xrInitializeLoaderKHR", (PFN_xrVoidFunction*)&pInit)) || !pInit)
    {
        plat_Log("nolf: VR: no loader: %s", h ? "it is not one" : dlerror());
        s_pGet = NULL;
        return false;
    }
    XrLoaderInitInfoAndroidKHR li = { XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR };
    li.applicationVM = s_pVM;
    li.applicationContext = s_hActivity;
    return Ok(pInit((const XrLoaderInitInfoBaseHeaderKHR*)&li), "xrInitializeLoaderKHR");
}
#endif

// What this runtime has beyond OpenXR itself
static std::vector<std::string> s_Has;
static bool Has(const char* p) { return std::find(s_Has.begin(), s_Has.end(), p) != s_Has.end(); }
static void AskWhatItHas()
{
    PFN_xrEnumerateInstanceExtensionProperties p = NULL;
    uint32_t n = 0;
    s_Has.clear();
    if (XR_FAILED(s_pGet(XR_NULL_HANDLE, "xrEnumerateInstanceExtensionProperties", (PFN_xrVoidFunction*)&p)) || !p ||
        XR_FAILED(p(NULL, 0, &n, NULL)))
        return;
    std::vector<XrExtensionProperties> v(n, XrExtensionProperties{ XR_TYPE_EXTENSION_PROPERTIES });
    if (XR_SUCCEEDED(p(NULL, n, &n, v.data())))
        for (const auto& e : v)
            s_Has.push_back(e.extensionName);
}

static std::string RuntimeLibrary()
{
    std::string json, path;
    if (const char* p = getenv("XR_RUNTIME_JSON"))
        path = p;
#ifdef _WIN32
    char b[1024];
    if (path.empty() && win_ActiveRuntime(b, sizeof(b)))
        path = b;
#else
    if (path.empty())
    {
        const char* h = getenv("HOME");
        path = std::string(h ? h : "") + "/.config/openxr/1/active_runtime.json";
        if (access(path.c_str(), R_OK) != 0)
            path = "/etc/xdg/openxr/1/active_runtime.json";
    }
#endif
    if (path.empty() || !ReadText(path, &json))
        return "";
    size_t i = json.find("\"library_path\"");
    if (i == std::string::npos || (i = json.find(':', i)) == std::string::npos || (i = json.find('"', i)) == std::string::npos)
        return "";
    std::string lib;
    for (i++; i < json.size() && json[i] != '"'; i++)
        lib += json[i] == '\\' && i + 1 < json.size() ? json[++i] : json[i];
    // beside the file that names it, unless it says where
    bool bWhole = !lib.empty() && (lib[0] == '/' || lib[0] == '\\' || (lib.size() > 1 && lib[1] == ':'));
#ifndef _WIN32
    if (lib.find('/') == std::string::npos)
        bWhole = true;
#endif
    size_t nDir = path.find_last_of("/\\");
    if (!bWhole && nDir != std::string::npos)
        lib = path.substr(0, nDir + 1) + lib;
    plat_Log("nolf: VR: the runtime is %s", lib.c_str());
    return lib;
}

template<class F> static bool Get(const char* pName, F* pp)
{
    *pp = NULL;
    return XR_SUCCEEDED(s_pGet(s_Instance, pName, (PFN_xrVoidFunction*)pp)) && *pp;
}

const char* vr_Probe()
{
    if (s_Instance)
        return NULL;
#ifdef NOLF_QUEST
    if (!LoadLoader())
        return "This headset's VR system could not be used. (nolf.log says more.)";
    if (!s_pGet)
    {
#endif
    std::string lib = RuntimeLibrary();
    if (lib.empty())
        return "No VR program was found on this PC. Start Virtual Desktop (or SteamVR, or the Meta app), connect your headset "
               "with it, and then start this again.";
#ifdef _WIN32
    void* h = win_LoadRuntime(lib.c_str());
    auto pNegotiate = h ? (PFN_xrNegotiateLoaderRuntimeInterface)win_RuntimeSymbol(h, "xrNegotiateLoaderRuntimeInterface") : NULL;
#else
    void* h = dlopen(lib.c_str(), RTLD_NOW | RTLD_LOCAL);
    auto pNegotiate = h ? (PFN_xrNegotiateLoaderRuntimeInterface)dlsym(h, "xrNegotiateLoaderRuntimeInterface") : NULL;
#endif
    XrNegotiateLoaderInfo info = { XR_LOADER_INTERFACE_STRUCT_LOADER_INFO, XR_LOADER_INFO_STRUCT_VERSION, sizeof(info),
        1, XR_CURRENT_LOADER_RUNTIME_VERSION, XR_MAKE_VERSION(1, 0, 0), XR_MAKE_VERSION(1, 0x3ff, 0xfff) };
    XrNegotiateRuntimeRequest req = {};
    req.structType = XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST;
    req.structVersion = XR_RUNTIME_INFO_STRUCT_VERSION;
    req.structSize = sizeof(req);
    if (!pNegotiate || !Ok(pNegotiate(&info, &req), "the runtime") || !req.getInstanceProcAddr)
        return "The VR program on this PC could not be used. Start Virtual Desktop (or SteamVR, or the Meta app) again, connect "
               "your headset with it, and then start this again. (nolf.log says which one it is.)";
    s_pGet = req.getInstanceProcAddr;
#ifdef NOLF_QUEST
    }
    AskWhatItHas();
#endif

    PFN_xrCreateInstance pCreate;
    XrInstanceCreateInfo ci = { XR_TYPE_INSTANCE_CREATE_INFO };
#ifdef NOLF_QUEST
    std::vector<const char*> ext = { XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME, XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME };
    for (const char* p : { XR_FB_SWAPCHAIN_UPDATE_STATE_EXTENSION_NAME, XR_FB_FOVEATION_EXTENSION_NAME,
                           XR_FB_FOVEATION_CONFIGURATION_EXTENSION_NAME, XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME,
                           XR_EXT_PERFORMANCE_SETTINGS_EXTENSION_NAME, XR_KHR_ANDROID_THREAD_SETTINGS_EXTENSION_NAME })
    {
        plat_Log("nolf: VR: %s: %s", p, Has(p) ? "yes" : "no");
        if (Has(p))
            ext.push_back(p);
    }
    XrInstanceCreateInfoAndroidKHR ai = { XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR };
    ai.applicationVM = s_pVM;
    ai.applicationActivity = s_hActivity;
    ci.next = &ai;
#else
    std::vector<const char*> ext = { XR_KHR_opengl_enable_NAME };
#endif
    snprintf(ci.applicationInfo.applicationName, sizeof(ci.applicationInfo.applicationName), "No One Lives Forever");
    snprintf(ci.applicationInfo.engineName, sizeof(ci.applicationInfo.engineName), "nolfsrc");
    ci.applicationInfo.applicationVersion = 1;
    ci.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 34);
    ci.enabledExtensionCount = (uint32_t)ext.size();
    ci.enabledExtensionNames = ext.data();
    if (!Get("xrCreateInstance", &pCreate) || !Ok(pCreate(&ci, &s_Instance), "xrCreateInstance"))
    {
        s_Instance = XR_NULL_HANDLE;
        return "The VR program on this PC did not start with this game. It has to support OpenGL: Virtual Desktop (with VDXR) and "
               "SteamVR do. (nolf.log says more.)";
    }
    bool ok = true;
#define X(n) ok = Get("xr" #n, &n##_) && ok;
    VR_FUNCTIONS(X)
#undef X
    XrInstanceProperties ip = { XR_TYPE_INSTANCE_PROPERTIES };
    if (ok && XR_SUCCEEDED(GetInstanceProperties_(s_Instance, &ip)))
    {
        s_bVirtualDesktop = !strncmp(ip.runtimeName, "VirtualDesktop", 14);
        plat_Log("nolf: VR: %s %u.%u.%u", ip.runtimeName, (unsigned)XR_VERSION_MAJOR(ip.runtimeVersion),
                 (unsigned)XR_VERSION_MINOR(ip.runtimeVersion), (unsigned)XR_VERSION_PATCH(ip.runtimeVersion));
    }
    XrSystemGetInfo si = { XR_TYPE_SYSTEM_GET_INFO };
    si.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    if (!ok || !Ok(GetSystem_(s_Instance, &si, &s_System), "xrGetSystem"))
    {
        if (DestroyInstance_)
            DestroyInstance_(s_Instance);
        s_Instance = XR_NULL_HANDLE;
        return "No headset is connected. Put your headset on, connect it to this PC with Virtual Desktop (or Quest Link, or "
               "SteamVR), and then start this again.";
    }
    XrSystemProperties sp = { XR_TYPE_SYSTEM_PROPERTIES };
    if (XR_SUCCEEDED(GetSystemProperties_(s_Instance, s_System, &sp)))
        plat_Log("nolf: VR: the headset is %s", sp.systemName);
    return NULL;
}

// ---- the controllers ----------------------------------------------------------------------------------

static XrPath Path(const char* p)
{
    XrPath n = XR_NULL_PATH;
    StringToPath_(s_Instance, p, &n);
    return n;
}
static XrAction MakeAction(const char* pName, const char* pShown, XrActionType eType)
{
    XrActionCreateInfo ci = { XR_TYPE_ACTION_CREATE_INFO };
    snprintf(ci.actionName, sizeof(ci.actionName), "%s", pName);
    snprintf(ci.localizedActionName, sizeof(ci.localizedActionName), "%s", pShown);
    ci.actionType = eType;
    ci.countSubactionPaths = 2;
    ci.subactionPaths = s_Side;
    XrAction a = XR_NULL_HANDLE;
    Ok(CreateAction_(s_Set, &ci, &a), pName);
    return a;
}

static void MakeActions()
{
    if (!s_Set)
    {
        XrActionSetCreateInfo ci = { XR_TYPE_ACTION_SET_CREATE_INFO };
        snprintf(ci.actionSetName, sizeof(ci.actionSetName), "game");
        snprintf(ci.localizedActionSetName, sizeof(ci.localizedActionSetName), "The game");
        if (!Ok(CreateActionSet_(s_Instance, &ci, &s_Set), "xrCreateActionSet"))
            return;
        s_Side[0] = Path("/user/hand/left");
        s_Side[1] = Path("/user/hand/right");
        s_Trigger = MakeAction("trigger", "Trigger", XR_ACTION_TYPE_FLOAT_INPUT);
        s_Squeeze = MakeAction("grip", "Grip", XR_ACTION_TYPE_FLOAT_INPUT);
        s_Stick = MakeAction("stick", "Stick", XR_ACTION_TYPE_VECTOR2F_INPUT);
        s_Click = MakeAction("stick_click", "Stick pressed", XR_ACTION_TYPE_BOOLEAN_INPUT);
        s_Lower = MakeAction("lower", "Lower button", XR_ACTION_TYPE_BOOLEAN_INPUT);
        s_Upper = MakeAction("upper", "Upper button", XR_ACTION_TYPE_BOOLEAN_INPUT);
        s_Menu = MakeAction("menu", "Menu", XR_ACTION_TYPE_BOOLEAN_INPUT);
        s_Aim = MakeAction("aim", "Where it points", XR_ACTION_TYPE_POSE_INPUT);
        s_Hold = MakeAction("hold", "Where it is held", XR_ACTION_TYPE_POSE_INPUT);
        s_Buzz = MakeAction("buzz", "What is felt", XR_ACTION_TYPE_VIBRATION_OUTPUT);

        struct Bind { XrAction a; const char* p; };
        auto Suggest = [](const char* pProfile, const std::vector<Bind>& v) {
            std::vector<XrActionSuggestedBinding> b;
            for (const Bind& x : v)
                b.push_back({ x.a, Path(x.p) });
            XrInteractionProfileSuggestedBinding s = { XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING };
            s.interactionProfile = Path(pProfile);
            s.countSuggestedBindings = (uint32_t)b.size();
            s.suggestedBindings = b.data();
            Ok(SuggestInteractionProfileBindings_(s_Instance, &s), pProfile);
        };
#define HAPTIC { s_Buzz, "/user/hand/left/output/haptic" }, { s_Buzz, "/user/hand/right/output/haptic" }
#define L "/user/hand/left/input/"
#define R "/user/hand/right/input/"
        Suggest("/interaction_profiles/oculus/touch_controller", {
            { s_Trigger, L "trigger/value" }, { s_Trigger, R "trigger/value" }, { s_Squeeze, L "squeeze/value" },
            { s_Squeeze, R "squeeze/value" }, { s_Stick, L "thumbstick" }, { s_Stick, R "thumbstick" },
            { s_Click, L "thumbstick/click" }, { s_Click, R "thumbstick/click" }, { s_Lower, L "x/click" },
            { s_Lower, R "a/click" }, { s_Upper, L "y/click" }, { s_Upper, R "b/click" }, { s_Menu, L "menu/click" },
            { s_Aim, L "aim/pose" }, { s_Hold, L "grip/pose" }, { s_Aim, R "aim/pose" }, { s_Hold, R "grip/pose" }, HAPTIC });
        // M-P8-33: not to Virtual Desktop. Set to emulate Index controllers it takes
        // these for a Quest's, and has nothing there for the menu button
        if (!s_bVirtualDesktop)
        Suggest("/interaction_profiles/valve/index_controller", {
            { s_Trigger, L "trigger/value" }, { s_Trigger, R "trigger/value" }, { s_Squeeze, L "squeeze/value" },
            { s_Squeeze, R "squeeze/value" }, { s_Stick, L "thumbstick" }, { s_Stick, R "thumbstick" },
            { s_Click, L "thumbstick/click" }, { s_Click, R "thumbstick/click" }, { s_Lower, L "a/click" },
            { s_Lower, R "a/click" }, { s_Upper, L "b/click" }, { s_Upper, R "b/click" }, { s_Menu, L "trackpad/force" },
            { s_Aim, L "aim/pose" }, { s_Hold, L "grip/pose" }, { s_Aim, R "aim/pose" }, { s_Hold, R "grip/pose" }, HAPTIC });
        Suggest("/interaction_profiles/khr/simple_controller", {
            { s_Trigger, L "select/click" }, { s_Trigger, R "select/click" }, { s_Menu, L "menu/click" },
            { s_Aim, L "aim/pose" }, { s_Hold, L "grip/pose" }, { s_Aim, R "aim/pose" }, { s_Hold, R "grip/pose" }, HAPTIC });
#undef HAPTIC
#undef L
#undef R
    }
    XrSessionActionSetsAttachInfo ai = { XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO };
    ai.countActionSets = 1;
    ai.actionSets = &s_Set;
    Ok(AttachSessionActionSets_(s_Session, &ai), "xrAttachSessionActionSets");
    for (int i = 0; i < 2; i++)
    {
        XrActionSpaceCreateInfo si = { XR_TYPE_ACTION_SPACE_CREATE_INFO };
        for (int nPose = 0; nPose < 2; nPose++)
        {
        si.action = nPose ? s_Hold : s_Aim;
        si.subactionPath = s_Side[i];
        si.poseInActionSpace.orientation.w = 1;
        XrSpace& h = nPose ? s_Hands[i].Grip : s_Hands[i].Aim;
        h = XR_NULL_HANDLE;
        Ok(CreateActionSpace_(s_Session, &si, &h), "xrCreateActionSpace");
        }
    }
}

static float Float(XrAction a, int nSide)
{
    XrActionStateGetInfo gi = { XR_TYPE_ACTION_STATE_GET_INFO, NULL, a, s_Side[nSide] };
    XrActionStateFloat s = { XR_TYPE_ACTION_STATE_FLOAT };
    return XR_SUCCEEDED(GetActionStateFloat_(s_Session, &gi, &s)) && s.isActive ? s.currentState : 0;
}
static bool Down(XrAction a, int nSide)
{
    XrActionStateGetInfo gi = { XR_TYPE_ACTION_STATE_GET_INFO, NULL, a, s_Side[nSide] };
    XrActionStateBoolean s = { XR_TYPE_ACTION_STATE_BOOLEAN };
    return XR_SUCCEEDED(GetActionStateBoolean_(s_Session, &gi, &s)) && s.isActive && s.currentState;
}
static bool Stick(int nSide, float* x, float* y)
{
    XrActionStateGetInfo gi = { XR_TYPE_ACTION_STATE_GET_INFO, NULL, s_Stick, s_Side[nSide] };
    XrActionStateVector2f s = { XR_TYPE_ACTION_STATE_VECTOR2F };
    *x = *y = 0;
    if (!XR_SUCCEEDED(GetActionStateVector2f_(s_Session, &gi, &s)) || !s.isActive)
        return false;
    *x = s.currentState.x;
    *y = s.currentState.y;
    return true;
}

static struct { bool bThere, bLower[2], bUpper[2], bClick[2], bMenu; float fTrigger[2], fGrip[2], x[2], y[2]; } s_In;

static bool Locate(XrSpace s, XrPosef* p)
{
    XrSpaceLocation loc = { XR_TYPE_SPACE_LOCATION };
    if (!s || !XR_SUCCEEDED(LocateSpace_(s, s_Local, s_nTime, &loc)) ||
        !(loc.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT) ||
        !(loc.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT))
        return false;
    *p = loc.pose;
    return true;
}

static void ReadHands()
{
    memset(&s_In, 0, sizeof(s_In));
    for (Hand& h : s_Hands)
        h.bAim = h.bGrip = false;
    if (!s_Set || s_eState != XR_SESSION_STATE_FOCUSED)
        return;
    XrActiveActionSet a = { s_Set, XR_NULL_PATH };
    XrActionsSyncInfo si = { XR_TYPE_ACTIONS_SYNC_INFO };
    si.countActiveActionSets = 1;
    si.activeActionSets = &a;
    if (!Ok(SyncActions_(s_Session, &si), "xrSyncActions"))
        return;
    for (int i = 0; i < 2; i++)
    {
        s_In.bThere |= Stick(i, &s_In.x[i], &s_In.y[i]);
        s_In.fTrigger[i] = Float(s_Trigger, i);
        s_In.fGrip[i] = Float(s_Squeeze, i);
        s_In.bLower[i] = Down(s_Lower, i);
        s_In.bUpper[i] = Down(s_Upper, i);
        s_In.bClick[i] = Down(s_Click, i);
        Hand& h = s_Hands[i];
        h.bAim = Locate(h.Aim, &h.AimPose);
        h.bGrip = Locate(h.Grip, &h.GripPose);
    }
    s_In.bMenu = Down(s_Menu, 0);
}

// M-P6-23: from both being pulled until neither is
static bool BothPulled()
{
    static bool s_b;
    const float a = s_In.fTrigger[0], b = s_In.fTrigger[1];
    s_b = s_b ? a > 0.25f || b > 0.25f : a > 0.5f && b > 0.5f;
    return s_b;
}

static bool s_bKick;                        // the right stick was (plat_VRKick)

// M-P8-42: while the left hand has a gun its upper button (Y) is that gun's, as B is the
// right one's: the menu on the watch does not open then. The game says so with every
// picture, and it stays so until the game has said the opposite for a while: not for a
// moment only, as when the gun goes from hand to hand. It is counted in pictures, not in
// time: a slow one must not open it. Long without a word (a film): it is over
static bool s_bLeftGun;
static int  s_nLeftNot, s_nLeftSilent;      // pictures: it was said to have none; nothing was said
static bool s_bLeftUpper;                   // it is pressed, for the gun
static void LeftGunSaid(int nSays)
{
    if (!nSays)
        return;
    s_nLeftSilent = 0;
    s_nLeftNot = nSays > 0 ? 0 : s_nLeftNot + 1;
    s_bLeftGun = nSays > 0 || (s_bLeftGun && s_nLeftNot < 30);
}

// The pad's buttons, for what the player has them bound to (XInput's bits).
// The first list is what the hands do in play, the second what menus want.
// M-P8-36: seen from behind her (p6_tactical.cpp) they are a pad's: the right one
// shoots, the left one aims, the grips change weapons, the left stick pressed ducks
static bool s_bOutside;
extern "C" void plat_VROutside(int b) { s_bOutside = b != 0; }

bool vr_ReadPad(VRPad* p, bool bInPlay)
{
    enum { UP = 1, DOWN = 2, RIGHT = 8, START = 0x10, A = 0x1000, B = 0x2000, X = 0x4000,
           Y = 0x8000 };
    memset(p, 0, sizeof(*p));
    if (!vr_Running() || !s_In.bThere)
        return false;
    unsigned n = 0;
    // B, the right stick pressed and pulled down, as menus know them and as play does: one
    // that is held from the one into the other does nothing there until let go
    static bool s_bStale[3], s_bWasClick, s_bWasInPlay;
    bool bHeld[3] = { s_In.bUpper[1], s_In.y[1] < -0.85f, s_In.bClick[1] };
    for (int i = 0; i < 3; i++)
    {
        s_bStale[i] = bHeld[i] && (s_bStale[i] || bInPlay != s_bWasInPlay);
        bHeld[i] = bHeld[i] && !s_bStale[i];
    }
    s_bWasInPlay = bInPlay;
    n |= s_In.bLower[1] ? A : 0;            // jump
    n |= s_In.bLower[0] ? X : 0;            // use
    n |= s_In.bMenu ? START : 0;            // (Y is the panel's: Panel())
    if (!bInPlay)
    {
        n |= bHeld[0] ? B : 0;             // back
        // M-P6-23: a menu is told of the triggers only when both are pulled: one alone
        // is the pointing hand's (Point)
        if (BothPulled())
            p->lt = p->rt = 1;
        s_bKick = s_bWasClick = false;
    }
    if (bInPlay && s_bOutside)
    {
        enum { LB = 0x100, RB = 0x200 };
        n |= s_In.bClick[0] ? B : 0;
        n |= bHeld[0] ? Y : 0;             // reload
        n |= s_In.fGrip[0] > 0.6f ? LB : 0;
        n |= s_In.fGrip[1] > 0.6f ? RB : 0;
        s_bKick |= bHeld[2] && !s_bWasClick;
        s_bWasClick = bHeld[2];
        p->lt = s_In.fTrigger[0];
        p->rt = s_In.fTrigger[1];
        p->rx = s_In.x[1];
        p->ry = s_In.y[1];
    }
    else if (bInPlay)
    {
        // (M-P8-23: weapons are chosen on the watch, or drawn)
        n |= s_In.bClick[0] ? RIGHT : 0;    // bullet time
        n |= bHeld[0] ? Y : 0;             // reload
        n |= s_bLeftUpper && !s_Gun.hSecond ? Y : 0;    // (one of its own: p8_second.cpp)
        s_bKick |= bHeld[2] && !s_bWasClick;
        s_bWasClick = bHeld[2];
        // up: other ammunition; down: duck, and up again (what is pulled down
        // far enough is let go of a little later, so that a thumb does it once)
        static bool s_bDown;
        s_bDown = bHeld[1] && fabsf(s_In.x[1]) < 0.5f || s_bDown && s_In.y[1] < -0.5f && !s_bStale[1];
        n |= s_bDown ? B : 0;
        if (fabsf(s_In.x[1]) < 0.4f)
            n |= s_In.y[1] > 0.85f ? UP : 0;
        // M-P8-19: the hand that has the weapon shoots.  A trigger that was pulled when it
        // came there, as when it was caught, does nothing until it is let go
        static bool s_bStaleTrigger;
        static int  s_nMainWas = 1;
        const int   nMain = s_nMain;
        s_bStaleTrigger = s_In.fTrigger[nMain] > 0.25f && (s_bStaleTrigger || nMain != s_nMainWas || s_bLetGo);
        s_nMainWas = nMain;
        p->lt = s_In.fTrigger[1 - nMain];
        p->rt = s_bStaleTrigger ? 0 : s_In.fTrigger[nMain];
        p->rx = s_In.x[1];
        p->ry = s_In.y[1];
    }
    p->lx = s_In.x[0];
    p->ly = s_In.y[0];
    p->nButtons = n;
    return true;
}

// ---- the session ---------------------------------------------------------------------------------------

#ifdef NOLF_QUEST
static const XrStructureType IMAGE_TYPE = XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR;
static bool Foveates()
{
    return Has(XR_FB_SWAPCHAIN_UPDATE_STATE_EXTENSION_NAME) && Has(XR_FB_FOVEATION_EXTENSION_NAME) &&
           Has(XR_FB_FOVEATION_CONFIGURATION_EXTENSION_NAME);
}

// The headset is told what this is: a game, which wants its speed kept up
static void Faster()
{
    if (Has(XR_EXT_PERFORMANCE_SETTINGS_EXTENSION_NAME))
    {
        PFN_xrPerfSettingsSetPerformanceLevelEXT p;
        if (Get("xrPerfSettingsSetPerformanceLevelEXT", &p))
        {
            Ok(p(s_Session, XR_PERF_SETTINGS_DOMAIN_CPU_EXT, XR_PERF_SETTINGS_LEVEL_SUSTAINED_HIGH_EXT), "the processor's level");
            Ok(p(s_Session, XR_PERF_SETTINGS_DOMAIN_GPU_EXT, XR_PERF_SETTINGS_LEVEL_SUSTAINED_HIGH_EXT), "the graphics' level");
        }
    }
    if (Has(XR_KHR_ANDROID_THREAD_SETTINGS_EXTENSION_NAME))
    {
        PFN_xrSetAndroidApplicationThreadKHR p;
        if (Get("xrSetAndroidApplicationThreadKHR", &p))
            Ok(p(s_Session, XR_ANDROID_THREAD_TYPE_RENDERER_MAIN_KHR, (uint32_t)gettid()), "the game's thread");
    }
    if (Has(XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME))
    {
        PFN_xrRequestDisplayRefreshRateFB p;
        const char* pHz = getenv("NOLF_VR_HZ");
        if (Get("xrRequestDisplayRefreshRateFB", &p))
            Ok(p(s_Session, pHz ? (float)atof(pHz) : 72.0f), "pictures a second");
    }
}
static void Foveate()
{
    PFN_xrCreateFoveationProfileFB pMake;
    PFN_xrDestroyFoveationProfileFB pDrop;
    PFN_xrUpdateSwapchainFB pUpdate;
    if (!Foveates() || !Get("xrCreateFoveationProfileFB", &pMake) || !Get("xrDestroyFoveationProfileFB", &pDrop) ||
        !Get("xrUpdateSwapchainFB", &pUpdate))
        return;
    // as much of it as the load asks for
    XrFoveationLevelProfileCreateInfoFB li = { XR_TYPE_FOVEATION_LEVEL_PROFILE_CREATE_INFO_FB };
    li.level = XR_FOVEATION_LEVEL_HIGH_FB;
    li.dynamic = XR_FOVEATION_DYNAMIC_LEVEL_ENABLED_FB;
    XrFoveationProfileCreateInfoFB pi = { XR_TYPE_FOVEATION_PROFILE_CREATE_INFO_FB, &li };
    XrFoveationProfileFB h = XR_NULL_HANDLE;
    if (!Ok(pMake(s_Session, &pi, &h), "xrCreateFoveationProfileFB"))
        return;
    for (int i = 0; i < 2; i++)
    {
        XrSwapchainStateFoveationFB st = { XR_TYPE_SWAPCHAIN_STATE_FOVEATION_FB };
        st.profile = h;
        Ok(pUpdate(s_Chain[i].h, (const XrSwapchainStateBaseHeaderFB*)&st), "xrUpdateSwapchainFB");
    }
    pDrop(h);
}
#else
static const XrStructureType IMAGE_TYPE = XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR;
#endif

static bool MakeChain(int i, int w, int h, int nMips = 1)
{
    XrSwapchainCreateInfo ci = { XR_TYPE_SWAPCHAIN_CREATE_INFO };
#ifdef NOLF_QUEST
    // (coarser towards the edges, where the lenses blur what is there)
    XrSwapchainCreateInfoFoveationFB fi = { XR_TYPE_SWAPCHAIN_CREATE_INFO_FOVEATION_FB };
    fi.flags = XR_SWAPCHAIN_CREATE_FOVEATION_SCALED_BIN_BIT_FB;
    if (i < 2 && Foveates())
        ci.next = &fi;
#endif
    ci.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
    ci.format = s_nFormat;
    ci.sampleCount = 1;
    ci.width = (uint32_t)w;
    ci.height = (uint32_t)h;
    ci.faceCount = ci.arraySize = 1;
    ci.mipCount = (uint32_t)nMips;
    auto& c = s_Chain[i];
    c.w = w;
    c.h_ = h;
    c.nMips = nMips;
    c.bDrawn = false;
    c.Images.clear();
    if (!Ok(CreateSwapchain_(s_Session, &ci, &c.h), "xrCreateSwapchain"))
    {
        c.h = XR_NULL_HANDLE;
        return nMips > 1 && MakeChain(i, w, h);
    }
    uint32_t n = 0;
    EnumerateSwapchainImages_(c.h, 0, &n, NULL);
    std::vector<VRImageGL> v(n, VRImageGL{ IMAGE_TYPE, NULL, 0 });
    if (!Ok(EnumerateSwapchainImages_(c.h, n, &n, (XrSwapchainImageBaseHeader*)v.data()), "xrEnumerateSwapchainImages"))
        return false;
    for (const VRImageGL& x : v)
        c.Images.push_back(x.image);
    return n > 0;
}

static XrSpace MakeSpace(XrReferenceSpaceType e)
{
    XrReferenceSpaceCreateInfo ci = { XR_TYPE_REFERENCE_SPACE_CREATE_INFO };
    ci.referenceSpaceType = e;
    ci.poseInReferenceSpace.orientation.w = 1;
    XrSpace s = XR_NULL_HANDLE;
    Ok(CreateReferenceSpace_(s_Session, &ci, &s), "xrCreateReferenceSpace");
    return s;
}

// M-P1-28: Performance, Quality, Enhanced: an eye has as many pixels as a screen
// of 1280x720, 1920x1080 or 2560x1440, in the headset's own proportions; 0: what
// the headset asks for
int plat_QualityLines(int nQuality);
static int s_nQuality, s_nEyesOf;       // chosen; and what the eyes were made for
static struct { int w, h, nMaxW, nMaxH; } s_Asks;
extern "C" void plat_VRQuality(int nQuality) { s_nQuality = nQuality; }
static void EyesFor(int nQuality, int* w, int* h)
{
    *w = s_Asks.w, *h = s_Asks.h;
    int n = plat_QualityLines(nQuality);
    if (!n || *w <= 0 || *h <= 0)
        return;
    float f = sqrtf((float)n * n * 16 / 9 / ((float)*w * *h));
    f = std::min(f, std::min((float)s_Asks.nMaxW / *w, (float)s_Asks.nMaxH / *h));
    *w = (int)(*w * f + 0.5f) & ~1, *h = (int)(*h * f + 0.5f) & ~1;
}

bool vr_NewEyes()
{
    if (s_nQuality == s_nEyesOf || !s_Session || s_bFrame || s_Chain[0].bHeld || s_Chain[1].bHeld)
        return false;
    int w, h, nWasW = s_Chain[0].w, nWasH = s_Chain[0].h_;
    s_nEyesOf = s_nQuality;
    EyesFor(s_nQuality, &w, &h);
    if (w == nWasW && h == nWasH)
        return false;
    for (int nTry = 0; nTry < 2; nTry++)
    {
        for (int i = 0; i < 2; i++)
        {
            if (s_Chain[i].h)
                DestroySwapchain_(s_Chain[i].h);
            s_Chain[i].h = XR_NULL_HANDLE;
        }
        if (MakeChain(0, w, h) && MakeChain(1, w, h))
            break;
        w = nWasW, h = nWasH;               // (no room for them: as they were)
    }
#ifdef NOLF_QUEST
    Foveate();
#endif
    plat_Log("nolf: VR: %dx%d for each eye now", s_Chain[0].w, s_Chain[0].h_);
    return true;
}

bool vr_Start(int nWidth, int nHeight)
{
    if (!s_bWanted || s_Session)
        return s_Session != XR_NULL_HANDLE;
    if (const char* p = vr_Probe())
    {
        plat_Log("nolf: VR: %s", p);
        return false;
    }
    VRGetRequirements pReq;
#ifdef NOLF_QUEST
    VRRequirementsGL req = { XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR };
    if (!Get("xrGetOpenGLESGraphicsRequirementsKHR", &pReq) || !Ok(pReq(s_Instance, s_System, &req), "OpenGL ES' requirements"))
        return false;
    XrGraphicsBindingOpenGLESAndroidKHR bind = { XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR };
    bind.display = eglGetCurrentDisplay();
    bind.context = eglGetCurrentContext();
    EGLint nId = 0, nFound = 0;
    eglQueryContext(bind.display, bind.context, EGL_CONFIG_ID, &nId);
    const EGLint want[] = { EGL_CONFIG_ID, nId, EGL_NONE };
    eglChooseConfig(bind.display, want, &bind.config, 1, &nFound);
#else
    VRRequirementsGL req = { XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_KHR };
    if (!Get("xrGetOpenGLGraphicsRequirementsKHR", &pReq) || !Ok(pReq(s_Instance, s_System, &req), "OpenGL's requirements"))
        return false;
    VRBindingWin32 bind = { XR_TYPE_GRAPHICS_BINDING_OPENGL_WIN32_KHR };
#ifdef _WIN32
    win_GLContext(&bind.hDC, &bind.hGLRC);
#endif
#endif
    XrSessionCreateInfo ci = { XR_TYPE_SESSION_CREATE_INFO, &bind };
    ci.systemId = s_System;
    if (!Ok(CreateSession_(s_Instance, &ci, &s_Session), "xrCreateSession"))
    {
        s_Session = XR_NULL_HANDLE;
        return false;
    }
    s_eState = XR_SESSION_STATE_UNKNOWN;
    s_bRunning = s_bFrame = s_bHead = false;
    s_Local = MakeSpace(XR_REFERENCE_SPACE_TYPE_LOCAL);
    s_View = MakeSpace(XR_REFERENCE_SPACE_TYPE_VIEW);
    MakeActions();
#ifdef NOLF_QUEST
    Faster();
#endif

    uint32_t n = 0;
    EnumerateSwapchainFormats_(s_Session, 0, &n, NULL);
    std::vector<int64_t> formats(n);
    EnumerateSwapchainFormats_(s_Session, n, &n, formats.data());
    s_nFormat = 0;                          // GL_SRGB8_ALPHA8: the game's colours are the screen's; or GL_RGBA8
    for (int64_t nWant : { 0x8C43, 0x8058 })
        for (int64_t f : formats)
            if (!s_nFormat && f == nWant)
                s_nFormat = f;
    XrViewConfigurationView v[2] = { { XR_TYPE_VIEW_CONFIGURATION_VIEW }, { XR_TYPE_VIEW_CONFIGURATION_VIEW } };
    if (!s_nFormat || !Ok(EnumerateViewConfigurationViews_(s_Instance, s_System, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &n, v),
                          "the headset's views"))
    {
        plat_Log("nolf: VR: no picture format (%d of them)", (int)formats.size());
        vr_Stop();
        return false;
    }
    int w = (int)v[0].recommendedImageRectWidth, h = (int)v[0].recommendedImageRectHeight;
    float fScale = getenv("NOLF_VR_SCALE") ? (float)atof(getenv("NOLF_VR_SCALE")) : 1;
    if (fScale > 0.2f && fScale < 3)
        w = (int)(w * fScale) & ~1, h = (int)(h * fScale) & ~1;
    s_Asks = { w, h, (int)v[0].maxImageRectWidth, (int)v[0].maxImageRectHeight };
    s_nEyesOf = s_nQuality;
    if (s_nQuality)
        EyesFor(s_nQuality, &w, &h);
    int nMips = 1;
#ifndef NOLF_QUEST
    // no coarser than the resolution the player chose: at 3840x2160 an eye has 2160
    // lines at least, whatever the headset's software would do with
    if (h < nHeight && !s_nQuality && !getenv("NOLF_VR_SCALE"))
    {
        float f = std::min((float)nHeight / h, 2.0f);
        f = std::min(f, std::min((float)v[0].maxImageRectWidth / w, (float)v[0].maxImageRectHeight / h));
        if (f > 1)
            w = (int)(w * f + 0.5f) & ~1, h = (int)(h * f + 0.5f) & ~1;
    }
    // (the menus' picture is larger than it is seen: with smaller copies of it, it does not shimmer)
    for (int n = nWidth > 2000 ? nHeight : 0; n > 600; n /= 2)
        nMips++;
#endif
    if (!MakeChain(0, w, h) || !MakeChain(1, w, h) || !MakeChain(2, nWidth, nHeight, nMips) || !MakeChain(3, WATCH_W, WATCH_H))
    {
        vr_Stop();
        return false;
    }
#ifdef NOLF_QUEST
    Foveate();
#endif
    plat_Log("nolf: VR: %dx%d for each eye, format 0x%x, the flat picture %dx%d", w, h, (unsigned)s_nFormat, nWidth, nHeight);
    return true;
}

void vr_Stop()
{
    if (!s_Session)
        return;
#ifndef __ANDROID__
    // The game was told to end, and by now it has saved all it does. What is left
    // is to take the session, its pictures and OpenGL apart, where the headset's
    // software may wait for itself for ever: it is told, and the program is over
    if (plat_bEnding)
    {
        if (s_bRunning)
            RequestExitSession_(s_Session);
        plat_Log("nolf: the end");
        fflush(NULL);
#ifdef _WIN32
        win_End(0);
#else
        _exit(0);
#endif
    }
#endif
    if (s_bFrame)
        vr_EndFrame();
    for (auto& c : s_Chain)
    {
        if (c.h)
            DestroySwapchain_(c.h);
        c.h = XR_NULL_HANDLE;
        c.bHeld = false;
        c.Images.clear();
    }
    for (Hand& h : s_Hands)
    {
        if (h.Aim)
            DestroySpace_(h.Aim);
        if (h.Grip)
            DestroySpace_(h.Grip);
        h = Hand();
    }
    if (s_Local)
        DestroySpace_(s_Local);
    if (s_View)
        DestroySpace_(s_View);
    s_Local = s_View = XR_NULL_HANDLE;
    DestroySession_(s_Session);
    s_Session = XR_NULL_HANDLE;
    s_bRunning = s_bFrame = s_bScene = s_bHead = false;
    memset(&s_In, 0, sizeof(s_In));
}

void vr_Leave()
{
    vr_Stop();
    if (s_Instance && DestroyInstance_)
        DestroyInstance_(s_Instance);
    s_Instance = XR_NULL_HANDLE;
}

static bool   s_bFocusedOnce;               // the headset has given the game to its player
static Uint32 s_nUnsettled;                 // until then it may still find out where ahead is
static int s_nRecentred;                    // how often the player had it put before him anew

static void Events()
{
    static const char* const s_States[] = { "unknown", "idle", "ready", "synchronized", "visible", "focused", "stopping",
                                            "loss pending", "exiting" };
    for (;;)
    {
        XrEventDataBuffer e = { XR_TYPE_EVENT_DATA_BUFFER };
        if (PollEvent_(s_Instance, &e) != XR_SUCCESS)
            return;
        if (e.type == XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING)
            s_nRecentred++, s_nUnsettled = SDL_GetTicks() + 1500;      // (it is told before it is so)
        if (e.type != XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED)
            continue;
        s_eState = ((XrEventDataSessionStateChanged*)&e)->state;
        if (s_eState == XR_SESSION_STATE_FOCUSED && !s_bFocusedOnce)
            s_bFocusedOnce = true, s_nUnsettled = SDL_GetTicks() + 1500;
        plat_Log("nolf: VR: %s", (unsigned)s_eState < 9 ? s_States[s_eState] : "?");
        if (s_eState == XR_SESSION_STATE_READY)
        {
            XrSessionBeginInfo bi = { XR_TYPE_SESSION_BEGIN_INFO, NULL, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO };
            s_bRunning = Ok(BeginSession_(s_Session, &bi), "xrBeginSession");
        }
        else if (s_eState == XR_SESSION_STATE_STOPPING)
        {
            s_bRunning = false;
            EndSession_(s_Session);
        }
        else if (s_eState == XR_SESSION_STATE_EXITING || s_eState == XR_SESSION_STATE_LOSS_PENDING)
        {
            s_bRunning = false;             // the game goes on, on the monitor
#ifdef NOLF_QUEST                           // (where there is one)
            SDL_Event q;
            memset(&q, 0, sizeof(q));
            q.type = SDL_QUIT;
            SDL_PushEvent(&q);
#endif
        }
    }
}

// ---- places ----------------------------------------------------------------------------------------------

// As the game has them: a rotation as rows, its columns right, up, forward.
static void Rotation(const XrQuaternionf& q, float m[9])
{
    float x = q.x, y = q.y, z = q.z, w = q.w;
    m[0] = 1 - 2 * (y * y + z * z), m[1] = 2 * (x * y - w * z), m[2] = -2 * (x * z + w * y);
    m[3] = 2 * (x * y + w * z), m[4] = 1 - 2 * (x * x + z * z), m[5] = -2 * (y * z - w * x);
    m[6] = -2 * (x * z - w * y), m[7] = -2 * (y * z + w * x), m[8] = 1 - 2 * (x * x + y * y);
}
static void YawPitch(const float m[9], float* pYaw, float* pPitch)
{
    float x = m[2], y = m[5], z = m[8];
    float a = x, b = z;
    if (fabsf(y) > 0.9f)                    // looking up or down: the top of the head says where to
    {
        float s = y > 0 ? -1.0f : 1.0f;
        a = s * m[1], b = s * m[7];
    }
    *pYaw = atan2f(a, b);
    *pPitch = -asinf(y > 1 ? 1 : y < -1 ? -1 : y);
}

// The flat picture's place in the room: before the player, upright.
static const float SCREEN_FAR = 2.4f, SCREEN_AS_EVER = 3.2f;
// M-P8-34: how wide, in metres: the player's choice (VRMenuSize, a percentage)
static float s_fScreenWide = SCREEN_AS_EVER;
extern "C" void plat_VRMenuSize(int nPercent)
{
    s_fScreenWide = SCREEN_AS_EVER * (nPercent <= 0 ? 100 : std::min(std::max(nPercent, 40), 150)) / 100;
}
static struct { bool bSet; float x, y, z, fYaw; Uint32 nAway; int nRecentred; } s_Screen;

static void PlaceScreen(bool bAnew)
{
    if (!s_bHead)
        return;
    // M-P8-34: as a game starts, the headset does not know yet where its player is and
    // what is ahead: until it does, and a little longer, the picture stays before the eyes.
    // It hung where they were thought to be, far to the side, for as long as the films ran
    if (!s_bFocusedOnce || (int)(s_nUnsettled - SDL_GetTicks()) > 0)
        bAnew = true;
    float m[9], fYaw, fPitch;
    Rotation(s_Head.orientation, m);
    YawPitch(m, &fYaw, &fPitch);
    float dx = s_Screen.x - s_Head.position.x, dz = s_Screen.z + s_Head.position.z;
    float fAway = atan2f(dx, dz) - fYaw;
    while (fAway > 3.14159265f) fAway -= 6.2831853f;
    while (fAway < -3.14159265f) fAway += 6.2831853f;
    if (fabsf(fAway) < 1.0f)
        s_Screen.nAway = SDL_GetTicks();
    if (s_Screen.bSet && !bAnew && SDL_GetTicks() - s_Screen.nAway < 1200 && s_Screen.nRecentred == s_nRecentred)
        return;
    s_Screen.bSet = true;
    s_Screen.nRecentred = s_nRecentred;
    s_Screen.nAway = SDL_GetTicks();
    s_Screen.fYaw = fYaw;
    s_Screen.x = s_Head.position.x + sinf(fYaw) * SCREEN_FAR;
    s_Screen.y = s_Head.position.y;
    s_Screen.z = -s_Head.position.z + cosf(fYaw) * SCREEN_FAR;
}

// ---- the panel over the watch on the left hand (M-P8-10) ----------------------------------------------------
//
// Y opens and closes it. It stands over the wrist and looks at the player. A
// finger of the right hand is put on it as on a screen, and drawn along to scroll;
// or that hand points, and pulls the trigger, which does not shoot then, nor
// anywhere near the panel. The stick scrolls.

static struct
{
    float fSize = 0.34f;                    // how wide, metres
    bool  bAllowed = true;
    float fGrown;                           // 0: closed, 1: open
    bool  bSet;
    float C[3], R[3], U[3], N[3];           // its middle; right, up, towards the player (the room, z forward)
    bool  bAt, bDown, bPoke, bReady;        // pointed at; touched; by the finger itself, which came from before it
    float x, y;
    Uint32 nLast;
} s_Panel;

static struct { bool bSet; float v[3]; } s_Tip;     // the right hand's finger's end, in its grip's axes, metres

extern "C" void plat_VRWatch(int bOn, float fSize)
{
    s_Panel.bAllowed = bOn != 0;
    s_Panel.fSize = std::min(std::max(fSize, 0.15f), 0.8f);
}

extern "C" void plat_VRBuzz(int nHand, int nHow, int nMs);
static float Dot3(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void Panel()
{
    static bool s_bWasY;
    bool bY = s_In.bUpper[0];
    s_bLeftUpper = s_bLeftUpper && bY;
    if (++s_nLeftSilent > 200)
        s_bLeftGun = false;
    if (bY && !s_bWasY && !watch_IsOpen() && s_bLeftGun)
        s_bLeftUpper = true;                // M-P8-42
    else if (bY && !s_bWasY && s_Panel.bAllowed)
    {
        watch_Open(!watch_IsOpen());
        plat_VRBuzz(0, 500, 30);
    }
    s_bWasY = bY;
    s_In.bUpper[0] = false;                 // (it is for nothing else)
    watch_Update();

    Uint32 nNow = SDL_GetTicks();
    float fTime = std::min((nNow - s_Panel.nLast) / 1000.0f, 0.1f);
    s_Panel.nLast = nNow;
    float fTo = watch_IsOpen() ? 1.0f : 0.0f;
    s_Panel.fGrown += std::min(std::max(fTo - s_Panel.fGrown, -fTime * 7), fTime * 6);
    if (s_Panel.fGrown <= 0 || !s_bHead)
    {
        if (s_Panel.bDown)
            watch_Touch(-1, s_Panel.x, s_Panel.y);
        s_Panel.bSet = s_Panel.bAt = s_Panel.bDown = s_Panel.bPoke = false;
        return;
    }
    const float fW = s_Panel.fSize, fH = fW * WATCH_H / WATCH_W;
    const float Head[3] = { s_Head.position.x, s_Head.position.y, -s_Head.position.z };
    if (s_Hands[0].bGrip || !s_Panel.bSet)
    {
        float W[3] = { Head[0] - 0.1f, Head[1] - 0.35f, Head[2] + 0.4f };
        if (s_Hands[0].bGrip)
        {
            const XrVector3f& p = s_Hands[0].GripPose.position;
            W[0] = p.x, W[1] = p.y, W[2] = -p.z;
        }
        W[1] += 0.06f + fH / 2;
        float d[3] = { W[0] - s_Panel.C[0], W[1] - s_Panel.C[1], W[2] - s_Panel.C[2] }, f = 1 - expf(-16 * fTime);
        if (!s_Panel.bSet || Dot3(d, d) > 0.25f)
            f = 1;                          // (a hand shakes: what is read must not)
        for (int i = 0; i < 3; i++)
            s_Panel.C[i] += d[i] * f;
        s_Panel.bSet = true;
    }
    float *N = s_Panel.N, *R = s_Panel.R, *U = s_Panel.U;
    for (int i = 0; i < 3; i++)
        N[i] = Head[i] - s_Panel.C[i];
    float n = sqrtf(Dot3(N, N));
    if (n < 0.05f)
        return;
    for (int i = 0; i < 3; i++)
        N[i] /= n;
    float h = sqrtf(N[0] * N[0] + N[2] * N[2]);
    if (h > 0.05f)
        R[0] = -N[2] / h, R[1] = 0, R[2] = N[0] / h;
    U[0] = -N[1] * R[2], U[1] = h, U[2] = N[1] * R[0];     // (left-handed: the room as the game has it)

    // The right hand. One point of it does everything: its finger's end, or the
    // muzzle of the pistol in it. From afar it is where that points; the nearer it
    // comes, the more the place on the panel that is right before it. At the panel
    // both are the same, and there is nothing to jump between.
    bool bWas = s_Panel.bAt;
    static bool s_bOwn, s_bEats;            // the trigger is the panel's; it stays so till it is let go of
    const float fTrigger = s_In.fTrigger[1];
    s_Panel.bAt = false;
    const Hand& hand = s_Hands[1];
    bool bNear = false, bTouch = false;
    if (hand.bAim && hand.bGrip && s_Panel.fGrown > 0.9f)
    {
        float m[9], g[9], T[3], d[3];
        Rotation(hand.AimPose.orientation, m);
        Rotation(hand.GripPose.orientation, g);
        const float F[3] = { m[2], m[5], m[8] };
        const float P[3] = { hand.GripPose.position.x, hand.GripPose.position.y, -hand.GripPose.position.z };
        for (int i = 0; i < 3; i++)
        {
            T[i] = P[i] + (s_Gun.nTip == 1 ? g[i * 3] * s_Gun.Tip[0] + g[i * 3 + 1] * s_Gun.Tip[1] + g[i * 3 + 2] * s_Gun.Tip[2] :
                           s_Gun.nTip == 0 && s_Tip.bSet ? g[i * 3] * s_Tip.v[0] + g[i * 3 + 1] * s_Tip.v[1] + g[i * 3 + 2] * s_Tip.v[2] :
                           F[i] * 0.10f);
            d[i] = T[i] - s_Panel.C[i];
        }
        const float FAR_ = 0.16f, CLOSE = 0.04f, BEHIND = -0.12f;
        float fOff = Dot3(d, N), a = Dot3(d, R), b = Dot3(d, U);
        float k = fOff <= CLOSE ? 1 : fOff >= FAR_ ? 0 : (FAR_ - fOff) / (FAR_ - CLOSE);
        k = k * k * (3 - 2 * k);
        float fTowards = -Dot3(F, N), t = fTowards > 0.1f && fOff > 0 ? fOff / fTowards : -1;
        bool  bSees = k >= 1 || (t > 0 && t < 2);
        if (k < 1 && bSees)
        {
            a += Dot3(F, R) * t * (1 - k);
            b += Dot3(F, U) * t * (1 - k);
        }
        float u = a / fW + 0.5f, v = 0.5f - b / fH;
        bool bIn = bSees && u > -0.02f && u < 1.02f && v > -0.02f && v < 1.02f;
        // (a hand that is about to touch it, or beside it, does not shoot)
        bNear = fOff < FAR_ && fOff > BEHIND && fabsf(Dot3(d, R)) < fW / 2 + 0.08f && fabsf(Dot3(d, U)) < fH / 2 + 0.08f;
        if (fTrigger < 0.3f)
            s_bOwn = true;
        else if (!bWas && !bNear && !s_Panel.bDown)
            s_bOwn = false;                 // (pulled already as the hand came along: it shoots on)

        // it is touched by what came from before it
        if (!bIn || fOff < BEHIND || fOff > 0.10f)
            s_Panel.bReady = false;
        else if (fOff > 0.008f)
            s_Panel.bReady = true;
        s_Panel.bPoke = s_Panel.bReady && fOff < (s_Panel.bDown && s_Panel.bPoke ? 0.010f : 0.0f);
        s_Panel.bAt = bIn && (fOff > 0 ? s_bOwn || bNear : s_Panel.bReady);
        bTouch = s_Panel.bAt && (s_Panel.bPoke || (fOff > 0.05f && s_bOwn && fTrigger > (s_Panel.bDown ? 0.3f : 0.55f)));
        if (s_Panel.bAt)
        {
            float x = u * WATCH_W, y = v * WATCH_H, f = bWas ? 1 - expf(-(35 + 25 * k) * fTime) : 1;
            s_Panel.x += (x - s_Panel.x) * f, s_Panel.y += (y - s_Panel.y) * f;
            if (fabsf(s_In.y[1]) > 0.25f)
                watch_Scroll(-s_In.y[1] * 1400 * fTime);
            s_In.y[1] = 0;
        }
    }
    if ((s_Panel.bAt || bNear) && s_bOwn)
        s_bEats = true;
    else if (fTrigger < 0.1f)
        s_bEats = false;
    if (s_bEats || bNear)
        s_In.fTrigger[1] = 0;
    if (bTouch != s_Panel.bDown)
        watch_Touch(bTouch ? 1 : -1, s_Panel.x, s_Panel.y);
    else if (bTouch)
        watch_Touch(0, s_Panel.x, s_Panel.y);
    s_Panel.bDown = bTouch;
}

// Where the right hand's finger ends, as it was drawn: kept as a place in that hand
void vr_Tip(const float* w)
{
    const Hand& h = s_Hands[1];
    if (!s_bScene || !h.bGrip || s_Ask.fScale <= 0)
        return;
    float X = (w[0] - s_Ask.At[0]) / s_Ask.fScale, Y = (w[1] - s_Ask.At[1]) / s_Ask.fScale, Z = (w[2] - s_Ask.At[2]) / s_Ask.fScale;
    float c = cosf(s_Ask.fYaw), s = sinf(s_Ask.fYaw), g[9], v[3], e = 0;
    float d[3] = { X * c - Z * s + s_Ask.From[0] - h.GripPose.position.x, Y + s_Ask.From[1] - h.GripPose.position.y,
                   X * s + Z * c + s_Ask.From[2] + h.GripPose.position.z };
    Rotation(h.GripPose.orientation, g);
    for (int i = 0; i < 3; i++)
        v[i] = g[i] * d[0] + g[3 + i] * d[1] + g[6 + i] * d[2], e += (v[i] - s_Tip.v[i]) * (v[i] - s_Tip.v[i]);
    if (Dot3(v, v) > 0.3f * 0.3f)
        return;                             // (no hand is as long)
    // (it turns a little smoother than the hand does: that is not to be felt)
    float f = !s_Tip.bSet || e > 0.04f * 0.04f ? 1 : 0.08f;
    for (int i = 0; i < 3; i++)
        s_Tip.v[i] += (v[i] - s_Tip.v[i]) * f;
    s_Tip.bSet = true;
}

bool vr_PanelCursor(float* pX, float* pY, bool* pDown)
{
    *pX = s_Panel.x, *pY = s_Panel.y, *pDown = s_Panel.bDown;
    return s_Panel.bAt;
}
bool vr_PanelFlat() { return vr_Running() && s_bFrame && (!s_bScene || s_Ask.nMenu) && s_Panel.bSet && s_Panel.fGrown > 0; }
bool vr_Panel(float* p)
{
    if (!s_bScene || s_Ask.nMenu || !s_Panel.bSet || s_Panel.fGrown <= 0)
        return false;
    // from the wrist it grows
    float g = s_Panel.fGrown * (2 - s_Panel.fGrown), fH = s_Panel.fSize * WATCH_H / WATCH_W, c = cosf(s_Ask.fYaw), s = sinf(s_Ask.fYaw);
    float v[3][3];
    for (int i = 0; i < 3; i++)
    {
        v[0][i] = s_Panel.C[i] - s_Panel.U[i] * fH / 2 * (1 - g) - s_Ask.From[i];
        v[1][i] = s_Panel.R[i] * s_Panel.fSize / 2 * g;
        v[2][i] = s_Panel.U[i] * fH / 2 * g;
    }
    for (int k = 0; k < 3; k++)
    {
        float x = v[k][0] * s_Ask.fScale, y = v[k][1] * s_Ask.fScale, z = v[k][2] * s_Ask.fScale;
        p[k * 3] = x * c + z * s + (k ? 0 : s_Ask.At[0]);
        p[k * 3 + 1] = y + (k ? 0 : s_Ask.At[1]);
        p[k * 3 + 2] = -x * s + z * c + (k ? 0 : s_Ask.At[2]);
    }
    return true;
}

// The right hand (or the left, if its trigger was used) points at a menu.
static void Point()
{
    static int  s_nHand = 1;
    static bool s_bDown;
    static int  s_nX = -1, s_nY = -1;
    if (BothPulled())
    {
        // (the first of them has pressed something already: let go of beside it, it does nothing)
        if (s_bDown)
            plat_FingerMouse(0, 0, -1);
        s_bDown = false;
        return;
    }
    for (int i = 0; i < 2; i++)
        if (s_In.fTrigger[i] > 0.6f && !s_bDown)
            s_nHand = i;
    const Hand& h = s_Hands[s_nHand];
    if (!s_In.bThere || !h.bAim || !s_Screen.bSet || (s_Panel.bAt && !s_bDown))     // (the panel is before it)
        return;
    float m[9];
    Rotation(h.AimPose.orientation, m);
    float c = cosf(s_Screen.fYaw), s = sinf(s_Screen.fYaw);
    float px = h.AimPose.position.x - s_Screen.x, py = h.AimPose.position.y - s_Screen.y, pz = -h.AimPose.position.z - s_Screen.z;
    float nPos = px * s + pz * c, nDir = m[2] * s + m[8] * c;       // along the screen's normal
    if (nDir < 0.05f)
        return;
    float t = -nPos / nDir;
    float u = (px + m[2] * t) * c - (pz + m[8] * t) * s, v = py + m[5] * t;
    int w = 1, hh = 1;
    if (plat_SDLWindow())
        SDL_GetWindowSize(plat_SDLWindow(), &w, &hh);
    float fTall = s_fScreenWide * s_Chain[2].h_ / s_Chain[2].w;
    // (the picture has its own shape in a window of another: plat_ToDraw)
    int rw = w, rh = (int)((int64_t)w * s_Chain[2].h_ / s_Chain[2].w);
    if (rh > hh)
        rh = hh, rw = (int)((int64_t)hh * s_Chain[2].w / s_Chain[2].h_);
    float fx = u / s_fScreenWide + 0.5f, fy = 0.5f - v / fTall;
    int x = (w - rw) / 2 + (int)(fx * rw), y = (hh - rh) / 2 + (int)(fy * rh);
    bool bIn = fx >= 0 && fy >= 0 && fx < 1 && fy < 1, bPull = s_In.fTrigger[s_nHand] > (s_bDown ? 0.3f : 0.6f);
    if (bPull != s_bDown && (bIn || s_bDown))
    {
        s_bDown = bPull;
        plat_FingerMouse(std::min(std::max(x, 0), w - 1), std::min(std::max(y, 0), hh - 1), bPull ? 1 : -1);
        s_nX = x, s_nY = y;
    }
    else if (bIn && (abs(x - s_nX) > w / 300 || abs(y - s_nY) > hh / 170))   // (a still hand shakes: the stick chooses too)
    {
        plat_FingerMouse(x, y, 0);
        s_nX = x, s_nY = y;
    }
}

// ---- a frame ---------------------------------------------------------------------------------------------

void vr_BeginFrame()
{
    if (!s_Session)
        return;
    Events();
    s_bScene = false;
    // M-P8-35: for the one frame only. vr_Room, which alone took it back, is not asked
    // while there are scenes: after one without, the flat picture stayed away for good
    s_bLasting = false;
    s_Ask.bAsked = false;
    s_Gun.bOn = 0;
    if (!s_bRunning || plat_bEnding)       // (at the end nothing waits for the headset's software)
    {
        memset(&s_In, 0, sizeof(s_In));
#ifdef NOLF_QUEST
        SDL_Delay(5);                   // (nothing else sets the pace)
#endif
        return;
    }
    XrFrameWaitInfo wi = { XR_TYPE_FRAME_WAIT_INFO };
    XrFrameState fs = { XR_TYPE_FRAME_STATE };
    if (!Ok(WaitFrame_(s_Session, &wi, &fs), "xrWaitFrame"))
        return;
    s_nTime = fs.predictedDisplayTime;
    s_bRender = fs.shouldRender;
    static bool s_bSaid;
    if (!s_bSaid && fs.predictedDisplayPeriod > 0)
    {
        s_bSaid = true;
        plat_Log("nolf: VR: %.0f pictures a second", 1e9 / fs.predictedDisplayPeriod);
    }
    XrFrameBeginInfo bi = { XR_TYPE_FRAME_BEGIN_INFO };
    if (!Ok(BeginFrame_(s_Session, &bi), "xrBeginFrame"))
        return;
    s_bFrame = true;
    XrSpaceLocation loc = { XR_TYPE_SPACE_LOCATION };
    if (XR_SUCCEEDED(LocateSpace_(s_View, s_Local, s_nTime, &loc)) &&
        (loc.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT))
    {
        s_bHead = true;
        s_Head = loc.pose;
    }
    ReadHands();
    Panel();
}

unsigned vr_Acquire(int i)
{
    auto& c = s_Chain[i];
    if (!s_bFrame || !c.h)
        return 0;
    uint32_t n = 0;
    XrSwapchainImageWaitInfo wi = { XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO, NULL, 1000000000 };     // (a second)
    if (c.bHeld)
        n = c.nHeld;                    // (one that was not ready in time)
    else if (!Ok(AcquireSwapchainImage_(c.h, NULL, &n), "xrAcquireSwapchainImage"))
        return 0;
    XrResult r = WaitSwapchainImage_(c.h, &wi);
    c.bHeld = r == XR_TIMEOUT_EXPIRED;
    c.nHeld = n;
    if (c.bHeld || !Ok(r, "xrWaitSwapchainImage") || n >= c.Images.size())
        return 0;
    c.bDrawn = true;
    return c.Images[n];
}
int  vr_Mips(int i) { return s_Chain[i].nMips; }
void vr_Release(int i) { Ok(ReleaseSwapchainImage_(s_Chain[i].h, NULL), "xrReleaseSwapchainImage"); }

bool vr_TakeScene(float* p)
{
    if (!s_bFrame || !s_Ask.bAsked || !s_bHead)
        return false;
    s_Ask.bAsked = false;
    XrViewLocateInfo li = { XR_TYPE_VIEW_LOCATE_INFO, NULL, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, s_nTime, s_Local };
    XrViewState vs = { XR_TYPE_VIEW_STATE };
    XrView v[2] = { { XR_TYPE_VIEW }, { XR_TYPE_VIEW } };
    uint32_t n = 0;
    if (!Ok(LocateViews_(s_Session, &li, &vs, 2, &n, v), "xrLocateViews") || n != 2 ||
        !(vs.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT))
        return false;
    s_Eyes[0] = v[0];
    s_Eyes[1] = v[1];
    float c = cosf(s_Ask.fYaw), s = sinf(s_Ask.fYaw);
    // from the room to the game's world: turned with the player's body
    auto Place = [&](const XrPosef& o, float* q) {
        float x = (o.position.x - s_Ask.From[0]) * s_Ask.fScale, y = (o.position.y - s_Ask.From[1]) * s_Ask.fScale;
        float z = (-o.position.z - s_Ask.From[2]) * s_Ask.fScale, m[9];
        q[0] = s_Ask.At[0] + x * c + z * s;
        q[1] = s_Ask.At[1] + y;
        q[2] = s_Ask.At[2] - x * s + z * c;
        Rotation(o.orientation, m);
        for (int i = 0; i < 3; i++)
        {
            q[3 + i] = m[i] * c + m[6 + i] * s;
            q[6 + i] = m[3 + i];
            q[9 + i] = -m[i] * s + m[6 + i] * c;
        }
    };
    XrPosef head = v[0].pose;               // between the eyes
    head.position.x = (v[0].pose.position.x + v[1].pose.position.x) / 2;
    head.position.y = (v[0].pose.position.y + v[1].pose.position.y) / 2;
    head.position.z = (v[0].pose.position.z + v[1].pose.position.z) / 2;
    XrSpaceLocation loc = { XR_TYPE_SPACE_LOCATION };
    if (XR_SUCCEEDED(LocateSpace_(s_View, s_Local, s_nTime, &loc)) && (loc.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT))
        head.orientation = loc.pose.orientation;
    Place(head, p);
    for (int i = 0; i < 2; i++)
    {
        float* q = p + 12 + i * 16;
        Place(v[i].pose, q);
        q[12] = tanf(-v[i].fov.angleLeft);
        q[13] = tanf(v[i].fov.angleRight);
        q[14] = tanf(v[i].fov.angleUp);
        q[15] = tanf(-v[i].fov.angleDown);
    }
    return s_bScene = true;
}

// M-P8-17: no scene this frame, but not a film either: the room is drawn into
// the eyes (vr_TakeScene has them, in metres), with the flat picture in it.
// pScreen: where that is, how it is turned, how wide.  A world that is gone
// for a moment stands meanwhile
bool vr_Room(float* pScreen)
{
    s_bLasting = false;
    if (!s_bFrame || s_bScene || !s_bRoom || !s_bHead)
        return false;
    if (s_nLastScene && SDL_GetTicks() - s_nLastScene < 350)
    {
        s_bLasting = true;
        return false;
    }
    PlaceScreen(false);
    memset(&s_Ask, 0, sizeof(s_Ask));
    s_Ask.bAsked = true;
    s_Ask.fScale = 1;
    s_Ask.nMenu = 2;
    pScreen[0] = s_Screen.x;
    pScreen[1] = s_Screen.y;
    pScreen[2] = s_Screen.z;
    pScreen[3] = s_Screen.fYaw;
    pScreen[4] = SCREEN_FAR;
    return true;
}

void vr_EndFrame()
{
    if (!s_bFrame)
        return;
    s_bFrame = false;
    static bool s_bWasFixed;
    bool bScene = (s_bScene || s_bLasting) && s_Chain[0].bDrawn && s_Chain[1].bDrawn;
    bool bOver = bScene && !s_Ask.nMenu;    // the flat picture lies over the view, and goes with it
    if (s_bScene && !(s_Ask.nMenu == 2 && s_Ask.fScale == 1))
        s_nLastScene = SDL_GetTicks();
    XrCompositionLayerProjectionView pv[2];
    XrCompositionLayerProjection proj = { XR_TYPE_COMPOSITION_LAYER_PROJECTION };
    XrCompositionLayerQuad quad = { XR_TYPE_COMPOSITION_LAYER_QUAD };
    XrCompositionLayerQuad panel = { XR_TYPE_COMPOSITION_LAYER_QUAD };
    const XrCompositionLayerBaseHeader* Layers[3];
    XrFrameEndInfo ei = { XR_TYPE_FRAME_END_INFO };
    if (bScene)
    {
        for (int i = 0; i < 2; i++)
        {
            pv[i] = { XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW };
            pv[i].pose = s_Eyes[i].pose;
            pv[i].fov = s_Eyes[i].fov;
            pv[i].subImage.swapchain = s_Chain[i].h;
            pv[i].subImage.imageRect.extent = { s_Chain[i].w, s_Chain[i].h_ };
        }
        proj.space = s_Local;
        proj.viewCount = 2;
        proj.views = pv;
        Layers[ei.layerCount++] = (const XrCompositionLayerBaseHeader*)&proj;
    }
    // (the panel has all that this shows in play, and would be behind it)
    if (s_Chain[2].bDrawn && !s_bLasting && !(bOver && s_Panel.bSet && s_Panel.fGrown > 0.3f))
    {
        quad.subImage.swapchain = s_Chain[2].h;
        quad.subImage.imageRect.extent = { s_Chain[2].w, s_Chain[2].h_ };
        quad.pose.orientation.w = 1;
        float fAspect = (float)s_Chain[2].h_ / s_Chain[2].w, fWide = s_fScreenWide;
        if (bOver)
        {
            // over the view, far enough for the eyes to have it and what is aimed at together
            float fFar = 5;
            fWide = fFar * 0.95f;
            quad.space = s_View;
            quad.pose.position = { 0, 0, -fFar };
            quad.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        }
        else
        {
            PlaceScreen(!s_bWasFixed);
            if (bScene && s_Ask.nMenu == 1)
                quad.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
            int n = s_Chain[2].h_ * 4 / 3;
            if (bScene && s_Ask.nMenu == 2 && n < s_Chain[2].w)
            {
                // a menu's page is 4:3: not the black beside it
                quad.subImage.imageRect.offset.x = (s_Chain[2].w - n) / 2;
                quad.subImage.imageRect.extent.width = n;
            }
            quad.space = s_Local;
            quad.pose.position = { s_Screen.x, s_Screen.y, -s_Screen.z };
            quad.pose.orientation = { 0, -sinf(s_Screen.fYaw / 2), 0, cosf(s_Screen.fYaw / 2) };
        }
        quad.size = { fWide * quad.subImage.imageRect.extent.width / s_Chain[2].w, fWide * fAspect };
        Layers[ei.layerCount++] = (const XrCompositionLayerBaseHeader*)&quad;
    }
    if (!bOver && !s_bLasting && s_Panel.bSet && s_Panel.fGrown > 0 && s_Chain[3].bDrawn)
    {
        float g = s_Panel.fGrown * (2 - s_Panel.fGrown), fH = s_Panel.fSize * WATCH_H / WATCH_W;
        panel.subImage.swapchain = s_Chain[3].h;
        panel.subImage.imageRect.extent = { WATCH_W, WATCH_H };
        panel.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        panel.space = s_Local;
        panel.pose.position = { s_Panel.C[0] - s_Panel.U[0] * fH / 2 * (1 - g), s_Panel.C[1] - s_Panel.U[1] * fH / 2 * (1 - g),
                                -(s_Panel.C[2] - s_Panel.U[2] * fH / 2 * (1 - g)) };
        // turned about the room's up, then tilted: its normal goes to the head
        float fYaw = atan2f(s_Panel.N[0], -s_Panel.N[2]), fTilt = -asinf(std::min(1.0f, std::max(-1.0f, s_Panel.N[1])));
        float cy = cosf(fYaw / 2), sy = sinf(fYaw / 2), cx = cosf(fTilt / 2), sx = sinf(fTilt / 2);
        panel.pose.orientation = { cy * sx, sy * cx, -sy * sx, cy * cx };
        panel.size = { s_Panel.fSize * g, fH * g };
        Layers[ei.layerCount++] = (const XrCompositionLayerBaseHeader*)&panel;
    }
    ei.displayTime = s_nTime;
    ei.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    ei.layers = Layers;
    if (!s_bRender)
        ei.layerCount = 0;
    Ok(EndFrame_(s_Session, &ei), "xrEndFrame");
    if (!s_bLasting)
        s_bWasFixed = !bOver;
    if (bScene)
        s_fFade = s_fNextFade, s_fNextFade = 0;
    else
        s_fFade = s_fNextFade = 0;
}

// ---- what the game asks -----------------------------------------------------------------------------------

// Whether a headset's software is there, and its json, for the launcher
bool vr_Runtime(std::string* pPath)
{
#ifdef NOLF_QUEST
    return false;
#else
    char b[1024] = "";
    if (const char* p = getenv("XR_RUNTIME_JSON"))
        snprintf(b, sizeof(b), "%s", p);
#ifdef _WIN32
    else if (!win_ActiveRuntime(b, sizeof(b)))
        b[0] = 0;
#endif
    *pPath = b;
    return b[0] && access(b, R_OK) == 0;
#endif
}
extern "C" int plat_VROn() { return s_bWanted && s_Session; }

// Where the head is: x, y, z in metres, how it is turned (yaw, pitch; right
// and down positive), and the right stick; how often it was centred anew.
// 0: not known.
extern "C" int plat_VRHead(float* p, int* pRecentred)
{
    if (!vr_Running() || !s_bHead)
        return 0;
    float m[9];
    p[0] = s_Head.position.x;
    p[1] = s_Head.position.y;
    p[2] = -s_Head.position.z;
    Rotation(s_Head.orientation, m);
    YawPitch(m, &p[3], &p[4]);
    p[5] = s_In.x[1];
    p[6] = s_In.y[1];
    *pRecentred = s_nRecentred;
    return 1;
}

// Whether she is to kick: once for each time it was pressed
extern "C" int plat_VRKick()
{
    bool b = s_bKick;
    s_bKick = false;
    return b;
}

// The next scene is the player's own view: the camera is at p[0..2] when the
// head is at p[3..5] of the room, which is turned by p[6]; p[7] units a metre.
// p[8]: what is flat lies over the view (0), or stands in the room and is seen
// through (1), or not (2).
extern "C" void plat_VRScene(const float* p)
{
    s_Ask.bAsked = true;
    memcpy(s_Ask.At, p, 12);
    memcpy(s_Ask.From, p + 3, 12);
    s_Ask.fYaw = p[6];
    s_Ask.fScale = p[7];
    s_Ask.nMenu = (int)p[8];
}
// How dark it is, 0 to 1, for this frame; and whether there is something around a flat picture
extern "C" void plat_VRFade(float f) { s_fNextFade = f; }
extern "C" void plat_VRRoom(int b) { s_bRoom = b != 0; }

// M-P8-02: the hands, in the head's room (vrgun.h). 0: not in a headset
extern "C" int plat_VRHands(void* pOut)
{
    VRHands* p = (VRHands*)pOut;
    memset(p, 0, sizeof(*p));
    if (!vr_Running())
        return 0;
    for (int i = 0; i < 2; i++)
    {
        const Hand& h = s_Hands[i];
        auto& o = p->h[i];
        o.bKnown = h.bAim && h.bGrip;
        if (!o.bKnown)
            continue;
        o.Pos[0] = h.GripPose.position.x;
        o.Pos[1] = h.GripPose.position.y;
        o.Pos[2] = -h.GripPose.position.z;
        Rotation(h.AimPose.orientation, o.Aim);
        Rotation(h.GripPose.orientation, o.Grip);
        o.fTrigger = s_In.fTrigger[i];
        o.fGrip = s_In.fGrip[i];
    }
    p->bLeftUpper = s_bLeftUpper;
    return 1;
}
// The weapon as it is held (VRGun), for the scene that comes; and whether the
// left grip is for it, not a button
extern "C" void plat_VRGun(const void* p, int bLeftGrip)
{
    s_Gun = *(const VRGun*)p;
    s_nMain = s_Gun.bOn && s_Gun.bMirror ? 0 : 1;
    s_bLetGo = s_Gun.bOn && s_Gun.bEmpty;
    LeftGunSaid(s_Gun.bLeftGun);
    if (bLeftGrip >= 0)
        s_nHolds = bLeftGrip;
}
// What a hand feels: 0 the left, 1 the right; 0..1000
extern "C" void plat_VRBuzz(int nHand, int nHow, int nMs)
{
    if (!vr_Running() || !s_Buzz || nHow <= 0 || nMs <= 0 || s_eState != XR_SESSION_STATE_FOCUSED)
        return;
    XrHapticActionInfo ai = { XR_TYPE_HAPTIC_ACTION_INFO, NULL, s_Buzz, s_Side[nHand & 1] };
    XrHapticVibration v = { XR_TYPE_HAPTIC_VIBRATION };
    v.duration = (XrDuration)nMs * 1000000;
    v.frequency = XR_FREQUENCY_UNSPECIFIED;
    v.amplitude = std::min(nHow, 1000) / 1000.0f;
    ApplyHapticFeedback_(s_Session, &ai, (const XrHapticBaseHeader*)&v);
}
// The pads' motors: the hand with the weapon feels it, both what is strong,
// or while both hold it
void vr_Rumble(int nHeavy, int nLight, int nMs)
{
    int n = std::max(nHeavy, nLight * 2 / 3);
    const int nMain = s_nMain;
    plat_VRBuzz(nMain, n, nMs);
    if (s_nHolds || nMs >= 150)
        plat_VRBuzz(1 - nMain, n * 2 / 3, nMs);
}
bool vr_Gun(void* p)
{
    if (!s_bScene || !s_Gun.bOn)
        return false;
    *(VRGun*)p = s_Gun;
    return true;
}

// From the pads' side: a menu shows
void vr_Menu() { Point(); }

#else

void vr_Want(bool) {}
bool vr_Wanted() { return false; }
bool vr_Running() { return false; }
const char* vr_Probe() { return NULL; }
bool vr_Start(int, int) { return false; }
int vr_Mips(int) { return 1; }
void vr_Stop() {}
void vr_Leave() {}
void vr_EyeSize(int*, int*) {}
bool vr_NewEyes() { return false; }
extern "C" void plat_VRQuality(int) {}
extern "C" void plat_VRMenuSize(int) {}
void vr_BeginFrame() {}
void vr_EndFrame() {}
unsigned vr_Acquire(int) { return 0; }
void vr_Release(int) {}
bool vr_TakeScene(float*) { return false; }
float vr_Fade() { return 0; }
bool vr_ReadPad(VRPad*, bool) { return false; }
void vr_Menu() {}
void vr_Tip(const float*) {}
bool vr_Panel(float*) { return false; }
bool vr_PanelFlat() { return false; }
bool vr_PanelCursor(float*, float*, bool*) { return false; }
extern "C" void plat_VRWatch(int, float) {}
bool vr_Runtime(std::string*) { return false; }
extern "C" int plat_VROn() { return 0; }
extern "C" int plat_VRHead(float*, int*) { return 0; }
extern "C" int plat_VRKick() { return 0; }
extern "C" void plat_VROutside(int) {}
extern "C" void plat_VRScene(const float*) {}
extern "C" void plat_VRFade(float) {}
extern "C" void plat_VRRoom(int) {}
bool vr_Room(float*) { return false; }
extern "C" int plat_VRHands(void*) { return 0; }
extern "C" void plat_VRGun(const void*, int) {}
extern "C" void plat_VRBuzz(int, int, int) {}
void vr_Rumble(int, int, int) {}
bool vr_Gun(void*) { return false; }

#endif
