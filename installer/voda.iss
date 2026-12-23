; VODA Windows installer (Inno Setup 6)
; Built by CI:  iscc /DAppVersion=1.0.0 /DBuildDir=..\build\Voda_artefacts\Release installer\voda.iss

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\build\Voda_artefacts\Release"
#endif

[Setup]
AppId={{6B1C2E4A-9D0F-4B7E-A1C3-5E2F8D9A0B11}
AppName=VODA
AppVersion={#AppVersion}
AppPublisher=Voda Audio
DefaultDirName={autopf}\VODA
DefaultGroupName=VODA
OutputBaseFilename=VODA-Setup-{#AppVersion}
OutputDir=..\dist
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DisableProgramGroupPage=yes
UninstallDisplayName=VODA {#AppVersion}

[Types]
Name: "full"; Description: "VST3 + Standalone"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin (C:\Program Files\Common Files\VST3)"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone app"; Types: full

[Files]
Source: "{#BuildDir}\VST3\VODA.vst3\*"; DestDir: "{commoncf64}\VST3\VODA.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\VODA.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion isreadme

[Icons]
Name: "{group}\VODA"; Filename: "{app}\VODA.exe"; Components: standalone
Name: "{group}\Uninstall VODA"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\VODA.exe"; Description: "Pokreni VODA standalone"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked
