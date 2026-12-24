# needs: looks at what WeaverOS wants from outside, and gets what is missing once the person said yes (docs/needs.md).
#
# This is all of it on Windows, in the PowerShell that every Windows has, as Python is one of the things it gets: needs.cmd
# starts it, and so do needs.py and the terminal's word `needs`. On Linux needs.py does the same. What there is to get, from
# where and in which words, is in needs.json. No letter here is beyond ASCII: that PowerShell reads such a file by a table of
# the system's own.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

# ---- the line ----

$purposes = @(); $only = $null; $without = @(); $dry = $false; $yes = $false; $json = $false
$list = [IO.File]::ReadAllText($(if ($env:WEAVEROS_NEEDS_LIST) { $env:WEAVEROS_NEEDS_LIST } else { Join-Path $PSScriptRoot 'needs.json' }), [Text.Encoding]::UTF8) | ConvertFrom-Json
$known = @($list.purposes | ForEach-Object { $_.id })
$ids = @($list.all | ForEach-Object { $_.id })
function Stop-Line($words) { [Console]::Error.WriteLine("needs: $words"); exit 2 }
for ($i = 0; $i -lt $args.Count; $i++) {
  $a = [string]$args[$i]
  switch -Regex ($a) {
    '^--dry-run$' { $dry = $true; break }
    '^--yes$' { $yes = $true; break }
    '^--json$' { $json = $true; break }
    '^--(only|without)$' {
      $said = @(([string]$args[++$i]) -split '[,\s]+' | Where-Object { $_ })
      foreach ($each in $said) { if ($ids -notcontains $each) { Stop-Line "there is no '$each' in the list: it has $($ids -join ', ')" } }
      if ($a -eq '--only') { $only = $said } else { $without = $said }
      break
    }
    default {
      if ($known -notcontains $a) { Stop-Line "'$a' is no purpose. Say one of $($known -join ', '); or --only <what>, --without <what>, --dry-run, --yes, --json" }
      $purposes += $a
    }
  }
}

# ---- saying ----

$live = -not [Console]::IsOutputRedirected
if (-not $live) { [Console]::OutputEncoding = New-Object Text.UTF8Encoding $false }
$wide = 100
if ($live) { try { $wide = [Math]::Min(110, [Math]::Max(60, [Console]::WindowWidth - 1)) } catch { } }
$tick = [char]0x2713; $ring = 'o'
if (-not $env:WT_SESSION) { $tick = [char]0x221A }
if (-not $live) { $tick = '+' }

function Say($words = '', $indent = 0, $colour = $null) {
  # Words broken at spaces, so that each line stays under the first.
  $line = ''
  foreach ($word in ([string]$words -split ' ')) {
    if ($line -and ($indent + $line.Length + 1 + $word.Length) -gt $wide) { Write-Row (' ' * $indent + $line) $colour; $line = $word }
    elseif ($line) { $line += " $word" } else { $line = $word }
  }
  Write-Row (' ' * $indent + $line) $colour
}
function Write-Row($row, $colour) { if ($live -and $colour) { Write-Host $row -ForegroundColor $colour } else { [Console]::Out.WriteLine($row) } }
function Size($mb) { if ($mb -ge 1000) { '{0:0.0} GB' -f ($mb / 1000) } else { "$mb MB" } }
function And-List($words) { $w = @($words); if ($w.Count -lt 2) { "$w" } else { ($w[0..($w.Count - 2)] -join ', ') + ' and ' + $w[-1] } }

# ---- looking ----

$data = if ($env:WEAVEROS_DATA) { $env:WEAVEROS_DATA } else { Join-Path $env:USERPROFILE '.weaveros' }
$tools = Join-Path $data 'tools'
# And what the builder's installer brought along, beside weaveros.exe: this file is in it twice, as it runs and as source.
$places = @($tools)
foreach ($up in '..\..', '..\..\..\..') {
  $top = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot $up))
  if ((Test-Path -LiteralPath (Join-Path $top 'weaveros.exe')) -and (Test-Path -LiteralPath (Join-Path $top 'tools'))) { $places += Join-Path $top 'tools' }
}

