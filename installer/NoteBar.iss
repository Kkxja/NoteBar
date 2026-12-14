#define AppName "NoteBar"

#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif

#ifndef SourceDir
  #error "Pass /DSourceDir=<deployed application directory>"
#endif

#ifndef RedistPath
  #error "Pass /DRedistPath=<Visual C++ Redistributable path>"
#endif

[Setup]
AppId={{A76F41AD-6499-4D4D-A790-59A1F7615A11}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=NoteBar
AppPublisherURL=https://github.com/Kkxja/NoteBar
AppSupportURL=https://github.com/Kkxja/NoteBar/issues
AppUpdatesURL=https://github.com/Kkxja/NoteBar/releases
DefaultDirName={localappdata}\Programs\NoteBar
DefaultGroupName=NoteBar
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputDir=..\dist
OutputBaseFilename=NoteBar-Setup-{#AppVersion}-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\NoteBar.exe
CloseApplications=yes
RestartApplications=no
DisableProgramGroupPage=yes
SetupLogging=yes
SetupIconFile=..\resources\notebar.ico

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RedistPath}"; DestName: "vc_redist.x64.exe"; Flags: dontcopy

[Icons]
Name: "{group}\NoteBar"; Filename: "{app}\NoteBar.exe"; WorkingDir: "{app}"; IconFilename: "{app}\NoteBar.exe"
Name: "{autodesktop}\NoteBar"; Filename: "{app}\NoteBar.exe"; WorkingDir: "{app}"; IconFilename: "{app}\NoteBar.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional icons:"

[Run]
Filename: "{app}\NoteBar.exe"; Description: "Launch NoteBar"; Flags: nowait postinstall skipifsilent runasoriginaluser; Check: CanLaunchNoteBar

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "NoteBar"; Flags: uninsdeletevalue

[Code]
var
  RuntimeRestartRequired: Boolean;

function RuntimeIsInstalled(): Boolean;
var
  Installed: Cardinal;
  Major: Cardinal;
  Minor: Cardinal;
  Build: Cardinal;
  Revision: Cardinal;
  RequiredMS: Cardinal;
  RequiredLS: Cardinal;
  InstalledMS: Cardinal;
  InstalledLS: Cardinal;
  Key: String;
begin
  Result := False;
  Key := 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64';

  if not RegQueryDWordValue(HKLM64, Key, 'Installed', Installed) then
    Exit;

  if Installed <> 1 then
    Exit;

  if not RegQueryDWordValue(HKLM64, Key, 'Major', Major) then
    Exit;

  if not RegQueryDWordValue(HKLM64, Key, 'Minor', Minor) then
    Exit;

  if not RegQueryDWordValue(HKLM64, Key, 'Bld', Build) then
    Exit;

  if not RegQueryDWordValue(HKLM64, Key, 'Rbld', Revision) then
    Exit;

  if not GetVersionNumbers(
    ExpandConstant('{tmp}\vc_redist.x64.exe'),
    RequiredMS, RequiredLS
  ) then
    Exit;

  InstalledMS := Major * 65536 + Minor;
  InstalledLS := Build * 65536 + Revision;

  Result := (InstalledMS > RequiredMS) or
    ((InstalledMS = RequiredMS) and (InstalledLS >= RequiredLS));
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ResultCode: Integer;
begin
  Result := '';

  ExtractTemporaryFile('vc_redist.x64.exe');

  if RuntimeIsInstalled() then
  begin
    Log('Compatible Visual C++ Runtime is already installed.');
    Exit;
  end;

  WizardForm.StatusLabel.Caption :=
    'Installing Microsoft Visual C++ Runtime...';

  Log('Installing Visual C++ Redistributable.');

  if not ShellExec(
    'runas',
    ExpandConstant('{tmp}\vc_redist.x64.exe'),
    '/install /quiet /norestart',
    '',
    SW_SHOWNORMAL,
    ewWaitUntilTerminated,
    ResultCode
  ) then
  begin
    Result := 'Could not start Visual C++ Runtime installation. Error: ' +
      IntToStr(ResultCode);
    Exit;
  end;

  Log('Visual C++ installation exit code: ' + IntToStr(ResultCode));

  case ResultCode of
    0:
      begin
        if not RuntimeIsInstalled() then
          Result := 'Visual C++ Runtime installation could not be verified.';
      end;

    3010, 1641:
      begin
        RuntimeRestartRequired := True;
      end;

    1638:
      begin
        if not RuntimeIsInstalled() then
          Result := 'A compatible Visual C++ Runtime could not be verified.';
      end;
  else
    Result := 'Visual C++ Runtime installation failed. Error: ' +
      IntToStr(ResultCode);
  end;
end;

function NeedRestart(): Boolean;
begin
  Result := RuntimeRestartRequired;
end;

function CanLaunchNoteBar(): Boolean;
begin
  Result := not RuntimeRestartRequired;
end;