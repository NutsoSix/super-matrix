; Super Matrix installer (Inno Setup 6.7+).
;
; Installs, from release\SuperMatrix-v<version> (the same files as the ZIP):
;   * SuperMatrix.vst3                    -> VST3 folder (own page)
;   * SuperMatrix.exe (standalone, ASIO)  -> app folder (optional)
;   * USER_MANUAL.md                      -> app folder\Documentation
;
; "Install for all users" (admin, default) uses Common Files\VST3 and Program
; Files. "Install for me only" uses %LOCALAPPDATA%\Programs\Common\VST3 (the VST3
; per-user folder) and needs no admin.
;
; Dark wizard in the synth's colours. Artwork: Installer\wizard_*.png and
; Assets\icon.ico, built by Assets\src\make_assets.py.
;
; Compile:  "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" SuperMatrix.iss
; Silent test install (no admin, nothing in the real folders):
;   Setup.exe /VERYSILENT /CURRENTUSER /DIR=<dir> /VST3DIR=<dir>

#define ProductName "Super Matrix"
#define AppVersion "0.3.2"
#define CompanyName "NutsoSix"
#define AppURL "https://github.com/NutsoSix/super-matrix"
#define Root "..\..\.."
#define Rel Root + "\release\SuperMatrix-v" + AppVersion
#define ExeName "SuperMatrix.exe"
#define Vst3Name "SuperMatrix.vst3"

