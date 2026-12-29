#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef OutputBaseFilename
  #define OutputBaseFilename "SonarPractice_0.0.0_Setup"
#endif

[Setup]
AppName=SonarPractice
AppVersion={#AppVersion}
OutputBaseFilename={#OutputBaseFilename}
DefaultDirName={autopf}\SonarPractice
ArchitecturesInstallIn64BitMode=x64compatible

[Files]
; ignoreversion: all release candidates share one file version (e.g. 0.1.4.0), and
; Inno Setup would otherwise keep the old SonarPractice.exe on update.
Source: "deploy\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Tasks]
Name: "desktopicon"; Description: "Create a desktop icon"; GroupDescription: "Additional icons:"; Flags: checkedonce

[Icons]
Name: "{userdesktop}\SonarPractice"; Filename: "{app}\SonarPractice.exe"; Tasks: desktopicon

Name: "{autoprograms}\SonarPractice"; Filename: "{app}\SonarPractice.exe"; WorkingDir: "{app}"
