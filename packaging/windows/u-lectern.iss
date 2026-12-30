; The installer, made from the folder build.sh puts together; build.sh runs it. For the user, without an administrator,
; or for everyone when picked at the start.
#ifndef AppVersion
  #error build.sh gives AppVersion
#endif
#define Build "..\..\build-package"

[Setup]
; the same in every version: an update finds the installed one by it
AppId={{2F5D2AE7-75CD-4E5A-82F6-33A5A2C9D644}
AppName=U-Lectern
AppVersion={#AppVersion}
AppPublisher=suacayipkisi
AppPublisherURL=https://github.com/suacayipkisi/U-Lectern
DefaultDirName={autopf}\U-Lectern
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; the first Windows with ConPTY
MinVersion=10.0.17763
LicenseFile=..\..\LICENSE
SetupIconFile=u-lectern.ico
UninstallDisplayIcon={app}\bin\u-lectern.exe
OutputDir={#Build}
OutputBaseFilename=u-lectern-{#AppVersion}-windows-x86_64-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ChangesEnvironment=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "tr"; MessagesFile: "compiler:Languages\Turkish.isl"

[CustomMessages]
en.AddPath=Add u-lectern to PATH (in a terminal: u-lectern <folder>)
tr.AddPath=u-lectern'i PATH'e ekle (terminalde: u-lectern <klasör>)

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked
Name: "path"; Description: "{cm:AddPath}"

[InstallDelete]
; DLLs of an older version that this one no longer has
Type: files; Name: "{app}\bin\*.dll"

[Files]
Source: "{#Build}\package\u-lectern\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\U-Lectern"; Filename: "{app}\bin\u-lectern.exe"; Parameters: "--start"
Name: "{autodesktop}\U-Lectern"; Filename: "{app}\bin\u-lectern.exe"; Parameters: "--start"; Tasks: desktopicon

[Run]
Filename: "{app}\bin\u-lectern.exe"; Parameters: "--start"; Description: "{cm:LaunchProgram,U-Lectern}"; Flags: nowait postinstall skipifsilent

[Code]
const
  UserKey = 'Environment';
  SystemKey = 'SYSTEM\CurrentControlSet\Control\Session Manager\Environment';

procedure ReadPath(var Root: Integer; var Key, Path: String);
begin
  if IsAdminInstallMode then begin
    Root := HKEY_LOCAL_MACHINE;
    Key := SystemKey;
  end else begin
    Root := HKEY_CURRENT_USER;
    Key := UserKey;
  end;
  if not RegQueryStringValue(Root, Key, 'Path', Path) then
    Path := '';
end;

{ Where Dir is in ';' + Path + ';', or 0. }
function PathPos(Path, Dir: String): Integer;
begin
  Result := Pos(';' + Lowercase(Dir) + ';', ';' + Lowercase(Path) + ';');
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Root: Integer;
  Key, Path, Dir: String;
begin
  if (CurStep <> ssPostInstall) or not WizardIsTaskSelected('path') then
    exit;
  Dir := ExpandConstant('{app}\bin');
  ReadPath(Root, Key, Path);
  if PathPos(Path, Dir) > 0 then
    exit;
  if (Path <> '') and (Path[Length(Path)] <> ';') then
    Path := Path + ';';
  RegWriteExpandStringValue(Root, Key, 'Path', Path + Dir);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Root, At: Integer;
  Key, Path, Dir: String;
begin
  if CurUninstallStep <> usPostUninstall then
    exit;
  Dir := ExpandConstant('{app}\bin');
  ReadPath(Root, Key, Path);
  At := PathPos(Path, Dir);
  if At = 0 then
    exit;
  Path := ';' + Path + ';';
  Delete(Path, At, Length(Dir) + 1);
  RegWriteExpandStringValue(Root, Key, 'Path', Copy(Path, 2, Length(Path) - 2));
end;
