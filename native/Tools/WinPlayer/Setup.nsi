; Unicode user installation. The release script generates an exact allow-list
; for the payload. Never recursively remove the installation or user profile.
Unicode true
RequestExecutionLevel user
ManifestDPIAware true
ManifestSupportedOS all
SetCompressor /FINAL zlib
SetDatablockOptimize on
CRCCheck force
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
Name "掠空 Airshift 0.2.16"
OutFile "Setup-unsigned.exe"
BrandingText "AIRSHIFT    /    Ts1ngyun     ·     0.2.16"
InstallDir "$LOCALAPPDATA\Programs\Airshift\0.2.16"
ShowInstDetails nevershow
ShowUninstDetails nevershow
VIProductVersion "0.2.16.0"
VIAddVersionKey /LANG=2052 "ProductName" "Airshift"
VIAddVersionKey /LANG=2052 "CompanyName" "Ts1ngyun"
VIAddVersionKey /LANG=2052 "FileDescription" "掠空 Airshift 安装程序"
VIAddVersionKey /LANG=2052 "FileVersion" "0.2.16.0"
VIAddVersionKey /LANG=2052 "ProductVersion" "0.2.16"
VIAddVersionKey /LANG=2052 "LegalCopyright" "Airshift contributors / Ts1ngyun"
!define REGKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\AirshiftNative0216"
!define SHORTCUT "掠空 Airshift 0.2.16.lnk"
!define MUI_ICON "Application.ico"
!define MUI_UNICON "Application.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "安装掠空 Airshift"
!define MUI_WELCOMEPAGE_TEXT "Windows x64 试飞版   /   0.2.16$\r$\n$\r$\n包含霜湾群岛和九项训练。攀升与航天基地可在机库按 G 另行安装。$\r$\n$\r$\n本程序只为当前用户安装。新版机库需要 Microsoft Edge WebView2 运行时。安装过程不联网，也不修改系统信任设置。$\r$\n$\r$\n发布者 Ts1ngyun 使用自签名证书。请核对安装包的来源和 SHA-256。"
!define MUI_LICENSEPAGE_CHECKBOX
!define MUI_LICENSEPAGE_TEXT_TOP "请阅读游玩须知、许可范围和工坊免责声明。完整文件随游戏提供。"
!define MUI_LICENSEPAGE_CHECKBOX_TEXT "我已阅读并同意以上内容"
!define MUI_INSTFILESPAGE_FINISHHEADER_TEXT "安装完成"
!define MUI_FINISHPAGE_RUN "$INSTDIR\Airshift.exe"
!define MUI_FINISHPAGE_RUN_TEXT "开始试飞"
!define MUI_FINISHPAGE_RUN_NOTCHECKED
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\Play-Windows.txt"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "查看操作说明"
!define MUI_FINISHPAGE_SHOWREADME_NOTCHECKED
!define MUI_FINISHPAGE_TEXT "在开始菜单搜索 Airshift 即可启动。首次进入请阅读游戏内须知。$\r$\n$\r$\n设置、回放、涂装和地图单独存放在当前用户目录，卸载时会保留。"
!define MUI_UNCONFIRMPAGE_TEXT_TOP "卸载掠空 Airshift 0.2.16 的安装文件和快捷方式。个人设置、回放及工坊作品将保留。卸载前请退出游戏。"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "ReadFirst.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH
!insertmacro MUI_LANGUAGE "SimpChinese"
!uninstfinalize '"${PYTHON}" "${SIGN}" "%1" uninstall' = 0

Function .onInit
  SetShellVarContext current
  SetRegView 64
  StrCpy $INSTDIR "$LOCALAPPDATA\Programs\Airshift\0.2.16"
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "此版本需要 Windows x64 系统。"
    Abort
  ${EndIf}
FunctionEnd
Function un.onInit
  SetShellVarContext current
  SetRegView 64
  ${If} $INSTDIR != "$LOCALAPPDATA\Programs\Airshift\0.2.16"
    MessageBox MB_ICONSTOP "安装位置已更改，未移除文件。"
    Abort
  ${EndIf}
  IfFileExists "$INSTDIR\Airshift-0216.install" +3 0
    MessageBox MB_ICONSTOP "无法确认安装目录，未移除文件。"
    Abort
FunctionEnd

Section "掠空 Airshift 0.2.16 （必选）" Core
  SectionIn RO
  SetRegView 64
  StrCpy $INSTDIR "$LOCALAPPDATA\Programs\Airshift\0.2.16"
  IfFileExists "$INSTDIR\Airshift-0216.install" upgrade 0
  IfFileExists "$INSTDIR\*.*" conflict install
  conflict:
    MessageBox MB_ICONSTOP "安装目录中已有其他文件。请先检查 $INSTDIR ，本次未替换文件。"
    Abort
  upgrade:
    MessageBox MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2 "已安装此版本。确认已退出游戏，重新安装程序文件？个人存档将保留。" /SD IDNO IDYES install
    Abort
  install:
  FindWindow $0 "AirshiftNative0216"
  ${If} $0 != 0
    MessageBox MB_ICONSTOP "请先退出已打开的掠空，再运行安装程序。"
    Abort
  ${EndIf}
  SetOutPath "$INSTDIR"
  FileOpen $0 "$INSTDIR\Airshift-0216.install" w
  FileWrite $0 "Ts1ngyun / Airshift / native 0.2.16"
  FileClose $0
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  !include "payload.nsh"
  SetOutPath "$INSTDIR"
  CreateShortcut "$SMPROGRAMS\${SHORTCUT}" "$INSTDIR\Airshift.exe"
  WriteRegStr HKCU "${REGKEY}" "DisplayName" "掠空 Airshift 0.2.16"
  WriteRegStr HKCU "${REGKEY}" "DisplayVersion" "0.2.16"
  WriteRegStr HKCU "${REGKEY}" "Publisher" "Ts1ngyun"
  WriteRegStr HKCU "${REGKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${REGKEY}" "DisplayIcon" "$INSTDIR\Airshift.exe"
  WriteRegStr HKCU "${REGKEY}" "URLInfoAbout" "https://github.com/Ts1ngyun/Airshift"
  WriteRegStr HKCU "${REGKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKCU "${REGKEY}" "EstimatedSize" ${SIZEKB}
  WriteRegDWORD HKCU "${REGKEY}" "NoModify" 1
  WriteRegDWORD HKCU "${REGKEY}" "NoRepair" 1
SectionEnd
Section /o "创建桌面快捷方式" Desktop
  SetOutPath "$INSTDIR"
  CreateShortcut "$DESKTOP\${SHORTCUT}" "$INSTDIR\Airshift.exe"
  WriteRegDWORD HKCU "${REGKEY}" "DesktopLink" 1
SectionEnd
!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
!insertmacro MUI_DESCRIPTION_TEXT ${Core} "安装游戏和开始菜单快捷方式。无需管理员权限。"
!insertmacro MUI_DESCRIPTION_TEXT ${Desktop} "在当前用户的桌面创建启动快捷方式。"
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  FindWindow $0 "AirshiftNative0216"
  ${If} $0 != 0
    MessageBox MB_ICONSTOP "请先退出掠空。"
    Abort
  ${EndIf}
  SetRegView 64
  ReadRegDWORD $0 HKCU "${REGKEY}" "DesktopLink"
  ${If} $0 = 1
    Delete "$DESKTOP\${SHORTCUT}"
  ${EndIf}
  Delete "$SMPROGRAMS\${SHORTCUT}"
  !include "remove.nsh"
  Delete "$INSTDIR\Airshift-0216.install"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "${REGKEY}"
SectionEnd
