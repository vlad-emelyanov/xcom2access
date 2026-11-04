<#
One command that gives a fresh git worktree what the build needs, run from inside the worktree:

  pwsh tools/worktree-setup.ps1            init the submodules, configure build/
  pwsh tools/worktree-setup.ps1 -Build     ... and build target X2Access (Release)

Neither generated_sdk/ nor build/ is in git and submodules start empty, so a worktree cannot build
until: deps/prism, deps/minhook and deps/CodeRed-Generator are populated, and build/ is configured
with -DX2ACCESS_SDK_DIR pointing at the MAIN tree's generated_sdk/X2SDK. Safe to re-run. Offline:
it never contacts the game and never deploys. Works under PowerShell 7 and Windows PowerShell 5.1.
#>
[CmdletBinding()]
Param(
    [switch] $Build,
    [string] $SdkDir = ""      # override the main tree's generated_sdk/X2SDK
)
$ErrorActionPreference = "Stop"

function Fail([string] $Message) { [Console]::Error.WriteLine("worktree-setup: $Message"); exit 1 }

function Invoke-Git {
    $out = & git @args 2>&1
    if ($LASTEXITCODE -ne 0) { Fail "git $($args -join ' ') failed:`n$($out -join "`n")" }
    return $out
}

$here = Split-Path -Parent $PSScriptRoot
Set-Location $here
if (-not (Get-Command git -ErrorAction Ignore)) { Fail "git is not on PATH" }

$top = [System.IO.Path]::GetFullPath(([string](Invoke-Git rev-parse --show-toplevel | Select-Object -First 1)).Trim())

# The first entry of `worktree list` is always the main working tree.
$mainLine = [string](Invoke-Git worktree list --porcelain | Where-Object { "$_" -like "worktree *" } | Select-Object -First 1)
$main = [System.IO.Path]::GetFullPath($mainLine.Substring(9).Trim())
$isMain = ($main.TrimEnd('\', '/') -ieq $top.TrimEnd('\', '/'))
Write-Output "worktree: $top"
Write-Output "main tree: $main$(if ($isMain) { ' (this is it)' })"

# 1. Submodules (idempotent: already-populated ones are left alone).
$mods = "deps/prism", "deps/minhook", "deps/CodeRed-Generator"
[void](Invoke-Git submodule update --init @mods)
foreach ($m in $mods) {
    if (-not (Get-ChildItem (Join-Path $top $m) -Force -ErrorAction Ignore | Select-Object -First 1)) {
        Fail "$m is still empty after submodule update"
    }
}
Write-Output "submodules ready: $($mods -join ', ')"

# 2. The SDK lives in the main tree only.
if (-not $SdkDir) { $SdkDir = Join-Path $main "generated_sdk/X2SDK" }
if (-not (Test-Path $SdkDir -PathType Container)) {
    Fail "SDK not found at $SdkDir. Generate it in the main tree first (docs/build.md), or pass -SdkDir."
}
$SdkDir = (Resolve-Path $SdkDir).Path -replace '\\', '/'

# 3. CMake: PATH first, then the standard install.
$cmakeCmd = Get-Command cmake -ErrorAction Ignore
$cmake = if ($cmakeCmd) { $cmakeCmd.Source } else { "C:\Program Files\CMake\bin\cmake.exe" }
if (-not (Test-Path $cmake)) { Fail "cmake not found on PATH or at $cmake" }

$buildDir = Join-Path $top "build"
Write-Output "configuring $buildDir (SDK $SdkDir)"
& $cmake -S $top -B $buildDir -A x64 "-DX2ACCESS_SDK_DIR=$SdkDir"
if ($LASTEXITCODE -ne 0) { Fail "cmake configure failed" }

# 4. Optional build. Not piped through anything that could stop reading early.
if ($Build) {
    Write-Output "building X2Access (Release)"
    & $cmake --build $buildDir --config Release --target X2Access -- /m /v:minimal /nologo
    if ($LASTEXITCODE -ne 0) { Fail "build failed" }
    $asi = Join-Path $buildDir "bin/Release/X2Access.asi"
    if (-not (Test-Path $asi)) { Fail "build reported success but $asi is missing" }
    Write-Output "built $asi"
} else {
    Write-Output "configured. Build with: cmake --build build --config Release --target X2Access"
}
