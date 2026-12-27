param([ValidateSet("x86_64-pc-windows-msvc", "i686-pc-windows-msvc")][string]$Target = "x86_64-pc-windows-msvc")
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "native-step.ps1")
. (Join-Path $PSScriptRoot "native-cold-diagnostics.ps1")
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
Set-Location $repo
$arch = if ($Target -eq "i686-pc-windows-msvc") { "x86" } else { "x64" }
$bin = Join-Path $repo "target\$Target\debug"
$cli = Join-Path $bin "shirusu.exe"
$dll = Join-Path $bin "shirusu_agent_dll.dll"
Invoke-Native { cargo build -p shirusu-e2e --target $Target --bin shirusu-capture-drop-e2e --bin shirusu-verify-reattach } "capture abandonment helper ($arch)"
$dropHelper = Join-Path $bin "shirusu-capture-drop-e2e.exe"
$scopeHelper = Join-Path $bin "shirusu-verify-reattach.exe"
$work = Join-Path $repo ("target\attach-rollback-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory $work | Out-Null
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "MSVC compiler not found" }
$dev = Join-Path $vs "Common7\Tools\VsDevCmd.bat"
$source = Join-Path $repo "e2e\native\attach-rollback.cpp"
$exe = Join-Path $work "attach-rollback.exe"
$compile = "`"$dev`" -arch=$arch && cl /nologo /W4 /WX /O2 /GS- /Fe:`"$exe`" /Fo:`"$work\fixture.obj`" `"$source`" /link /ENTRY:entry /SUBSYSTEM:CONSOLE /NODEFAULTLIB kernel32.lib"
$buildScript = Join-Path $work "build.cmd"
@("@echo off", "call $compile") | Set-Content -Encoding ascii $buildScript
Invoke-Native { cmd /d /c $buildScript } "attach rollback fixture ($arch)"
$targetProcess = $null
$recorderProcess = $null
$coldDir = Join-Path $work "cold-diagnostics"
$previousColdDir = $env:SHIRUSU_COLD_DIAGNOSTIC_DIR
$coldError = $null
$threadApiArgs = @()
$pidApiId = $null
$priorColdFiles = @()
try {
    $catalogResult = Invoke-NativeCaptured -FilePath $cli -ArgumentList @("capabilities", "--json") -TimeoutSeconds 60
    if ($catalogResult.ExitCode -ne 0) { throw "could not read API catalog" }
    $catalog = $catalogResult.Output | ConvertFrom-Json
    foreach ($apiName in @("GetCurrentProcessId", "GetLastError", "SetLastError", "CreateFileW")) {
        $matchesApi = @($catalog.apis | Where-Object { $_.module -ieq "kernel32.dll" -and $_.function -ceq $apiName })
        if ($matchesApi.Count -ne 1) { throw "expected one catalog entry for $apiName" }
        $apiId = [uint32]$matchesApi[0].id
        if ($apiName -ceq "GetCurrentProcessId") { $pidApiId = $apiId }
        $threadApiArgs += @("--thread-api-id", "$apiId")
    }
} catch {
    $coldError = $_.Exception.Message
    $threadApiArgs = @()
}
function Wait-Marker([string]$name) {
    $deadline = [DateTime]::UtcNow.AddSeconds(30)
    while (-not (Test-Path (Join-Path $work $name))) {
        if ($targetProcess.HasExited) { throw "attach target exited early: $($targetProcess.ExitCode)" }
        if ([DateTime]::UtcNow -ge $deadline) { throw "timed out waiting for $name" }
        Start-Sleep -Milliseconds 20
    }
}
try {
    # All attach attempts share this fixture process, but the individual
    # Agent mappings are bound to distinct session identities.
    $env:SHIRUSU_COLD_DIAGNOSTIC_DIR = $null
    if ($null -eq $coldError) {
        try {
            New-Item -ItemType Directory $coldDir | Out-Null
            $env:SHIRUSU_COLD_DIAGNOSTIC_DIR = $coldDir
        } catch { $coldError = $_.Exception.Message }
    }
    $targetProcess = Start-Process -FilePath $exe -WorkingDirectory $work -PassThru
    Wait-Marker "ready"
    for ($attempt = 0; $attempt -lt 3; $attempt++) {
        # A directory cannot be opened as a Trace file. This fails after init.
        $failure = & $cli attach $targetProcess.Id --dll $dll --output $work 2>&1
        $exitCode = $LASTEXITCODE
        $failure | Set-Content (Join-Path $work "failure-$attempt.txt")
        if ($exitCode -ne 1 -or ($failure -join "
") -notmatch 'rollback: Confirmed') {
            throw "attach failure did not confirm rollback: $failure"
        }
        if ($targetProcess.HasExited) { throw "failed attach terminated the application" }
    }
    foreach ($mode in @("drop", "unwind")) {
        $discarded = Join-Path $work "abandoned-$mode.trace"
        Invoke-NativeWithTimeout -FilePath $dropHelper -ArgumentList @($dll, "$($targetProcess.Id)", $discarded, $mode)
        if ($targetProcess.HasExited) { throw "abandoned attach terminated the application" }
    }
    # Snapshot only names from earlier sessions, before requesting the
    # original rollback check. Do not require every failed session to have
    # made a diagnostic mapping, but never attribute its file to the final one.
    if ($null -eq $coldError) {
        try {
            $priorColdFiles = @(Get-ChildItem -LiteralPath $coldDir -File -Filter "cold-*.bin" | Select-Object -ExpandProperty Name)
        } catch { $coldError = $_.Exception.Message }
    }
    New-Item -ItemType File (Join-Path $work "check-rollback") | Out-Null
    Wait-Marker "rollback-checked"

    $trace = Join-Path $work "reattach.trace"
    $start = [System.Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $cli
    $start.WorkingDirectory = $work
    $start.UseShellExecute = $false
    foreach ($argument in @("attach", "$($targetProcess.Id)", "--dll", $dll, "--output", $trace)) {
        $start.ArgumentList.Add($argument)
    }
    $recorderProcess = [System.Diagnostics.Process]::Start($start)
    Wait-Marker "reattach.trace"
    New-Item -ItemType File (Join-Path $work "exercise") | Out-Null
    Wait-Marker "exercise-done"
    New-Item -ItemType File (Join-Path $work "stop") | Out-Null
    if (-not $recorderProcess.WaitForExit(30000)) { throw "reattach recorder did not finish" }
    if ($recorderProcess.ExitCode -notin @(0,2)) { throw "reattach failed: $($recorderProcess.ExitCode)" }
    if (-not $targetProcess.WaitForExit(10000) -or $targetProcess.ExitCode -ne 0) {
        throw "application result changed by failed attach"
    }
    $raw = & $cli inspect $trace --json @threadApiArgs
    if ($LASTEXITCODE -notin @(0,1)) { throw "reattach trace could not be inspected" }
    $summary = ($raw -join "
") | ConvertFrom-Json
    $api = @($summary.api_stats | Where-Object { $_.api -eq "kernel32!GetCurrentProcessId" })
    $cold = $null
    if ($null -eq $coldError) {
        try {
            $cold = Read-ReattachColdDiagnostics $coldDir $summary.thread_api_stats ([uint64]$targetProcess.Id) $priorColdFiles
        } catch {
            $coldError = $_.Exception.Message
            $cold = $null
        }
    }
    $exerciseScope = $null
    $scopeOK = $false
    try {
        # Unlike the fixture itself, this numeric-only reader may hold
        # decoded event bytes; never retain a new process dump on timeout.
        $scopeDiagnosticDir = $env:SHIRUSU_DIAGNOSTIC_DIR
        try {
            $env:SHIRUSU_DIAGNOSTIC_DIR = $null
            $scopeResult = Invoke-NativeCaptured -FilePath $scopeHelper -ArgumentList @($trace, "$($targetProcess.Id)") -TimeoutSeconds 60
        } finally {
            $env:SHIRUSU_DIAGNOSTIC_DIR = $scopeDiagnosticDir
        }
        $scopeResultData = $scopeResult.Output | ConvertFrom-Json
        # Select and coerce only numeric fields; never retain helper text or
        # any raw event payload, even on an unexpected diagnostic error.
        $fields = @("status")
        if ($null -ne $scopeResultData.paired) {
            $fields += @("session_id", "process_id", "writer", "start", "end", "enter", "leave", "paired")
        }
        $exerciseScope = [ordered]@{}
        foreach ($field in $fields) {
            $value = $scopeResultData.$field
            if ($value -isnot [int] -and $value -isnot [long] -and $value -isnot [uint64] -and
                $value -isnot [System.Numerics.BigInteger]) { throw "invalid numeric scope receipt" }
            $exerciseScope[$field] = [uint64]$value
        }
        $scopeOK = ($scopeResult.ExitCode -eq 0 -and $exerciseScope.status -eq 0 -and
            $exerciseScope.enter -eq 100 -and $exerciseScope.leave -eq 100 -and $exerciseScope.paired -eq 100 -and
            $null -ne $cold -and $exerciseScope.session_id -eq $cold.session_id -and
            $cold.raw_pid -eq $targetProcess.Id -and $null -ne $pidApiId -and
            @($cold.owners | Where-Object { $_.trace_thread_id -eq $exerciseScope.writer -and
                $_.raw_tid -ne 0 -and $_.status -eq 1 }).Count -eq 1 -and
            @($summary.thread_api_stats | Where-Object { $_.session_id -eq $exerciseScope.session_id -and
                $_.process_id -eq $exerciseScope.process_id -and $_.raw_pid -eq $targetProcess.Id -and
                $_.thread_id -eq $exerciseScope.writer -and $_.api_id -eq $pidApiId -and
                $_.enter -ge 100 -and $_.leave -ge 100 }).Count -eq 1)
    } catch {
        $scopeOK = $false
        $exerciseScope = $null
    }
    try {
        # Save only final-session numeric evidence before the original gate
        # throws. A diagnostic problem does not change the assertion order.
        $receipt = [ordered]@{
            version=1; target=$Target; commit=(git rev-parse HEAD)
            target_pid=[uint64]$targetProcess.Id; minimum_exercise_calls=100
            pid_api_count=$api.Count
            pid_enter=$(if ($api.Count -eq 1) { $api[0].enter } else { $null })
            pid_leave=$(if ($api.Count -eq 1) { $api[0].leave } else { $null })
            observed_thread_api_stats=@($summary.thread_api_stats)
            event_integrity=$summary.integrity.event_integrity
            capture_coverage=$summary.integrity.capture_coverage
            cold_diagnostic=$cold; cold_diagnostic_error=$coldError
            exercise_scope=$exerciseScope
        }
        $receiptPath = Join-Path $work "reattach-cold.json"
        $receipt | ConvertTo-Json -Depth 8 | Set-Content $receiptPath
        if ($env:SHIRUSU_DIAGNOSTIC_DIR) {
            Copy-Item -LiteralPath $receiptPath -Destination $env:SHIRUSU_DIAGNOSTIC_DIR -Force
        }
    } catch {
        if ($null -eq $coldError) { $coldError = $_.Exception.Message }
    }
    if ($api.Count -ne 1 -or $api[0].enter -lt 100 -or $api[0].leave -lt 100) {
        throw "reattach did not record the requested API exercise"
    }
    $coverageRaw = & $cli coverage $trace --json
    if ($LASTEXITCODE -notin @(0,1)) { throw "coverage ledger failed" }
    $coverage = ($coverageRaw -join [Environment]::NewLine) | ConvertFrom-Json
    $pidApi = @($coverage.apis | Where-Object { $_.api -eq "kernel32!GetCurrentProcessId" })
    if ($pidApi.Count -ne 1 -or $pidApi[0].enter -lt 100) { throw "coverage observation count missing" }
    $iat = @($pidApi[0].hook_evidence | Where-Object { $_.method -eq "iat" -and $_.reason -eq "noncanonical-import-preserved" })
    $inline = @($pidApi[0].hook_evidence | Where-Object { $_.method -eq "inline" })
    if ($iat.Count -ne 1 -or $inline.Count -ne 1 -or -not $inline[0].reason) { throw "native per-API hook evidence missing" }
    if ($null -ne $coldError) { throw "reattach cold diagnostic failed: $coldError" }
    if (-not $scopeOK) { throw "reattach marker-scoped PID exercise incomplete" }
    Write-Host "API coverage ledger passed ($arch)"
    Write-Host "Attach rollback, abandonment, unwind, IAT wrapper preservation and reattach passed ($arch)"
} finally {
    $env:SHIRUSU_COLD_DIAGNOSTIC_DIR = $previousColdDir
    foreach ($process in @($recorderProcess, $targetProcess)) {
        if ($null -ne $process) {
            if (-not $process.HasExited) { $process.Kill($true); $null = $process.WaitForExit(10000) }
            $process.Dispose()
        }
    }
    if ($env:SHIRUSU_DIAGNOSTIC_DIR) {
        Get-ChildItem $work -File | Where-Object { $_.Extension -in @(".trace", ".txt") } |
            Copy-Item -Destination $env:SHIRUSU_DIAGNOSTIC_DIR
    }
    # Target and recorder are gone; the bounded raw numeric sidecars were
    # consumed into the final-session receipt, not copied to the artifact.
    if (Test-Path -LiteralPath $coldDir) {
        try { Remove-Item -LiteralPath $coldDir -Recurse -Force }
        catch { Write-Warning "reattach cold diagnostic temporary cleanup failed" }
    }
}
