; Inno Setup 6.5+/7 安裝腳本(請以 UTF-8 含 BOM 儲存)
; 用 package.bat 編譯,或用 Inno Setup Compiler 開啟後按 F9。
[Setup]
AppId={{7C1D2A58-3B0E-4E6B-9A57-5E0F6B1C9D42}
AppName=醬倉頡
AppVersion=1.2.0
AppPublisher=醬倉頡
AppCopyright=Copyright (c) 2026 醬倉頡 作者(免費軟體,MIT 授權)
InfoBeforeFile=..\NOTICE.txt
DefaultDirName={autopf}\CangjieIME
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=CangjieIME-Setup
SetupIconFile=..\tsf\cangjie.ico
UninstallDisplayName=醬倉頡 輸入法
UninstallDisplayIcon={app}\x64\CangjieSettings.exe
Compression=lzma2
SolidCompression=yes

[Languages]
Name: "tchinese"; MessagesFile: "ChineseTraditional.isl"

[Files]
; 64 位元 DLL + 設定程式 + 資料(DLL 會從自己所在的資料夾讀取資料檔)
Source: "..\build64\Release\CangjieIME.dll"; DestDir: "{app}\x64"; Flags: ignoreversion regserver 64bit restartreplace uninsrestartdelete
Source: "..\build64\Release\CangjieSettings.exe"; DestDir: "{app}\x64"; Flags: ignoreversion
Source: "..\data\cangjie5.txt"; DestDir: "{app}\x64"; Flags: ignoreversion
Source: "..\data\cangjie3.txt"; DestDir: "{app}\x64"; Flags: ignoreversion
Source: "..\data\phrases.txt"; DestDir: "{app}\x64"; Flags: ignoreversion
; 32 位元 DLL + 設定程式 + 資料(給 32 位元應用程式使用)
Source: "..\build32\Release\CangjieIME.dll"; DestDir: "{app}\x86"; Flags: ignoreversion regserver 32bit restartreplace uninsrestartdelete
Source: "..\build32\Release\CangjieSettings.exe"; DestDir: "{app}\x86"; Flags: ignoreversion
Source: "..\data\cangjie5.txt"; DestDir: "{app}\x86"; Flags: ignoreversion
Source: "..\data\cangjie3.txt"; DestDir: "{app}\x86"; Flags: ignoreversion
Source: "..\data\phrases.txt"; DestDir: "{app}\x86"; Flags: ignoreversion

; 版權與授權文件
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\NOTICE.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\data\LICENSE-DATA-LGPL-3.0.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\醬倉頡 設定"; Filename: "{app}\x64\CangjieSettings.exe"

[Run]
; 以「原本登入的使用者」身分把輸入法加入他的輸入法清單(Windows 設定 > 語言與區域 > 鍵盤 才看得到)
Filename: "{app}\x64\CangjieSettings.exe"; Parameters: "/enable"; Flags: runasoriginaluser waituntilterminated runhidden
Filename: "{app}\x64\CangjieSettings.exe"; Description: "開啟醬倉頡設定視窗(&S)"; Flags: postinstall nowait skipifsilent runasoriginaluser unchecked

[UninstallRun]
Filename: "{app}\x64\CangjieSettings.exe"; Parameters: "/disable"; RunOnceId: "DisableJiangCangjie"; Flags: runhidden

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    MsgBox('醬倉頡已安裝完成。' + #13#10 + #13#10 +
           '請到「設定 > 時間與語言 > 語言與區域 > 中文(繁體,台灣) > 語言選項 > 鍵盤」確認「醬倉頡」與「醬倉頡 簡易」兩個項目都在清單中,' +
           '之後用 Win+空白鍵 切換輸入法(要打簡易就選「醬倉頡 簡易」)。' + #13#10 +
           '若清單沒有出現,請登出後再登入一次。', mbInformation, MB_OK);
end;
