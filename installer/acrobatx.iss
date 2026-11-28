; Inno Setup script for AcrobatX PDF Studio
; Built by CI with: ISCC.exe /DAppArch=x64 /DBinDir=... installer/acrobatx.iss

#ifndef AppArch
#define AppArch "x64"
#endif

#ifndef BinDir
#define BinDir "..\stage\bin"
#endif

#if AppArch == "x64"
#define ArchName "64-bit"
#define DefaultDirName "{pf}\AcrobatX PDF Studio"
#else
#define ArchName "32-bit"
#define DefaultDirName "{pf32}\AcrobatX PDF Studio"
#endif

[Setup]
AppId={{D932D6BD-4C64-49A6-8303-6BDEC6EB9725}
AppName=AcrobatX PDF Studio
AppVersion=1.0.0
AppVerName=AcrobatX PDF Studio 1.0.0 ({#ArchName})
AppPublisher=AcrobatX Project
DefaultDirName={#DefaultDirName}
DefaultGroupName=AcrobatX PDF Studio
UninstallDisplayName=AcrobatX PDF Studio
UninstallDisplayIcon={app}\AcrobatX.exe
SetupIconFile=../resources/icons/app/acrobatx.ico
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed={#AppArch}
PrivilegesRequiredOverridesAllowed=dialog
OutputDir=.
OutputBaseFilename=AcrobatX-PDF-Studio-Setup-{#AppArch}
ChangesAssociations=yes

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"
; Deliberately unchecked: the user must opt in to changing the default PDF application.
Name: "pdfassociation"; Description: "Set AcrobatX as the default PDF viewer"; \
    GroupDescription: "File associations:"; Flags: unchecked

[Files]
Source: "{#BinDir}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\AcrobatX PDF Studio"; Filename: "{app}\AcrobatX.exe"
Name: "{group}\Uninstall AcrobatX PDF Studio"; Filename: "{uninstallexe}"
Name: "{autodesktop}\AcrobatX PDF Studio"; Filename: "{app}\AcrobatX.exe"; Tasks: desktopicon

[Registry]
; Only written when the user explicitly opts in via the task above.
Root: HKCU; Subkey: "Software\Classes\AcrobatXPDFStudio.Document"; \
    ValueType: string; ValueData: "AcrobatX PDF Studio Document"; Tasks: pdfassociation
Root: HKCU; Subkey: "Software\Classes\AcrobatXPDFStudio.Document\shell\open\command"; \
    ValueType: string; ValueData: """{app}\AcrobatX.exe"" ""%1"""; Tasks: pdfassociation
Root: HKCU; Subkey: "Software\Classes\AcrobatXPDFStudio.Document\DefaultIcon"; \
    ValueType: string; ValueData: """{app}\AcrobatX.exe,0"""; Tasks: pdfassociation
Root: HKCU; Subkey: "Software\Classes\.pdf"; \
    ValueType: string; ValueData: "AcrobatXPDFStudio.Document"; Tasks: pdfassociation; \
    Flags: uninsdeletevalue

[Run]
Filename: "{app}\AcrobatX.exe"; Description: "{cm:LaunchProgram,AcrobatX PDF Studio}"; \
    Flags: nowait postinstall skipifsilent

[Code]
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  CurrentDefault: string;
begin
  if CurUninstallStep = usUninstall then
  begin
    if RegQueryStringValue(HKEY_CURRENT_USER, 'Software\Classes\.pdf', '', CurrentDefault) then
    begin
      if CurrentDefault = 'AcrobatXPDFStudio.Document' then
        RegDeleteValue(HKEY_CURRENT_USER, 'Software\Classes\.pdf', '');
    end;
    RegDeleteKeyIncludingSubkeys(HKEY_CURRENT_USER, 'Software\Classes\AcrobatXPDFStudio.Document');
  end;
end;
