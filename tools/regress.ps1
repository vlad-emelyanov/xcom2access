# Light speech regression runner. Drives the running game through tools/xctl.ps1 and checks the speech.
#
#   tools/regress.ps1                  every tests/regress/*.txt not tagged slow
#   tools/regress.ps1 shell_menu help  just those (a named slow scenario runs too)
#   tools/regress.ps1 -Start           launch the game first if it is not running
#   tools/regress.ps1 -DryRun          parse the scenarios and print the steps; no game contact
#
# Scenario format and the rules for adding one: docs/dev-harness.md, "Speech regression runner".
# Exit codes follow xctl: 0 pass, 1 a scenario or the audit failed, 5 the game crashed or hung.
Param(
    [Parameter(ValueFromRemainingArguments = $true)] [string[]] $Scenario = @(),
    [switch] $Start,
    [switch] $DryRun
)
$ErrorActionPreference = "Stop"

$xctl = Join-Path $PSScriptRoot "xctl.ps1"
$dir = Join-Path (Split-Path -Parent $PSScriptRoot) "tests/regress"
$pwsh = (Get-Command pwsh).Source
$verbs = @("pad", "key", "expect", "absent", "screen", "wait", "tag")

# One scenario file -> @{ Name; Slow; Steps = @(@{ N; Verb; Arg; Secs }); Errors }.
function Read-Scenario([string] $Path) {
    $s = @{ Name = [IO.Path]::GetFileNameWithoutExtension($Path); Slow = $false; Steps = @(); Errors = @() }
    $n = 0
    foreach ($raw in Get-Content $Path) {
        $n++
        $line = $raw.Trim()
        if (-not $line -or $line.StartsWith("#")) { continue }
        $verb, $arg = ($line -split '\s+', 2)
        if ($null -eq $arg) { $arg = "" }
        $verb = $verb.ToLowerInvariant()
        if ($verb -notin $verbs) { $s.Errors += "line ${n}: unknown verb '$verb'"; continue }
        if ($verb -eq "tag") {
            if ($arg -eq "slow") { $s.Slow = $true } else { $s.Errors += "line ${n}: unknown tag '$arg'" }
            continue
        }
        if (-not $arg) { $s.Errors += "line ${n}: '$verb' needs an argument"; continue }
        $secs = 0
        if ($verb -eq "wait" -and $arg -match '^(.*\S)\s+(\d+)$') { $arg = $Matches[1]; $secs = [int]$Matches[2] }
        if ($verb -in "pad", "key") { $arg = ($arg -split '[\s,]+' | Where-Object { $_ }) -join "," }
        else {
            try { [void][regex]::new($arg) } catch { $s.Errors += "line ${n}: bad regex '$arg'"; continue }
        }
        $s.Steps += @{ N = $n; Verb = $verb; Arg = $arg; Secs = $secs }
    }
    return $s
}

# Runs xctl and returns @{ Code; Lines }.
function Invoke-Xctl([string[]] $XArgs) {
    $out = & $pwsh -NoProfile -File $xctl @XArgs 2>&1
    return @{ Code = $LASTEXITCODE; Lines = @($out | ForEach-Object { "$_" }) }
}

function Get-Speech([string[]] $Lines) {
    return @($Lines | Where-Object { $_ -match '^SR> ' } | ForEach-Object { $_.Substring(4) })
}

# ---- choose scenarios
$files = @(Get-ChildItem $dir -Filter *.txt | Sort-Object Name)
$picked = @()
if ($Scenario.Count) {
    foreach ($name in $Scenario) {
        $f = $files | Where-Object { $_.BaseName -eq ($name -replace '\.txt$', '') }
        if (-not $f) { Write-Output "no such scenario: $name"; exit 1 }
        $picked += Read-Scenario $f.FullName
    }
}
else {
    foreach ($f in $files) {
        $s = Read-Scenario $f.FullName
        if (-not $s.Slow) { $picked += $s }
    }
}

