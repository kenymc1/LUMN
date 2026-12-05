; Inno Setup script for LUMN (Windows 10/11, 64-bit).
; Build: iscc /DMyVersion=0.1.0 /DBuildDir=C:\path\to\build installer\windows\LUMN.iss

#ifndef MyVersion
  #define MyVersion "0.1.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build"
#endif
#define Art BuildDir + "\LUMN_artefacts\Release"
#define IArt BuildDir + "\LUMNInstrument_artefacts\Release"

[Setup]
AppId={{0B8761C7-EDEB-48C5-86A7-C38F85682175}
AppName=LUMN
AppVersion={#MyVersion}
AppPublisher=McEastlandAudio
DefaultDirName={autopf}\McEastlandAudio\LUMN
DefaultGroupName=LUMN
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir={#BuildDir}\installer
OutputBaseFilename=LUMN-{#MyVersion}-windows
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=LUMN
SetupIconFile=..\..\Resources\icon\LUMN.ico
UninstallDisplayIcon={app}\LUMN.exe

[Types]
Name: "full"; Description: "VST3 effect, VST3 instrument and standalone app"
Name: "custom"; Description: "Choose what to install"; Flags: iscustom

[Components]
Name: "vst3"; Description: "LUMN VST3 effect (for Ableton Live and most DAWs)"; Types: full custom; Flags: fixed
Name: "inst"; Description: "LUMN Instrument VST3 (for MIDI tracks)"; Types: full custom
Name: "app";  Description: "LUMN standalone app"; Types: full

[Tasks]
Name: "desktopicon"; Description: "Put a LUMN icon on the desktop"; Components: app

[Files]
; VST3 bundles go in the shared VST3 folder every DAW scans: C:\Program Files\Common Files\VST3
Source: "{#Art}\VST3\LUMN.vst3\*"; DestDir: "{commoncf64}\VST3\LUMN.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion
Source: "{#IArt}\VST3\LUMN Instrument.vst3\*"; DestDir: "{commoncf64}\VST3\LUMN Instrument.vst3"; Components: inst; Flags: recursesubdirs ignoreversion
Source: "{#Art}\Standalone\LUMN.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{group}\LUMN"; Filename: "{app}\LUMN.exe"; Components: app
Name: "{autodesktop}\LUMN"; Filename: "{app}\LUMN.exe"; Components: app; Tasks: desktopicon
Name: "{group}\Uninstall LUMN"; Filename: "{uninstallexe}"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\LUMN.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\LUMN Instrument.vst3"
