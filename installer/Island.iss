[Setup]
AppId={{836571AC-94C7-41AB-A15F-CFE534F1D150}
AppName=Jarvis Island
AppVersion={#IslandVersion}
VersionInfoVersion={#IslandVersion}.0
AppPublisher=Jarvis Island
DefaultDirName={localappdata}\Programs\Jarvis Island
DefaultGroupName=Jarvis Island
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.22000
DisableDirPage=no
SetupIconFile=..\src\island.ico
UninstallDisplayIcon={app}\JarvisIsland.exe
OutputDir=..\dist
OutputBaseFilename=JarvisIsland_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
AppMutex=Local\JarvisIsland.v1
CloseApplications=yes
RestartApplications=no
[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
[CustomMessages]
en.Startup=Start Jarvis Island with Windows
ru.Startup=Запускать Jarvis Island вместе с Windows
en.Purge=Delete local Jarvis Island preferences, history and logs?
ru.Purge=Удалить настройки, историю и журналы Jarvis Island?
[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked
Name: "startup"; Description: "{cm:Startup}"; Flags: unchecked
[Files]
Source: "..\build\Release\JarvisIsland.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{group}\Jarvis Island"; Filename: "{app}\JarvisIsland.exe"
Name: "{userdesktop}\Jarvis Island"; Filename: "{app}\JarvisIsland.exe"; Tasks: desktopicon
[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "JarvisIsland"; ValueData: """{app}\JarvisIsland.exe"""; Tasks: startup; Flags: uninsdeletevalue
[Run]
Filename: "{app}\JarvisIsland.exe"; Description: "{cm:LaunchProgram,Jarvis Island}"; Flags: nowait postinstall skipifsilent
[Code]
procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  Folder: String;
begin
  if Step = usPostUninstall then begin
    RegDeleteValue(HKCU,'Software\Microsoft\Windows\CurrentVersion\Run','JarvisIsland');
    if not UninstallSilent then
      if MsgBox(ExpandConstant('{cm:Purge}'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then begin
        Folder := ExpandConstant('{localappdata}\JarvisIsland\');
        DeleteFile(Folder+'settings.ini');
        DeleteFile(Folder+'backup.ini');
        DeleteFile(Folder+'events.log');
        DeleteFile(Folder+'sessions.tsv');
        RemoveDir(Folder);
      end;
  end;
end;
