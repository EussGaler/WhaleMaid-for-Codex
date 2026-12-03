#ifndef Payload
  #error Supply /DPayload=path to the Windows release WhaleMaid directory
#endif
#ifndef Output
  #define Output "."
#endif
[Setup]
#ifdef InstallerTest
AppId={{A02ABC2F-4551-40AC-B8BA-104E12500A50}
#else
AppId={{7E457BA8-6B6C-44A5-920C-29FBCBA50150}
#endif
AppName=WhaleMaid-for-Codex
AppVersion=1.5.0
AppPublisher=EussGaler
AppPublisherURL=https://github.com/EussGaler/WhaleMaid-for-Codex
DefaultDirName={localappdata}\Programs\WhaleMaid
DefaultGroupName=WhaleMaid-for-Codex
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#Output}
OutputBaseFilename=WhaleMaid-for-Codex-Windows-x64-v1.5.0-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=..\..\..\src\desktop-app\icons\app.ico
UninstallFilesDir={app}\uninstaller
UninstallDisplayIcon={app}\app\WhaleMaidPet.exe
CloseApplications=yes
RestartApplications=no
SetupLogging=yes
LicenseFile=..\..\..\LICENSE
[Languages]
Name: "chinesesimplified"; MessagesFile: "ChineseSimplified.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"
[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; Flags: unchecked
[Files]
Source: "{#Payload}\app\*"; DestDir: "{app}\app"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Payload}\scripts\*.ps1"; DestDir: "{app}\scripts"; Flags: ignoreversion
Source: "{#Payload}\uninstall.exe"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{group}\WhaleMaid-for-Codex"; Filename: "{app}\app\WhaleMaidPet.exe"
Name: "{group}\卸载 WhaleMaid-for-Codex"; Filename: "{app}\uninstall.exe"
Name: "{autodesktop}\WhaleMaid-for-Codex"; Filename: "{app}\app\WhaleMaidPet.exe"; Tasks: desktopicon
[Run]
Filename: "{app}\app\WhaleMaidPet.exe"; Description: "启动 WhaleMaid-for-Codex"; Flags: nowait postinstall skipifsilent
[Code]
function RunIntegration(Script: String; out ExitCode: Integer): Boolean;
begin
  Result := Exec(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'),
    '-NoProfile -ExecutionPolicy Bypass -File "' + ExpandConstant('{app}\scripts\') + Script +
    '" -InstallRoot "' + ExpandConstant('{app}') + '" -IntegrationOnly -NoLaunch',
    '', SW_HIDE, ewWaitUntilTerminated, ExitCode);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var ExitCode: Integer; Hook: String;
begin
  Result := '';
  Hook := ExpandConstant('{app}\app\WhaleMaidHook.exe');
  if FileExists(Hook) then begin
    Exec(Hook, '--status shutdown', '', SW_HIDE, ewWaitUntilTerminated, ExitCode);
    Sleep(1000);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var ExitCode: Integer;
begin
  if CurStep = ssPostInstall then begin
    if not RunIntegration('install-whalemaid.ps1', ExitCode) or (ExitCode <> 0) then
      RaiseException('Codex 接入未完成，请查看 %LOCALAPPDATA%\WhaleMaid\logs\installer.log 后重试安装。');
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var ExitCode: Integer;
begin
  if CurUninstallStep <> usUninstall then Exit;
  if not Exec(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'),
    '-NoProfile -ExecutionPolicy Bypass -File "' + ExpandConstant('{app}\scripts\uninstall-whalemaid.ps1') +
    '" -InstallRoot "' + ExpandConstant('{app}') + '" -IntegrationOnly',
    '', SW_HIDE, ewWaitUntilTerminated, ExitCode) or (ExitCode <> 0) then
    RaiseException('无法清理 Codex 接入配置。请查看卸载日志，解决问题后重试。');
end;
