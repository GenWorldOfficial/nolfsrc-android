/* nolfcrt_win.h -- nolfcrt.h's first lines in the Windows build of the platform
 * layer: the system's own headers, then other names for what native/plat
 * defines that Windows and its C library have too (made with a list of
 * nolfwin.h's functions), and the little of POSIX that is not here.
 */
#ifndef NOLFCRT_WIN_H
#define NOLFCRT_WIN_H

#define __USE_MINGW_ANSI_STDIO 1
#define _POSIX_THREAD_SAFE_FUNCTIONS 1
#include <ctype.h>
#include <direct.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <limits.h>
#include <malloc.h>
#include <math.h>
#include <process.h>
#include <pthread.h>
#include <sched.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#ifdef __cplusplus
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#endif

#undef strupr
#define strupr nolf_win_strupr
#undef strlwr
#define strlwr nolf_win_strlwr
#undef _strupr
#define _strupr nolf_win__strupr
#undef _strlwr
#define _strlwr nolf_win__strlwr
#undef itoa
#define itoa nolf_win_itoa
#undef _itoa
#define _itoa nolf_win__itoa
#undef ltoa
#define ltoa nolf_win_ltoa
#undef _ltoa
#define _ltoa nolf_win__ltoa
#undef ultoa
#define ultoa nolf_win_ultoa
#undef _ultoa
#define _ultoa nolf_win__ultoa
#undef _splitpath
#define _splitpath nolf_win__splitpath
#undef _makepath
#define _makepath nolf_win__makepath
#undef _fullpath
#define _fullpath nolf_win__fullpath
#undef _mkdir
#define _mkdir nolf_win__mkdir
#undef _filelength
#define _filelength nolf_win__filelength
#undef filelength
#define filelength nolf_win_filelength
#undef _findfirst
#define _findfirst nolf_win__findfirst
#undef _findnext
#define _findnext nolf_win__findnext
#undef _findclose
#define _findclose nolf_win__findclose
#undef _finddata_t
#define _finddata_t nolf_win__finddata_t
#undef _beginthread
#define _beginthread nolf_win__beginthread
#undef _endthread
#define _endthread nolf_win__endthread
#undef _set_new_handler
#define _set_new_handler nolf_win__set_new_handler
#undef _PNH
#define _PNH nolf_win__PNH
#undef AdjustWindowRect
#define AdjustWindowRect nolf_win_AdjustWindowRect
#undef BeginPaint
#define BeginPaint nolf_win_BeginPaint
#undef BitBlt
#define BitBlt nolf_win_BitBlt
#undef CallWindowProc
#define CallWindowProc nolf_win_CallWindowProc
#undef ChangeDisplaySettings
#define ChangeDisplaySettings nolf_win_ChangeDisplaySettings
#undef ClientToScreen
#define ClientToScreen nolf_win_ClientToScreen
#undef ClipCursor
#define ClipCursor nolf_win_ClipCursor
#undef CloseHandle
#define CloseHandle nolf_win_CloseHandle
#undef CoCreateInstance
#define CoCreateInstance nolf_win_CoCreateInstance
#undef CoInitialize
#define CoInitialize nolf_win_CoInitialize
#undef CoInitializeEx
#define CoInitializeEx nolf_win_CoInitializeEx
#undef CoTaskMemAlloc
#define CoTaskMemAlloc nolf_win_CoTaskMemAlloc
#undef CoTaskMemFree
#define CoTaskMemFree nolf_win_CoTaskMemFree
#undef CoUninitialize
#define CoUninitialize nolf_win_CoUninitialize
#undef CopyFile
#define CopyFile nolf_win_CopyFile
#undef CreateCompatibleDC
#define CreateCompatibleDC nolf_win_CreateCompatibleDC
#undef CreateCursor
#define CreateCursor nolf_win_CreateCursor
#undef CreateDIBSection
#define CreateDIBSection nolf_win_CreateDIBSection
#undef CreateDirectory
#define CreateDirectory nolf_win_CreateDirectory
#undef CreateEvent
#define CreateEvent nolf_win_CreateEvent
#undef CreateEventA
#define CreateEventA nolf_win_CreateEventA
#undef CreateFileA
#define CreateFileA nolf_win_CreateFileA
#undef CreateFont
#define CreateFont nolf_win_CreateFont
#undef CreatePen
#define CreatePen nolf_win_CreatePen
#undef CreateSolidBrush
#define CreateSolidBrush nolf_win_CreateSolidBrush
#undef CreateThread
#define CreateThread nolf_win_CreateThread
#undef CreateWindowEx
#define CreateWindowEx nolf_win_CreateWindowEx
#undef DebugBreak
#define DebugBreak nolf_win_DebugBreak
#undef DefWindowProc
#define DefWindowProc nolf_win_DefWindowProc
#undef DeleteCriticalSection
#define DeleteCriticalSection nolf_win_DeleteCriticalSection
#undef DeleteDC
#define DeleteDC nolf_win_DeleteDC
#undef DeleteFile
#define DeleteFile nolf_win_DeleteFile
#undef DeleteObject
#define DeleteObject nolf_win_DeleteObject
#undef DestroyCursor
#define DestroyCursor nolf_win_DestroyCursor
#undef DestroyWindow
#define DestroyWindow nolf_win_DestroyWindow
#undef DirectInputCreateA
#define DirectInputCreateA nolf_win_DirectInputCreateA
#undef DispatchMessage
#define DispatchMessage nolf_win_DispatchMessage
#undef DrawText
#define DrawText nolf_win_DrawText
#undef EndPaint
#define EndPaint nolf_win_EndPaint
#undef EnterCriticalSection
#define EnterCriticalSection nolf_win_EnterCriticalSection
#undef EnumDisplaySettings
#define EnumDisplaySettings nolf_win_EnumDisplaySettings
#undef ExtTextOut
#define ExtTextOut nolf_win_ExtTextOut
#undef FillRect
#define FillRect nolf_win_FillRect
#undef FindResource
#define FindResource nolf_win_FindResource
#undef FindWindow
#define FindWindow nolf_win_FindWindow
#undef FormatMessage
#define FormatMessage nolf_win_FormatMessage
#undef FreeLibrary
#define FreeLibrary nolf_win_FreeLibrary
#undef GdiFlush
#define GdiFlush nolf_win_GdiFlush
#undef GetAsyncKeyState
#define GetAsyncKeyState nolf_win_GetAsyncKeyState
#undef GetCharABCWidths
#define GetCharABCWidths nolf_win_GetCharABCWidths
#undef GetCharWidth32
#define GetCharWidth32 nolf_win_GetCharWidth32
#undef GetClassLong
#define GetClassLong nolf_win_GetClassLong
#undef GetClientRect
#define GetClientRect nolf_win_GetClientRect
#undef GetComputerName
#define GetComputerName nolf_win_GetComputerName
#undef GetCurrentDirectory
#define GetCurrentDirectory nolf_win_GetCurrentDirectory
#undef GetCurrentProcess
#define GetCurrentProcess nolf_win_GetCurrentProcess
#undef GetCurrentProcessId
#define GetCurrentProcessId nolf_win_GetCurrentProcessId
#undef GetCurrentThread
#define GetCurrentThread nolf_win_GetCurrentThread
#undef GetCurrentThreadId
#define GetCurrentThreadId nolf_win_GetCurrentThreadId
#undef GetCursorPos
#define GetCursorPos nolf_win_GetCursorPos
#undef GetDC
#define GetDC nolf_win_GetDC
#undef GetDesktopWindow
#define GetDesktopWindow nolf_win_GetDesktopWindow
#undef GetDeviceCaps
#define GetDeviceCaps nolf_win_GetDeviceCaps
#undef GetDriveType
#define GetDriveType nolf_win_GetDriveType
#undef GetEnvironmentVariable
#define GetEnvironmentVariable nolf_win_GetEnvironmentVariable
#undef GetExitCodeThread
#define GetExitCodeThread nolf_win_GetExitCodeThread
#undef GetFileAttributes
#define GetFileAttributes nolf_win_GetFileAttributes
#undef GetFileSize
#define GetFileSize nolf_win_GetFileSize
#undef GetFocus
#define GetFocus nolf_win_GetFocus
#undef GetForegroundWindow
#define GetForegroundWindow nolf_win_GetForegroundWindow
#undef GetKeyState
#define GetKeyState nolf_win_GetKeyState
#undef GetKeyboardLayout
#define GetKeyboardLayout nolf_win_GetKeyboardLayout
#undef GetKeyboardState
#define GetKeyboardState nolf_win_GetKeyboardState
#undef GetLastError
#define GetLastError nolf_win_GetLastError
#undef GetLocalTime
#define GetLocalTime nolf_win_GetLocalTime
#undef GetMessage
#define GetMessage nolf_win_GetMessage
#undef GetModuleFileName
#define GetModuleFileName nolf_win_GetModuleFileName
#undef GetModuleHandle
#define GetModuleHandle nolf_win_GetModuleHandle
#undef GetParent
#define GetParent nolf_win_GetParent
#undef GetPrivateProfileInt
#define GetPrivateProfileInt nolf_win_GetPrivateProfileInt
#undef GetPrivateProfileString
#define GetPrivateProfileString nolf_win_GetPrivateProfileString
#undef GetProcAddress
#define GetProcAddress nolf_win_GetProcAddress
#undef GetProcessHeap
#define GetProcessHeap nolf_win_GetProcessHeap
#undef GetStockObject
#define GetStockObject nolf_win_GetStockObject
#undef GetSystemDirectory
#define GetSystemDirectory nolf_win_GetSystemDirectory
#undef GetSystemMetrics
#define GetSystemMetrics nolf_win_GetSystemMetrics
#undef GetSystemTime
#define GetSystemTime nolf_win_GetSystemTime
#undef GetTempFileName
#define GetTempFileName nolf_win_GetTempFileName
#undef GetTempPath
#define GetTempPath nolf_win_GetTempPath
#undef GetTextCharacterExtra
#define GetTextCharacterExtra nolf_win_GetTextCharacterExtra
#undef GetTextExtentPoint32
#define GetTextExtentPoint32 nolf_win_GetTextExtentPoint32
#undef GetTextMetrics
#define GetTextMetrics nolf_win_GetTextMetrics
#undef GetTickCount
#define GetTickCount nolf_win_GetTickCount
#undef GetUserName
#define GetUserName nolf_win_GetUserName
#undef GetVersionExA
#define GetVersionExA nolf_win_GetVersionExA
#undef GetWindowLong
#define GetWindowLong nolf_win_GetWindowLong
#undef GetWindowLongPtr
#define GetWindowLongPtr nolf_win_GetWindowLongPtr
#undef GetWindowRect
#define GetWindowRect nolf_win_GetWindowRect
#undef GetWindowText
#define GetWindowText nolf_win_GetWindowText
#undef GetWindowsDirectory
#define GetWindowsDirectory nolf_win_GetWindowsDirectory
#undef GlobalAlloc
#define GlobalAlloc nolf_win_GlobalAlloc
#undef GlobalFree
#define GlobalFree nolf_win_GlobalFree
#undef GlobalLock
#define GlobalLock nolf_win_GlobalLock
#undef GlobalUnlock
#define GlobalUnlock nolf_win_GlobalUnlock
#undef HeapCompact
#define HeapCompact nolf_win_HeapCompact
#undef InitializeCriticalSection
#define InitializeCriticalSection nolf_win_InitializeCriticalSection
#undef InterlockedDecrement
#define InterlockedDecrement nolf_win_InterlockedDecrement
#undef InterlockedExchange
#define InterlockedExchange nolf_win_InterlockedExchange
#undef InterlockedIncrement
#define InterlockedIncrement nolf_win_InterlockedIncrement
#undef IntersectRect
#define IntersectRect nolf_win_IntersectRect
#undef InvalidateRect
#define InvalidateRect nolf_win_InvalidateRect
#undef IsBadReadPtr
#define IsBadReadPtr nolf_win_IsBadReadPtr
#undef IsIconic
#define IsIconic nolf_win_IsIconic
#undef IsWindow
#define IsWindow nolf_win_IsWindow
#undef IsWindowVisible
#define IsWindowVisible nolf_win_IsWindowVisible
#undef Java_org_nolf_game_NolfActivity_nativeGyro
#define Java_org_nolf_game_NolfActivity_nativeGyro nolf_win_Java_org_nolf_game_NolfActivity_nativeGyro
#undef Java_org_nolf_game_NolfActivity_nativeKey
#define Java_org_nolf_game_NolfActivity_nativeKey nolf_win_Java_org_nolf_game_NolfActivity_nativeKey
#undef Java_org_nolf_game_NolfActivity_nativeLog
#define Java_org_nolf_game_NolfActivity_nativeLog nolf_win_Java_org_nolf_game_NolfActivity_nativeLog
#undef Java_org_nolf_game_NolfActivity_nativePanel
#define Java_org_nolf_game_NolfActivity_nativePanel nolf_win_Java_org_nolf_game_NolfActivity_nativePanel
#undef Java_org_nolf_game_NolfActivity_nativePanelTouch
#define Java_org_nolf_game_NolfActivity_nativePanelTouch nolf_win_Java_org_nolf_game_NolfActivity_nativePanelTouch
#undef Java_org_nolf_game_NolfActivity_nativeSticks
#define Java_org_nolf_game_NolfActivity_nativeSticks nolf_win_Java_org_nolf_game_NolfActivity_nativeSticks
#undef LeaveCriticalSection
#define LeaveCriticalSection nolf_win_LeaveCriticalSection
#undef LoadCursor
#define LoadCursor nolf_win_LoadCursor
#undef LoadIcon
#define LoadIcon nolf_win_LoadIcon
#undef LoadImage
#define LoadImage nolf_win_LoadImage
#undef LoadLibrary
#define LoadLibrary nolf_win_LoadLibrary
#undef LoadLibraryA
#define LoadLibraryA nolf_win_LoadLibraryA
#undef LoadResource
#define LoadResource nolf_win_LoadResource
#undef LoadString
#define LoadString nolf_win_LoadString
#undef LocalAlloc
#define LocalAlloc nolf_win_LocalAlloc
#undef LocalFree
#define LocalFree nolf_win_LocalFree
#undef LockResource
#define LockResource nolf_win_LockResource
#undef MapVirtualKey
#define MapVirtualKey nolf_win_MapVirtualKey
#undef MapVirtualKeyEx
#define MapVirtualKeyEx nolf_win_MapVirtualKeyEx
#undef MapWindowPoints
#define MapWindowPoints nolf_win_MapWindowPoints
#undef MessageBox
#define MessageBox nolf_win_MessageBox
#undef MessageBoxA
#define MessageBoxA nolf_win_MessageBoxA
#undef MoveFile
#define MoveFile nolf_win_MoveFile
#undef MoveWindow
#define MoveWindow nolf_win_MoveWindow
#undef MulDiv
#define MulDiv nolf_win_MulDiv
#undef MultiByteToWideChar
#define MultiByteToWideChar nolf_win_MultiByteToWideChar
#undef OffsetRect
#define OffsetRect nolf_win_OffsetRect
#undef OpenFile
#define OpenFile nolf_win_OpenFile
#undef OutputDebugString
#define OutputDebugString nolf_win_OutputDebugString
#undef OutputDebugStringA
#define OutputDebugStringA nolf_win_OutputDebugStringA
#undef PatBlt
#define PatBlt nolf_win_PatBlt
#undef PeekMessage
#define PeekMessage nolf_win_PeekMessage
#undef PostMessage
#define PostMessage nolf_win_PostMessage
#undef PostQuitMessage
#define PostQuitMessage nolf_win_PostQuitMessage
#undef PtInRect
#define PtInRect nolf_win_PtInRect
#undef PulseEvent
#define PulseEvent nolf_win_PulseEvent
#undef QueryPerformanceCounter
#define QueryPerformanceCounter nolf_win_QueryPerformanceCounter
#undef QueryPerformanceFrequency
#define QueryPerformanceFrequency nolf_win_QueryPerformanceFrequency
#undef ReadFile
#define ReadFile nolf_win_ReadFile
#undef Rectangle
#define Rectangle nolf_win_Rectangle
#undef RegCloseKey
#define RegCloseKey nolf_win_RegCloseKey
#undef RegCreateKey
#define RegCreateKey nolf_win_RegCreateKey
#undef RegCreateKeyEx
#define RegCreateKeyEx nolf_win_RegCreateKeyEx
#undef RegDeleteKey
#define RegDeleteKey nolf_win_RegDeleteKey
#undef RegDeleteValue
#define RegDeleteValue nolf_win_RegDeleteValue
#undef RegEnumKeyEx
#define RegEnumKeyEx nolf_win_RegEnumKeyEx
#undef RegEnumValue
#define RegEnumValue nolf_win_RegEnumValue
#undef RegOpenKey
#define RegOpenKey nolf_win_RegOpenKey
#undef RegOpenKeyEx
#define RegOpenKeyEx nolf_win_RegOpenKeyEx
#undef RegQueryValueEx
#define RegQueryValueEx nolf_win_RegQueryValueEx
#undef RegSetValueEx
#define RegSetValueEx nolf_win_RegSetValueEx
#undef RegisterClass
#define RegisterClass nolf_win_RegisterClass
#undef ReleaseCapture
#define ReleaseCapture nolf_win_ReleaseCapture
#undef ReleaseDC
#define ReleaseDC nolf_win_ReleaseDC
#undef RemoveDirectory
#define RemoveDirectory nolf_win_RemoveDirectory
#undef ResetEvent
#define ResetEvent nolf_win_ResetEvent
#undef ResumeThread
#define ResumeThread nolf_win_ResumeThread
#undef ScreenToClient
#define ScreenToClient nolf_win_ScreenToClient
#undef SelectObject
#define SelectObject nolf_win_SelectObject
#undef SendMessage
#define SendMessage nolf_win_SendMessage
#undef SetBkColor
#define SetBkColor nolf_win_SetBkColor
#undef SetBkMode
#define SetBkMode nolf_win_SetBkMode
#undef SetCapture
#define SetCapture nolf_win_SetCapture
#undef SetClassLong
#define SetClassLong nolf_win_SetClassLong
#undef SetCurrentDirectory
#define SetCurrentDirectory nolf_win_SetCurrentDirectory
#undef SetCursor
#define SetCursor nolf_win_SetCursor
#undef SetCursorPos
#define SetCursorPos nolf_win_SetCursorPos
#undef SetEnvironmentVariable
#define SetEnvironmentVariable nolf_win_SetEnvironmentVariable
#undef SetErrorMode
#define SetErrorMode nolf_win_SetErrorMode
#undef SetEvent
#define SetEvent nolf_win_SetEvent
#undef SetFilePointer
#define SetFilePointer nolf_win_SetFilePointer
#undef SetFocus
#define SetFocus nolf_win_SetFocus
#undef SetForegroundWindow
#define SetForegroundWindow nolf_win_SetForegroundWindow
#undef SetLastError
#define SetLastError nolf_win_SetLastError
#undef SetPriorityClass
#define SetPriorityClass nolf_win_SetPriorityClass
#undef SetRect
#define SetRect nolf_win_SetRect
#undef SetRectEmpty
#define SetRectEmpty nolf_win_SetRectEmpty
#undef SetTextCharacterExtra
#define SetTextCharacterExtra nolf_win_SetTextCharacterExtra
#undef SetTextColor
#define SetTextColor nolf_win_SetTextColor
#undef SetThreadPriority
#define SetThreadPriority nolf_win_SetThreadPriority
#undef SetWindowLong
#define SetWindowLong nolf_win_SetWindowLong
#undef SetWindowLongPtr
#define SetWindowLongPtr nolf_win_SetWindowLongPtr
#undef SetWindowPos
#define SetWindowPos nolf_win_SetWindowPos
#undef SetWindowText
#define SetWindowText nolf_win_SetWindowText
#undef ShowCursor
#define ShowCursor nolf_win_ShowCursor
#undef ShowWindow
#define ShowWindow nolf_win_ShowWindow
#undef SizeofResource
#define SizeofResource nolf_win_SizeofResource
#undef Sleep
#define Sleep nolf_win_Sleep
#undef SuspendThread
#define SuspendThread nolf_win_SuspendThread
#undef SystemParametersInfo
#define SystemParametersInfo nolf_win_SystemParametersInfo
#undef TerminateThread
#define TerminateThread nolf_win_TerminateThread
#undef TextOut
#define TextOut nolf_win_TextOut
#undef ToAscii
#define ToAscii nolf_win_ToAscii
#undef TranslateMessage
#define TranslateMessage nolf_win_TranslateMessage
#undef UnregisterClass
#define UnregisterClass nolf_win_UnregisterClass
#undef UpdateWindow
#define UpdateWindow nolf_win_UpdateWindow
#undef WaitForMultipleObjects
#define WaitForMultipleObjects nolf_win_WaitForMultipleObjects
#undef WaitForSingleObject
#define WaitForSingleObject nolf_win_WaitForSingleObject
#undef WriteFile
#define WriteFile nolf_win_WriteFile
#undef WritePrivateProfileString
#define WritePrivateProfileString nolf_win_WritePrivateProfileString
#undef timeBeginPeriod
#define timeBeginPeriod nolf_win_timeBeginPeriod
#undef timeEndPeriod
#define timeEndPeriod nolf_win_timeEndPeriod
#undef timeGetTime
#define timeGetTime nolf_win_timeGetTime
#define GUID_NULL nolf_win_GUID_NULL
#define IID_IUnknown nolf_win_IID_IUnknown
#define IID_IStream nolf_win_IID_IStream
#define IID_IPersistStream nolf_win_IID_IPersistStream
#define GUID_XAxis nolf_win_GUID_XAxis
#define GUID_YAxis nolf_win_GUID_YAxis
#define GUID_ZAxis nolf_win_GUID_ZAxis
#define GUID_RxAxis nolf_win_GUID_RxAxis
#define GUID_RyAxis nolf_win_GUID_RyAxis
#define GUID_RzAxis nolf_win_GUID_RzAxis
#define GUID_Slider nolf_win_GUID_Slider
#define GUID_Button nolf_win_GUID_Button
#define GUID_Key nolf_win_GUID_Key
#define GUID_POV nolf_win_GUID_POV
#define GUID_Unknown nolf_win_GUID_Unknown
#define GUID_SysMouse nolf_win_GUID_SysMouse
#define GUID_SysKeyboard nolf_win_GUID_SysKeyboard
#define GUID_Joystick nolf_win_GUID_Joystick
#define IID_IDirectInputA nolf_win_IID_IDirectInputA
#define IID_IDirectInputDeviceA nolf_win_IID_IDirectInputDeviceA
#define IID_IDirectInputDevice2A nolf_win_IID_IDirectInputDevice2A

#undef mkdir
#define mkdir(p, m)     mkdir(p)
#ifndef O_CLOEXEC
#define O_CLOEXEC       0
#endif
static inline int setenv(const char* n, const char* v, int bReplace) { return !bReplace && getenv(n) ? 0 : _putenv_s(n, v); }
static inline int unsetenv(const char* n) { return _putenv_s(n, ""); }
static inline int pause(void) { usleep(1000000); return -1; }
static inline int sched_getcpu(void) { return 0; }

/* names with * and ?, in any case */
#define FNM_CASEFOLD    1
static inline int fnmatch(const char* p, const char* s, int nFlags)
{
    for (; *p; p++, s++)
    {
        if (*p == '*')
        {
            for (;; s++)
            {
                if (!fnmatch(p + 1, s, nFlags))
                    return 0;
                if (!*s)
                    return 1;
            }
        }
        if (!*s || (*p != '?' && tolower((unsigned char)*p) != tolower((unsigned char)*s)))
            return 1;
    }
    return *s != 0;
}

#endif
