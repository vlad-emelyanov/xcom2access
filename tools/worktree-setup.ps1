<#
One command that gives a fresh git worktree what the build needs, run from inside the worktree:

  pwsh tools/worktree-setup.ps1            init the submodules, configure build/
  pwsh tools/worktree-setup.ps1 -Build     ... and build target X2Access (Release)
  pwsh tools/worktree-setup.ps1 -Deploy    ... and prepare what `xctl build` and the companion `deploy`
                                           target need (.env, the two X2 submodule trees, the shader cache)

Neither generated_sdk/ nor build/ is in git and submodules start empty, so a worktree cannot build
until: deps/prism, deps/minhook and deps/CodeRed-Generator are populated, and build/ is configured
with -DX2ACCESS_SDK_DIR pointing at the MAIN tree's generated_sdk/X2SDK. Safe to re-run. Offline:
it never contacts the game and never deploys (-Deploy only PREPARES; it runs no deploy target). Works under PowerShell 7 and Windows PowerShell 5.1.
#>
[CmdletBinding()]
Param(
    [switch] $Build,
    [switch] $Deploy,         # prepare .env, X2ModBuildCommon, the Highlander and the shader cache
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

# 1b. -Deploy: the inputs `xctl build` and the companion `deploy` target need. Prepares only.
if ($Deploy -and -not $isMain) {
    # .env: per-machine paths, untracked.
    $envSrc = Join-Path $main ".env"; $envDst = Join-Path $top ".env"
    if (Test-Path $envDst) { Write-Output ".env present" }
    elseif (Test-Path $envSrc) { Copy-Item $envSrc $envDst; Write-Output "copied .env from the main tree" }
    else { Fail "no .env in the main tree ($envSrc); copy env.example there first" }

    # The two companion submodules. Prefer the main tree's populated copy (offline, no clone of the
    # Highlander), WITHOUT its .git pointer file (a copied pointer breaks git status here); else init.
    foreach ($m in "deps/X2ModBuildCommon", "deps/X2WOTCCommunityHighlander") {
        $dst = Join-Path $top $m; $src = Join-Path $main $m
        $have = Get-ChildItem $dst -Force -ErrorAction Ignore | Where-Object { $_.Name -ne ".git" } | Select-Object -First 1
        if ($have) { Write-Output "$m present"; continue }
        $srcHas = Get-ChildItem $src -Force -ErrorAction Ignore | Where-Object { $_.Name -ne ".git" } | Select-Object -First 1
        if ($srcHas) {
            New-Item -ItemType Directory -Force $dst | Out-Null
            & robocopy $src $dst /E /XF .git /NFL /NDL /NJH /NJS /NP | Out-Null
            if ($LASTEXITCODE -ge 8) { Fail "robocopy $m failed ($LASTEXITCODE)" }
            $global:LASTEXITCODE = 0
            Write-Output "copied $m from the main tree"
        } else {
            [void](Invoke-Git submodule update --init $m)
            Write-Output "initialised submodule $m"
        }
        if (-not (Get-ChildItem $dst -Force -ErrorAction Ignore | Where-Object { $_.Name -ne ".git" } | Select-Object -First 1)) { Fail "$m is still empty" }
    }

    # Shader cache: without it the build runs the shader precompile and sits for 20 minutes.
    # Copied with a fresh timestamp so it reads as newer than the sources.
    $cacheDst = Join-Path $top "mods/BuildCache"
    $caches = @(Get-ChildItem (Join-Path $main "mods/BuildCache") -Filter "*ModShaderCache.upk" -ErrorAction Ignore)
    if (-not $caches) { Write-Output "warning: no mods/BuildCache/*ModShaderCache.upk in the main tree; run a build there once" }
    New-Item -ItemType Directory -Force $cacheDst | Out-Null
    foreach ($c in $caches) {
        $d = Join-Path $cacheDst $c.Name
        if (-not (Test-Path $d)) { Copy-Item $c.FullName $d }
        (Get-Item $d).LastWriteTime = Get-Date
    }
    Write-Output "deploy inputs ready (prepared only; no deploy target was run)"
} elseif ($Deploy) {
    Write-Output "-Deploy: this is the main tree, nothing to prepare"
}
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
