; drONE installer for Windows (64-bit), built with NSIS (also on Linux: makensis).
;   makensis -DVERSION=1.1.0 -DDIST=<folder with VST3\ and Standalone\> -DDOCS=<docs folder> drONE.nsi
; Installs drONE, drONE FX, drONE Lite and drONE FX Lite as VST3 into the standard folder
; C:\Program Files\Common Files\VST3, which every VST3 host scans. Optional: standalone apps,
; the manual, start menu entries. Registers an uninstaller under "Apps & features".

Unicode true
ManifestDPIAware true
!include "MUI2.nsh"
!include "x64.nsh"
!include "LogicLib.nsh"

!ifndef VERSION
  !define VERSION "1.1.0"
!endif
!ifndef DIST
  !define DIST "dist"
!endif
!ifndef DOCS
  !define DOCS "..\..\docs"
!endif
!ifndef OUTFILE
  !define OUTFILE "drONE-${VERSION}-Windows-Setup.exe"
!endif

!define APPNAME "drONE"
!define COMPANY "drONE Audio"
!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\drONE"

Name "${APPNAME} ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\${COMPANY}\drONE"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
BrandingText "${COMPANY}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=1033 "ProductName" "drONE"
VIAddVersionKey /LANG=1033 "CompanyName" "${COMPANY}"
VIAddVersionKey /LANG=1033 "FileDescription" "drONE Installer"
VIAddVersionKey /LANG=1033 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=1033 "LegalCopyright" "${COMPANY}"

!define MUI_ICON "drONE.ico"
!define MUI_UNICON "drONE.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "welcome.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "welcome.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "header.bmp"
!define MUI_ABORTWARNING
!define MUI_COMPONENTSPAGE_SMALLDESC

!define MUI_WELCOMEPAGE_TITLE "$(WelcomeTitle)"
!define MUI_WELCOMEPAGE_TEXT "$(WelcomeText)"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "$(FinishTitle)"
!define MUI_FINISHPAGE_TEXT "$(FinishText)"
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\drONE Handbuch.pdf"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "$(OpenManual)"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "German"
!insertmacro MUI_LANGUAGE "English"

LangString WelcomeTitle ${LANG_GERMAN} "drONE ${VERSION} installieren"
LangString WelcomeTitle ${LANG_ENGLISH} "Install drONE ${VERSION}"
LangString WelcomeText ${LANG_GERMAN} "Dieser Assistent installiert die Plug-ins$\r$\n$\r$\n    drONE  (Instrument)$\r$\n    drONE FX  (Effekt)$\r$\n    drONE Lite  und  drONE FX Lite$\r$\n$\r$\nals VST3 in den Standardordner, den jede DAW automatisch durchsucht.$\r$\n$\r$\nSchließe deine DAW vor der Installation."
LangString WelcomeText ${LANG_ENGLISH} "This wizard installs the plug-ins$\r$\n$\r$\n    drONE  (instrument)$\r$\n    drONE FX  (effect)$\r$\n    drONE Lite  and  drONE FX Lite$\r$\n$\r$\nas VST3 into the standard folder that every DAW scans automatically.$\r$\n$\r$\nPlease close your DAW before installing."
LangString FinishTitle ${LANG_GERMAN} "drONE ist installiert"
LangString FinishTitle ${LANG_ENGLISH} "drONE is installed"
LangString FinishText ${LANG_GERMAN} "Die Plug-ins liegen in$\r$\nC:\Program Files\Common Files\VST3$\r$\n$\r$\nÖffne deine DAW und lass sie nach neuen Plug-ins suchen (meist geschieht das beim Start automatisch). drONE und drONE Lite findest du bei den Instrumenten, drONE FX und drONE FX Lite bei den Effekten."
LangString FinishText ${LANG_ENGLISH} "The plug-ins are in$\r$\nC:\Program Files\Common Files\VST3$\r$\n$\r$\nOpen your DAW and let it scan for new plug-ins (most do this at start-up). drONE and drONE Lite are instruments, drONE FX and drONE FX Lite are effects."
LangString OpenManual ${LANG_GERMAN} "Handbuch öffnen"
LangString OpenManual ${LANG_ENGLISH} "Open the manual (German)"
LangString SecVst3 ${LANG_GERMAN} "VST3-Plug-ins (alle vier)"
LangString SecVst3 ${LANG_ENGLISH} "VST3 plug-ins (all four)"
LangString SecApps ${LANG_GERMAN} "Standalone-Apps"
LangString SecApps ${LANG_ENGLISH} "Standalone apps"
LangString SecDocs ${LANG_GERMAN} "Handbuch (PDF)"
LangString SecDocs ${LANG_ENGLISH} "Manual (PDF, German)"
LangString SecMenu ${LANG_GERMAN} "Startmenü-Einträge"
LangString SecMenu ${LANG_ENGLISH} "Start menu entries"
LangString DescVst3 ${LANG_GERMAN} "drONE, drONE FX, drONE Lite und drONE FX Lite für jede VST3-fähige DAW."
LangString DescVst3 ${LANG_ENGLISH} "drONE, drONE FX, drONE Lite and drONE FX Lite for every VST3 host."
LangString DescApps ${LANG_GERMAN} "Die vier Plug-ins als eigene Programme, ohne DAW spielbar."
LangString DescApps ${LANG_ENGLISH} "The four plug-ins as programs of their own, playable without a DAW."
LangString DescDocs ${LANG_GERMAN} "Das ausführliche Handbuch."
LangString DescDocs ${LANG_ENGLISH} "The full manual."
LangString DescMenu ${LANG_GERMAN} "Verknüpfungen zu Apps, Handbuch und Deinstallation."
LangString DescMenu ${LANG_ENGLISH} "Shortcuts to the apps, the manual and the uninstaller."
LangString Need64 ${LANG_GERMAN} "drONE benötigt ein 64-Bit-Windows."
LangString Need64 ${LANG_ENGLISH} "drONE needs 64-bit Windows."

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "$(Need64)"
    Abort
  ${EndIf}
  SetRegView 64
  ; German UI on German systems, English otherwise
  ${If} $LANGUAGE != ${LANG_GERMAN}
    StrCpy $LANGUAGE ${LANG_ENGLISH}
  ${EndIf}