[Setup]
AppId={{9C2F8A4E-278C-4F76-B689-FDA82702C98C}
AppName={#ProductName}
AppVersion={#AppVersion}
AppVerName={#ProductName} {#AppVersion}
AppPublisher={#CompanyName}
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}
DefaultDirName={autopf}\{#CompanyName}\{#ProductName}
DefaultGroupName={#ProductName}
DisableProgramGroupPage=yes
DisableDirPage=no
DisableWelcomePage=no
AlwaysShowDirOnReadyPage=yes
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog commandline
OutputDir={#Root}\release
OutputBaseFilename=SuperMatrix-{#AppVersion}-Windows-Setup
LicenseFile=..\Documentation\LICENSE.txt
SetupIconFile=..\Assets\icon.ico
UninstallDisplayIcon={app}\icon.ico
UninstallDisplayName={#ProductName} {#AppVersion}
Compression=lzma2/ultra64
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.vst3
WizardStyle=modern dark
WizardBackColor=#0D0F12
WizardImageFile=wizard_side@1x.png,wizard_side@2x.png,wizard_side@3x.png
WizardSmallImageFile=wizard_small@1x.png,wizard_small@2x.png,wizard_small@3x.png
WizardSizePercent=110
VersionInfoVersion={#AppVersion}.0
VersionInfoCompany={#CompanyName}
VersionInfoDescription={#ProductName} installer
VersionInfoProductName={#ProductName}
VersionInfoProductVersion={#AppVersion}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
WelcomeLabel1=Super Matrix {#AppVersion}
WelcomeLabel2=32-voice analog-style polysynth on the Oberheim Matrix voice.%n%n  •  Matrix-6 / 1000 voice + Matrix-12 / Xpander extensions%n  •  15-mode VCF, 5 envelopes, 5 LFOs, 20-path matrix%n  •  Loads Matrix-6/6R/1000 and Matrix-12/Xpander .syx / .mid%n  •  Everything on one page, no menu diving%n  •  Standalone app with ASIO%n%nClose your DAW before continuing, so the plugin can be replaced.
SelectDirLabel3=Setup will install the standalone app and the manual into this folder. (The VST3 plugin gets its own page next.)

[Types]
Name: "full"; Description: "Full: VST3 plugin + standalone app"
Name: "plugins"; Description: "VST3 plugin only"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 instrument: Super Matrix"; Types: full plugins custom; Flags: fixed
Name: "standalone"; Description: "Standalone app (ASIO / Windows Audio)"; Types: full custom

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut for the standalone app"; GroupDescription: "{cm:AdditionalIcons}"; Components: standalone

[InstallDelete]
Type: filesandordirs; Name: "{code:GetVst3Dir}\{#Vst3Name}"

[Files]
Source: "{#Rel}\VST3\{#Vst3Name}\*"; DestDir: "{code:GetVst3Dir}\{#Vst3Name}"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Rel}\Standalone\{#ExeName}"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "..\Assets\icon.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Rel}\USER_MANUAL.md"; DestDir: "{app}\Documentation"; Flags: ignoreversion
Source: "..\Documentation\LICENSE.txt"; DestDir: "{app}\Documentation"; Flags: ignoreversion
Source: "..\Documentation\THIRD_PARTY_LICENSES.md"; DestDir: "{app}\Documentation"; Flags: ignoreversion
Source: "..\CHANGELOG.md"; DestDir: "{app}\Documentation"; Flags: ignoreversion

[Icons]
Name: "{group}\{#ProductName}"; Filename: "{app}\{#ExeName}"; Components: standalone
Name: "{group}\User manual"; Filename: "{app}\Documentation\USER_MANUAL.md"
Name: "{group}\Uninstall {#ProductName}"; Filename: "{uninstallexe}"; IconFilename: "{app}\icon.ico"
Name: "{autodesktop}\{#ProductName}"; Filename: "{app}\{#ExeName}"; Components: standalone; Tasks: desktopicon

[Run]
Filename: "{app}\{#ExeName}"; Description: "Launch the Super Matrix standalone"; Flags: postinstall skipifsilent nowait unchecked; Components: standalone
Filename: "{code:GetVst3Dir}"; Description: "Open the VST3 folder"; Flags: postinstall skipifsilent shellexec nowait unchecked
Filename: "{app}\Documentation\USER_MANUAL.md"; Description: "Read the user manual"; Flags: postinstall skipifsilent shellexec nowait unchecked

[UninstallDelete]
Type: dirifempty; Name: "{app}\Documentation"
Type: dirifempty; Name: "{app}"

[Code]
var
  Vst3Page: TInputDirWizardPage;

function DefaultVst3Dir: String;
begin
  if IsAdminInstallMode then
    Result := ExpandConstant('{commoncf64}\VST3')
  else
    Result := ExpandConstant('{localappdata}\Programs\Common\VST3');
end;

procedure InitializeWizard;
var
  Initial: String;
begin
  Vst3Page := CreateInputDirPage(wpSelectDir,
    'VST3 Plugin Folder',
    'Where should the Super Matrix VST3 be installed?',
    'Setup will install "{#Vst3Name}" into this folder.' + #13#10#13#10 +
    'The standard VST3 folder is scanned by every DAW. If you choose another folder, ' +
    'add it to your DAW''s plugin paths.',
    False, '');
  Vst3Page.Add('VST3 folder:');
  Initial := ExpandConstant('{param:VST3DIR|}');
  if Initial = '' then
    Initial := GetPreviousData('Vst3Dir', DefaultVst3Dir);
  Vst3Page.Values[0] := Initial;
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'Vst3Dir', Vst3Page.Values[0]);
end;

function GetVst3Dir(Param: String): String;
begin
  Result := RemoveBackslashUnlessRoot(Vst3Page.Values[0]);
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo,
  MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := 'Install locations:' + NewLine +
            Space + 'VST3 plugin:  ' + GetVst3Dir('') + NewLine +
            Space + 'App and manual:  ' + ExpandConstant('{app}') + NewLine;
  if MemoTypeInfo <> '' then Result := Result + NewLine + MemoTypeInfo + NewLine;
  if MemoComponentsInfo <> '' then Result := Result + NewLine + MemoComponentsInfo + NewLine;
  if MemoTasksInfo <> '' then Result := Result + NewLine + MemoTasksInfo + NewLine;
end;

procedure CurPageChanged(CurPageID: Integer);
var
  Text: String;
begin
  if CurPageID = wpFinished then
  begin
    Text := 'Super Matrix {#AppVersion} is installed.' + #13#10#13#10 +
            'VST3 instrument:' + #13#10 + '    ' + AddBackslash(GetVst3Dir('')) + '{#Vst3Name}' + #13#10#13#10;
    if WizardIsComponentSelected('standalone') then
      Text := Text + 'Standalone app (pick your ASIO interface and MIDI keyboard in Options > Audio/MIDI Settings):' + #13#10 +
              '    ' + ExpandConstant('{app}\{#ExeName}') + #13#10#13#10;
    Text := Text + 'Rescan plugins in your DAW to find Super Matrix.';
    WizardForm.FinishedLabel.Caption := Text;
    WizardForm.AdjustLabelHeight(WizardForm.FinishedLabel);
    WizardForm.RunList.Top := WizardForm.FinishedLabel.Top + WizardForm.FinishedLabel.Height + ScaleY(10);
    WizardForm.RunList.Height := WizardForm.FinishedPage.ClientHeight - WizardForm.RunList.Top - ScaleY(4);
  end;
end;