function Renew-Path {
  # What was installed since this window was opened is on the PATH of new windows alone.
  if ($env:WEAVEROS_NEEDS_LIST) { return } # a check has a PATH of its own
  $now = @($env:Path -split ';' | Where-Object { $_ })
  foreach ($whose in 'User', 'Machine') {
    foreach ($each in ([string][Environment]::GetEnvironmentVariable('Path', $whose) -split ';')) { if ($each -and $now -notcontains $each) { $now += $each } }
  }
  $env:Path = $now -join ';'
}

function Hear($file, $words, $seconds = 20) {
  # What a program says, and its exit code; $null when it does not start or does not end.
  $p = New-Object Diagnostics.Process
  $p.StartInfo.FileName = $file; $p.StartInfo.Arguments = $words
  $p.StartInfo.UseShellExecute = $false; $p.StartInfo.CreateNoWindow = $true
  $p.StartInfo.RedirectStandardOutput = $true; $p.StartInfo.RedirectStandardError = $true
  try { [void]$p.Start() } catch { return $null }
  $out = $p.StandardOutput.ReadToEndAsync(); $err = $p.StandardError.ReadToEndAsync()
  if (-not $p.WaitForExit($seconds * 1000)) { try { $p.Kill() } catch { }; return $null }
  @{ code = $p.ExitCode; said = $out.Result + $err.Result }
}

function Numbers($version) { ,@([string]$version -split '\.' | ForEach-Object { [int]$_ }) }
function Not-Older($version, $least) {
  $a = Numbers $version; $b = Numbers $least
  for ($i = 0; $i -lt $b.Count; $i++) {
    $x = if ($i -lt $a.Count) { $a[$i] } else { 0 }
    if ($x -ne $b[$i]) { return $x -gt $b[$i] }
  }
  $true
}

function Files-Of($n) {
  # Where its program may be: by its name on the PATH, where its installer puts it, and what this helper got.
  $f = $n.found_by
  $names = if ($f.windows) { @($f.windows) } else { @($f.program) }
  foreach ($name in $names) {
    $first, $more = $name -split ' ', 2
    foreach ($c in @(Get-Command $first -CommandType Application -All -ErrorAction SilentlyContinue)) { @{ file = $c.Source; more = [string]$more } }
  }
  foreach ($each in @($f.windows_files | Where-Object { $_ })) {
    $file = [Environment]::ExpandEnvironmentVariables($each)
    if (Test-Path -LiteralPath $file -PathType Leaf) { @{ file = $file; more = '' } }
  }
  $from = $n.fetch.'windows-x64'
  if ($from.unpack) {
    $kind = $from.unpack -replace '-[0-9.]+$', ''
    foreach ($folder in @($places | Where-Object { Test-Path -LiteralPath $_ } | ForEach-Object { Get-ChildItem -LiteralPath $_ -Directory } | Where-Object { $_.Name -match ('^' + [regex]::Escape($kind) + '-[0-9.]+$') } | Sort-Object Name -Descending)) {
      $file = Join-Path (Join-Path $folder.FullName $from.programs) "$($f.program).exe"
      if (Test-Path -LiteralPath $file) { @{ file = $file; more = '' } }
    }
  }
}

function Look($n) {
  # What there is of it: state (here, old, missing), version, and where.
  $f = $n.found_by
  if ($f.visual_studio) { return Look-Studio $n }
  if ($f.folder) {
    foreach ($folder in @(@($env:LIVING_WASI_SDK) + @($places | ForEach-Object { Join-Path $_ $f.folder }) | Where-Object { $_ })) {
      if (Test-Path -LiteralPath (Join-Path $folder 'bin\clang++.exe')) { return @{ state = 'here'; version = [string]$n.at_least; at = $folder } }
    }
    return @{ state = 'missing' }
  }
  $old = $null
  foreach ($each in @(Files-Of $n)) {
    if (-not $f.says) { return @{ state = 'here'; version = ''; at = $each.file } } # it is there: more is not asked of it
    $heard = Hear $each.file (("$($each.more) $($f.says)").Trim())
    if (-not $heard -or $heard.code -ne 0) { continue } # as Windows' own `python`, which only offers the Store
    if ($heard.said -notmatch '\d+(\.\d+)+') { continue }
    $version = $Matches[0]
    if (-not $n.at_least -or (Not-Older $version $n.at_least)) { return @{ state = 'here'; version = $version; at = $each.file } }
    if (-not $old) { $old = @{ state = 'old'; version = $version; at = $each.file } }
  }
  if ($old) { return $old }
  @{ state = 'missing' }
}