FunctionEnd

Function un.onInit
  SetRegView 64
FunctionEnd

!macro InstallVst3 NAME
  RMDir /r "$COMMONFILES64\VST3\${NAME}.vst3"
  SetOutPath "$COMMONFILES64\VST3"
  File /r "${DIST}\VST3\${NAME}.vst3"
!macroend

Section "!$(SecVst3)" SEC_VST3
  SectionIn RO
  !insertmacro InstallVst3 "drONE"
  !insertmacro InstallVst3 "drONE FX"
  !insertmacro InstallVst3 "drONE Lite"
  !insertmacro InstallVst3 "drONE FX Lite"

  SetOutPath "$INSTDIR"
  File "drONE.ico"
  WriteUninstaller "$INSTDIR\Uninstall drONE.exe"
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayName" "drONE ${VERSION} (drONE, drONE FX, Lite)"
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINSTKEY}" "Publisher" "${COMPANY}"
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayIcon" "$INSTDIR\drONE.ico"
  WriteRegStr HKLM "${UNINSTKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINSTKEY}" "UninstallString" '"$INSTDIR\Uninstall drONE.exe"'
  WriteRegDWORD HKLM "${UNINSTKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTKEY}" "NoRepair" 1
SectionEnd

Section "$(SecApps)" SEC_APPS
  SetOutPath "$INSTDIR"
  File "${DIST}\Standalone\drONE.exe"
  File "${DIST}\Standalone\drONE FX.exe"
  File "${DIST}\Standalone\drONE Lite.exe"
  File "${DIST}\Standalone\drONE FX Lite.exe"
SectionEnd

Section "$(SecDocs)" SEC_DOCS
  SetOutPath "$INSTDIR"
  File "${DOCS}\drONE Handbuch.pdf"
SectionEnd

Section "$(SecMenu)" SEC_MENU
  CreateDirectory "$SMPROGRAMS\drONE"
  ${If} ${FileExists} "$INSTDIR\drONE.exe"
    CreateShortcut "$SMPROGRAMS\drONE\drONE.lnk" "$INSTDIR\drONE.exe"
    CreateShortcut "$SMPROGRAMS\drONE\drONE FX.lnk" "$INSTDIR\drONE FX.exe"
    CreateShortcut "$SMPROGRAMS\drONE\drONE Lite.lnk" "$INSTDIR\drONE Lite.exe"
    CreateShortcut "$SMPROGRAMS\drONE\drONE FX Lite.lnk" "$INSTDIR\drONE FX Lite.exe"
  ${EndIf}
  ${If} ${FileExists} "$INSTDIR\drONE Handbuch.pdf"
    CreateShortcut "$SMPROGRAMS\drONE\drONE Handbuch.lnk" "$INSTDIR\drONE Handbuch.pdf"
  ${EndIf}
  CreateShortcut "$SMPROGRAMS\drONE\drONE deinstallieren.lnk" "$INSTDIR\Uninstall drONE.exe"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_VST3} "$(DescVst3)"
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_APPS} "$(DescApps)"
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_DOCS} "$(DescDocs)"
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_MENU} "$(DescMenu)"
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  RMDir /r "$COMMONFILES64\VST3\drONE.vst3"
  RMDir /r "$COMMONFILES64\VST3\drONE FX.vst3"
  RMDir /r "$COMMONFILES64\VST3\drONE Lite.vst3"
  RMDir /r "$COMMONFILES64\VST3\drONE FX Lite.vst3"
  Delete "$INSTDIR\drONE.exe"
  Delete "$INSTDIR\drONE FX.exe"
  Delete "$INSTDIR\drONE Lite.exe"
  Delete "$INSTDIR\drONE FX Lite.exe"
  Delete "$INSTDIR\drONE Handbuch.pdf"
  Delete "$INSTDIR\drONE.ico"
  Delete "$INSTDIR\Uninstall drONE.exe"
  RMDir "$INSTDIR"
  RMDir "$PROGRAMFILES64\${COMPANY}"
  RMDir /r "$SMPROGRAMS\drONE"
  DeleteRegKey HKLM "${UNINSTKEY}"
  ; user presets in Documents\drONE are kept on purpose
SectionEnd