if ($DryRun) {
    $bad = 0
    foreach ($s in $picked) {
        Write-Output "== $($s.Name)$(if ($s.Slow) { ' [slow]' })"
        foreach ($st in $s.Steps) {
            $extra = if ($st.Secs) { "  ($($st.Secs)s)" } else { "" }
            Write-Output ("  {0,3}  {1,-6} {2}{3}" -f $st.N, $st.Verb, $st.Arg, $extra)
        }
        foreach ($e in $s.Errors) { Write-Output "  PARSE ERROR $e"; $bad++ }
    }
    exit ([int]($bad -gt 0))
}

# ---- the game must be up at the main menu
$launched = $false
if (-not (Get-Process XCom2 -ErrorAction Ignore)) {
    if (-not $Start) { Write-Output "the game is not running; start it at the main menu, or pass -Start"; exit 1 }
    $r = Invoke-Xctl @("start")
    $r.Lines | ForEach-Object { Write-Output $_ }
    if ($r.Code -ne 0) { exit $r.Code }
    $launched = $true
}
$r = Invoke-Xctl @("status")
if ($r.Code -eq 5) { $r.Lines | ForEach-Object { Write-Output $_ }; exit 5 }
if (-not ($r.Lines -join "`n").Trim()) { Write-Output "the dev server does not answer on 8774 (not armed, or the game is still loading)"; exit 1 }

# ---- warm-up after a fresh launch: the first inputs of a new process are lost (measured 2026-11-02,
# help and load_list failed with silence, then passed on a rerun; a fixed F24 warm-up was not enough,
# help still failed on the first run after -Start). So wait for PROOF that input reaches the mod, using
# only ABSOLUTE moves so a lost press or a lost line can never leave the selection off by one: End then
# Home, and ready once Home's own speech names the FIRST main-menu row. A lost End leaves the cursor on
# the first row, where Home is silent (the edge jump speaks only a move), so the pair retries; a lost
# line still left the press landed, and the next Home lands on the same row. Attach speech is ignored:
# only the Home call's speech is tested, and only against the first row. A closing Home makes the end
# state the first row whatever happened. Not ?: help pages step on a repeat inside 8 s, so a ? here
# would make help.txt hear page 2. At most five pairs; usually one, about 3 s; a mod that never answers
# costs about 15 s and is reported, and the scenarios then fail on their own. Then one pad press nothing
# claims on the main menu (R3 is in no row of the pad table and the shell binds nothing to it), for the
# pad's own first-input loss.
$firstRow = '(?i)new game|новая игра'
if ($launched) {
    $ready = $false
    for ($try = 1; $try -le 5 -and -not $ready; $try++) {
        foreach ($k in "End", "Home") {
            $r = Invoke-Xctl @("key", $k, "-Settle", "1500", "-Quiet", "300")
            if ($r.Code -eq 5) { $r.Lines | ForEach-Object { Write-Output $_ }; Write-Output "CRASH during warm-up"; exit 5 }
        }
        if (Get-Speech $r.Lines | Where-Object { $_ -match $firstRow }) { $ready = $true }
    }
    $r = Invoke-Xctl @("key", "Home", "-Settle", "600", "-Quiet", "300")
    if ($r.Code -eq 5) { $r.Lines | ForEach-Object { Write-Output $_ }; Write-Output "CRASH during warm-up"; exit 5 }
    if (-not $ready) { Write-Output "warm-up: five End, Home pairs never spoke the first main menu row; input may not be reaching the game" }
    $r = Invoke-Xctl @("pad", "R3", "-Settle", "600", "-Quiet", "300")
    if ($r.Code -eq 5) { $r.Lines | ForEach-Object { Write-Output $_ }; Write-Output "CRASH during warm-up"; exit 5 }
}

