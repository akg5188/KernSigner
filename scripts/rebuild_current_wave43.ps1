# Rebuild the current pinned Wave43 v0.0.7 firmware (commit 33e43fcbfc434d95328df55f0f37f5b801ae7fcf)
# without modifying the active checkout.
param(
    [string]$OutputDir = ""
)

$ErrorActionPreference = "Stop"

$SourceCommit = "33e43fcbfc434d95328df55f0f37f5b801ae7fcf"
$IdfCommit = "735507283d5b2f9fb363a1901172dbd9e847945d"
$ToolchainVersion = "esp-14.2.0_20260121"

$Repo = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
if ([string]::IsNullOrWhiteSpace($OutputDir)) {
    if ($Repo -match '[^\x00-\x7F]') {
        $OutputDir = Join-Path $env:SystemDrive "ks_build_wave43_repro"
    } else {
        $OutputDir = Join-Path $Repo "build_wave_43_current_repro"
    }
} elseif (-not [System.IO.Path]::IsPathRooted($OutputDir)) {
    $OutputDir = Join-Path $Repo $OutputDir
}
$SourceDir = Join-Path $OutputDir "source"

if (Test-Path -LiteralPath $OutputDir) {
    throw "Output already exists: $OutputDir (choose a new directory)"
}

git -C $Repo cat-file -e "$SourceCommit^{commit}" 2>$null
if ($LASTEXITCODE -ne 0) {
    Write-Host "Fetching pinned source commit $SourceCommit..."
    git -C $Repo fetch --no-tags origin $SourceCommit
    if ($LASTEXITCODE -ne 0) { throw "Failed to fetch $SourceCommit" }
}

$IdfPath = $env:IDF_PATH
if ([string]::IsNullOrWhiteSpace($IdfPath)) {
    $Candidates = @(
        "C:\Espressif\frameworks\esp-idf-v5.5.4",
        (Join-Path $env:USERPROFILE "esp-idf-v5.5.4"),
        (Join-Path $env:USERPROFILE "esp\esp-idf-v5.5.4")
    )
    foreach ($Candidate in $Candidates) {
        if (Test-Path -LiteralPath (Join-Path $Candidate "export.ps1")) {
            $IdfPath = $Candidate
            break
        }
    }
}

if ([string]::IsNullOrWhiteSpace($IdfPath) -or -not (Test-Path -LiteralPath (Join-Path $IdfPath "export.ps1"))) {
    throw "ESP-IDF v5.5.4 not found; set IDF_PATH to its directory."
}

$ActualIdfCommit = (git -C $IdfPath rev-parse HEAD 2>$null).Trim()
if ($ActualIdfCommit -ne $IdfCommit) {
    throw "Wrong ESP-IDF commit; expected $IdfCommit, got $ActualIdfCommit"
}

$env:PYTHONUTF8 = "1"
$env:PYTHONIOENCODING = "utf-8"
if ([string]::IsNullOrWhiteSpace($env:IDF_TOOLS_PATH) -and (Test-Path -LiteralPath "C:\Espressif\tools")) {
    $env:IDF_TOOLS_PATH = "C:\Espressif"
}
if ([string]::IsNullOrWhiteSpace($env:IDF_PYTHON_ENV_PATH) -and (Test-Path -LiteralPath "C:\Espressif\python_env\idf5.5_py3.11_env\Scripts\python.exe")) {
    $env:IDF_PYTHON_ENV_PATH = "C:\Espressif\python_env\idf5.5_py3.11_env"
}
if (Test-Path -LiteralPath "C:\Espressif\tools\idf-python\3.11.2\python.exe") {
    $env:PATH = "C:\Espressif\tools\idf-python\3.11.2;" + $env:PATH
}
$env:IDF_PATH = $IdfPath
. (Join-Path $IdfPath "export.ps1")

$CompilerCmd = Get-Command riscv32-esp-elf-gcc -ErrorAction SilentlyContinue
if (-not $CompilerCmd -or $CompilerCmd.Source -notlike "*$ToolchainVersion*") {
    $Found = if ($CompilerCmd) { $CompilerCmd.Source } else { "none" }
    throw "Wrong riscv32-esp-elf toolchain; expected $ToolchainVersion, got $Found"
}

New-Item -ItemType Directory -Path $OutputDir | Out-Null
git -C $Repo worktree add --detach $SourceDir $SourceCommit
if ($LASTEXITCODE -ne 0) { throw "git worktree add failed" }

git -C $SourceDir submodule update --init --recursive
if ($LASTEXITCODE -ne 0) { throw "git submodule update failed" }

Push-Location $SourceDir
try {
    $PyExe = (Get-Command python -ErrorAction SilentlyContinue).Source
    $IdfArgs = @(
        "-B", "build_wave_43_verify",
        "-D", "SDKCONFIG=build_wave_43_verify/sdkconfig",
        "-D", "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.defaults.wave_43"
    )
    if ($PyExe) {
        $IdfArgs += @("-D", ("PYTHON3_EXECUTABLE=" + ($PyExe -replace '\\', '/')))
    }
    $IdfArgs += "build"
    idf.py @IdfArgs
    if ($LASTEXITCODE -ne 0) { throw "idf.py build failed" }
} finally {
    Pop-Location
}

Write-Host ""
Write-Host "PASS: Wave43 firmware built from pinned commit $SourceCommit"
$Images = @(
    "build_wave_43_verify\kernsigner.bin",
    "build_wave_43_verify\bootloader\bootloader.bin",
    "build_wave_43_verify\partition_table\partition-table.bin",
    "build_wave_43_verify\ota_data_initial.bin"
)
foreach ($Rel in $Images) {
    $FullPath = Join-Path $SourceDir $Rel
    $Hash = (Get-FileHash -LiteralPath $FullPath -Algorithm SHA256).Hash.ToLowerInvariant()
    Write-Host "$Hash  $FullPath"
}
Write-Host "This script does not flash any device."
