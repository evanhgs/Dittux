; Dittux for Windows – installer (Inno Setup 6).
;
; Packages the native Windows application of this repository (Ditto.exe, built
; by CP_Main_10.sln into Release64\) under the Dittux name:
;   - per-user install (%LOCALAPPDATA%\Programs\Dittux), no administrator prompt;
;   - Visual C++ / MFC runtimes deployed next to the exe (nothing else to install);
;   - optional start with Windows (same "Ditto" Run value as the app's own option,
;     so it replaces a previous Ditto autostart instead of adding a second one).
;
; Build:  set DITTUX_VERSION=1.0.12  &&  iscc DittoSetup\Dittux.iss
; Output: DittoSetup\output\Dittux-Windows-Setup.exe

#define MyAppName      "Dittux"
#define MyAppVersion   GetEnv('DITTUX_VERSION')
#if MyAppVersion == ""
  #undef MyAppVersion
  #define MyAppVersion "0.0.0"
#endif
#define MyAppURL       "https://github.com/evanhgs/Dittux"
#define MyAppExe       "Ditto.exe"

[Setup]
AppId=fr.dittux.app
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppName}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}/issues
AppUpdatesURL={#MyAppURL}/releases/latest
AppCopyright=Dittux contributors, based on Ditto by Scott Brogden (GPL-3.0)
VersionInfoVersion={#MyAppVersion}
VersionInfoDescription={#MyAppName} installer

PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0

DefaultDirName={autopf}\{#MyAppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
WizardStyle=modern
SetupIconFile=..\res\Ditto.ico
UninstallDisplayIcon={app}\{#MyAppExe}
UninstallDisplayName={#MyAppName}
CloseApplications=force
SetupLogging=yes

OutputDir=output
OutputBaseFilename=Dittux-Windows-Setup
Compression=lzma2/max
SolidCompression=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "french";  MessagesFile: "compiler:Languages\French.isl"

[CustomMessages]
english.RunAtStartup=Start Dittux with Windows
french.RunAtStartup=Lancer Dittux au démarrage de Windows
english.LaunchApp=Launch Dittux
french.LaunchApp=Lancer Dittux

[Tasks]
Name: "startup"; Description: "{cm:RunAtStartup}"

[Files]
Source: "..\Release64\{#MyAppExe}";             DestDir: "{app}"; Flags: ignoreversion
Source: "..\Release64\ICU_Loader.dll";          DestDir: "{app}"; Flags: ignoreversion
Source: "..\Release64\Addins\DittoUtil.dll";    DestDir: "{app}\Addins"; Flags: ignoreversion
; App-local Visual C++ and MFC runtimes, taken from the build machine (sysnative:
; the 64-bit System32 as seen by the 32-bit Inno Setup compiler).
Source: "C:\Windows\sysnative\vcruntime140.dll";   DestDir: "{app}"; Flags: ignoreversion
Source: "C:\Windows\sysnative\vcruntime140_1.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "C:\Windows\sysnative\msvcp140.dll";       DestDir: "{app}"; Flags: ignoreversion
Source: "C:\Windows\sysnative\mfc140u.dll";        DestDir: "{app}"; Flags: ignoreversion
Source: "..\Debug\Language\*"; DestDir: "{app}\Language"; Flags: ignoreversion
Source: "..\Debug\Themes\*";   DestDir: "{app}\Themes";   Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExe}"

[Registry]
; Settings are shared with Ditto (HKCU\Software\Ditto): an existing history and
; configuration are picked up as they are, and kept on uninstall.
Root: HKCU; Subkey: "Software\Ditto"; ValueType: string; ValueName: "LanguageFile"; ValueData: "French"; Languages: french; Flags: createvalueifdoesntexist
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "Ditto"; ValueData: """{app}\{#MyAppExe}"""; Tasks: startup; Flags: uninsdeletevalue

[Run]
Filename: "{app}\{#MyAppExe}"; Description: "{cm:LaunchApp}"; Flags: nowait postinstall

[Code]
// A running Ditto or Dittux (even installed elsewhere) holds the clipboard
// chain and the database: close it before installing.
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ResultCode: Integer;
begin
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/IM {#MyAppExe} /F', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  Result := '';
end;