# ---- run
$clock = Get-Date
$allSpeech = New-Object System.Collections.Generic.List[string]
$results = @()
foreach ($s in $picked) {
    $failure = $null
    if ($s.Errors.Count) { $failure = "scenario does not parse: " + ($s.Errors -join "; ") }
    $heard = @()
    foreach ($st in $s.Steps) {
        if ($failure) { break }
        switch ($st.Verb) {
            { $_ -in "pad", "key" } {
                $r = Invoke-Xctl @($st.Verb, $st.Arg)
                if ($r.Code -eq 5) { $r.Lines | ForEach-Object { Write-Output $_ }; Write-Output "CRASH in $($s.Name) at line $($st.N)"; exit 5 }
                $heard = @(Get-Speech $r.Lines)
                $allSpeech.AddRange([string[]]$heard)
                if ($r.Code -ne 0) { $failure = "xctl exited $($r.Code): $($r.Lines -join ' | ')" }
            }
            "wait" {
                # A press already consumed the speech it caused, so look there before waiting for more.
                if ($heard | Where-Object { $_ -match $st.Arg }) { break }
                $secs = if ($st.Secs) { $st.Secs } else { 10 }
                $r = Invoke-Xctl @("wait", $st.Arg, "-Timeout", "$secs")
                if ($r.Code -eq 5) { $r.Lines | ForEach-Object { Write-Output $_ }; Write-Output "CRASH in $($s.Name) at line $($st.N)"; exit 5 }
                $heard = @(Get-Speech $r.Lines)
                $allSpeech.AddRange([string[]]$heard)
                if ($r.Code -ne 0) { $failure = "no speech matched within ${secs}s" }
            }
            "expect" { if (-not ($heard | Where-Object { $_ -match $st.Arg })) { $failure = "nothing spoken matched" } }
            "absent" { if ($heard | Where-Object { $_ -match $st.Arg }) { $failure = "a spoken line matched" } }
            "screen" {
                $r = Invoke-Xctl @("status")
                if ($r.Code -eq 5) { $r.Lines | ForEach-Object { Write-Output $_ }; exit 5 }
                if (($r.Lines -join "`n") -notmatch $st.Arg) { $failure = "/status did not match" }
            }
        }
        if ($failure) {
            $failure = "line $($st.N): $($st.Verb) $($st.Arg)`n      $failure`n      speech: " +
                $(if ($heard.Count) { ($heard | ForEach-Object { "SR> $_" }) -join "`n              " } else { "(silence)" })
        }
    }
    $results += @{ Name = $s.Name; Failure = $failure }
    if ($failure) { Write-Output "FAIL $($s.Name)  $failure" } else { Write-Output "ok   $($s.Name)" }
}

# ---- audit over all speech of the run
$auditFailed = $false
$double = @($allSpeech | Where-Object { $_ -match '  ' })
$markup = @($allSpeech | Where-Object { $_ -match '<[/A-Za-z]|%\w|XGParam' })
Write-Output ""
Write-Output "audit: $($allSpeech.Count) lines, $($double.Count) with a double space, $($markup.Count) with unresolved markup"
foreach ($l in ($double | Select-Object -Unique -First 10)) { Write-Output "  DOUBLE SPACE: $l" }
foreach ($l in ($markup | Select-Object -Unique -First 10)) { Write-Output "  MARKUP: $l" }
if ($double.Count -or $markup.Count) { $auditFailed = $true }
Write-Output "top shapes:"
$allSpeech | ForEach-Object { $_ -replace '\d+', 'N' } | Group-Object | Sort-Object Count -Descending |
    Select-Object -First 10 | ForEach-Object { Write-Output ("  {0,4}  {1}" -f $_.Count, $_.Name) }

$failed = @($results | Where-Object { $_.Failure })
$secs = [int]((Get-Date) - $clock).TotalSeconds
Write-Output ""
Write-Output "$($results.Count - $failed.Count)/$($results.Count) scenarios passed in ${secs}s$(if ($auditFailed) { ', audit FAILED' })"
exit ([int]($failed.Count -gt 0 -or $auditFailed))
