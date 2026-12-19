; Inputs are supplied by Build-Setup.ps1. Keep the AppId stable for upgrades.
[Setup]
AppId=BreakPointHarbourClub
AppName=Break Point
AppVersion={#GameVersion}
AppVerName=Break Point {#GameVersion}
VersionInfoVersion={#GameVersion}.0
AppPublisher=Break Point
AppPublisherURL=https://github.com/agoodquant/BreakPoint
AppSupportURL=https://github.com/agoodquant/BreakPoint/issues
AppUpdatesURL=https://github.com/agoodquant/BreakPoint/releases/latest
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\Break Point
DisableProgramGroupPage=yes
DisableWelcomePage=no
DisableReadyPage=yes
LicenseFile={#GameRoot}\EULA.txt
UninstallDisplayName=Break Point
UninstallDisplayIcon={app}\BreakPoint.ico
SetupIconFile={#Artwork}\BreakPoint.ico
WizardStyle=modern
WizardImageFile={#Artwork}\Court.png
WizardSmallImageFile={#Artwork}\Ball.png
OutputBaseFilename=BreakPoint-Setup
Compression=lzma2/fast
SolidCompression=no

[Messages]
WelcomeLabel1=Welcome to Break Point
WelcomeLabel2=Harbour Club  /  Windows x64%n%nPlay a singles match, enter the Harbour Cup or practise a stroke. Everything runs on this PC.%n%nSetup adds Break Point to your Start menu. Your records and settings stay separate from the game files.
FinishedHeadingLabel=Ready to play
FinishedLabel=Find Break Point in the Start menu. Press F1 in the game for controls, or F11 for full screen.

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Shortcuts"; Flags: unchecked

[Files]
Source: "{#GameRoot}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs
Source: "{#Artwork}\BreakPoint.ico"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{userprograms}\Break Point"; Filename: "{app}\BreakPoint.exe"; WorkingDir: "{app}"; IconFilename: "{app}\BreakPoint.ico"
Name: "{userdesktop}\Break Point"; Filename: "{app}\BreakPoint.exe"; WorkingDir: "{app}"; IconFilename: "{app}\BreakPoint.ico"; Tasks: desktopicon

[Run]
; The Unreal bootstrapper checks for the bundled VC++ runtime on first launch.
Filename: "{app}\BreakPoint.exe"; WorkingDir: "{app}"; Description: "&Play Break Point"; Flags: postinstall nowait skipifsilent
Filename: "{app}\PLAY.txt"; Description: "Open the &controls guide"; Flags: postinstall shellexec nowait skipifsilent unchecked
