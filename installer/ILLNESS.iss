#define MyAppName "ILLNESS"
#define MyAppVersion "0.1.0"
#define MyAppPublisher "Hunterice"

[Setup]
AppId={{A8F0E94A-9C3B-4D38-8D9A-1A11E5500001}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={commoncf}\VST3
DisableDirPage=no
UsePreviousAppDir=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
OutputDir=..\build\installer-output
OutputBaseFilename=ILLNESS-Setup-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
Uninstallable=yes
CloseApplications=yes
RestartApplications=no

[Files]
; Copy the complete VST3 bundle, including Contents, binaries and resources.
; The selected directory may be on C:, D:, E:, F: or another mounted drive.
Source: "..\build\ILLNESS_artefacts\Release\VST3\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Code]
function NextButtonClick(CurPageID: Integer): Boolean;
var
  DriveRoot: string;
begin
  Result := True;
  if CurPageID = wpSelectDir then
  begin
    DriveRoot := ExtractFileDrive(WizardDirValue);
    if (DriveRoot = '') or (not DirExists(DriveRoot + '\')) then
    begin
      MsgBox('The selected drive is not available. Choose an existing drive and folder.', mbError, MB_OK);
      Result := False;
    end;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  StandardVST3Path: string;
begin
  if CurStep = ssPostInstall then
  begin
    StandardVST3Path := ExpandConstant('{commoncf}\VST3');
    if CompareText(ExpandConstant('{app}'), StandardVST3Path) <> 0 then
      MsgBox('ILLNESS was installed to a custom folder. Add that folder to your DAW VST3 search paths, then rescan plugins. The default VST3 folder is used automatically by most Windows DAWs.', mbInformation, MB_OK);
  end;
end;