function Look-Studio($n) {
  $folder = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer'
  $where = @('vswhere.exe', 'vswhere.cmd') | ForEach-Object { Join-Path $folder $_ } | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
  if (-not $where) { return @{ state = 'missing' } }
  $all = Hear $where '-products * -format json -utf8'
  $with = Hear $where "-products * -format json -utf8 -requires $($n.found_by.visual_studio -join ' ')"
  if (-not $all -or -not $with) { return @{ state = 'missing' } }
  $newest = { param($heard) @($heard.said | ConvertFrom-Json | ForEach-Object { $_ } | Sort-Object { [version]$_.installationVersion } -Descending)[0] }
  $it = & $newest $with
  if ($it) { return @{ state = $(if (Not-Older $it.installationVersion $n.at_least) { 'here' } else { 'old' }); version = ([version]$it.installationVersion).ToString(2); at = $it.installationPath; called = $it.displayName } }
  $any = @($all.said | ConvertFrom-Json | ForEach-Object { $_ } | Where-Object { $_.productId -like '*BuildTools' -and (Not-Older $_.installationVersion $n.at_least) })[0]
  if ($any) { return @{ state = 'missing'; there = $any.installationPath; setup = (Join-Path $folder 'setup.exe') } } # without the compiler: it is added
  @{ state = 'missing' }
}

# ---- how it is got ----

function Winget-Words($n) {
  "install --id $($n.from.winget) --exact --source winget --accept-source-agreements --accept-package-agreements" + $(if ($n.winget_more) { " $($n.winget_more)" })
}

