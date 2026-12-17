; Inno Setup script for drONE (Windows, 64-bit): three looks (Analog, Ink, Mythic), each as drONE, drONE FX,
; drONE Lite and drONE FX Lite
; Build:  iscc /DAppVersion=1.2.0 /DDist=..\..\dist installer\windows\drONE.iss
; The CI passes the paths; signing is done by the workflow (signtool) when a certificate is configured.

#ifndef AppVersion
  #define AppVersion "1.2.0"
#endif
#ifndef Dist
  #define Dist "..\..\dist"
#endif

[Setup]
AppId={{6B0E2D3A-8F7C-4D1E-9A55-D20E0A0D1F01}
AppName=drONE
AppVersion={#AppVersion}
AppPublisher=drONE Audio
DefaultDirName={commonpf64}\drONE Audio\drONE
DefaultGroupName=drONE
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=drONE-{#AppVersion}-Windows-Setup
OutputDir={#Dist}\..\installer-out
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
SetupIconFile=drONE.ico
UninstallDisplayIcon={app}\drONE.ico
UninstallDisplayName=drONE {#AppVersion} (Analog, Ink, Mythic; VST3 + CLAP)
VersionInfoVersion={#AppVersion}
VersionInfoCompany=drONE Audio
VersionInfoDescription=drONE Installer
VersionInfoProductName=drONE
WizardImageFile=welcome.bmp
WizardSmallImageFile=header.bmp
CloseApplications=yes

[Languages]
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "analog";     Description: "drONE Analog Series (the hardware panel)";                    Types: full custom
Name: "ink";        Description: "drONE Ink Series (ink prints on paper, day and night)";      Types: full custom
Name: "mythic";     Description: "drONE Mythic Series (misty forest, glowing sigil)";          Types: full custom
Name: "clap";       Description: "CLAP versions too (Bitwig, Reaper, FL Studio 2024+ ...)";      Types: full
Name: "standalone"; Description: "Standalone apps";                                             Types: full
Name: "manual";     Description: "Manual (PDF, German)";                                        Types: full

[InstallDelete]
; the plug-ins of version 1.1 and older were called "drONE", "drONE FX", ... (now drONE Analog ...): same plug-in IDs,
; so the old bundles have to go, or hosts would list them twice
Type: filesandordirs; Name: "{commoncf64}\VST3\drONE.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\drONE FX.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\drONE Lite.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\drONE FX Lite.vst3"
Type: files; Name: "{commoncf64}\CLAP\drONE.clap"
Type: files; Name: "{commoncf64}\CLAP\drONE FX.clap"
Type: files; Name: "{commoncf64}\CLAP\drONE Lite.clap"
Type: files; Name: "{commoncf64}\CLAP\drONE FX Lite.clap"
Type: files; Name: "{app}\drONE.exe"
Type: files; Name: "{app}\drONE FX.exe"
Type: files; Name: "{app}\drONE Lite.exe"
Type: files; Name: "{app}\drONE FX Lite.exe"

[Files]
Source: "{#Dist}\VST3\drONE Analog.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Analog.vst3"; Components: analog; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE Analog FX.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Analog FX.vst3"; Components: analog; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE Analog Lite.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Analog Lite.vst3"; Components: analog; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE Analog FX Lite.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Analog FX Lite.vst3"; Components: analog; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\CLAP\drONE Analog*.clap"; DestDir: "{commoncf64}\CLAP"; Components: analog and clap; Flags: ignoreversion
Source: "{#Dist}\Standalone\drONE Analog*.exe"; DestDir: "{app}"; Components: analog and standalone; Flags: ignoreversion
Source: "{#Dist}\VST3\drONE Ink.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Ink.vst3"; Components: ink; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE Ink FX.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Ink FX.vst3"; Components: ink; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE Ink Lite.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Ink Lite.vst3"; Components: ink; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE Ink FX Lite.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Ink FX Lite.vst3"; Components: ink; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\CLAP\drONE Ink*.clap"; DestDir: "{commoncf64}\CLAP"; Components: ink and clap; Flags: ignoreversion
Source: "{#Dist}\Standalone\drONE Ink*.exe"; DestDir: "{app}"; Components: ink and standalone; Flags: ignoreversion
Source: "{#Dist}\VST3\drONE Mythic.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Mythic.vst3"; Components: mythic; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE Mythic FX.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Mythic FX.vst3"; Components: mythic; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE Mythic Lite.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Mythic Lite.vst3"; Components: mythic; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE Mythic FX Lite.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Mythic FX Lite.vst3"; Components: mythic; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\CLAP\drONE Mythic*.clap"; DestDir: "{commoncf64}\CLAP"; Components: mythic and clap; Flags: ignoreversion
Source: "{#Dist}\Standalone\drONE Mythic*.exe"; DestDir: "{app}"; Components: mythic and standalone; Flags: ignoreversion
Source: "{#Dist}\drONE Handbuch.pdf";   DestDir: "{app}"; Components: manual; Flags: ignoreversion skipifsourcedoesntexist
Source: "drONE.ico";                    DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\drONE Analog (Standalone)"; Filename: "{app}\drONE Analog.exe"; Components: analog and standalone
Name: "{group}\drONE Analog FX (Standalone)"; Filename: "{app}\drONE Analog FX.exe"; Components: analog and standalone
Name: "{group}\drONE Analog Lite (Standalone)"; Filename: "{app}\drONE Analog Lite.exe"; Components: analog and standalone
Name: "{group}\drONE Analog FX Lite (Standalone)"; Filename: "{app}\drONE Analog FX Lite.exe"; Components: analog and standalone
Name: "{group}\drONE Ink (Standalone)"; Filename: "{app}\drONE Ink.exe"; Components: ink and standalone
Name: "{group}\drONE Ink FX (Standalone)"; Filename: "{app}\drONE Ink FX.exe"; Components: ink and standalone
Name: "{group}\drONE Ink Lite (Standalone)"; Filename: "{app}\drONE Ink Lite.exe"; Components: ink and standalone
Name: "{group}\drONE Ink FX Lite (Standalone)"; Filename: "{app}\drONE Ink FX Lite.exe"; Components: ink and standalone
Name: "{group}\drONE Mythic (Standalone)"; Filename: "{app}\drONE Mythic.exe"; Components: mythic and standalone
Name: "{group}\drONE Mythic FX (Standalone)"; Filename: "{app}\drONE Mythic FX.exe"; Components: mythic and standalone
Name: "{group}\drONE Mythic Lite (Standalone)"; Filename: "{app}\drONE Mythic Lite.exe"; Components: mythic and standalone
Name: "{group}\drONE Mythic FX Lite (Standalone)"; Filename: "{app}\drONE Mythic FX Lite.exe"; Components: mythic and standalone
Name: "{group}\drONE deinstallieren";       Filename: "{uninstallexe}"
Name: "{group}\drONE Handbuch";        Filename: "{app}\drONE Handbuch.pdf"; Components: manual

[Run]
Filename: "{app}\drONE Handbuch.pdf"; Description: "Open the manual"; Flags: postinstall shellexec skipifsilent unchecked; Components: manual
