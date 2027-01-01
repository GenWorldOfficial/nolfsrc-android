; nolf.nsi -- the installer for Windows: the program and a copy of the player's
; own game files into one folder of the user's. No administrator needed.
;   makensis -DPROGRAM=<out/windows/nolf> -DOUT=<NOLF-Windows-Setup.exe> -DVERSION=1.0.0 nolf.nsi
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"

Name "No One Lives Forever (unofficial)"
OutFile "${OUT}"
RequestExecutionLevel user
InstallDir "$LOCALAPPDATA\Games\NOLF"
InstallDirRegKey HKCU "Software\nolfsrc-android" "Dir"
SetCompressor /SOLID lzma
BrandingText "Not made by or supported by Monolith Productions"
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "No One Lives Forever (unofficial)"
VIAddVersionKey "FileDescription" "Unofficial installer. Not made by or supported by Monolith Productions."
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "All rights to the game reserved to their holders"

Var Game
Var Update   ; M-P1-43: /S /UPDATE [/START] /D=<where>: only the program, for one that is there
Var Start
!define UN "Software\Microsoft\Windows\CurrentVersion\Uninstall\nolfsrc-android"

!define MUI_ICON "..\..\native\windows\nolf.ico"
!define MUI_UNICON "..\..\native\windows\nolf.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "side.bmp"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "No One Lives Forever"
!define MUI_WELCOMEPAGE_TEXT "This installs an unofficial 64-bit Windows version of the game.$\r$\n$\r$\nThis add-on is not made by or supported by Monolith Productions, or any of its affiliates and subsidiaries.$\r$\n$\r$\nYou need your own installed copy of The Operative: No One Lives Forever, Game of the Year Edition. Its files are copied, about 1.1 GB. Your copy is not changed."
!insertmacro MUI_PAGE_WELCOME
!define MUI_PAGE_HEADER_TEXT "Rights and notices"
!define MUI_PAGE_HEADER_SUBTEXT "All rights to the game are reserved to their holders."
!define MUI_LICENSEPAGE_TEXT_TOP " "
!define MUI_LICENSEPAGE_TEXT_BOTTOM "Press I Agree to go on."
!insertmacro MUI_PAGE_LICENSE "..\NOTICE.txt"

!define MUI_PAGE_HEADER_TEXT "Your copy of the game"
!define MUI_PAGE_HEADER_SUBTEXT "Where is No One Lives Forever installed?"
!define MUI_DIRECTORYPAGE_TEXT_TOP "Choose the folder of your own copy of the game: the one with NOLF.REZ in it. It is only read."
!define MUI_DIRECTORYPAGE_TEXT_DESTINATION "Your game folder"
!define MUI_DIRECTORYPAGE_VARIABLE $Game
!define MUI_DIRECTORYPAGE_VERIFYONLEAVE
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE LeaveGame
!insertmacro MUI_PAGE_DIRECTORY

!define MUI_PAGE_HEADER_TEXT "Where to install"
!define MUI_PAGE_HEADER_SUBTEXT "A new folder of its own."
!define MUI_DIRECTORYPAGE_TEXT_TOP "The new version goes here, with a copy of the game's files. Do not choose your game folder."
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE LeaveDir
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\nolf.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Play now"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function .onInit
  ReadRegStr $Game HKCU "Software\nolfsrc-android" "Game"
  ; silent: setup.exe /S /GAME=<folder> /D=<where>
  ${GetParameters} $0
  ClearErrors
  ${GetOptions} $0 "/GAME=" $1
  ${IfNot} ${Errors}
    StrCpy $Game $1
  ${EndIf}
  ${If} $Game == ""
    StrCpy $Game "C:\Program Files (x86)\Fox\No One Lives Forever"
  ${EndIf}
  ClearErrors
  ${GetOptions} $0 "/UPDATE" $1
  ${IfNot} ${Errors}
    StrCpy $Update 1
  ${EndIf}
  ClearErrors
  ${GetOptions} $0 "/START" $1
  ${IfNot} ${Errors}
    StrCpy $Start 1
  ${EndIf}
FunctionEnd

; the program's own files, all of them unpacked before the first is changed
!macro Swap NAME
  ${If} $0 == ""
    Delete "$INSTDIR\${NAME}.old"
    ClearErrors
    Rename "$INSTDIR\${NAME}" "$INSTDIR\${NAME}.old"
    ClearErrors
    Rename "$INSTDIR\update\new\${NAME}" "$INSTDIR\${NAME}"
    ${If} ${Errors}
      StrCpy $0 1
    ${EndIf}
  ${EndIf}
