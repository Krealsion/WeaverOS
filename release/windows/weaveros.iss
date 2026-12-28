; weaveros.iss: the two installers for Windows, for one person, with no administrator. `python weaveros.py release` makes
; both, from the folder that the .zip has too (cmake/ship.cmake), so that none of them differ:
;
;   ISCC -dVersion=0.1.0 -dShip=<that folder> -dFiles=<files.txt> -dHelper=<kit/needs> -dStamp=<yyyy-mm-dd> -dMegabytes=<n> [-dSource=<folder> -dTools=<folder>] weaveros.iss
;
; With those two it is the builder's: the same, the source that applications are built with, and what builds them (release/brought.py).
; Every sentence that is shown is for somebody who has never opened a terminal. Nothing is changed before the last page,
; which says all of it. What is done to a session or an open window is asked of WeaverOS's own programs
; (weaveros.exe --chore ..., weaveros-keeper.exe): this file knows where things are, and not how they work.

#ifndef Version
  #error `python weaveros.py release` gives this what it wants
#endif
#define Exe "weaveros.exe"
#define Id "{6B0F6E0E-6E0B-4C0B-9A53-7B1C3C6C2B51}"
#ifdef Source
  #define Kind "-builder"
#else
  #define Kind ""
#endif

[Setup]
; Never another one: by it a newer WeaverOS finds the one that is there, and the builder's the other.
AppId={{#Id}
; Opened twice, as a slow PC invites to: the second says so, and does not put the same files in beside the first.
SetupMutex=WeaverOS-setup-6B0F6E0E
AppName=WeaverOS
AppVersion={#Version}
AppVerName=WeaverOS {#Version}
AppPublisher=Krealsion
AppCopyright=Copyright (c) 2026 Joshua DeMoss. AGPL-3.0-only
VersionInfoVersion={#Version}.0
VersionInfoDescription=Puts WeaverOS onto this PC
OutputBaseFilename=weaveros-{#Version}-windows-x64{#Kind}-setup
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; What nobody tried is said on the first page and the last, and is no reason to turn anybody away. Below this it cannot begin at all.
MinVersion=10.0
DefaultDirName={autopf}\WeaverOS
DisableWelcomePage=no
DisableDirPage=auto
DisableProgramGroupPage=yes
ShowLanguageDialog=no
UninstallDisplayIcon={app}\{#Exe}
UninstallDisplayName=WeaverOS
SetupIconFile=weaveros.ico
WizardImageFile=beside.png
WizardSmallImageFile=corner.png
WizardStyle=modern dynamic
WizardSizePercent=125,125
Compression=lzma2/max
SolidCompression=yes
; What is open goes on: its files are put aside below, and nobody is asked to close anything.
CloseApplications=no
RestartApplications=no
ChangesEnvironment=yes
; With it, what is opened from the last page could not follow a folder that the person has moved elsewhere by a link.
RedirectionGuard=no
; Two builds of the same commits are the same file.
TimeStampsInUTC=yes
TouchDate={#Stamp}
TouchTime=00:00

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"

[Messages]
SetupAppRunningError=This installer is open already. Go on in its window, and press Cancel here.
SetupWindowTitle=WeaverOS {#Version}
WinVersionTooLowError=WeaverOS cannot begin on this Windows: its programs call things that came with Windows 10. Nothing was changed.
OnlyOnTheseArchitectures=WeaverOS cannot begin here: its programs are built for 64-bit processors of Intel and AMD, and this Windows runs none of those. Windows 11 on ARM does. Nothing was changed.
WelcomeLabel1=WeaverOS
WizardSelectDir=Where it goes
SelectDirDesc=A folder of your own account, so that no administrator is asked.
SelectDirLabel3=WeaverOS goes into this folder. If you do not mind where, leave it as it is.
SelectDirBrowseLabel=What you make with it is kept somewhere else, and stays when WeaverOS is taken out.
WizardSelectTasks=A few things you may want
SelectTasksDesc=You need none of them, and can have each later as well.
SelectTasksLabel2=Tick what you like, and press Next.
WizardReady=This is all that will happen
ReadyLabel1=Nothing has been changed until now.
ReadyLabel2a=Press Install when you agree with all of it, or Back to change something.
ReadyLabel2b=Press Install when you agree with all of it, or Back to change something.
FinishedHeadingLabel=WeaverOS is on your PC
ExitSetupMessage=WeaverOS is not installed yet, and nothing has been changed.%n%nLeave now?
ConfirmUninstall=Take WeaverOS out of this PC?%n%nWhat you made with it is another matter: you are asked about that next.
UninstalledAll=WeaverOS is taken out.

[Tasks]
Name: "desktop"; Description: "An icon on the desktop"; Flags: unchecked
Name: "signin"; Description: "Ready when I sign in to Windows: it starts by itself, and stays out of sight until I call it with Ctrl+Alt+W"; Flags: unchecked
Name: "path"; Description: "The word `weaveros` in any command line (adds its folder to your PATH)"; Flags: unchecked

[Files]
Source: "{#Helper}\*"; Flags: dontcopy
Source: "{#Ship}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
#ifdef Source
Source: "{#Source}\*"; DestDir: "{app}\source"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Tools}\*"; DestDir: "{app}\tools"; Flags: ignoreversion recursesubdirs createallsubdirs
#endif
; What this one put here, so that a newer one can take away what it no longer has, and nothing else.
Source: "{#Files}"; DestDir: "{app}"; DestName: "files.txt"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\WeaverOS"; Filename: "{app}\{#Exe}"; WorkingDir: "{app}"; Comment: "Your applications, and the place where you type to them"
Name: "{autodesktop}\WeaverOS"; Filename: "{app}\{#Exe}"; WorkingDir: "{app}"; Tasks: desktop
; In the folder where a person can see what starts with Windows, and take it out: Settings, Apps, Startup lists it as well.
Name: "{userstartup}\WeaverOS"; Filename: "{app}\{#Exe}"; Parameters: "--out-of-sight"; WorkingDir: "{app}"; Tasks: signin; Comment: "Has WeaverOS ready when you sign in"

[UninstallDelete]
Type: filesandordirs; Name: "{app}\aside"
; What `make` built there for every application.
Type: filesandordirs; Name: "{app}\source\WeaverOS\build"

[Code]
const
  Gap = '      ';
  NL = #13#10;
type
  TNeed = record
    Id, Title, Purposes, Found, Old, Why, Without, Size, Runs: String;
    Admin: Boolean;
  end;
var
  Needs: array of TNeed;
  NeedsPage: TWizardPage;
  NeedsList: TNewCheckListBox;
  Rows: array of Integer;       { which need stands in which row of the list }
  Looked, Missing: Boolean;     { this PC was looked at; and something is not on it }
  FilesBefore: TArrayOfString;  { what the WeaverOS that is here put into its folder }
  Was, WasIn: String;           { its version, and its folder; nothing when none is here }
  SessionRan: Boolean;          { whether one ran as this began: it goes on as it was }
  NotGot: String;               { what was wanted from outside and did not come }

{ ---- where things are, as WeaverOS's own programs have it ---- }

function DataFolder: String;
begin
  Result := GetEnv('WEAVEROS_DATA');
  if Result = '' then Result := GetEnv('USERPROFILE') + '\.weaveros';
end;

function HomeFolder: String;
begin
  Result := GetEnv('WEAVEROS_HOME');
  if Result = '' then Result := DataFolder + '\session';
end;

{ Runs a program with no window: whether it ended well, and what it said. }
function Asked(const Exe, Params: String; var Said: TArrayOfString): Boolean;
var
  Told: TExecOutput;
  Code: Integer;
begin
  Result := False;
  SetArrayLength(Said, 0);
  if (Pos('\', Exe) > 0) and not FileExists(Exe) then Exit;
  try
    Result := ExecAndCaptureOutput(Exe, Params, '', SW_HIDE, ewWaitUntilTerminated, Code, Told) and (Code = 0);
    Said := Told.StdOut;
    Log(Format('%s %s: ended with %d', [Exe, Params, Code]));
  except
    Log(Exe + ' could not be asked: ' + GetExceptionMessage);
  end;
end;

function SessionRuns(const App: String): Boolean;
var
  Said: TArrayOfString;
  I: Integer;
begin
  Result := False;
  Asked(App + '\parts\weaveros-keeper.exe', 'status --home "' + HomeFolder + '"', Said);
  for I := 0 to GetArrayLength(Said) - 1 do
    if Pos('session: pid', Said[I]) = 1 then Result := True;
end;

{ The WeaverOS whose window is open for this person now, wherever it is: its file, or nothing. }
function OpenNow(const App: String): String;
var
  Said: TArrayOfString;
begin
  Result := '';
  if Asked(App + '\{#Exe}', '--chore open', Said) and (GetArrayLength(Said) > 0) then Result := Trim(Said[0]);
end;

function InKilobytes(const Folder: String): Int64;
var
  F: TFindRec;
begin
  Result := 0;
  if not FindFirst(Folder + '\*', F) then Exit;
  try
    repeat
      if (F.Name <> '.') and (F.Name <> '..') and (F.Attributes and FILE_ATTRIBUTE_REPARSE_POINT = 0) then
        if F.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0 then Result := Result + InKilobytes(Folder + '\' + F.Name)
        else Result := Result + (Int64(F.SizeHigh) * 4294967296 + F.SizeLow + 1023) div 1024;
    until not FindNext(F);
  finally
    FindClose(F);
  end;
end;

function Large(const Kilobytes: Int64): String;
begin
  if Kilobytes < 1024 then Result := IntToStr(Kilobytes) + ' KB'
  else Result := IntToStr((Kilobytes + 512) div 1024) + ' MB';
end;

{ ---- what may be had from outside: kit/needs says what, and gets it ---- }

function Field(var Row: String): String;
var
  At: Integer;
begin
  At := Pos(#9, Row);
  if At = 0 then At := Length(Row) + 1;
  Result := Copy(Row, 1, At - 1);
  Delete(Row, 1, At);
end;

{ A value of the helper's `--json`, which is one line and has no value in a value: of the need with this id. }
function Answer(const All, Id, Key: String): String;
var
  At, I: Integer;
  Row, One: String;
begin
  Result := '';
  At := Pos('"id":"' + Id + '"', All);
  if At = 0 then Exit;
  Row := Copy(All, At, Length(All));
  I := Pos('}', Row);
  if I > 0 then Row := Copy(Row, 1, I);
  At := Pos('"' + Key + '":', Row);
  if At = 0 then Exit;
  Row := Copy(Row, At + Length(Key) + 3, Length(Row));
  if Copy(Row, 1, 1) = '"' then begin
    I := 2;
    while (I <= Length(Row)) and (Row[I] <> '"') do begin
      One := Row[I];
      I := I + 1;
      if One = '\' then begin
        One := Copy(Row, I, 1);
        I := I + 1;
        if One = 'n' then One := NL
        else if One = 'u' then begin
          One := Chr(StrToIntDef('$' + Copy(Row, I, 4), 63));
          I := I + 4;
        end;
      end;
      Result := Result + One;
    end;
  end else begin
    I := 1;
    while (I <= Length(Row)) and (Pos(Row[I], ',}] ') = 0) do begin
      Result := Result + Row[I];
      I := I + 1;
    end;
  end;
end;

{ The helper takes some seconds to look at this PC. It does so while the first pages are read. }
procedure BeginToLook;
var
  Code: Integer;
  At: String;
begin
  ExtractTemporaryFiles('{tmp}\needs.*');
  At := ExpandConstant('{tmp}');
  Exec(ExpandConstant('{cmd}'), '/c ""' + At + '\needs.cmd" --json > "' + At + '\looked.part" 2>nul & move /y "' + At + '\looked.part" "' + At + '\looked.json" >nul"', At, SW_HIDE, ewNoWait, Code);
end;

procedure ReadNeeds;
var
  Rows, Said: TArrayOfString;
  I, N: Integer;
  Row, All, State: String;
begin
  LoadStringsFromFile(ExpandConstant('{tmp}\needs.rows'), Rows);
  I := 0;
  while not FileExists(ExpandConstant('{tmp}\looked.json')) and (I < 200) do begin
    Sleep(100);
    I := I + 1;
  end;
  LoadStringsFromFile(ExpandConstant('{tmp}\looked.json'), Said);
  for I := 0 to GetArrayLength(Said) - 1 do All := All + Said[I];
  StringChangeEx(All, '": ', '":', True); { with a space after each name or without }
  Log('what is on this PC: ' + All);
  for I := 0 to GetArrayLength(Rows) - 1 do begin
    Row := Rows[I];
    if Pos(#9, Row) = 0 then Continue;
    N := GetArrayLength(Needs);
    SetArrayLength(Needs, N + 1);
    Needs[N].Id := Field(Row);
    Needs[N].Title := Field(Row);
    Needs[N].Purposes := ',' + Field(Row) + ',';
    Needs[N].Why := Field(Row);
    Needs[N].Without := Field(Row);
    State := Answer(All, Needs[N].Id, 'state');
    if State = 'here' then Needs[N].Found := Answer(All, Needs[N].Id, 'version') + ' ';
    if State = 'old' then Needs[N].Old := Answer(All, Needs[N].Id, 'version');
    Needs[N].Runs := Answer(All, Needs[N].Id, 'line');
    Needs[N].Size := Answer(All, Needs[N].Id, 'megabytes');
    Needs[N].Admin := Answer(All, Needs[N].Id, 'administrator') = 'true';
  end;
end;

{ Whether this installer speaks of it. What only WeaverOS itself or a native application is built with is the wizard's to
  offer: it is large, and few want it. }
function Shown(const N: TNeed): Boolean;
begin
  Result := (Pos(',agents,', N.Purposes) > 0) or (Pos(',git,', N.Purposes) > 0){#Kind == "" ? "" : " or (Pos(',applications,', N.Purposes) > 0)"};
#ifdef Tools
  if Pos(',' + N.Id + ',', ',wasi-sdk,cmake,ninja,') > 0 then Result := False; { which it brings along: release/brought.py }
#endif
end;

procedure MakeNeedsPage;
var
  Above: TNewStaticText;
begin
  NeedsPage := CreateCustomPage(wpSelectTasks, 'What WeaverOS can use besides', '{#Kind == "" ? "It runs without any of these. Below each stands what is missing then." : "What is ticked is wanted to build applications. The rest is as you like."}');
  Above := TNewStaticText.Create(NeedsPage);
  Above.Parent := NeedsPage.Surface;
  Above.Width := NeedsPage.SurfaceWidth;
  Above.WordWrap := True;
  Above.Caption := 'Tick what you want to have as well. Each comes from its maker, and the next page says how. If you are not sure, leave it: type `needs` in WeaverOS at any time, and it offers them again.';
  Above.AdjustHeight;
  NeedsList := TNewCheckListBox.Create(NeedsPage);
  NeedsList.Parent := NeedsPage.Surface;
  NeedsList.Top := Above.Top + Above.Height + ScaleY(10);
  NeedsList.Width := NeedsPage.SurfaceWidth;
  NeedsList.Height := NeedsPage.SurfaceHeight - NeedsList.Top;
  NeedsList.Anchors := [akLeft, akTop, akRight, akBottom];
  NeedsList.BorderStyle := bsNone;
  NeedsList.ParentColor := True;
  NeedsList.ShowLines := False;
  NeedsList.WantTabs := True;
  NeedsList.MinItemHeight := ScaleY(26);
end;

procedure FillNeedsPage;
var
  I: Integer;
  Words, Here: String;
begin
  if Looked then Exit;
  Looked := True;
  ReadNeeds;
  for I := 0 to GetArrayLength(Needs) - 1 do
    if Shown(Needs[I]) then begin
      SetArrayLength(Rows, GetArrayLength(Rows) + 1);
      Rows[GetArrayLength(Rows) - 1] := I;
      if Needs[I].Found <> '' then begin
        SetArrayLength(Rows, GetArrayLength(Rows) - 1);
        if Here <> '' then Here := Here + ', ';
        Here := Here + Needs[I].Title + ' ' + Trim(Needs[I].Found);
      end else begin
        Missing := True;
        Words := Needs[I].Title;
        if Needs[I].Old <> '' then Words := Words + ' (' + Needs[I].Old + ' is here, and too old)';
        if Needs[I].Size <> '' then Words := Words + ', ' + Needs[I].Size + ' MB';
        Words := Words + NL + Needs[I].Why + NL + 'Without it: ' + Needs[I].Without + '.';
        if Needs[I].Runs = '' then Words := Words + NL + 'It cannot be fetched on this PC by this window. `needs` in WeaverOS says where it is to be had.';
        NeedsList.AddCheckBox(Words, '', 0, {#Kind == "" ? "False" : "(Pos(',applications,', Needs[I].Purposes) > 0) and (Needs[I].Runs <> '')"}, Needs[I].Runs <> '', False, False, nil);
      end;
    end;
  if Here <> '' then NeedsList.AddGroup('On this PC already: ' + Here + '.', '', 0, nil);
end;

function Wanted(const Row: Integer): Boolean;
begin
  Result := NeedsList.Checked[Row] and (Needs[Rows[Row]].Found = '') and (Needs[Rows[Row]].Runs <> '');
end;

{ ---- the pages ---- }

{ What is not known about this Windows, in words for whoever decides; or nothing. /BUILD=19045 has it speak as on that one, for a look at the page. }
function Untried: String;
var
  Version: TWindowsVersion;
  Build: Integer;
begin
  GetWindowsVersionEx(Version);
  Build := StrToIntDef(ExpandConstant('{param:BUILD|}'), Version.Build);
  Result := '';
  if Build < 17763 then
    Result := 'This Windows 10 is older than version 1809. WeaverOS calls something that came with that one, so it will most likely not open here. Windows Update mends it. You can go on all the same.'
  else if Build < 22000 then
    Result := 'WeaverOS was made and tried on Windows 11. On Windows 10 we have not tried it: it may well run, and something may look or work otherwise. You can take it out again at any time. Please tell us how it went.';
end;

function InitializeSetup: Boolean;
begin
  RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#Id}_is1', 'DisplayVersion', Was);
  RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#Id}_is1', 'InstallLocation', WasIn);
  WasIn := RemoveBackslashUnlessRoot(WasIn);
  if not FileExists(WasIn + '\{#Exe}') and not DirExists(WasIn) then Was := '';
  Result := True;
end;

{ What this one is to the one that is here: 1 newer, 0 the same, -1 older. }
function Newer: Integer;
var
  Mine, Theirs: Int64;
begin
  Result := 1;
  if StrToVersion('{#Version}', Mine) and StrToVersion(Was, Theirs) then Result := ComparePackedVersion(Mine, Theirs);
end;

procedure InitializeWizard;
var
  Words: String;
begin
  if Was = '' then
    Words := 'WeaverOS is a place on your PC for small applications: what others made, and what you or your agent make yourselves. Each has a window of its own, and goes on where it was, also tomorrow. A small game comes along, and shows you how it all works.' + NL + NL +
      'This puts it onto your PC, for you alone. It takes a minute, and no administrator.' + NL + NL + 'Nothing is changed before the last page, which says all that will happen.'
  else if Newer > 0 then
    Words := 'WeaverOS ' + Was + ' is on this PC. This puts {#Version} in its place.' + NL + NL + 'Your applications and all they keep stay as they are. You need not close anything first.' + NL + NL + 'Nothing is changed before the last page, which says all that will happen.'
  else if Newer = 0 then
    Words := 'WeaverOS {#Version} is on this PC already. This puts each of its files there once more, for the day one is missing or broken.' + NL + NL + 'Your applications and all they keep stay as they are.' + NL + NL + 'Nothing is changed before the last page, which says all that will happen.'
  else
    Words := 'This goes back: WeaverOS ' + Was + ' is on this PC, and this puts the older {#Version} in its place.' + NL + NL + 'Your applications and what they keep stay. One that wants the newer WeaverOS does not open until you have that again, and says so.' + NL + NL + 'Nothing is changed before the last page, which says all that will happen.';
  if Untried <> '' then Words := Untried + NL + NL + Words;
  WizardForm.WelcomeLabel2.Caption := Words;
  MakeNeedsPage;
  if not WizardSilent then BeginToLook;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := False;
  if PageID <> NeedsPage.ID then Exit;
  if WizardSilent then begin Result := True; Exit; end;
  FillNeedsPage;
  Result := not Missing; { nothing to choose }
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
var
  I: Integer;
  Outside, Runs: String;
begin
  if Untried <> '' then Result := Untried + NewLine + NewLine;
  Result := Result + 'WeaverOS {#Version} goes into' + NewLine + Gap + WizardDirValue + NewLine + Gap + '({#Megabytes} MB{#Kind == "" ? "" : ", with all that applications are built with but Python"})' + NewLine + NewLine;
  Result := Result + 'You find it in the Start menu, as WeaverOS';
  if WizardIsTaskSelected('desktop') then Result := Result + ', and on the desktop';
  Result := Result + '.' + NewLine;
  if WizardIsTaskSelected('signin') then Result := Result + 'It starts by itself when you sign in to Windows, and stays out of sight until you call it. (A shortcut in your Startup folder.)' + NewLine;
  if WizardIsTaskSelected('path') then Result := Result + 'Its folder is added to your PATH.' + NewLine;
  Result := Result + NewLine;
  for I := 0 to GetArrayLength(Rows) - 1 do
    if Wanted(I) then begin
      Outside := Outside + Gap + Needs[Rows[I]].Title + ', about ' + Needs[Rows[I]].Size + ' MB';
      if Needs[Rows[I]].Admin then Outside := Outside + '. Windows asks you for an administrator';
      Runs := Needs[Rows[I]].Runs;
      StringChangeEx(Runs, NL, NewLine + Gap + Gap, True);
      Outside := Outside + NewLine + Gap + Gap + Runs + NewLine;
    end;
  if Outside <> '' then Result := Result + 'After that, these are fetched:' + NewLine + Outside + NewLine
  else Result := Result + 'Nothing is fetched from the internet.' + NewLine + NewLine;
  if Was <> '' then begin
    if SessionRuns(WasIn) then Result := Result + 'What runs in WeaverOS goes on meanwhile. The {#Version} takes over when you type `restart` in it, or after your PC was off.' + NewLine + NewLine
  end;
  Result := Result + 'What you make is kept in' + NewLine + Gap + DataFolder + NewLine + 'What is there already stays as it is.' + NewLine + NewLine;
  Result := Result + 'To take it out again: Settings, Apps, Installed apps, WeaverOS, Uninstall.';
end;

{ ---- the installing ---- }

{ Before the first file: a disk that is full half way would leave some files of the one version and some of the other. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  There, Above: String;
  Free, Total: Int64;
begin
  Result := '';
  { Asked of the folder, or of the nearest above it that is there: another disk may be mounted in one. }
  There := WizardDirValue;
  Above := ExtractFileDir(There);
  while not DirExists(There) and (Above <> '') and (Above <> There) do begin
    There := Above;
    Above := ExtractFileDir(There);
  end;
  if GetSpaceOnDisk64(There, Free, Total) and (Free < Int64({#Megabytes} + 20) * 1000000) then
    Result := 'There is too little room on the disk: WeaverOS wants {#Megabytes} MB there, and a little more while it is put in, and ' + IntToStr(Free div 1000000) + ' MB are free. Make some room, or go back and choose another folder.' + NL + NL + 'Nothing has been changed.';
end;

{ A program that runs cannot be written over, but it can be given another place: it goes on from there, and the new one
  is put where it was. }
procedure PutAside(const App, Name: String);
var
  F: TFileStream;
  Free: Boolean;
begin
  if not FileExists(App + '\' + Name) then Exit;
  Free := True;
  try
    F := TFileStream.Create(App + '\' + Name, fmOpenReadWrite or fmShareExclusive);
    F.Free;
  except
    Free := False;
  end;
  if Free then Exit;
  ForceDirectories(App + '\aside');
  if RenameFile(App + '\' + Name, App + '\aside\' + GetDateTimeString('yyyymmdd-hhnnss', #0, #0) + '-' + ExtractFileName(Name)) then Log(Name + ' runs, and is put aside')
  else Log(Name + ' is held, and could not be put aside');
end;

procedure PutAsideWhatRuns(const App: String);
begin
  DelTree(App + '\aside', True, True, True); { what no longer runs of those before; what does stays }
  PutAside(App, '{#Exe}');
  PutAside(App, 'SDL3.dll');
  PutAside(App, 'parts\weaveros-keeper.exe');
  PutAside(App, 'parts\weaveros-root.exe');
end;

{ What the one before had put here and this one has no more. }
procedure TakeAwayWhatIsGone(const App: String);
var
  Now: TArrayOfString;
  All: TStringList;
  I: Integer;
begin
  if not LoadStringsFromFile(App + '\files.txt', Now) then Exit;
  All := TStringList.Create;
  try
    All.Sorted := True;
    for I := 0 to GetArrayLength(Now) - 1 do All.Add(Lowercase(Now[I]));
    for I := 0 to GetArrayLength(FilesBefore) - 1 do
      if (FilesBefore[I] <> '') and (Pos('..', FilesBefore[I]) = 0) and (Pos(':', FilesBefore[I]) = 0) and (All.IndexOf(Lowercase(FilesBefore[I])) < 0) then begin
        DeleteFile(App + '\' + FilesBefore[I]);
        RemoveDir(ExtractFileDir(App + '\' + FilesBefore[I])); { when that was the last one in it }
      end;
  finally
    All.Free;
  end;
end;

const
  Environment = 'Environment';

{ Where this folder stands in the PATH, as a whole one between two `;`, or 0. }
function InPath(const Whole, App: String): Integer;
begin
  Result := Pos(';' + Lowercase(App) + ';', ';' + Lowercase(Whole) + ';');
end;

{ Into the person's own PATH, or out of it: every other letter of it stays as it was. }
procedure IntoPath(const App: String; const Yes: Boolean);
var
  Whole: String;
  At: Integer;
begin
  if not RegQueryStringValue(HKCU, Environment, 'Path', Whole) then Whole := '';
  At := InPath(Whole, App);
  if Yes = (At > 0) then Exit;
  if not Yes then begin
    if At + Length(App) <= Length(Whole) then Delete(Whole, At, Length(App) + 1) { and the `;` after it }
    else if At > 1 then Delete(Whole, At - 1, Length(App) + 1)                   { or the one before, when it is the last }
    else Whole := '';
  end
  else if (Whole = '') then Whole := App
  else if Copy(Whole, Length(Whole), 1) = ';' then Whole := Whole + App + ';'
  else Whole := Whole + ';' + App;
  if Whole = '' then RegDeleteValue(HKCU, Environment, 'Path')
  else if Pos('%', Whole) > 0 then RegWriteExpandStringValue(HKCU, Environment, 'Path', Whole) { names such as %USERPROFILE% in it are to be read }
  else RegWriteStringValue(HKCU, Environment, 'Path', Whole);
end;

procedure GetWhatIsWanted(const App: String);
var
  I, Code: Integer;
  Ids: String;
begin
  for I := 0 to GetArrayLength(Rows) - 1 do
    if Wanted(I) then begin
      if Ids <> '' then Ids := Ids + ',';
      Ids := Ids + Needs[Rows[I]].Id;
    end;
  if Ids = '' then Exit;
  WizardForm.StatusLabel.Caption := 'Fetching what you ticked. A window shows how far it is.';
  WizardForm.FilenameLabel.Caption := '';
  if not Exec(ExpandConstant('{cmd}'), '/c ""' + App + '\kit\needs\needs.cmd" --only ' + Ids + ' --yes"', App, SW_SHOWNORMAL, ewWaitUntilTerminated, Code) or (Code <> 0) then NotGot := Ids;
end;

procedure CurStepChanged(Step: TSetupStep);
var
  App: String;
  Said: TArrayOfString;
begin
  App := RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  if Step = ssInstall then begin
    SessionRan := (Was <> '') and SessionRuns(App);
    LoadStringsFromFile(App + '\files.txt', FilesBefore);
    PutAsideWhatRuns(App);
  end;
  if Step = ssPostInstall then begin
    TakeAwayWhatIsGone(App);
    IntoPath(App, WizardIsTaskSelected('path'));
    if not WizardIsTaskSelected('signin') then DeleteFile(ExpandConstant('{userstartup}\WeaverOS.lnk'));
    if not WizardIsTaskSelected('desktop') then DeleteFile(ExpandConstant('{autodesktop}\WeaverOS.lnk'));
    { A session that was here before takes this one's program at its next start. One that runs goes on as it is. }
    if FileExists(HomeFolder + '\guests.json') then
      Asked(App + '\parts\weaveros-keeper.exe', 'install --home "' + HomeFolder + '" --from "' + App + '\session"', Said);
    GetWhatIsWanted(App);
  end;
end;

procedure CurPageChanged(PageID: Integer);
var
  Words: String;
begin
  if PageID <> wpFinished then Exit;
  Words := 'Tomorrow it is in the Start menu: type `weaver`, and press Enter. While it runs, Ctrl+Alt+W brings it up from anywhere, and Escape puts it away.';
  if SessionRan then Words := 'What runs in WeaverOS goes on as it was. To have the {#Version} there too, type `restart` in it when it suits you: all of it comes back as it was.' + NL + NL + Words;
  if NotGot <> '' then Words := Words + NL + NL + 'Not all that you ticked could be fetched. WeaverOS runs without it, and `needs` in it offers it again.';
  WizardForm.FinishedLabel.Caption := Words;
  WizardForm.FinishedLabel.AdjustHeight;
  WizardForm.RunList.Top := WizardForm.FinishedLabel.Top + WizardForm.FinishedLabel.Height + ScaleY(16);
end;

{ Before it is opened from the last page. A WeaverOS that is open from another folder, such as the one of the .zip, would
  only show itself, so that one is asked to close first. }
procedure MakeRoom;
var
  App, Other: String;
  Said: TArrayOfString;
begin
  App := RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  Other := OpenNow(App);
  if (Other <> '') and (CompareText(ExtractFileDir(Other), App) <> 0) and not Asked(App + '\{#Exe}', '--chore quit', Said) then
    MsgBox('Another WeaverOS is open, from' + NL + ExtractFileDir(Other) + NL + NL + 'Something still runs in it. When that is done, type `quit` there, and open WeaverOS from the Start menu.', mbInformation, MB_OK);
end;

{ ---- taking it out ---- }

function InitializeUninstall: Boolean;
var
  App, Words: String;
  Said: TArrayOfString;
begin
  Result := True;
  App := RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  while (OpenNow(App) <> '') and not Asked(App + '\{#Exe}', '--chore quit', Said) do
    if UninstallSilent or (MsgBox('WeaverOS is open, and something still runs in it. End that first, type `quit` there, and press Retry.', mbInformation, MB_RETRYCANCEL) <> IDRETRY) then begin
      Result := False;
      Exit;
    end;
  if SessionRuns(App) and not Asked(App + '\{#Exe}', '--chore stop', Said) and SessionRuns(App) then begin
    Words := 'What runs in WeaverOS does not end by itself: something in it stands still. End it now? What it kept until a moment ago stays.';
    if not UninstallSilent and (MsgBox(Words, mbConfirmation, MB_YESNO) <> IDYES) then Result := False
    else Asked(App + '\{#Exe}', '--chore stop --now', Said);
  end;
end;

procedure TakeProgramsOnce(const Home: String);
var
  F: TFindRec;
begin
  DelTree(Home + '\program', True, True, True);
  DelTree(Home + '\program.previous', True, True, True);
  DelTree(Home + '\program.refused', True, True, True);
  DelTree(Home + '\next', True, True, True);
  DelTree(Home + '\cores', True, True, True);
  if FindFirst(Home + '\weaveros-keeper*.exe', F) then
    try
      repeat DeleteFile(Home + '\' + F.Name); until not FindNext(F);
    finally
      FindClose(F);
    end;
end;

{ In the session's home, the copies of WeaverOS's own programs: nobody made those. }
procedure TakeProgramsOutOfHome;
var
  Home: String;
  F: TFindRec;
  I: Integer;
  Left: Boolean;
begin
  Home := HomeFolder;
  if not FileExists(Home + '\guests.json') then Exit;
  { A program that has just ended may hold its file for a moment longer. }
  for I := 1 to 25 do begin
    TakeProgramsOnce(Home);
    Left := DirExists(Home + '\program') or DirExists(Home + '\next') or DirExists(Home + '\program.previous');
    if FindFirst(Home + '\weaveros-keeper*.exe', F) then begin
      Left := True;
      FindClose(F);
    end;
    if not Left then Exit;
    Sleep(200);
  end;
end;

{ `stop` is answered a moment before the session and its keeper are gone, and as long as they run nothing of theirs can be taken away. }
function Ended(const App: String): Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to 50 do begin
    if not SessionRuns(App) then begin
      Result := True;
      Exit;
    end;
    Sleep(200);
  end;
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  App, Data: String;
begin
  App := RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  Data := DataFolder;
  if Step = usUninstall then begin
    IntoPath(App, False);
    if Ended(App) then TakeProgramsOutOfHome;
  end;
  { Only a folder that is WeaverOS's: WEAVEROS_DATA may name any. }
  if (Step = usPostUninstall) and not UninstallSilent and (FileExists(HomeFolder + '\guests.json') or FileExists(Data + '\terminal\settings.json')) then
    if TaskDialogMsgBox('What you made with WeaverOS is still here',
      'It is in ' + Data + ', ' + Large(InKilobytes(Data)) + ': your applications, what they keep, and your letters.' + NL + NL + 'A WeaverOS that you put onto this PC later goes on with it.',
      mbConfirmation, MB_YESNO, ['Keep it'#13#10'You can delete that folder yourself at any time.', 'Delete it'#13#10'For good. There is no way back.'], 0) = IDNO then
      if MsgBox('Delete ' + Data + ' and all that is in it, for good?', mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then DelTree(Data, True, True, True);
end;

[Run]
Filename: "{app}\{#Exe}"; Description: "Open WeaverOS now"; Flags: postinstall nowait skipifsilent; BeforeInstall: MakeRoom
