param(
    [string]$ExePath = "build/bin/Debug/GLTFSampleViewer.exe",
    [int]$BenchmarkFrames = 180,
    [string]$OutputDir = "build/regression/pure_crg",
    [switch]$SkipBuild
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$exeFull = $ExePath
if (-not [System.IO.Path]::IsPathRooted($exeFull)) {
    $exeFull = Join-Path $repoRoot $ExePath
}
$exeFull = (Resolve-Path $exeFull).Path

if (-not $SkipBuild) {
    Write-Host "[PureCRG] Build GLTFSampleViewer (Debug)..."
    & cmake --build (Join-Path $repoRoot "build") --config Debug --target GLTFSampleViewer
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Build failed with code $LASTEXITCODE"
        exit $LASTEXITCODE
    }
}

$timestamp = Get-Date -Format "yyyyMMdd_HHmmss"
$runDir = Join-Path $repoRoot $OutputDir
$runDir = Join-Path $runDir $timestamp
New-Item -ItemType Directory -Path $runDir -Force | Out-Null

$commonArgs = @(
    "-rp", $repoRoot,
    "-b",
    "-bfs", "$BenchmarkFrames"
)

$cases = @(
    @{ Name = "pure_gdr_smaa_toycar"; Args = @("--gltf-model=ToyCar", "--gltf-model-glb=1", "--gltf-gdr=1", "--gltf-smaa=1", "--gltf-wireframe=0") },
    @{ Name = "pure_gdr_no_smaa"; Args = @("--gltf-model=ToyCar", "--gltf-model-glb=1", "--gltf-gdr=1", "--gltf-smaa=0", "--gltf-wireframe=0") },
    @{ Name = "pure_gdr_wireframe"; Args = @("--gltf-model=ToyCar", "--gltf-model-glb=1", "--gltf-gdr=1", "--gltf-smaa=1", "--gltf-wireframe=1") },
    @{ Name = "pure_legacy_smaa"; Args = @("--gltf-model=ToyCar", "--gltf-model-glb=1", "--gltf-gdr=0", "--gltf-smaa=1", "--gltf-wireframe=0") },
    @{ Name = "pure_legacy_no_smaa"; Args = @("--gltf-model=ToyCar", "--gltf-model-glb=1", "--gltf-gdr=0", "--gltf-smaa=0", "--gltf-wireframe=0") },
    @{ Name = "pure_gdr_transmission_focus"; Args = @("--gltf-model=ToyCar", "--gltf-model-glb=1", "--gltf-gdr=1", "--gltf-smaa=1", "--gltf-wireframe=0") }
)

$results = @()
$failed = $false

foreach ($case in $cases) {
    $caseName = $case.Name
    $stdoutPath = Join-Path $runDir ("{0}.stdout.log" -f $caseName)
    $stderrPath = Join-Path $runDir ("{0}.stderr.log" -f $caseName)
    $argList = @($commonArgs + $case.Args)

    Write-Host "[PureCRG] Run case: $caseName"
    $start = Get-Date
    $process = Start-Process -FilePath $exeFull `
        -WorkingDirectory $repoRoot `
        -ArgumentList $argList `
        -RedirectStandardOutput $stdoutPath `
        -RedirectStandardError $stderrPath `
        -PassThru -Wait
    $end = Get-Date

    $validationCount = 0
    if (Test-Path $stdoutPath) {
        $validationCount += (Select-String -Path $stdoutPath -Pattern "Validation Error|ERROR:" -SimpleMatch:$false | Measure-Object).Count
    }
    if (Test-Path $stderrPath) {
        $validationCount += (Select-String -Path $stderrPath -Pattern "Validation Error|ERROR:" -SimpleMatch:$false | Measure-Object).Count
    }

    $passed = ($process.ExitCode -eq 0 -and $validationCount -eq 0)
    if (-not $passed) { $failed = $true }

    $results += [PSCustomObject]@{
        Name = $caseName
        ExitCode = $process.ExitCode
        ValidationErrors = $validationCount
        DurationSec = [Math]::Round(($end - $start).TotalSeconds, 3)
        Passed = $passed
        Stdout = $stdoutPath
        Stderr = $stderrPath
    }
}

$summaryJson = Join-Path $runDir "summary.json"
$summaryTxt = Join-Path $runDir "summary.txt"
$results | ConvertTo-Json -Depth 4 | Out-File -FilePath $summaryJson -Encoding utf8
$results | Format-Table -AutoSize | Out-String | Out-File -FilePath $summaryTxt -Encoding utf8

Write-Host "[PureCRG] Summary: $summaryTxt"
Write-Host "[PureCRG] Summary: $summaryJson"

if ($failed) {
    Write-Error "Pure CRG regression has failed cases."
    exit 1
}

Write-Host "[PureCRG] All cases passed."
exit 0
