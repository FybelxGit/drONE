; Inno Setup script for drONE, drONE FX, drONE Lite and drONE FX Lite (Windows, 64-bit)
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
UninstallDisplayName=drONE {#AppVersion} (drONE, drONE FX, Lite; VST3 + CLAP)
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
Name: "vst3";       Description: "VST3 plug-ins (drONE, drONE FX, drONE Lite, drONE FX Lite)"; Types: full custom; Flags: fixed
Name: "clap";       Description: "CLAP plug-ins (Bitwig, Reaper, FL Studio 2024+ ...)"; Types: full
Name: "standalone"; Description: "Standalone apps";               Types: full
Name: "manual";     Description: "Manual (PDF, German)";          Types: full

[Files]
Source: "{#Dist}\VST3\drONE.vst3\*";    DestDir: "{commoncf64}\VST3\drONE.vst3";    Components: vst3; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE FX.vst3\*"; DestDir: "{commoncf64}\VST3\drONE FX.vst3"; Components: vst3; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE Lite.vst3\*"; DestDir: "{commoncf64}\VST3\drONE Lite.vst3"; Components: vst3; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\VST3\drONE FX Lite.vst3\*"; DestDir: "{commoncf64}\VST3\drONE FX Lite.vst3"; Components: vst3; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Dist}\CLAP\*.clap";         DestDir: "{commoncf64}\CLAP";              Components: clap; Flags: ignoreversion
Source: "{#Dist}\Standalone\*.exe";     DestDir: "{app}";                           Components: standalone; Flags: ignoreversion
Source: "{#Dist}\drONE Handbuch.pdf";   DestDir: "{app}";                           Components: manual; Flags: ignoreversion skipifsourcedoesntexist
Source: "drONE.ico";                    DestDir: "{app}";                           Flags: ignoreversion

[Icons]
Name: "{group}\drONE (Standalone)";    Filename: "{app}\drONE.exe";    Components: standalone
Name: "{group}\drONE FX (Standalone)"; Filename: "{app}\drONE FX.exe"; Components: standalone
Name: "{group}\drONE Lite (Standalone)";    Filename: "{app}\drONE Lite.exe";    Components: standalone
Name: "{group}\drONE FX Lite (Standalone)"; Filename: "{app}\drONE FX Lite.exe"; Components: standalone
Name: "{group}\drONE deinstallieren";       Filename: "{uninstallexe}"
Name: "{group}\drONE Handbuch";        Filename: "{app}\drONE Handbuch.pdf"; Components: manual

[Run]
Filename: "{app}\drONE Handbuch.pdf"; Description: "Open the manual"; Flags: postinstall shellexec skipifsilent unchecked; Components: manual
