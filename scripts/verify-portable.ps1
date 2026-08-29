param(
    [Parameter(Mandatory = $true)]
    [string]$Executable
)

$ErrorActionPreference = 'Stop'
$workspaceRoot = Split-Path -Parent $PSScriptRoot
$verificationRoot = [System.IO.Path]::GetFullPath((Join-Path $workspaceRoot 'build\portable-verification'))
$testRoot = [System.IO.Path]::GetFullPath((Join-Path $verificationRoot ([Guid]::NewGuid().ToString('N'))))
$comparison = [System.StringComparison]::OrdinalIgnoreCase
if (-not $testRoot.StartsWith($verificationRoot + [System.IO.Path]::DirectorySeparatorChar, $comparison)) {
    throw "便携测试目录越界：$testRoot"
}

$programDirectory = Join-Path $testRoot '程序 文件'
$codexHome = Join-Path $testRoot 'Codex 配置\深层目录'
$copiedExecutable = Join-Path $programDirectory 'CodexTaskLight.exe'
$hadCodexHome = Test-Path -LiteralPath 'Env:CODEX_HOME'
$previousCodexHome = $env:CODEX_HOME
$backgroundProcess = $null

function Invoke-PortableCommand {
    param([Parameter(Mandatory = $true)][string]$Argument)
    $process = Start-Process -FilePath $copiedExecutable `
        -ArgumentList $Argument `
        -WindowStyle Hidden `
        -Wait `
        -PassThru
    if ($process.ExitCode -ne 0) {
        throw "便携验证命令失败：$Argument（退出码 $($process.ExitCode)）"
    }
}

