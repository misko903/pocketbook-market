; The installer for Windows: finds the reader connected over USB and copies the market to it.
; It changes nothing in Windows itself, so it needs no administrator and has no uninstaller.
; makensis -DVERSION=0.7.3 -DPACKAGE=<folder that holds applications> -DOUT=<absolute path of the .exe> tools/windows/setup.nsi
Unicode true
!include MUI2.nsh
!include LogicLib.nsh
!include nsDialogs.nsh

!ifndef VERSION
  !define VERSION dev
!endif
!searchparse /noerrors "${VERSION}" "" V1 "." V2 "." V3
!ifndef V3
  !define NUMBERS 0.0.0.0
!else
  !define NUMBERS "${V1}.${V2}.${V3}.0"
!endif

Name "PB Community Market"
Caption "PB Community Market ${VERSION}"
BrandingText "github.com/misko903/pocketbook-market"
OutFile "${OUT}"
RequestExecutionLevel user
SetCompressor /SOLID lzma
ManifestDPIAware true
ManifestSupportedOS all
AllowSkipFiles off
ShowInstDetails nevershow
SetOverwrite on
InstallDir "$TEMP"  ; never used: the files go to $Reader
VIProductVersion "${NUMBERS}"
VIAddVersionKey /LANG=0 ProductName "PB Community Market"
VIAddVersionKey /LANG=0 FileDescription "Installs PB Community Market on a PocketBook reader"
VIAddVersionKey /LANG=0 FileVersion "${VERSION}"
VIAddVersionKey /LANG=0 ProductVersion "${VERSION}"
VIAddVersionKey /LANG=0 LegalCopyright "misko903, GPL-3.0"

!define DRIVE_REMOVABLE 2
!define DRIVE_FIXED 3
!define NEEDED_KB 8192

Var Reader    ; the chosen drive, "E:"
Var Drives    ; what the list shows now: to change it only when a drive comes or goes
Var Found     ; the same, while looking
Var Scanned   ; the drive being looked at
Var Kind      ; of $Scanned: "reader", "other" or ""
Var Label
Var Combo
Var Status
Var Next

!define MUI_ICON market.ico
!define MUI_WELCOMEFINISHPAGE_BITMAP side.bmp
!define MUI_ABORTWARNING
!define MUI_CUSTOMFUNCTION_GUIINIT guiInit

!define MUI_WELCOMEPAGE_TITLE "$(T_WELCOME)"
!define MUI_WELCOMEPAGE_TEXT "$(T_ABOUT)"
!insertmacro MUI_PAGE_WELCOME
Page custom choose chosen
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "$(T_DONE)"
!define MUI_FINISHPAGE_TEXT_LARGE
!define MUI_FINISHPAGE_TEXT "$(T_AFTER)"
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "$(T_EJECT)"
!define MUI_FINISHPAGE_RUN_FUNCTION eject
!insertmacro MUI_PAGE_FINISH

; The first one is used when Windows speaks none of them
!insertmacro MUI_LANGUAGE English
!insertmacro MUI_LANGUAGE Czech
!insertmacro MUI_LANGUAGE French
!insertmacro MUI_LANGUAGE German
!insertmacro MUI_LANGUAGE Italian
!insertmacro MUI_LANGUAGE Polish
!insertmacro MUI_LANGUAGE Slovak
!insertmacro MUI_LANGUAGE Spanish
!include texts.nsh

Function .onInit
  IfSilent 0 +3
    SetErrorLevel 2  ; somebody has to choose the reader
    Quit
  System::Call 'kernel32::SetErrorMode(i 1)'  ; no "insert a disk" for an empty card reader
FunctionEnd

Function guiInit
  GetDlgItem $Next $HWNDPARENT 1
FunctionEnd

