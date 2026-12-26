; Fortuan-Windows.exe: the installer of the Windows download (Inno Setup 6.7).
; Built by make_installer.ps1 from the same folder the update zip carries, so an installed copy and an unzipped one
; hold the same files and the app's own updater keeps working: it installs for the current user, into a folder that
; user may write in, and never asks for an administrator.
;   ISCC /DAppName=Fortuan /DAppVersion=1.864 /DFileVersion=1.864.0.900 /DSrc=<unzipped folder> /DOutDir=<dir> fortuan.iss
#ifndef AppName
  #define AppName "Fortuan"
#endif
#ifndef AppVersion
  #define AppVersion "0.0"
#endif
#ifndef FileVersion
  #define FileVersion "0.0.0.0"
#endif
#ifndef OutDir
  #define OutDir "."
#endif
#define Exe "Fortuan Native.exe"
#define Song "Fortuan.Song"

[Setup]
; Never change AppId: Windows knows an installed Fortuan by it, and a new installer replaces the old copy through it.
AppId={{1D1F54B1-8C46-4AAA-A85C-72A0E8ABECE4}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Fortuan
AppPublisherURL=https://github.com/Fortuan-Audio/Fortuan
AppSupportURL=https://github.com/Fortuan-Audio/Fortuan/issues
AppCopyright=GPL-3.0-or-later
VersionInfoVersion={#FileVersion}
VersionInfoDescription={#AppName} Setup
DefaultDirName={autopf}\{#AppName}
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=commandline
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#OutDir}
OutputBaseFilename=Fortuan-Windows
Compression=lzma2/max
SolidCompression=yes
SetupIconFile=..\..\..\native\app\res\icon\icon.ico
UninstallDisplayIcon={app}\{#Exe}
UninstallDisplayName={#AppName}
WizardStyle=modern dark
WizardImageFile=art\side-100.png,art\side-125.png,art\side-150.png,art\side-175.png,art\side-200.png
WizardSmallImageFile=art\small-100.png,art\small-125.png,art\small-150.png,art\small-175.png,art\small-200.png
DisableWelcomePage=no
DisableDirPage=no
DisableProgramGroupPage=yes
DisableReadyPage=yes
AllowNoIcons=yes
ChangesAssociations=yes
CloseApplications=yes
RestartApplications=no
ShowLanguageDialog=no

[Messages]
WelcomeLabel1={#AppName} {#AppVersion}
WelcomeLabel2=A free and open source DAW.%n%nIt is installed just for you, so Windows does not ask for an administrator and {#AppName} can keep itself up to date.
FinishedHeadingLabel={#AppName} is installed
FinishedLabel=It is in the Start menu. To remove it later: Settings, Apps, {#AppName}.
FinishedLabelNoIcons=To remove it later: Settings, Apps, {#AppName}.

[Tasks]
Name: desktopicon; Description: "Shortcut on the desktop"
Name: assoc; Description: "Open songs (.421) with {#AppName}"

[Files]
Source: "{#Src}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#Exe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#Exe}"; Tasks: desktopicon

[Registry]
; a song opens with a double-click and shows Fortuan's icon; removed again with the program
Root: HKA; Subkey: "Software\Classes\.421\OpenWithProgids"; ValueType: string; ValueName: "{#Song}"; ValueData: ""; Flags: uninsdeletevalue; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\{#Song}"; ValueType: string; ValueName: ""; ValueData: "Fortuan song"; Flags: uninsdeletekey; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\{#Song}\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#Exe},0"; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\{#Song}\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#Exe}"" ""%1"""; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\Applications\{#Exe}\SupportedTypes"; ValueType: string; ValueName: ".421"; ValueData: ""; Flags: uninsdeletekey; Tasks: assoc

[Run]
Filename: "{app}\{#Exe}"; Description: "Open {#AppName} now"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; what the app's own updates added after the install
Type: filesandordirs; Name: "{app}"

[Code]
// One page: Welcome with an Install button. The folder and the two tick boxes show only after "Options".
var
  ShowOptions: Boolean;
  Options: TNewStaticText;

procedure OptionsClick(Sender: TObject);
begin
  ShowOptions := True;
  WizardForm.NextButton.OnClick(WizardForm.NextButton);
end;

procedure InitializeWizard;
begin
  Options := TNewStaticText.Create(WizardForm);
  Options.Parent := WizardForm.WelcomePage;
  Options.Caption := 'Options';
  Options.Cursor := crHand;
  Options.Font.Style := [fsUnderline];
  Options.Left := WizardForm.WelcomeLabel2.Left;
  Options.Top := WizardForm.WelcomePage.ClientHeight - ScaleY(36);
  Options.OnClick := @OptionsClick;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (not ShowOptions) and ((PageID = wpSelectDir) or (PageID = wpSelectTasks));
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpWelcome) and (not ShowOptions) then
    WizardForm.NextButton.Caption := SetupMessage(msgButtonInstall);
end;
