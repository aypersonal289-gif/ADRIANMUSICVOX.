[Setup]
AppName=AdrianMusicVox
AppVersion=1.0.0
AppPublisher=AdrianMusicVox
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=Output
OutputBaseFilename=AdrianMusicVox-Setup-1.0.0
UninstallFilesDir={commonappdata}\AdrianMusicVox
[Files]
Source: "..\build\AdrianMusicVox_artefacts\Release\VST3\AdrianMusicVox.vst3\*"; DestDir: "{commoncf64}\VST3\AdrianMusicVox.vst3"; Flags: recursesubdirs ignoreversion