!macroend
!macro Back NAME
  ${If} ${FileExists} "$INSTDIR\${NAME}.old"
    Delete "$INSTDIR\${NAME}"
    Rename "$INSTDIR\${NAME}.old" "$INSTDIR\${NAME}"
  ${EndIf}
!macroend
!macro All DO
  !insertmacro ${DO} "nolf.exe"
  !insertmacro ${DO} "libnolf_engine.so"
  !insertmacro ${DO} "libnolf_cshell.so"
  !insertmacro ${DO} "libnolf_object.so"
  !insertmacro ${DO} "libnolf_render.so"
  !insertmacro ${DO} "NOTICE.txt"
!macroend
!macro Gone NAME
  Delete "$INSTDIR\${NAME}.old"
!macroend

Function DoUpdate
  ${IfNot} ${FileExists} "$INSTDIR\libnolf_engine.so"
    SetErrorLevel 2
    Abort
  ${EndIf}
  ; the game that started this has to end first
  StrCpy $2 0
  ${Do}
    ClearErrors
    FileOpen $1 "$INSTDIR\nolf.exe" a
    ${IfNot} ${Errors}
      FileClose $1
      ${ExitDo}
    ${EndIf}
    IntOp $2 $2 + 1
    ${If} $2 > 120
      MessageBox MB_OK|MB_ICONEXCLAMATION "The update was not installed: the game is still running. Close it and try again."
      SetErrorLevel 4
      Abort
    ${EndIf}
    Sleep 250
  ${Loop}
  RMDir /r "$INSTDIR\update\new"
  ClearErrors
  SetOutPath "$INSTDIR\update\new"
  File "${PROGRAM}\nolf.exe"
  File "${PROGRAM}\libnolf_engine.so"
  File "${PROGRAM}\libnolf_cshell.so"
  File "${PROGRAM}\libnolf_object.so"
  File "${PROGRAM}\libnolf_render.so"
  File "..\NOTICE.txt"
  SetOutPath "$INSTDIR"
  StrCpy $0 ""
  ${If} ${Errors}
    StrCpy $0 1
  ${Else}
    !insertmacro All Swap
  ${EndIf}
  ${If} $0 == ""
    !insertmacro All Gone
    ReadRegStr $1 HKCU "Software\nolfsrc-android" "Dir"
    ${If} $1 == $INSTDIR
      WriteUninstaller "$INSTDIR\uninstall.exe"
      WriteRegStr HKCU "${UN}" "DisplayVersion" "${VERSION}"
    ${EndIf}
  ${Else}
    !insertmacro All Back
    SetErrorLevel 3
    MessageBox MB_OK|MB_ICONEXCLAMATION "The update could not be installed. The version you had is still there. Is there enough room on the disk?"
  ${EndIf}
  RMDir /r "$INSTDIR\update\new"
  ${If} $Start == 1
    Exec '"$INSTDIR\nolf.exe"'
  ${EndIf}
FunctionEnd

Function LeaveGame
  ${IfNot} ${FileExists} "$Game\NOLF.REZ"
    MessageBox MB_OK|MB_ICONEXCLAMATION "There is no NOLF.REZ in this folder.$\r$\n$\r$\nChoose the folder your copy of the game is installed in."
    Abort
  ${EndIf}
FunctionEnd

Function LeaveDir
  ; another version of the game lives here: this one would write over its
  ; NOLF.exe and take its settings
  ${IfNot} ${FileExists} "$INSTDIR\libnolf_engine.so"
    ${If} ${FileExists} "$INSTDIR\NOLF.REZ"
    ${OrIf} ${FileExists} "$INSTDIR\NOLF.exe"
    ${OrIf} ${FileExists} "$INSTDIR\lithtech.exe"
      MessageBox MB_OK|MB_ICONEXCLAMATION "There is another version of the game in this folder. Please choose a new, empty one, so that the other stays as it is."
      Abort
    ${EndIf}
  ${EndIf}
FunctionEnd

Section
  ${If} $Update == 1
    Call DoUpdate
    Return
  ${EndIf}
  ${IfNot} ${FileExists} "$Game\NOLF.REZ"
    SetErrorLevel 2
    Abort "There is no NOLF.REZ in $Game"
  ${EndIf}
  SetOutPath "$INSTDIR"
  ; the player's files, once
  ${IfNot} ${FileExists} "$INSTDIR\NOLF.REZ"
    DetailPrint "Copying the game's files. This takes a minute or two."
    ClearErrors
    CopyFiles /SILENT "$Game\*.rez" "$INSTDIR" 1100000
    ${If} ${Errors}
      SetErrorLevel 3
      MessageBox MB_OK|MB_ICONSTOP "The game's files could not be copied. Is there enough room on the disk?" /SD IDOK
      Abort
    ${EndIf}
    CopyFiles /SILENT "$Game\*.fnt" "$INSTDIR"
    CopyFiles /SILENT "$Game\*.cfg" "$INSTDIR"
    ${If} ${FileExists} "$Game\nolfcmds.txt"
      CopyFiles /SILENT "$Game\nolfcmds.txt" "$INSTDIR"
    ${EndIf}
    ${If} ${FileExists} "$Game\ltmsg.dll"
      CopyFiles /SILENT "$Game\ltmsg.dll" "$INSTDIR"
    ${EndIf}
    ${If} ${FileExists} "$Game\lithtech.exe"
      CopyFiles /SILENT "$Game\lithtech.exe" "$INSTDIR"
    ${EndIf}
    ${If} ${FileExists} "$Game\Movies\*.*"
      CopyFiles /SILENT "$Game\Movies" "$INSTDIR"
    ${EndIf}
    ${If} ${FileExists} "$Game\custom\*.*"
      CopyFiles /SILENT "$Game\custom" "$INSTDIR"
    ${EndIf}
    ${If} ${FileExists} "$Game\Save\*.*"
      CopyFiles /SILENT "$Game\Save" "$INSTDIR"
    ${EndIf}
  ${EndIf}
  File "${PROGRAM}\nolf.exe"
  File "${PROGRAM}\libnolf_engine.so"
  File "${PROGRAM}\libnolf_cshell.so"
  File "${PROGRAM}\libnolf_object.so"
  File "${PROGRAM}\libnolf_render.so"
  File "..\NOTICE.txt"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  ; the Thief mod, if it lies beside this installer or in the game's folder
  ${If} ${FileExists} "$EXEDIR\Thief*.rez"
    DetailPrint "The Thief levels..."
    CopyFiles /SILENT "$EXEDIR\Thief*.rez" "$INSTDIR" 360000
  ${ElseIf} ${FileExists} "$Game\Thief*.rez"
  ${AndIfNot} ${FileExists} "$INSTDIR\Thief*.rez"
    CopyFiles /SILENT "$Game\Thief*.rez" "$INSTDIR" 360000
  ${EndIf}
  CreateShortCut "$SMPROGRAMS\No One Lives Forever (unofficial).lnk" "$INSTDIR\nolf.exe"
  CreateShortCut "$DESKTOP\No One Lives Forever (unofficial).lnk" "$INSTDIR\nolf.exe"
  ; (nolf.exe asks: on the monitor or in VR; before 1.0.48 VR had these)
  Delete "$SMPROGRAMS\No One Lives Forever VR (unofficial).lnk"
  Delete "$DESKTOP\No One Lives Forever VR (unofficial).lnk"
  WriteRegStr HKCU "Software\nolfsrc-android" "Dir" "$INSTDIR"
  WriteRegStr HKCU "Software\nolfsrc-android" "Game" "$Game"
  WriteRegStr HKCU "${UN}" "DisplayName" "No One Lives Forever (unofficial)"
  WriteRegStr HKCU "${UN}" "DisplayIcon" "$INSTDIR\nolf.exe"
  WriteRegStr HKCU "${UN}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UN}" "Publisher" "GenWorldOfficial"
  WriteRegStr HKCU "${UN}" "URLInfoAbout" "https://github.com/GenWorldOfficial/nolfsrc-android"
  WriteRegStr HKCU "${UN}" "UninstallString" '"$INSTDIR\uninstall.exe"'
SectionEnd

Section "Uninstall"
  Delete "$INSTDIR\nolf.exe"
  Delete "$INSTDIR\libnolf_engine.so"
  Delete "$INSTDIR\libnolf_cshell.so"
  Delete "$INSTDIR\libnolf_object.so"
  Delete "$INSTDIR\libnolf_render.so"
  Delete "$INSTDIR\NOTICE.txt"
  Delete "$INSTDIR\uninstall.exe"
  Delete "$SMPROGRAMS\No One Lives Forever (unofficial).lnk"
  Delete "$DESKTOP\No One Lives Forever (unofficial).lnk"
  Delete "$SMPROGRAMS\No One Lives Forever VR (unofficial).lnk"
  Delete "$DESKTOP\No One Lives Forever VR (unofficial).lnk"
  DeleteRegKey HKCU "${UN}"
  DeleteRegKey HKCU "Software\nolfsrc-android"
  MessageBox MB_OK "The program is gone. The copied game files and your saves are still in$\r$\n$INSTDIR$\r$\n$\r$\nDelete that folder yourself if you do not want them." /SD IDOK
SectionEnd