try {
    New-Item -ItemType Directory -Force -Path $programDirectory | Out-Null
    Copy-Item -LiteralPath $Executable -Destination $copiedExecutable
    $env:CODEX_HOME = $codexHome

    Invoke-PortableCommand '--self-test'
    Invoke-PortableCommand '--install-hooks'

    $hooksPath = Join-Path $codexHome 'hooks.json'
    if (-not (Test-Path -LiteralPath $hooksPath)) {
        throw "未在自定义 CODEX_HOME 生成 hooks.json：$hooksPath"
    }
    $hooks = Get-Content -Raw -Encoding UTF8 -LiteralPath $hooksPath | ConvertFrom-Json
    $events = @('UserPromptSubmit', 'PermissionRequest', 'Stop', 'SessionEnd')
    foreach ($eventName in $events) {
        $handler = $hooks.hooks.$eventName[0].hooks[0]
        if ($handler.type -ne 'command') {
            throw "Hook 类型错误：$eventName"
        }
        if ([string]$handler.commandWindows -notlike "*$copiedExecutable*") {
            throw "Windows Hook 未引用便携 EXE：$eventName"
        }
        if ([string]$handler.commandWindows -match '(?i)python|powershell|\.bat\b|\.cmd\b') {
            throw "Hook 意外依赖外部脚本环境：$eventName"
        }
    }

    Invoke-PortableCommand '--check-hooks'

    $backgroundProcess = Start-Process -FilePath $copiedExecutable `
        -ArgumentList '--background' `
        -WindowStyle Hidden `
        -PassThru
    $bridgeReady = $false
    foreach ($attempt in 1..20) {
        Start-Sleep -Milliseconds 100
        $probe = Start-Process -FilePath $copiedExecutable `
            -ArgumentList @('--signal', 'running') `
            -WindowStyle Hidden `
            -Wait `
            -PassThru
        if ($probe.ExitCode -eq 0) {
            $bridgeReady = $true
            break
        }
    }
    if (-not $bridgeReady) {
        throw '本机灯光通道未在 2 秒内就绪。'
    }

    $sessionDirectory = Join-Path $codexHome 'sessions\2026\08\30'
    New-Item -ItemType Directory -Force -Path $sessionDirectory | Out-Null
    $sessionLog = Join-Path $sessionDirectory 'rollout-watcher-verification.jsonl'
    $utf8NoBom = [System.Text.UTF8Encoding]::new($false)
    $sessionMeta = @{
        type = 'session_meta'
        payload = @{
            session_id = 'portable-watcher-session'
            cwd = $programDirectory
        }
    } | ConvertTo-Json -Compress -Depth 4
    $taskStarted = @{
        type = 'event_msg'
        payload = @{
            type = 'task_started'
            turn_id = 'portable-watcher-turn'
        }
    } | ConvertTo-Json -Compress -Depth 4
    [System.IO.File]::WriteAllText(
        $sessionLog,
        $sessionMeta + [Environment]::NewLine + $taskStarted + [Environment]::NewLine,
        $utf8NoBom)

    $runtimeStatusPath = Join-Path $programDirectory 'CodexTaskLight.status.json'
    $runningObserved = $false
    foreach ($attempt in 1..40) {
        Start-Sleep -Milliseconds 100
        if (-not (Test-Path -LiteralPath $runtimeStatusPath)) { continue }
        try {
            $runtimeStatus = Get-Content -Raw -Encoding UTF8 -LiteralPath $runtimeStatusPath |
                ConvertFrom-Json
            if ($runtimeStatus.verified -and
                $runtimeStatus.source -eq 'codex-session-log' -and
                $runtimeStatus.state -eq 'running') {
                $runningObserved = $true
                break
            }
        } catch {
            # The writer uses atomic replacement; retry if antivirus briefly delays the rename.
        }
    }
    if (-not $runningObserved) {
        throw '会话监听器未识别 task_started 真实格式。'
    }

    $taskCompleted = @{
        type = 'event_msg'
        payload = @{
            type = 'task_complete'
            turn_id = 'portable-watcher-turn'
            last_agent_message = 'ignored by Codex Task Light'
        }
    } | ConvertTo-Json -Compress -Depth 4
    [System.IO.File]::AppendAllText(
        $sessionLog, $taskCompleted + [Environment]::NewLine, $utf8NoBom)
    $completedObserved = $false
    foreach ($attempt in 1..40) {
        Start-Sleep -Milliseconds 100
        try {
            $runtimeStatus = Get-Content -Raw -Encoding UTF8 -LiteralPath $runtimeStatusPath |
                ConvertFrom-Json
            if ($runtimeStatus.source -eq 'codex-session-log' -and
                $runtimeStatus.state -eq 'completed' -and
                $runtimeStatus.real_event_count -ge 2) {
                $completedObserved = $true
                break
            }
        } catch {
            # Retry the atomic status read.
        }
    }
    if (-not $completedObserved) {
        throw '会话监听器未识别 task_complete 真实格式。'
    }

    foreach ($state in @('needs-input', 'completed', 'failed', 'idle')) {
        Invoke-PortableCommand "--signal $state"
    }

    Invoke-PortableCommand '--uninstall-hooks'
    Invoke-PortableCommand '--exit'
    $backgroundProcess.WaitForExit(3000) | Out-Null
    Write-Output '便携验证通过：单个 EXE 可在中文/空格路径下完成会话监听、真实格式开始/完成事件、Hooks 备用通道和全状态切换。'
}
finally {
    if ($backgroundProcess -and -not $backgroundProcess.HasExited) {
        Stop-Process -Id $backgroundProcess.Id -Force -ErrorAction SilentlyContinue
    }
    if ($hadCodexHome) {
        $env:CODEX_HOME = $previousCodexHome
    } else {
        Remove-Item -LiteralPath 'Env:CODEX_HOME' -ErrorAction SilentlyContinue
    }
    if (Test-Path -LiteralPath $testRoot) {
        $resolvedTestRoot = [System.IO.Path]::GetFullPath($testRoot)
        if ($resolvedTestRoot.StartsWith($verificationRoot + [System.IO.Path]::DirectorySeparatorChar,
                                         $comparison)) {
            Remove-Item -LiteralPath $resolvedTestRoot -Recurse -Force
        }
    }
}
