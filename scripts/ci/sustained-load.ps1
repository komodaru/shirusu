# Sustained high-frequency capture (review P1). The native high-load
# benchmark is a finite burst: the Host may keep converting after the target
# exits, so "no loss" there says nothing about continuous recording. This runs
# the same calls for 10-30 s, paced and unpaced, and reports per run:
#   - application throughput per second (does capture slow it down over time?)
#   - events captured and the Host's received/converted rate
#   - loss rate (dropped / produced) and the integrity verdict
#   - Host queue peak, queue-full waits, and the backlog left at target exit
#     (Host wall time after the application's own measured interval)
# A measurement, not a gate: failures to run or observe the workload and a
# Trace with losses finalized as complete are fatal; loss itself is reported.
#
# Review 2026-11-14 gates:
#   V1: fewer events than the workload produced, with no loss record, fails.
#   V2: every Trace is read back with `shirusu inspect` before it is deleted;
#       it must finalize cleanly, without recovery issues, with the captured
#       event count.
#   V3: Host and target peak memory are recorded; the Host's peak private
#       memory must not grow with the recording length (10 s vs 30 s).
#   V4: each capture has its own deadline, dumps the Host when it hangs, and
#       the report is rewritten after every run so a later hang keeps it.
#   V5: one run records four threads at once (several Rings).
#   V7: the backlog is the Host's time after it saw the target exit.
# Interim review P1 (event accounting): the workload counts each API call
# itself as it returns (measurement.json "calls"). Each counted API's enter
# events in the Trace are compared with that count, and every difference is
# classified: lost (covered by loss records), not hooked (no event for an
# API the workload called), or extra (calls outside the loop, from the CRT
# or startup; allowed only for APIs the runtime also calls).
#   V14: -Length long (weekly) records for 10 minutes, so problems that grow
#       with time (index, loss records, open calls, Host memory) show up on
#       Windows and not only in the Linux transport stress.
param(
    [ValidateSet("x86_64-pc-windows-msvc", "i686-pc-windows-msvc")][string]$Target = "x86_64-pc-windows-msvc",
    [ValidateSet("short", "long")][string]$Length = "short"
)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "native-step.ps1")
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
Set-Location $repo
$arch = if ($Target -eq "i686-pc-windows-msvc") { "x86" } else { "x64" }
Invoke-Native { cargo build -p shirusu-cli -p shirusu-agent-dll --release --target $Target } "sustained load release binaries"
$bin = Join-Path $repo "target\$Target\release"
$cli = Join-Path $bin "shirusu.exe"
$dll = Join-Path $bin "shirusu_agent_dll.dll"
$work = Join-Path $repo ("target\sustained-load-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory $work | Out-Null
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "MSVC compiler not found" }
$dev = Join-Path $vs "Common7\Tools\VsDevCmd.bat"
$source = Join-Path $repo "e2e\native\sustained-load.cpp"
$exe = Join-Path $work "sustained-load.exe"
$compile = "`"$dev`" -arch=$arch && cl /nologo /W4 /WX /O2 /Fe:`"$exe`" /Fo:`"$work\fixture.obj`" `"$source`" /link kernel32.lib"
$buildScript = Join-Path $work "build.cmd"
@("@echo off", "call $compile") | Set-Content -Encoding ascii $buildScript
Invoke-Native { cmd /d /c $buildScript } "sustained load fixture ($arch)"

# Resolve numeric IDs from the actual capture binary's catalog, not from a
# hard-coded metadata order. This runs outside every measured capture.
$catalogResult = Invoke-NativeCaptured -FilePath $cli -ArgumentList @("capabilities", "--json") -TimeoutSeconds 60
if ($catalogResult.ExitCode -ne 0) { throw "could not read API catalog" }
$catalog = $catalogResult.Output | ConvertFrom-Json
$apiIds = [ordered]@{}
foreach ($api in @("GetCurrentProcessId", "HeapAlloc", "HeapFree", "Sleep")) {
    $matchesApi = @($catalog.apis | Where-Object { $_.module -ieq "kernel32.dll" -and $_.function -ceq $api })
    if ($matchesApi.Count -ne 1) { throw "expected one catalog entry for $api" }
    $apiIds[$api] = [uint32]$matchesApi[0].id
}
$threadApiArgs = @()
foreach ($id in $apiIds.Values) { $threadApiArgs += @("--thread-api-id", "$id") }

function Read-ColdDiagnostics([string]$dir, $stats) {
    $identities = @($stats | Select-Object session_id, process_id, raw_pid -Unique)
    if ($identities.Count -ne 1) { throw "cold diagnostic needs one observed process identity" }
    [uint64]$session = $identities[0].session_id
    [uint64]$rawPid = $identities[0].raw_pid
    $mapping = Join-Path $dir "writers-$session.bin"
    $cold = Join-Path $dir "cold-$session-$rawPid.bin"
    # Fixed little-endian u64 words; bound file size BEFORE reading.
    $size = (Get-Item -LiteralPath $mapping).Length
    if ($size -lt 40 -or $size -gt (40 + 4096 * 48)) { throw "invalid writer diagnostic size" }
    $b = [IO.File]::ReadAllBytes($mapping)
    if ($b.Length -ne $size -or -not [BitConverter]::IsLittleEndian) { throw "writer diagnostic changed or unsupported byte order" }
    if ([BitConverter]::ToUInt64($b, 0) -ne 0x31524e574f524853 -or
        [BitConverter]::ToUInt64($b, 8) -ne 1 -or [BitConverter]::ToUInt64($b, 16) -ne $session) {
        throw "invalid writer diagnostic header"
    }
    [uint64]$count = [BitConverter]::ToUInt64($b, 24)
    [uint64]$overflow = [BitConverter]::ToUInt64($b, 32)
    if ($count -gt 4096 -or $overflow -gt 1 -or ($overflow -eq 1 -and $count -ne 4096) -or $size -ne (40 + 48 * $count)) { throw "invalid writer diagnostic count" }
    $owners = @()
    $seen = [System.Collections.Generic.HashSet[uint64]]::new()
    for ($i = 0; $i -lt $count; $i++) {
        $w = @(0..5 | ForEach-Object { [BitConverter]::ToUInt64($b, (40 + 48 * $i + 8 * $_)) })
        if ($w[0] -ne [uint64]$identities[0].process_id -or $w[1] -ne $rawPid -or
            $w[2] -eq 0 -or $w[5] -gt 2 -or -not $seen.Add($w[2])) { throw "invalid writer diagnostic row" }
        if (($w[5] -eq 1 -and ($w[4] -eq 0 -or $w[4] -gt [uint32]::MaxValue)) -or
            ($w[5] -ne 1 -and ($w[3] -ne 0 -or $w[4] -ne 0))) { throw "invalid writer owner status" }
        $owners += [ordered]@{ trace_thread_id=$w[2]; generation=$w[3]; raw_tid=$w[4]; status=$w[5] }
    }
    $ownerComplete = ($overflow -eq 0)
    $observedTids = [System.Collections.Generic.HashSet[uint64]]::new()
    foreach ($tid in @($stats | Select-Object -ExpandProperty thread_id -Unique)) {
        $match = @($owners | Where-Object { $_.trace_thread_id -eq $tid -and $_.status -eq 1 })
        if ($match.Count -ne 1 -or -not $observedTids.Add([uint64]$match[0].raw_tid)) { $ownerComplete = $false }
    }
    $size = (Get-Item -LiteralPath $cold).Length
    if ($size -ne (8 * (8 + 4096 * 7))) { throw "invalid cold diagnostic size" }
    # Read the target's file-backed mapping through a mapped view as well;
    # ordinary file I/O is not assumed coherent with a mapped writer.
    $mapped = [IO.MemoryMappedFiles.MemoryMappedFile]::CreateFromFile(
        $cold, [IO.FileMode]::Open, [NullString]::Value, 0, [IO.MemoryMappedFiles.MemoryMappedFileAccess]::Read)
    try {
        $view = $mapped.CreateViewAccessor(0, $size, [IO.MemoryMappedFiles.MemoryMappedFileAccess]::Read)
        try {
            $b = [byte[]]::new([int]$size)
            if ($view.ReadArray(0, $b, 0, $b.Length) -ne $b.Length) { throw "cold diagnostic changed" }
        } finally { $view.Dispose() }
    } finally { $mapped.Dispose() }
    $h = @(0..7 | ForEach-Object { [BitConverter]::ToUInt64($b, (8 * $_)) })
    if ($h[0] -ne 0x31444c4f43524853 -or $h[1] -ne 1 -or $h[2] -ne $session -or
        $h[3] -ne $rawPid -or $h[4] -ne 4096 -or $h[5] -gt 4096 -or $h[6] -gt 1 -or $h[7] -ne 0) { throw "invalid cold diagnostic header" }
    $rows = @(); $partial = 0
    $limit = [int]$h[5]
    for ($i = 0; $i -lt $limit; $i++) {
        $w = @(0..6 | ForEach-Object { [BitConverter]::ToUInt64($b, (64 + 56 * $i + 8 * $_)) })
        if ($w[0] -eq 0) { $partial++; continue }
        if ($w[0] -ne ($i + 1) -or $w[1] -eq 0 -or $w[1] -gt [uint32]::MaxValue -or
             $w[3] -gt 10 -or $w[4] -gt 9 -or $w[5] -gt [uint32]::MaxValue -or
            ($w[4] -eq 0 -and ($w[5] -ne 0 -or $w[6] -ne 0))) { throw "invalid cold diagnostic row" }
        $rows += [ordered]@{ raw_tid=$w[1]; ordinal=$w[2]; reason=$w[3]; event=$w[4]; api_id=$w[5]; call_id=$w[6] }
    }
    return [ordered]@{ version=1; session_id=$session; raw_pid=$rawPid
        owner_overflow=($overflow -ne 0); owner_complete=$ownerComplete; owners=$owners; reserved=$h[5]
        attempt_records_complete=($h[6] -eq 0 -and $partial -eq 0)
        overflow_or_contention=($h[6] -ne 0); partial=$partial; attempts=$rows }
}

function Get-ThreadAccounting($measurement, $inspect, $accounting, $apiIds, $cold) {
    if ($null -eq $measurement.thread_calls -or $null -eq $inspect.thread_api_stats) {
        throw "missing per-thread accounting inputs"
    }
    $workers = @($measurement.thread_calls)
    $stats = @($inspect.thread_api_stats)
    if ($workers.Count -ne $measurement.threads) { throw "wrong fixture thread count" }
    if ($accounting.Count -ne $apiIds.Count) { throw "wrong counted API set" }
    $seen = [System.Collections.Generic.HashSet[uint64]]::new()
    [uint64]$iterations = 0
    foreach ($worker in $workers) {
        [uint64]$tid = $worker.thread_id
        if ($tid -eq 0 -or -not $seen.Add($tid)) { throw "invalid or duplicate fixture thread ID" }
        $iterations += [uint64]$worker.iterations
    }
    if ($iterations -ne [uint64]$measurement.iterations) { throw "per-thread iteration totals disagree" }
    # This fixture captures exactly one process; never match only a TID
    # across different sessions/processes.
    if (@($stats | Select-Object session_id, process_id, raw_pid -Unique).Count -gt 1) {
        throw "ambiguous process identity in per-thread capture"
    }
    $rows = @()
    foreach ($row in $accounting) {
        $api = $row.api
        if ($null -eq $apiIds[$api]) { throw "unknown counted API" }
        [uint32]$id = $apiIds[$api]
        $apiStats = @($stats | Where-Object { [uint32]$_.api_id -eq $id })
        $observedIds = [System.Collections.Generic.HashSet[uint64]]::new()
        [uint64]$sumCalled = 0
        [uint64]$sumEnter = 0
        [uint64]$sumLeave = 0
        foreach ($stat in $apiStats) {
            [uint64]$traceTid = $stat.thread_id
            if ($traceTid -eq 0 -or -not $observedIds.Add($traceTid)) {
                throw "invalid or duplicate captured Writer/API row"
            }
            $sumEnter += [uint64]$stat.enter
            $sumLeave += [uint64]$stat.leave
        }
        # Numeric and existing global-name tally come from the same streamed
        # events; equality catches an accidental filter/catalog mismatch.
        if ($sumEnter -ne [uint64]$row.enter -or $sumLeave -ne [uint64]$row.leave) {
            throw "per-thread captured totals disagree for API ID $id"
        }
        foreach ($worker in $workers) {
            [uint64]$tid = $worker.thread_id
            $count = $worker.calls.PSObject.Properties[$api]
            if ($null -eq $count) { throw "missing fixture call count for API ID $id" }
            [uint64]$called = $count.Value
            $sumCalled += $called
            # Only join through the generation-checked host owner sidecar.
            # Unknown/conflicting/multiple generations are never guessed.
            $owners = @($cold.owners | Where-Object { $_.raw_tid -eq $tid -and $_.status -eq 1 })
            $traceTid = $null; $enter = $null; $leave = $null; $firstEnter = $null; $firstLeave = $null
            if ($null -ne $cold -and $cold.owner_complete -and $owners.Count -eq 1) {
                $traceTid = $owners[0].trace_thread_id
                $observed = @($apiStats | Where-Object { $_.thread_id -eq $traceTid })
                $enter = [uint64]0; $leave = [uint64]0
                if ($observed.Count -eq 1) {
                    $enter = [uint64]$observed[0].enter; $leave = [uint64]$observed[0].leave
                    $firstEnter = $observed[0].first_enter_sequence; $firstLeave = $observed[0].first_leave_sequence
                }
            }
            $rows += [ordered]@{
                fixture_raw_tid = $tid; api_id = $id; called = $called
                trace_thread_id = $traceTid; enter = $enter; leave = $leave
                difference = $(if ($null -ne $enter) { [long]$enter - [long]$called } else { $null })
                first_enter_sequence = $firstEnter; first_leave_sequence = $firstLeave
            }
        }
        if ($sumCalled -ne [uint64]$row.called) { throw "per-thread fixture totals disagree for API ID $id" }
    }
    return $rows
}

function Get-ConfigValue([string]$config, [string]$key) {
    if ($config -match "(?:^|; )$key=(\d+)") { return [double]$Matches[1] }
    return $null
}
# (seconds, rate): paced runs at two rates and two durations, one unpaced run
# with an uncaptured baseline for the throughput ratio.
# The memory growth gate (V3) compares the pair in $growth.
if ($Length -eq "long") {
    # About 72 million and 144 million events: large enough for growth with
    # time to show, small enough to read back within the job.
    $runs = @(
        @{ seconds = 60; rate = "20000"; threads = 1 },
        @{ seconds = 600; rate = "20000"; threads = 1 },
        @{ seconds = 600; rate = "40000"; threads = 4 }
    )
    $growth = @("60s-20000-t1", "600s-20000-t1")
} else {
    $runs = @(
        @{ seconds = 10; rate = "50000"; threads = 1 },
        @{ seconds = 30; rate = "50000"; threads = 1 },
        @{ seconds = 10; rate = "200000"; threads = 1 },
        @{ seconds = 10; rate = "200000"; threads = 4 },
        @{ seconds = 10; rate = "max"; threads = 1 }
    )
    $growth = @("10s-50000-t1", "30s-50000-t1")
}
$results = @()
$complete = $false
$diagnostics = if ($env:SHIRUSU_DIAGNOSTIC_DIR) { $env:SHIRUSU_DIAGNOSTIC_DIR } else { Join-Path $work "diagnostics" }
$reportPath = Join-Path $work $(if ($Length -eq "long") { "sustained-load-long-$arch.json" } else { "sustained-load-$arch.json" })
function Write-Report([bool]$done) {
    $report = [ordered]@{
        benchmark = "native-sustained-load"; target = $Target; length = $Length; measurement_complete = $done
        os = [System.Runtime.InteropServices.RuntimeInformation]::OSDescription
        commit = (git rev-parse HEAD); agent_configuration = "release, full, default ring sizes"
        scope = "GetCurrentProcessId + HeapAlloc + HeapFree in a loop for a fixed duration, paced (sleeping when ahead) or unpaced, on one or more threads. Expected counts the loop and its Sleep calls; startup/shutdown add a few hundred events."
        results = $script:results
    }
    $report | ConvertTo-Json -Depth 8 | Set-Content $reportPath
    if ($env:SHIRUSU_DIAGNOSTIC_DIR) { Copy-Item $reportPath $env:SHIRUSU_DIAGNOSTIC_DIR -Force }
}
function Get-SummaryNumber([string]$text, [string]$pattern) {
    if ($text -match $pattern) { return [double]$Matches[1] }
    return $null
}
try {
    foreach ($run in $runs) {
        $name = "$($run.seconds)s-$($run.rate)-t$($run.threads)"
        $modes = if ($run.rate -eq "max") { @("baseline", "capture") } else { @("capture") }
        $baselineRate = $null
        foreach ($mode in $modes) {
            $dir = Join-Path $work "$name-$mode"
            New-Item -ItemType Directory $dir | Out-Null
            $trace = Join-Path $dir "capture.trace"
            Push-Location $dir
            $coldDir = $null
            try {
                $arguments = @("$($run.seconds)", $run.rate, "$($run.threads)")
                $wall = [System.Diagnostics.Stopwatch]::StartNew()
                if ($mode -eq "baseline") {
                    Invoke-NativeWithTimeout -FilePath $exe -ArgumentList $arguments -TimeoutSeconds 120
                } else {
                    $captureArgs = @("capture", "--dll", $dll, "--mode", "full", "--output", $trace, "--", $exe) + $arguments
                    $coldDir = Join-Path $dir ("cold-" + [guid]::NewGuid().ToString("N"))
                    New-Item -ItemType Directory $coldDir | Out-Null
                    $previousColdDir = $env:SHIRUSU_COLD_DIAGNOSTIC_DIR
                    try {
                        $env:SHIRUSU_COLD_DIAGNOSTIC_DIR = $coldDir
                        $captured = Invoke-NativeCaptured -FilePath $cli -ArgumentList $captureArgs -TimeoutSeconds (6 * $run.seconds + 120) -DumpDirectory $diagnostics
                    } finally {
                        $env:SHIRUSU_COLD_DIAGNOSTIC_DIR = $previousColdDir
                    }
                    $captureOutput = $captured.Output -split "`r?`n"
                    $captureExit = $captured.ExitCode
                    $captureOutput | Out-Host
                    if ($captureExit -notin @(0,2)) { throw "sustained capture failed: $captureExit" }
                }
                $wall.Stop()
                $m = Get-Content "measurement.json" -Raw | ConvertFrom-Json
                $appSeconds = $m.ticks / $m.qpc_frequency
                $itersPerSecond = $m.iterations / $appSeconds
                if ($mode -eq "baseline") { $baselineRate = $itersPerSecond; continue }
                # Read the capture summary instead of `shirusu inspect`: an
                # unpaced run records tens of millions of events, and inspect
                # loads every event into memory.
                $text = $captureOutput -join "`n"
                if ($text -notmatch 'events: (\d+) \(loss records: (\d+)\)') { throw "capture summary missing events" }
                $events = [double]$Matches[1]; $lossRecords = [double]$Matches[2]
                if ($text -notmatch 'queue full (\d+), drain wait ([\d.]+)ms, conversion wall ([\d.]+)ms, queue peak (\d+) bytes') { throw "capture summary missing host pipeline" }
                $queueFull = [double]$Matches[1]; $drainWaitMs = [double]$Matches[2]; $conversionMs = [double]$Matches[3]; $queuePeak = [double]$Matches[4]
                if ($text -notmatch 'event_integrity=(\w+)') { throw "capture summary missing integrity" }
                $integrity = $Matches[1]
                $hostPeakWs = Get-SummaryNumber $text 'host memory: peak working set (\d+) bytes'
                $hostPeakPrivate = Get-SummaryNumber $text 'host memory: peak working set \d+ bytes, peak private (\d+) bytes'
                $targetPeakWs = Get-SummaryNumber $text 'target memory: peak working set (\d+) bytes'
                $targetPeakPrivate = Get-SummaryNumber $text 'target memory: peak working set \d+ bytes, peak private (\d+) bytes'
                $afterExitMs = Get-SummaryNumber $text 'host after target exit: ([\d.]+)ms'
                $traceBytes = (Get-Item $trace).Length
                # V2: read the Trace back with the product's own Reader before
                # deleting it (unpaced traces reach gigabytes).
                $inspected = Invoke-NativeCaptured -FilePath $cli -ArgumentList (@("inspect", "--json") + $threadApiArgs + @($trace)) -TimeoutSeconds ([Math]::Max(900, 3 * $run.seconds)) -DumpDirectory $diagnostics
                # inspect exits 1 for a readable trace that lost events.
                if ($inspected.ExitCode -notin @(0, 1)) { throw "inspect could not read the sustained trace ($($inspected.ExitCode))" }
                $inspect = $inspected.Output | ConvertFrom-Json
                if ($inspected.ExitCode -eq 1 -and $inspect.integrity.status -ne "incomplete") { throw "inspect failed on a complete sustained trace (1)" }
                # Preserve a bounded observation before assertions can throw.
                # Even if building/writing the diagnostic fails, discard the
                # potentially multi-GB raw trace as before.
                try {
                    # Two events per call, three calls per iteration, plus each
                    # pacing Sleep; startup and shutdown add a few hundred more.
                    $sleeps = if ($null -ne $m.sleeps) { [double]$m.sleeps } else { 0.0 }
                    $expected = 6.0 * $m.iterations + 2.0 * $sleeps
                    # Independent accounting: workload's own per-API counts
                    # against the Trace's per-API enter counts.
                    $accounting = @()
                    if ($null -ne $m.calls) {
                        foreach ($prop in $m.calls.PSObject.Properties) {
                            $api = $prop.Name; $called = [double]$prop.Value
                            $stat = @($inspect.api_stats | Where-Object { $_.api -match "(^|[!.:])$api$" })
                            $entered = [double](($stat | Measure-Object -Property enter -Sum).Sum)
                            $left = [double](($stat | Measure-Object -Property leave -Sum).Sum)
                            $class = if ($stat.Count -eq 0 -or $entered -eq 0) { "not_hooked" }
                                elseif ($entered -lt $called) { "lost" }
                                elseif ($entered -gt $called) { "extra" }
                                else { "exact" }
                            $accounting += [ordered]@{ api = $api; called = $called; enter = $entered; leave = $left; class = $class; difference = $entered - $called }
                        }
                    }
                    $threadAccounting = @()
                    $threadAccountingError = $null
                    $coldDiagnostic = $null
                    $coldDiagnosticError = $null
                    try {
                        $coldDiagnostic = Read-ColdDiagnostics $coldDir $inspect.thread_api_stats
                    } catch {
                        $coldDiagnosticError = $_.Exception.Message
                    }
                    try {
                        $threadAccounting = @(Get-ThreadAccounting $m $inspect $accounting $apiIds $coldDiagnostic)
                    } catch {
                        # Preserve the original assertions and their failure
                        # precedence even when the new diagnostic disagrees.
                        $threadAccountingError = $_.Exception.Message
                    }
                    $result = [ordered]@{
                        run = $name; seconds = $run.seconds; rate = $run.rate
                        threads = $run.threads
                        app_seconds = $appSeconds; iterations = $m.iterations; pacing_sleeps = $sleeps
                        app_iterations_per_second = $itersPerSecond
                        app_iterations_per_second_by_second = $m.per_second
                        baseline_iterations_per_second = $baselineRate
                        throughput_ratio = $(if ($baselineRate) { $baselineRate / $itersPerSecond } else { $null })
                        trace_events = $events
                        application_events_expected = $expected
                        missing_events_estimate = [Math]::Max(0, $expected - $events)
                        loss_records = $lossRecords; trace_bytes = $traceBytes
                        # This is an observation, not a completeness verdict. The
                        # exact assertions below must still run before this is true.
                        run_assertions_passed = $false
                        accounting_observed = ($null -ne $m.calls)
                        api_accounting = $accounting
                        thread_accounting_observed = ($null -eq $threadAccountingError -and $threadAccounting.Count -gt 0 -and
                            @($threadAccounting | Where-Object { $null -eq $_.trace_thread_id -or $null -eq $_.enter }).Count -eq 0)
                        thread_accounting_totals_observed = ($null -eq $threadAccountingError)
                        cold_diagnostic = $coldDiagnostic
                        cold_diagnostic_error = $coldDiagnosticError
                        thread_accounting_error = $threadAccountingError
                        thread_accounting = $threadAccounting
                        fixture_thread_calls = @($m.thread_calls)
                        observed_thread_api_stats = @($inspect.thread_api_stats)
                        fixture_threads = $m.threads
                        inspected_threads = $inspect.threads
                        inspected_events = $inspect.events
                        inspected_exit = $inspected.ExitCode
                        inspected_status = $inspect.integrity.status
                        finalized_cleanly = $inspect.integrity.finalized_cleanly
                        recovery_issue_count = $inspect.integrity.recovery_issues.Count
                        capture_coverage = $inspect.integrity.capture_coverage
                        slot_coverage_missing_calls = (Get-SummaryNumber $text 'slot/coverage missing calls: (\d+)')
                        hooked_apis = (Get-SummaryNumber $text 'hook coverage: (\d+) hooked,')
                        missing_hook_apis = (Get-SummaryNumber $text 'hook coverage: \d+ hooked, (\d+) missing')
                        inspected_total_loss_count = $inspect.integrity.total_loss_count
                        inspected_loss_records = @($inspect.integrity.loss_records)
                        event_integrity = $integrity
                        host_events_per_second = $(if ($appSeconds -gt 0) { $events / $appSeconds } else { $null })
                        host_queue_peak_bytes = $queuePeak
                        host_queue_full = $queueFull
                        host_drain_wait_ms = $drainWaitMs
                        host_conversion_wall_ms = $conversionMs
                        # V7: Host time after it saw the target exit. The old wall
                        # time estimate included launch, injection and signature
                        # checks, and is kept only for comparison.
                        backlog_after_exit_ms = $afterExitMs
                        wall_minus_app_ms = $wall.Elapsed.TotalMilliseconds - 1000.0 * $appSeconds
                        host_peak_working_set_bytes = $hostPeakWs
                        host_peak_private_bytes = $hostPeakPrivate
                        target_peak_working_set_bytes = $targetPeakWs
                        target_peak_private_bytes = $targetPeakPrivate
                    }
                    $results += $result
                    Write-Report $false
                } finally {
                    Remove-Item $trace
                }
                if ($inspect.events -ne $events) { throw "trace holds $($inspect.events) events, the capture reported $events" }
                if (-not $inspect.integrity.finalized_cleanly) { throw "sustained trace did not finalize cleanly" }
                if ($inspect.integrity.recovery_issues.Count -gt 0) { throw "sustained trace has recovery issues: $($inspect.integrity.recovery_issues -join '; ')" }
                if ($lossRecords -gt 0 -and $integrity -eq "Complete") { throw "sustained trace with losses finalized as complete" }
                # V1: missing events with no loss record are a silent loss.
                if ($lossRecords -eq 0 -and $events -lt $expected) { throw "silent loss: $events events, at least $expected expected, no loss record" }
                if ($null -ne $m.calls) {
                    foreach ($row in $accounting) {
                        $api = $row.api; $called = $row.called; $entered = $row.enter
                        $left = $row.leave; $class = $row.class
                        # The CRT and startup also call the heap; nothing else
                        # outside the loop calls GetCurrentProcessId or Sleep.
                        $extraAllowed = if ($api -in @("HeapAlloc", "HeapFree")) { 100000 } else { 16 }
                        if ($class -eq "not_hooked") { throw "$name`: the workload called $api $called times but the trace has no event for it" }
                        if ($class -eq "lost" -and $lossRecords -eq 0) { throw "$name`: silent loss on $api ($entered of $called calls recorded, no loss record)" }
                        if ($class -eq "extra" -and ($entered - $called) -gt $extraAllowed) { throw "$name`: $api has $($entered - $called) more enter events than calls" }
                        if ($lossRecords -eq 0 -and $left -ne $entered) { throw "$name`: $api enter/leave mismatch ($entered/$left) without loss" }
                    }
                } else {
                    throw "measurement.json has no per-API call counts"
                }
                if ($null -ne $threadAccountingError) { throw "per-thread diagnostic failed: $threadAccountingError" }
                if ($null -ne $coldDiagnosticError) { throw "cold diagnostic failed: $coldDiagnosticError" }
                $result.run_assertions_passed = $true
                Write-Report $false
                $perSecond = ($m.per_second | ForEach-Object { "{0:N0}" -f $_ }) -join " "
                Write-Host ("Sustained {0} ({1}): app {2:N0} it/s, events={3:N0} expected~{4:N0} missing~{5:N0} loss records={6} integrity={7}, queue peak={8:N0}B full={9} drain wait={10:N1}ms, backlog after exit={11:N0}ms, host peak private={12:N0}B, ratio={13}" -f $name, $arch, $itersPerSecond, $events, $expected, $result.missing_events_estimate, $lossRecords, $integrity, $queuePeak, $queueFull, $drainWaitMs, $result.backlog_after_exit_ms, $hostPeakPrivate, $(if ($result.throughput_ratio) { "{0:N2}x" -f $result.throughput_ratio } else { "n/a" }))
                Write-Host "  per-second iterations: $perSecond"
            } finally {
                if ($mode -eq "capture" -and $null -ne $coldDir -and (Test-Path -LiteralPath $coldDir)) {
                    try { Remove-Item -LiteralPath $coldDir -Recurse -Force }
                    catch { Write-Warning "cold diagnostic temporary cleanup failed" }
                }
                Pop-Location
            }
        }
    }
    # V3: the Host's memory must not grow with the recording length.
    $short = $results | Where-Object { $_.run -eq $growth[0] }
    $long = $results | Where-Object { $_.run -eq $growth[1] }
    if ($short -and $long -and $short.host_peak_private_bytes -and $long.host_peak_private_bytes) {
        $limit = 2.0 * $short.host_peak_private_bytes + 64MB
        if ($long.host_peak_private_bytes -gt $limit) {
            throw ("host peak private memory grows with recording length: {0} {1:N0}B, {2} {3:N0}B" -f $growth[0], $short.host_peak_private_bytes, $growth[1], $long.host_peak_private_bytes)
        }
    }
    $complete = $true
} finally {
    Write-Report $complete
    Write-Host "Sustained load report: $reportPath"
}
