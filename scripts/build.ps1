param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release',
    [switch]$SkipPublish
)

$ErrorActionPreference = 'Stop'
$workspaceRoot = Split-Path -Parent $PSScriptRoot
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'

# Codex 的受控进程环境可能同时包含 Path 和 PATH。旧版 MSBuild 在创建
# 编译器子进程时会把它们视为重复键，因此只在本构建进程内合并为一个 Path。
$processEnvironment = [System.Environment]::GetEnvironmentVariables([System.EnvironmentVariableTarget]::Process)
$pathValues = @(
    foreach ($key in $processEnvironment.Keys) {
        if ([string]$key -ieq 'Path') { [string]$processEnvironment[$key] }
    }
)
Remove-Item -LiteralPath 'Env:Path' -ErrorAction SilentlyContinue
Remove-Item -LiteralPath 'Env:PATH' -ErrorAction SilentlyContinue
$env:Path = (($pathValues -join ';').Split(';') | Where-Object { $_ } | Select-Object -Unique) -join ';'

if (-not (Test-Path -LiteralPath $vswhere)) {
    throw '未找到 Visual Studio Build Tools (vswhere.exe)。'
}

$buildTools = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $buildTools) {
    throw '未安装 Visual C++ x64 构建工具。'
}

$msbuild = Join-Path $buildTools 'MSBuild\Current\Bin\MSBuild.exe'
if (-not (Test-Path -LiteralPath $msbuild)) {
    throw "未找到 MSBuild：$msbuild"
}

& $msbuild (Join-Path $workspaceRoot 'CodexTaskLight.sln') `
    /m `
    /t:Build `
    "/p:Configuration=$Configuration" `
    /p:Platform=x64 `
    /nologo `
    /verbosity:minimal

if ($LASTEXITCODE -ne 0) {
    throw "构建失败，退出码：$LASTEXITCODE"
}

$builtExecutable = Join-Path $workspaceRoot "build\$Configuration\CodexTaskLight.exe"
if (-not (Test-Path -LiteralPath $builtExecutable)) {
    throw "未找到构建产物：$builtExecutable"
}

if ($Configuration -eq 'Release') {
    $dumpbin = Join-Path $buildTools 'VC\Tools\MSVC'
    $dumpbin = Get-ChildItem -LiteralPath $dumpbin -Directory |
        Sort-Object Name -Descending |
        ForEach-Object { Join-Path $_.FullName 'bin\Hostx64\x64\dumpbin.exe' } |
        Where-Object { Test-Path -LiteralPath $_ } |
        Select-Object -First 1
    if (-not $dumpbin) {
        throw '未找到 dumpbin.exe，无法验证便携版依赖。'
    }
    $dependencyReport = (& $dumpbin /nologo /dependents $builtExecutable 2>&1) -join "`n"
    if ($dependencyReport -match '(?i)VCRUNTIME|MSVCP\d|UCRTBASE|PYTHON\d*\.DLL|HOSTFXR|CORECLR') {
        throw "发现不允许的外部运行库依赖：`n$dependencyReport"
    }
    Write-Output '依赖检查通过：仅使用 Windows 系统 DLL，无 Python/.NET/VC++ 运行库依赖。'
}

if ($SkipPublish) {
    Write-Output '编译完成；已按参数跳过 release 发布复制。'
    return
}

$releaseDir = Join-Path $workspaceRoot 'release'
New-Item -ItemType Directory -Force -Path $releaseDir | Out-Null
Copy-Item -Force -LiteralPath $builtExecutable -Destination $releaseDir
$guidePath = Join-Path $releaseDir 'README.md'
$chineseGuidePath = Join-Path $releaseDir 'README.zh-CN.md'
$licensePath = Join-Path $workspaceRoot 'LICENSE'
Copy-Item -Force -LiteralPath (Join-Path $workspaceRoot 'README.md') -Destination $guidePath
Copy-Item -Force -LiteralPath (Join-Path $workspaceRoot 'README.zh-CN.md') `
    -Destination $chineseGuidePath

$artifact = Get-Item -LiteralPath (Join-Path $releaseDir 'CodexTaskLight.exe')
if ($Configuration -eq 'Release') {
    & (Join-Path $PSScriptRoot 'verify-portable.ps1') -Executable $artifact.FullName
}
$zipPath = Join-Path $releaseDir 'CodexTaskLight-win-x64-portable.zip'
$portableFiles = @($artifact.FullName, $guidePath, $chineseGuidePath, $licensePath)
Compress-Archive -LiteralPath $portableFiles -DestinationPath $zipPath -Force
$singleFileZipPath = Join-Path $releaseDir 'CodexTaskLight-win11-x64-single-file.zip'
Compress-Archive -LiteralPath $artifact.FullName -DestinationPath $singleFileZipPath -Force
$checksumPath = Join-Path $releaseDir 'SHA256SUMS.txt'
$checksumFiles = @($artifact.FullName, $zipPath, $singleFileZipPath)
$checksumLines = foreach ($file in $checksumFiles) {
    $item = Get-Item -LiteralPath $file
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $item.FullName).Hash.ToLowerInvariant()
    "$hash  $($item.Name)"
}
$utf8NoBom = [System.Text.UTF8Encoding]::new($false)
[System.IO.File]::WriteAllLines($checksumPath, $checksumLines, $utf8NoBom)
$sha256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $artifact.FullName).Hash
Write-Output "构建完成：$($artifact.FullName)"
Write-Output "文件大小：$([math]::Round($artifact.Length / 1KB, 1)) KB"
Write-Output "便携包：$zipPath"
Write-Output "单文件包：$singleFileZipPath"
Write-Output "校验文件：$checksumPath"
Write-Output "SHA256：$sha256"
