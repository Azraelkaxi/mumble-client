# Pack a windeployqt output directory into a single setup exe for auto-update.
param(
    [Parameter(Mandatory = $true)]
    [string]$SourceDir,
    [Parameter(Mandatory = $true)]
    [string]$OutExe
)

$ErrorActionPreference = "Stop"

$gcc = "D:\develop\env\Qt\Tools\mingw1310_64\bin\gcc.exe"
$windres = "D:\develop\env\Qt\Tools\mingw1310_64\bin\windres.exe"
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$stubSrc = Join-Path $scriptDir "setup_stub.c"
$icon = "D:\develop\mumble\icons\mumble.ico"

if (-not (Test-Path $gcc)) { throw "gcc not found: $gcc" }
if (-not (Test-Path $windres)) { throw "windres not found: $windres" }
if (-not (Test-Path (Join-Path $SourceDir "mumble.exe"))) { throw "mumble.exe not found in $SourceDir" }

$work = Join-Path $env:TEMP ("mumble-setup-pack-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $work | Out-Null

try {
    $rc = Join-Path $work "setup_stub.rc"
    $res = Join-Path $work "setup_stub.res"
    $stub = Join-Path $work "setup_stub.exe"
    $zip = Join-Path $work "payload.zip"
    $iconEsc = $icon.Replace("\", "\\")
    Set-Content -Path $rc -Encoding Ascii -Value ("1 ICON `"$iconEsc`"")

    & $windres -O coff -i $rc -o $res
    if ($LASTEXITCODE -ne 0) { throw "windres failed: $LASTEXITCODE" }

    & $gcc -municode -mwindows -O2 -s -static-libgcc -o $stub $stubSrc $res -lole32 -luuid -lshell32 -luser32
    if ($LASTEXITCODE -ne 0) { throw "gcc failed: $LASTEXITCODE" }

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    if (Test-Path $zip) { Remove-Item $zip -Force }
    [System.IO.Compression.ZipFile]::CreateFromDirectory($SourceDir, $zip, [System.IO.Compression.CompressionLevel]::Optimal, $false)

    $outDir = Split-Path -Parent $OutExe
    if ($outDir -and -not (Test-Path $outDir)) { New-Item -ItemType Directory -Path $outDir | Out-Null }
    if (Test-Path $OutExe) { Remove-Item $OutExe -Force }

    $out = [System.IO.File]::Create($OutExe)
    try {
        $stubStream = [System.IO.File]::OpenRead($stub)
        try { $stubStream.CopyTo($out) } finally { $stubStream.Close() }

        $zipStream = [System.IO.File]::OpenRead($zip)
        try {
            $zipLen = [UInt64]$zipStream.Length
            $zipStream.CopyTo($out)
        } finally { $zipStream.Close() }

        $footer = New-Object byte[] 16
        [Array]::Copy([BitConverter]::GetBytes($zipLen), 0, $footer, 0, 8)
        [Array]::Copy([Text.Encoding]::ASCII.GetBytes("MUMSFX01"), 0, $footer, 8, 8)
        $out.Write($footer, 0, 16)
    } finally {
        $out.Close()
    }

    $sizeMb = [math]::Round((Get-Item $OutExe).Length / 1MB, 1)
    Write-Host "Wrote $OutExe ($sizeMb MB)"
} finally {
    if (Test-Path $work) { Remove-Item $work -Recurse -Force }
}
