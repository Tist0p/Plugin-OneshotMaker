param(
    [string]$Version = "3.1.0",
    [string]$Configuration = "Release",
    [string]$Generator = "Visual Studio 17 2022",
    [switch]$SkipPluginval
)

$ErrorActionPreference = "Stop"

$RootDir = Resolve-Path (Join-Path $PSScriptRoot "..")
$PluginDir = Join-Path $RootDir "plugin-vst3"
$BuildDir = Join-Path $PluginDir "build-win-release"
$DistDir = Join-Path $RootDir "dist"
$StageDir = Join-Path $DistDir "OneShotForge-win-x64"
$ZipPath = Join-Path $DistDir "OneShotForge-v$Version-win-x64.zip"

Write-Host "[release-win] Configuration OneShot Forge v$Version ($Configuration)..."

# 1. Configure & build Release
cmake -S $PluginDir -B $BuildDir -G $Generator -A x64
cmake --build $BuildDir --config $Configuration --parallel

# 2. Run CTest unit tests
Write-Host "[release-win] Execution des tests CTest..."
ctest --test-dir $BuildDir -C $Configuration --output-on-failure

# 3. Resolve built artifacts
$Vst3Src = Join-Path $BuildDir "OneShotForge_artefacts\$Configuration\VST3\OneShot Forge.vst3"
$ExeSrc = Join-Path $BuildDir "OneShotForge_artefacts\$Configuration\Standalone\OneShot Forge.exe"

if (-not (Test-Path $Vst3Src)) {
    throw "[release-win] Bundle VST3 introuvable : $Vst3Src"
}

# 4. Optional pluginval check
if (-not $SkipPluginval) {
    $PluginvalCmd = Get-Command pluginval.exe -ErrorAction SilentlyContinue
    if ($PluginvalCmd) {
        Write-Host "[release-win] Validation pluginval (strictness=5)..."
        & $PluginvalCmd.Source --strictness-level 5 --validate-in-process --timeout-ms 60000 --skip-gui-tests $Vst3Src
        if ($LASTEXITCODE -ne 0) {
            throw "[release-win] pluginval a echoue (code $LASTEXITCODE)."
        }
    } else {
        Write-Host "[release-win] pluginval.exe absent — etape ignoree."
    }
}

# 5. Stage files
if (Test-Path $StageDir) {
    Remove-Item -Recurse -Force $StageDir
}
New-Item -ItemType Directory -Force -Path $StageDir | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $StageDir "models") | Out-Null

Copy-Item -Recurse -Force $Vst3Src (Join-Path $StageDir "OneShot Forge.vst3")
if (Test-Path $ExeSrc) {
    Copy-Item -Force $ExeSrc (Join-Path $StageDir "OneShot Forge.exe")
}

$ExportsDir = Join-Path $RootDir "model\exports"
if (Test-Path $ExportsDir) {
    Copy-Item -Recurse -Force (Join-Path $ExportsDir "*") (Join-Path $StageDir "models") -ErrorAction SilentlyContinue
}

# 6. Create portable zip
if (Test-Path $ZipPath) {
    Remove-Item -Force $ZipPath
}
Compress-Archive -Path "$StageDir\*" -DestinationPath $ZipPath -Force
Write-Host "[release-win] Archive portable prete : $ZipPath"

# 7. Optional Inno Setup installer build
$Iscc = Get-Command iscc.exe -ErrorAction SilentlyContinue
$IssScript = Join-Path $RootDir "scripts\OneShotForge.iss"
if ($Iscc -and (Test-Path $IssScript)) {
    Write-Host "[release-win] Compilation de l'installateur Inno Setup..."
    & $Iscc.Source "/DMyAppVersion=$Version" "/DStageDir=$StageDir" $IssScript
} else {
    Write-Host "[release-win] iscc.exe (Inno Setup) absent — lancez OneShotForge.iss manuellement pour generer le .exe."
}