; Sets $Kind and $Label of the drive $Scanned. A reader has the folders of its firmware in the
; root. One with user profiles has no system\config there (seen on a PB634); system\profiles may be on a card too.
Function look
  Push $0
  Push $1
  StrCpy $Kind ""
  StrCpy $Label ""
  System::Call 'kernel32::GetDriveType(t "$Scanned\") i.r0'
  ${If} $0 = ${DRIVE_REMOVABLE}
  ${OrIf} $0 = ${DRIVE_FIXED}
    StrCpy $1 $WINDIR 2
    ${If} $1 != $Scanned
      System::Call 'kernel32::GetVolumeInformation(t "$Scanned\", t .r1, i ${NSIS_MAX_STRLEN}, p 0, p 0, p 0, p 0, i 0) i.r0'
      ${If} $0 <> 0
        StrCpy $Label $1
        ${If} ${FileExists} "$Scanned\system\config\*.*"
        ${OrIf} ${FileExists} "$Scanned\system\explorer-3\*.*"
          StrCpy $Kind reader
        ${Else}
          System::Call 'kernel32::GetDriveType(t "$Scanned\") i.r0'
          ${If} $0 = ${DRIVE_REMOVABLE}
            StrCpy $Kind other
          ${EndIf}
        ${EndIf}
      ${EndIf}
    ${EndIf}
  ${EndIf}
  Pop $1
  Pop $0
FunctionEnd

; Adds drives of the kind on the stack to $Found, each as "E:reader:label|"
Function collect
  Exch $0
  Push $1
  Push $2
  Push $3
  System::Call 'kernel32::GetLogicalDrives() i.r1'
  ${For} $2 0 25
    IntOp $3 1 << $2
    IntOp $3 $3 & $1
    ${If} $3 <> 0
      IntOp $3 $2 + 65
      IntFmt $Scanned "%c:" $3
      Call look
      ${If} $Kind == $0
        StrCpy $Found "$Found$Scanned$Kind:$Label|"
      ${EndIf}
    ${EndIf}
  ${Next}
  Pop $3
  Pop $2
  Pop $1
  Pop $0
FunctionEnd

; Shows the drives again when something was connected or disconnected
Function refresh
  StrCpy $Found "|"
  Push reader
  Call collect
  Push other
  Call collect
  ${If} $Found == $Drives
    Return
  ${EndIf}
  StrCpy $Drives $Found
  SendMessage $Combo ${CB_RESETCONTENT} 0 0
  StrCpy $R0 $Found "" 1
  StrCpy $R9 0   ; whether the chosen one is still there
  ${DoWhile} $R0 != ""
    StrCpy $R1 0
    ${Do}
      StrCpy $R2 $R0 1 $R1
      ${IfThen} $R2 == "|" ${|} ${ExitDo} ${|}
      IntOp $R1 $R1 + 1
    ${Loop}
    StrCpy $R3 $R0 $R1        ; E:reader:label
    IntOp $R1 $R1 + 1
    StrCpy $R0 $R0 "" $R1
    StrCpy $R4 $R3 2
    StrCpy $R5 $R3 1 2        ; r or o
    ${If} $R5 == r
      StrCpy $R6 $R3 "" 9
      StrCpy $R7 "PocketBook"
    ${Else}
      StrCpy $R6 $R3 "" 8
      StrCpy $R7 "$(T_OTHER)"
    ${EndIf}
    ${If} $R6 != ""
      StrCpy $R6 "$R6  "
    ${EndIf}
    ${NSD_CB_AddString} $Combo "$R4  $R6($R7)"
    ${If} $R4 == $Reader
      StrCpy $R9 1
    ${EndIf}
  ${Loop}
  ${If} $R9 = 0
    StrCpy $Reader ""
    StrCpy $R5 $Found 1 3     ; only a real reader is chosen without asking; readers come first
    ${If} $R5 == r
      StrCpy $Reader $Found 2 1
    ${EndIf}
  ${EndIf}
  ${If} $Reader != ""
    SendMessage $Combo ${CB_SELECTSTRING} -1 "STR:$Reader"
  ${EndIf}
  Call describe
FunctionEnd

; The line under the list, and whether one can go on
Function describe
  ${If} $Reader == ""
    ${NSD_SetText} $Status "$(T_WAITING)"
    EnableWindow $Next 0
    Return
  ${EndIf}
  EnableWindow $Next 1
  StrCpy $Scanned $Reader
  Call look
  ${If} $Kind != reader
    ${NSD_SetText} $Status "$(T_UNKNOWN)"
  ${ElseIf} ${FileExists} "$Reader\applications\market\market"
    ${NSD_SetText} $Status "$(T_THERE)"
  ${Else}
    ${NSD_SetText} $Status "$(T_READY)"
  ${EndIf}
