; The practice installer of the computer check: one text file, packed by Inno Setup as GOG packs its games
; (5.6, the version GOG's Dark Sun installers have). The test only unpacks it and never runs it.
[Setup]
AppName=Practice installer for the Dark Sun Recompiled test
AppVersion=1
DefaultDirName={userdocs}\Dark Sun Recompiled practice
PrivilegesRequired=lowest
Uninstallable=no
OutputDir=files
OutputBaseFilename=practice-installer
Compression=lzma2
[Files]
Source: "inside.txt"; DestDir: "{app}"
