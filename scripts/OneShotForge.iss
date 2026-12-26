#ifndef MyAppVersion
  #define MyAppVersion "3.1.0"
#endif
#ifndef StageDir
  #define StageDir "..\dist\OneShotForge-win-x64"
#endif

[Setup]
AppId={{8F3B4D2E-5C19-4A7B-9E6D-1A2B3C4D5E6F}
AppName=OneShot Forge
AppVersion={#MyAppVersion}
AppPublisher=OneShot Forge
DefaultDirName={autopf}\OneShot Forge
DefaultGroupName=OneShot Forge
OutputDir=..\dist
OutputBaseFilename=OneShotForge-Setup-v{#MyAppVersion}-win-x64
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Installation complete (VST3 + Standalone)"
Name: "vst3"; Description: "VST3 uniquement (FL Studio / DAW)"

[Components]
Name: "vst3"; Description: "Plugin VST3 (64-bit)"; Types: full vst3; Flags: fixed
Name: "standalone"; Description: "Application Standalone"; Types: full
Name: "models"; Description: "Modeles ONNX embarques (si presents)"; Types: full vst3

[Files]
Source: "{#StageDir}\OneShot Forge.vst3\*"; DestDir: "{commoncf64}\VST3\OneShot Forge.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StageDir}\OneShot Forge.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#StageDir}\models\*"; DestDir: "{userdocs}\OneShotForge\models"; Components: models; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist

[Icons]
Name: "{group}\OneShot Forge Standalone"; Filename: "{app}\OneShot Forge.exe"; Components: standalone
Name: "{group}\Desinstaller OneShot Forge"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\OneShot Forge.exe"; Description: "Lancer OneShot Forge Standalone"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked
