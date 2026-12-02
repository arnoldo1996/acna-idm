; ACNA IDM installer (Inno Setup 6)
; Build with: installer\build-installer.ps1
; Requires the portable package under dist\ACNA_IDM_0.1.0 first.

#define AppName "ACNA IDM"
#define AppVersion "0.1.0"
#define AppPublisher "ACNA Audio"
#define AppExe "ACNA IDM.exe"
#define SourceDir "..\dist\ACNA_IDM_0.1.0"

[Setup]
AppId={{8B0F5C2E-3D4A-4C1B-9E7D-AC0A1D3B0001}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
VersionInfoVersion={#AppVersion}
DefaultDirName={autopf}\ACNA Audio\IDM
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=ACNA_IDM_{#AppVersion}_Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
WizardImageFile=..\Assets\acna-wizard.bmp
WizardSmallImageFile=..\Assets\acna-wizard-small.bmp
SetupIconFile=..\Assets\acna-audio.ico
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName} {#AppVersion}
AllowNoIcons=yes
CloseApplications=yes
RestartApplications=no
ChangesAssociations=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"; Flags: unchecked

[Files]
Source: "{#SourceDir}\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\VST3\ACNA IDM.vst3\*"; DestDir: "{code:GetVst3Dir}\ACNA IDM.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\Documentation\*"; DestDir: "{app}\Documentation"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\Demo\*"; DestDir: "{app}\Demo"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\BUILD_INFO.txt"; DestDir: "{app}"; Flags: ignoreversion

Source: "..\docs\*.docx"; DestDir: "{app}\docs"; Flags: ignoreversion skipifsourcedoesntexist
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\ACNA IDM Manual"; Filename: "{app}\Documentation\ACNA_Idm_Manual_v0.1.0.docx"
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "Launch {#AppName}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; Runtime leftovers only; Documents\ACNA Audio is intentionally preserved.
Type: filesandordirs; Name: "{app}\Documentation"
Type: filesandordirs; Name: "{app}\Demo"
Type: dirifempty; Name: "{app}"

[Code]
// All-users installs write to the shared VST3 folder; per-user installs use the
// per-user VST3 folder so no elevation is needed.
function GetVst3Dir(Param: String): String;
begin
  if IsAdminInstallMode then
    Result := ExpandConstant('{commoncf}\VST3')
  else
    Result := ExpandConstant('{localappdata}\Programs\Common\VST3');
end;

// Show the VST3 location on the finished page so users can point their host at
// it if they use a non-standard plug-in folder.
procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpFinished then
    WizardForm.FinishedLabel.Caption :=
      WizardForm.FinishedLabel.Caption + #13#10#13#10 +
      'VST3 installed to: ' + GetVst3Dir('') + '\ACNA IDM.vst3';
end;