function Ways($n, $found) {
  # In the order in which they are tried: each with its line, whom it comes from, and whether an administrator is asked for.
  $from = $n.fetch.'windows-x64'
  if ($found.there) {
    $parts = ($n.parts | ForEach-Object { "--add $_" }) -join ' '
    return @{ way = 'more'; line = "`"$($found.setup)`" modify --installPath `"$($found.there)`" --passive --norestart $parts"; by = 'by the installer of Visual Studio that is here already'; administrator = $true }
  }
  $ways = @()
  if ($n.from.winget -and (Get-Command winget -CommandType Application -ErrorAction SilentlyContinue)) {
    $ways += @{ way = 'winget'; line = "winget $(Winget-Words $n)"; by = "by winget, Windows' own installer of programs"; administrator = [bool]$n.administrator.winget }
  }
  if ($from) {
    $maker = ([uri]$from.url).Host -replace '^www\.', ''
    if ($maker -eq 'github.com') { $maker += '/' + (([uri]$from.url).AbsolutePath.Trim('/') -split '/')[0] }
    if ($from.unpack) { $ways += @{ way = 'fetch'; line = "$($from.url)`n  into $(Join-Path $tools $from.unpack)"; by = "from $maker, its maker, into a folder of WeaverOS's own"; administrator = $false } }
    else { $ways += @{ way = 'fetch'; line = "$($from.url)`n  $($from.installer)"; by = "from $maker, its maker, by its own installer"; administrator = [bool]$n.administrator.fetch } }
  }
  if ($n.first -and $ways.Count -gt 1 -and $ways[0].way -ne $n.first) { [array]::Reverse($ways) }
  $ways
}

function Run-Here($file, $words) {
  # In this window, until it ends: its exit code. Ctrl+C ends it and all that was to come after it, and what is there is then said;
  # by itself that would end this helper too, before it could say anything.
  if (-not $live -or [Console]::IsInputRedirected) { & $file @words | Out-Host; return $LASTEXITCODE }
  $line = ($words | ForEach-Object { if ($_ -match '[\s"]') { '"' + $_ + '"' } else { $_ } }) -join ' '
  $before = [Console]::TreatControlCAsInput
  [Console]::TreatControlCAsInput = $true
  try {
    $p = Start-Process -FilePath $file -ArgumentList $line -NoNewWindow -PassThru
    $null = $p.Handle # or its exit code is not kept
    while (-not $p.WaitForExit(150)) {
      if ([Console]::KeyAvailable) {
        $key = [Console]::ReadKey($true)
        if ($key.Key -eq 'C' -and $key.Modifiers -band [ConsoleModifiers]::Control) {
          try { $p.Kill() } catch { }
          $p.WaitForExit(); [Console]::WriteLine()
          $script:stopped = $true
          throw 'you ended it'
        }
      }
    }
    $p.WaitForExit()
    $p.ExitCode
  } finally { [Console]::TreatControlCAsInput = $before }
}

function Get-File($n, $from) {
  # Fetched whole, looked at, and only then used. One that was cut off is taken up where it ended.
  $folder = Join-Path $tools 'fetched'
  [void](New-Item -ItemType Directory -Force $folder)
  $name = ([uri]$from.url).Segments[-1]
  $file = Join-Path $folder $name; $part = "$file.part"
  $may = if ($env:WEAVEROS_NEEDS_LIST) { '=https,http' } else { '=https' }
  $how = @('--fail', '--location', '--proto', $may, '--proto-redir', $may, '--retry', '3', '--connect-timeout', '30', '--continue-at', '-', '--output', $part)
  $how += if ($live) { '--progress-bar' } else { '--silent', '--show-error' }
  $whole = (Test-Path -LiteralPath $part) -and $from.bytes -gt 0 -and (Get-Item -LiteralPath $part).Length -eq $from.bytes
  if (-not $whole) {
    $code = Run-Here (Join-Path $env:SystemRoot 'System32\curl.exe') ($how + $from.url)
    if ($code -ne 0) { throw "it could not be fetched (curl ended with $code). What came so far is kept, and taken up the next time" }
  }
  $why = $null
  if ($from.sha256) {
    if ((Get-FileHash -LiteralPath $part -Algorithm SHA256).Hash -ne $from.sha256) { $why = 'its sum is not the one that its maker published' }
  }
  if (-not $why -and $from.signed_by) {
    Move-Item -LiteralPath $part -Destination $file -Force # a signature is read by the file's ending
    $s = Get-AuthenticodeSignature -LiteralPath $file
    if ("$($s.Status)" -ne 'Valid') { $why = "it carries no valid signature ($($s.Status))" }
    elseif ($s.SignerCertificate.Subject -notmatch ('(^|, )(CN|O)="?' + [regex]::Escape($from.signed_by))) { $why = "it is signed by $($s.SignerCertificate.Subject), and not by $($from.signed_by)" }
    if (-not $why) { return $file }
    Remove-Item -LiteralPath $file -Force
  }
  if ($why) { Remove-Item -LiteralPath $part -Force -ErrorAction SilentlyContinue; throw "what came was not opened, and is deleted: $why" }
  if (-not $from.sha256) { throw 'there is no sum to hold it against, so it is not opened' }
  Move-Item -LiteralPath $part -Destination $file -Force
  $file
}

function Unpack($from, $file) {
  $to = Join-Path $tools $from.unpack; $new = "$to.new-$PID"
  [void](New-Item -ItemType Directory -Force $new)
  try {
    $words = @('-xf', $file, '-C', $new)
    if ($from.top) { $words += '--strip-components', '1' }
    foreach ($each in @($from.take | Where-Object { $_ })) { $words += $(if ($from.top) { "$($from.top)/$each" } else { $each }) }
    if ((Run-Here (Join-Path $env:SystemRoot 'System32\tar.exe') $words) -ne 0) { throw 'it could not be unpacked' }
    if (Test-Path -LiteralPath $to) { Rename-Item -LiteralPath $to "$($from.unpack).before-$(Get-Date -Format yyyyMMdd-HHmmss)" }
    Rename-Item -LiteralPath $new $from.unpack
  } finally { if (Test-Path -LiteralPath $new) { Remove-Item -LiteralPath $new -Recurse -Force } }
  Remove-Item -LiteralPath $file -Force
  try { [IO.Directory]::Delete((Split-Path $file)) } catch { } # when nothing else waits in it
}

function Start-And-Wait($file, $words) {
  # With its own question for an administrator, where it asks one.
  try { $p = Start-Process -FilePath $file -ArgumentList $words -Wait -PassThru } catch { throw "it was not started: $($_.Exception.Message)" }
  switch ($p.ExitCode) {
    0 { return }
    3010 { $script:again = $true; return }
    { $_ -in 1602, 1223, 5004 } { throw 'it was ended before it was done, or Windows was told no' }
    default { throw "its installer ended with $($p.ExitCode)" }
  }
}

function Do-Way($n, $way) {
  $from = $n.fetch.'windows-x64'
  switch ($way.way) {
    'winget' {
      # Through cmd, so that the words reach winget as they were shown.
      $p = Start-Process -FilePath $env:ComSpec -ArgumentList "/d /s /c `"$($way.line)`"" -NoNewWindow -Wait -PassThru
      if ($p.ExitCode -ne 0) { throw ('winget ended with 0x{0:x8}' -f $p.ExitCode) }
    }
    'more' { Start-And-Wait $n.found.setup ($way.line -replace '^"[^"]*" ', '') }
    'fetch' {
      $file = Get-File $n $from
      if ($from.unpack) { Unpack $from $file } else { Start-And-Wait $file $from.installer; Remove-Item -LiteralPath $file -Force -ErrorAction SilentlyContinue }
    }
  }
}

function Sizes($n) {
  # In MB, to fetch and on the disk: of the way it comes by, where that one says so itself.
  $from = if (@($n.ways)[0].way -eq 'fetch') { $n.fetch.'windows-x64' }
  @{ fetch = $(if ($from.bytes -gt 1e5) { [Math]::Max(1, [int]($from.bytes / 1e6)) } else { $n.megabytes }); disk = $(if ($from.on_disk) { $from.on_disk } else { $n.on_disk }) }
}

function How-Undone($n, $way) {
  $from = $n.fetch.'windows-x64'
  if ($way.way -eq 'winget') { "winget uninstall --id $($n.from.winget) --exact" }
  elseif ($from.unpack) { "delete the folder $(Join-Path $tools $from.unpack)" }
  elseif ($from.undo) { $from.undo } else { "Windows' Settings, Apps" }
}

# ---- all of it ----

function Choose($rows) {
  @($rows | Where-Object {
      $_.on -ne 'linux' -and $without -notcontains $_.id -and $(if ($null -ne $only) { $only -contains $_.id } elseif ($purposes) { @($_.purposes | Where-Object { $purposes -contains $_ }).Count -gt 0 } else { $true }) })
}

function Look-At-All($rows) {
  foreach ($n in $rows) {
    if ($live -and -not $json) { [Console]::Write("`r  looking: $($n.name)".PadRight($wide)) }
    $found = Look $n
    $n | Add-Member -Force found $found
    $n | Add-Member -Force ways @(if ($found.state -ne 'here') { Ways $n $found })
  }
  if ($live -and -not $json) { [Console]::Write("`r" + ' ' * $wide + "`r") }
}

function Show-Here($n) {
  $words = $(if ($n.found.called) { $n.found.called } else { $n.name }) + $(if ($n.found.called) { '' } elseif ($n.found.version -and $n.found_by.says) { " $($n.found.version)" })
  Say "$tick  $words" 2 $(if ($n.found.state -eq 'here') { 'Green' })
}

function Show-Missing($n, $number, $taken) {
  $mark = if ($taken) { $number } else { '-' }
  $name = $n.name + $(if ($n.found.state -eq 'old') { ": $($n.found.version) is here, and $($n.at_least) is wanted" } elseif ($n.at_least -and $n.found_by.says) { ", $($n.at_least) or newer" })
  Say "$mark  $name" 2 $(if ($taken) { 'Yellow' } else { 'DarkGray' })
  if (-not $taken) { return Say "left out: $(@($n.without) -join '; ')" 5 'DarkGray' }
  Say $n.for 5
  Say "Without it $(@($n.without) -join '; ')." 5
  if (-not $n.ways) { return Say "It is not got from here: $($n.page)" 5 }
  $much = "$(Size (Sizes $n).fetch) to fetch, $(Size (Sizes $n).disk) on the disk" + $(if ($n.minutes) { ", about $($n.minutes) minutes" })
  Say ("It comes $($n.ways[0].by)" + $(if ($n.ways.Count -gt 1) { "; if that fails, $($n.ways[1].by)" }) + ". $much. Its licence: $($n.licence).") 5
  foreach ($line in ($n.ways[0].line -split "`n")) { Write-Row "       $line" 'Cyan' }
}

function Ask($prompt) {
  # One key where there is a person, one line where there is a script; $null when nobody is there.
  if ([Console]::IsInputRedirected) { [Console]::Write($prompt); $said = [Console]::In.ReadLine(); [Console]::WriteLine(); return $said }
  while ([Console]::KeyAvailable) { [void][Console]::ReadKey($true) } # a key from before the question answers nothing
  [Console]::Write($prompt)
  $key = [Console]::ReadKey($true)
  if ($key.Key -eq 'Enter') { [Console]::WriteLine(); return '' }
  if ($key.Key -eq 'Escape') { [Console]::WriteLine('no'); return 'n' }
  [Console]::WriteLine($key.KeyChar)
  "$($key.KeyChar)"
}

function As-Json($rows) {
  $all = foreach ($n in $rows) {
    $w = @($n.ways)[0]
    [ordered]@{ id = $n.id; name = $n.name; state = $n.found.state; version = [string]$n.found.version; at = [string]$n.found.at; called = [string]$n.found.called; way = $(if ($w) { $w.way } elseif ($n.found.state -eq 'here') { '' } else { 'none' })
      line = $(if ($w) { $w.line } else { '' }); administrator = [bool]$(if ($w) { $w.administrator }); megabytes = (Sizes $n).fetch }
  }
  $line = [ordered]@{ form = 1; all = @($all) } | ConvertTo-Json -Depth 5 -Compress
  # In ASCII, whatever table of letters the reader goes by.
  [regex]::Replace($line, '[^\x20-\x7e]', [Text.RegularExpressions.MatchEvaluator] { param($m) '\u{0:x4}' -f [int][char]$m.Value })
}

Renew-Path
if ($json) {
  $rows = Choose $list.all
  Look-At-All $rows
  [Console]::Out.WriteLine((As-Json $rows))
  exit $(if (@($rows | Where-Object { $_.found.state -ne 'here' })) { 1 } else { 0 })
}

if (-not $purposes -and $null -eq $only) {
  # Nothing was said of what it is for: all there is, and then the question.
  $rows = Choose $list.all
  Say 'WeaverOS runs on Windows 11 with nothing from outside. This is what more can be done with:'
  Say
  Look-At-All $rows
  foreach ($n in $rows) { if ($n.found.state -eq 'here') { Show-Here $n } else { Say "$ring  $($n.name): $(if ($n.found.state -eq 'old') { "$($n.found.version) is here, and $($n.at_least) is wanted" } else { 'not here' })" 2 'Yellow' } }
  Say
  $can = @($list.purposes | Where-Object { $_.id -ne 'run' })
  for ($i = 0; $i -lt $can.Count; $i++) {
    $lacks = @($rows | Where-Object { $_.purposes -contains $can[$i].id -and $_.found.state -ne 'here' })
    $mb = 0
    foreach ($n in $lacks) { $mb += (Sizes $n).fetch }
    Say "$($i + 1)  $($can[$i].says): $(if ($lacks) { "$($lacks.Count) missing, $(Size $mb)" } else { 'all is there' })" 2
  }
  Say
  if ($yes -or $dry) { Say "Say what it is for: needs $((@($can | ForEach-Object { $_.id })) -join ' | needs ')"; exit $(if ($dry) { 4 } else { 2 }) }
  $said = Ask "A number: see what that takes, and be asked before anything is done.   Enter: change nothing > "
  if ($said -notmatch '^[1-9]$' -or [int]$said -gt $can.Count) { Say 'Nothing was changed.'; exit 3 }
  $purposes = @($can[[int]$said - 1].id)
  Say
}

$rows = Choose $list.all
$for = if ($null -ne $only) { 'What was asked for' } else { 'What WeaverOS wants from outside, ' + (And-List @($list.purposes | Where-Object { $purposes -contains $_.id } | ForEach-Object { $_.says })) }
Say "$($for):"
Say
Look-At-All $rows
foreach ($n in $rows | Where-Object { $_.found.state -eq 'here' }) { Show-Here $n }
$missing = @($rows | Where-Object { $_.found.state -ne 'here' })
if (-not $rows) { Say 'Nothing: WeaverOS runs on Windows 11 as it is.' 2 }
if (-not $missing) { Say; Say 'All of it is there.'; exit 0 }

$left = @()
while ($true) {
  for ($i = 0; $i -lt $missing.Count; $i++) { Show-Missing $missing[$i] ($i + 1) ($left -notcontains $missing[$i].id); Say }
  # What asks for an administrator comes first: the person is still there then.
  $todo = @($missing | Where-Object { $left -notcontains $_.id -and $_.ways } | Sort-Object { -not $_.ways[0].administrator }, { [array]::IndexOf($missing, $_) })
  $mb = 0; $gb = 0
  foreach ($n in $todo) { $s = Sizes $n; $mb += $s.fetch; $gb += $s.disk }
  $root = @($todo | Where-Object { $_.ways[0].administrator })
  if (-not $todo) { Say 'So nothing is got.'; Say 'Nothing was changed.'; exit $(if ($dry) { 4 } elseif ($left) { 3 } else { 1 }) }
  Say "Together: $(Size $mb) to fetch, $(Size $gb) on the disk. $(if ($root) { "Windows asks you once whether an installer may make changes to your PC, as an administrator does: that is for $(And-List @($root | ForEach-Object { $_.name })), and you say yes there." } else { 'No administrator is needed.' })"
  $drive = New-Object IO.DriveInfo ([IO.Path]::GetPathRoot([IO.Path]::GetFullPath($data)))
  if ($drive.AvailableFreeSpace / 1MB -lt $mb + $gb) { Say "Drive $($drive.Name) has $(Size ([int]($drive.AvailableFreeSpace / 1MB))) free, which is not enough: make room first, or leave something out." 0 'Red' }
  if ($dry) { Say 'Nothing was done, as --dry-run was said.'; exit 4 }
  if ($yes) { Say 'It is done now without a question, as --yes was said.'; break }
  $said = Ask "Enter: get $(if ($todo.Count -eq 1) { 'it' } else { 'these' })   $(if ($missing.Count -gt 1) { 'a number: leave that one out, or take it in again   ' })n: change nothing > "
  if ($null -eq $said -or $said -match '^(n|no|q)$') { Say 'Nothing was changed.'; exit 3 }
  if ($said -eq '') { break }
  if ($said -match '^[1-9]$' -and [int]$said -le $missing.Count) {
    $id = $missing[[int]$said - 1].id
    $left = @(if ($left -contains $id) { $left | Where-Object { $_ -ne $id } } else { $left + $id })
  } else { Say 'That is none of these, so nothing was done.' }
  Say
}

$script:again = $script:stopped = $false; $done = @(); $failed = @(); $at = 0; $ended = $false
try {
  foreach ($n in $todo) {
    $at++
    Say; Say "$at of $($todo.Count): $($n.name)"
    if ($n.minutes) { Say "This takes about $($n.minutes) minutes. Its own window shows how far it is." 2 }
    $why = @()
    foreach ($way in $n.ways) {
      if ($why) { Say "$($why[-1]). So now $($way.by)." 2 }
      try {
        $said = $null
        try { Do-Way $n $way } catch { $said = "$($_.Exception.Message)" }
        Renew-Path
        $found = Look $n
        # What is there now counts, and not what an installer ends with: winget has a number also for `start Windows anew`.
        if ($found.state -ne 'here') { throw $(if ($said) { $said } else { 'its installer said that all went well, and it is not found' }) }
        if ($said) { Say "$said, and it is there all the same." 2 }
        $n.found = $found; $n | Add-Member -Force undo (How-Undone $n $way)
        $done += $n; $why = $null
        Say "$tick  it is there: $(if ($found.version) { $found.version } else { $found.at })" 2 'Green'
        break
      } catch { $why += "$($_.Exception.Message)" }
      if ($script:stopped) { break }
    }
    if ($script:stopped) { break }
    if ($why) { $failed += $n; Say "That did not go: $($why -join '; and then ')." 2 'Red' }
  }
  $ended = -not $script:stopped
} finally {
  # Also when it was ended half way: what is there now, and what is not.
  if (-not $ended) { [Console]::WriteLine(); [Console]::WriteLine('It was ended before it was done. What was fetched in part is kept, and taken up the next time.') }
  [Console]::WriteLine()
  if ($done) {
    [Console]::WriteLine('There now, and how each goes again:')
    foreach ($n in $done) { [Console]::WriteLine("  $($n.name): $($n.undo)") }
  }
  $open = @($todo | Where-Object { $done -notcontains $_ })
  if ($open) { [Console]::WriteLine("Still missing: $(And-List @($open | ForEach-Object { $_.name })). Run this again when you like: it looks anew, and gets only what is missing.") }
  if ($failed) { [Console]::WriteLine("By hand: $((@($failed | ForEach-Object { $_.page })) -join ', ')") }
  if ($script:again) { [Console]::WriteLine('Windows wants to be started anew before all of it works.') }
}
exit $(if ($failed -or $script:stopped) { 1 } else { 0 })