FunctionEnd

Function picked
  Pop $0
  ${NSD_GetText} $Combo $0
  StrCpy $Reader $0 2
  Call describe
FunctionEnd

Function choose
  !insertmacro MUI_HEADER_TEXT "$(T_CHOOSE)" "$(T_CHOOSE_MORE)"
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  ${NSD_CreateLabel} 0 0 100% 44u "$(T_CONNECT)"
  Pop $0
  ${NSD_CreateDropList} 0 50u 100% 80u ""
  Pop $Combo
  ${NSD_OnChange} $Combo picked
  ${NSD_CreateLabel} 0 72u 100% 64u ""
  Pop $Status
  SendMessage $Next ${WM_SETTEXT} 0 "STR:$(^InstallBtn)"
  StrCpy $Drives ""
  Call refresh
  ${NSD_CreateTimer} refresh 1500
  nsDialogs::Show
  ${NSD_KillTimer} refresh
FunctionEnd

Function chosen
  ${If} $Reader == ""
    Abort
  ${EndIf}
  StrCpy $Scanned $Reader
  Call look
  ${If} $Kind == ""   ; disconnected in the meantime
    Call refresh
    Abort
  ${EndIf}
  ${If} $Kind == other
    MessageBox MB_YESNO|MB_ICONEXCLAMATION|MB_DEFBUTTON2 "$(T_SURE)" IDYES +2
    Abort
  ${EndIf}
  System::Call 'kernel32::GetDiskFreeSpaceEx(t "$Reader\", *l .r0, p 0, p 0)'
  System::Int64Op $0 / 1024
  Pop $0
  System::Int64Op $0 < ${NEEDED_KB}
  Pop $0
  ${If} $0 = 1
    MessageBox MB_OK|MB_ICONSTOP "$(T_FULL)"
    Abort
  ${EndIf}
  ${If} $Reader == ""   ; disconnected while a question was open
    Abort
  ${EndIf}
  ${NSD_KillTimer} refresh
FunctionEnd

Section
  ; the program first, its entry among the applications last
  SetOutPath "$Reader\applications\market"
  File "${PACKAGE}\applications\market\*.*"
  SetOutPath "$Reader\applications"
  File "${PACKAGE}\applications\market.app"
  SetOutPath "$TEMP"  ; a folder in use could not be ejected
SectionEnd

Function .onInstFailed
  SetOutPath "$TEMP"
FunctionEnd

; Writes everything out and disconnects the drive, as "Eject" in Explorer does
Function eject
  StrCpy $2 0
  ; GENERIC_READ|GENERIC_WRITE, shared, OPEN_EXISTING
  System::Call 'kernel32::CreateFile(t "\\.\$Reader", i 0xC0000000, i 3, p 0, i 3, i 0, p 0) p.r0'
  ${If} $0 <> -1
    System::Call 'kernel32::FlushFileBuffers(p r0)'
    ${For} $1 1 10
      System::Call 'kernel32::DeviceIoControl(p r0, i 0x90018, p 0, i 0, p 0, i 0, *i, p 0) i.r2'  ; FSCTL_LOCK_VOLUME
      ${IfThen} $2 <> 0 ${|} ${ExitFor} ${|}
      Sleep 300
    ${Next}
    ${If} $2 <> 0
      System::Call 'kernel32::DeviceIoControl(p r0, i 0x90020, p 0, i 0, p 0, i 0, *i, p 0) i.r2'  ; FSCTL_DISMOUNT_VOLUME
      ${If} $2 <> 0
        System::Call 'kernel32::DeviceIoControl(p r0, i 0x2D4808, p 0, i 0, p 0, i 0, *i, p 0) i.r2'  ; IOCTL_STORAGE_EJECT_MEDIA
      ${EndIf}
    ${EndIf}
    System::Call 'kernel32::CloseHandle(p r0)'
  ${EndIf}
  ${If} $2 <> 0
    MessageBox MB_OK|MB_ICONINFORMATION "$(T_EJECTED)"
  ${Else}
    MessageBox MB_OK|MB_ICONEXCLAMATION "$(T_BUSY)"
  ${EndIf}
FunctionEnd
