# One-use local-to-this-runner diagnostic of the existing 10s / 200,000 / 4
# fixture only. Never publish subprocess output, traces, paths, or dumps.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Invoke-PrivateProcess {
    param([string]$File, [string[]]$Arguments, [string]$Directory,
          [int]$Seconds, [switch]$KeepOutput)
    $p = [System.Diagnostics.Process]::new()
    try {
        $p.StartInfo.FileName = $File
        $p.StartInfo.WorkingDirectory = $Directory
        $p.StartInfo.UseShellExecute = $false
        $p.StartInfo.RedirectStandardOutput = $true
        $p.StartInfo.RedirectStandardError = $true
        foreach ($name in @('GITHUB_TOKEN', 'GH_TOKEN', 'ACTIONS_RUNTIME_TOKEN',
                            'ACTIONS_ID_TOKEN_REQUEST_TOKEN', 'ACTIONS_ID_TOKEN_REQUEST_URL')) {
            $null = $p.StartInfo.Environment.Remove($name)
        }
        foreach ($a in $Arguments) { $p.StartInfo.ArgumentList.Add($a) }
        if (-not $p.Start()) { throw 'not_started' }
        $output = if ($KeepOutput) { $p.StandardOutput.ReadToEndAsync() }
                  else { $p.StandardOutput.BaseStream.CopyToAsync([IO.Stream]::Null) }
        $stderr = $p.StandardError.BaseStream.CopyToAsync([IO.Stream]::Null)
        if (-not $p.WaitForExit(1000 * $Seconds)) {
            $p.Kill($true)
            $null = $p.WaitForExit(10000)
            throw 'timed_out'
        }
        if (-not $output.Wait(10000) -or -not $stderr.Wait(10000)) {
            throw 'incomplete_child_output'
        }
        $text = if ($KeepOutput) { $output.GetAwaiter().GetResult() } else { '' }
        return @{ code = $p.ExitCode; text = $text }
    } finally { $p.Dispose() }
}

function Require-Count {
    param($Value, [long]$Maximum = 1000000000)
    if (($Value -isnot [long] -and $Value -isnot [int] -and $Value -isnot [ulong]) -or
        $Value -lt 0 -or $Value -gt $Maximum) { throw 'invalid_count' }
    return [long]$Value
}

function Convert-ProbeSummary {
    param($Measurement, $Inspection, [int]$InspectExit, [string]$CaptureText)
    if ($Measurement.seconds -ne 10 -or $Measurement.rate -ne 200000 -or $Measurement.threads -ne 4 -or
        $Measurement.ci_attribution_v1 -isnot [System.Collections.IList] -or
        $Measurement.ci_attribution_v1.Count -ne 26) { throw 'invalid_measurement' }
    $counts = @($Measurement.ci_attribution_v1 | ForEach-Object { Require-Count $_ })
    if ($counts.Count -ne 26) { throw 'invalid_measurement' }
    if ($CaptureText -notmatch 'events: (\d+) \(loss records: (\d+)\)') { throw 'missing_event_summary' }
    $events = Require-Count ([long]$Matches[1])
    $loss = Require-Count ([long]$Matches[2])
    if ($CaptureText -notmatch 'event_integrity=(\w+)') { throw 'missing_integrity_summary' }
    $integrity = switch ($Matches[1].ToLowerInvariant()) {
        'complete' { 'complete' }
        'incomplete' { 'incomplete' }
        default { 'other' }
    }
    $expected = 6L * (Require-Count $Measurement.iterations) + 2L * (Require-Count $Measurement.sleeps)
    $failed = @()
    if ($InspectExit -notin @(0, 1) -or ($InspectExit -eq 1 -and $Inspection.integrity.status -ne 'incomplete')) {
        $failed += 'inspect_error'
    }
    if ((Require-Count $Inspection.events) -ne $events) { $failed += 'trace_event_count_mismatch' }
    if ($Inspection.integrity.finalized_cleanly -isnot [bool] -or -not $Inspection.integrity.finalized_cleanly) {
        $failed += 'not_finalized'
    }
    if ($Inspection.integrity.recovery_issues.Count -gt 0) { $failed += 'trace_recovery_issues' }
    if ($loss -gt 0 -and $integrity -eq 'complete') { $failed += 'loss_marked_complete' }
    if ($loss -eq 0 -and $events -lt $expected) { $failed += 'below_event_floor_without_loss' }
    $rows = @()
    $names = @('GetCurrentProcessId', 'HeapAlloc', 'HeapFree', 'Sleep')
    for ($i = 0; $i -lt $names.Count; $i++) {
        $api = $names[$i]
        $called = Require-Count $Measurement.calls[$api]
        $entries = @($Inspection.api_stats | Where-Object { $_.api -match "(^|[!.:])$api$" })
        $enter = 0L; $leave = 0L
        foreach ($entry in $entries) {
            $enter += Require-Count $entry.enter
            $leave += Require-Count $entry.leave
        }
        if ($entries.Count -eq 0 -or $enter -eq 0) { $failed += "$($api):not_hooked" }
        if ($loss -eq 0 -and $enter -lt $called) { $failed += "$($api):missing_without_loss" }
        $extraAllowed = if ($api -in @('HeapAlloc', 'HeapFree')) { 100000 } else { 16 }
        if ($enter - $called -gt $extraAllowed) { $failed += "$($api):excess_entries" }
        if ($loss -eq 0 -and $enter -ne $leave) { $failed += "$($api):unpaired_without_loss" }
        $offset = 6 * $i
        $rows += [ordered]@{
            api = $api; expected_calls = $called; enter = $enter; leave = $leave
            enter_missed = [ordered]@{
                no_thread_state = $counts[$offset]
                no_owner_liveness = $counts[$offset + 1]
                after_detach = $counts[$offset + 2]
            }
            leave_missed = [ordered]@{
                no_thread_state = $counts[$offset + 3]
                no_owner_liveness = $counts[$offset + 4]
                after_detach = $counts[$offset + 5]
            }
        }
    }
    return [ordered]@{
        result = $(if ($failed.Count) { 'existing_gate_failed' } else { 'existing_gates_passed' })
        failed_gates = $failed
        trace_events = $events; expected_event_floor = $expected
        loss_records = $loss; event_integrity = $integrity
        api = $rows; failed_registrations = $counts[24]; untyped_low_memory = $counts[25]
    }
}

function Invoke-Probe {
    $summary = [ordered]@{
        schema = 'shirusu-sustained-attribution-v1'; fixture = '10s-200000-t4'
        os_build = [Environment]::OSVersion.Version.Build; result = 'unknown'; stage = 'preflight'
    }
    $work = $null
    try {
        if (-not $IsWindows -or -not $env:RUNNER_TEMP -or -not $env:GITHUB_STEP_SUMMARY) { throw 'unexpected_runner' }
        $repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
        $work = Join-Path $env:RUNNER_TEMP ('shirusu-attribution-' + [guid]::NewGuid().ToString('N'))
        $null = New-Item -ItemType Directory -Path $work
        $target = 'x86_64-pc-windows-msvc'
        $summary.stage = 'build_rust'
        $build = Invoke-PrivateProcess -File (Get-Command cargo -CommandType Application).Source -Directory $repo -Seconds 1200 -Arguments @(
            'build', '--locked', '--release', '--target', $target, '--target-dir', (Join-Path $work 'target'),
            '-p', 'shirusu-cli', '-p', 'shirusu-agent-dll', '--features', 'shirusu-agent-dll/ci-attribution')
        if ($build.code -ne 0) { throw 'build_failed' }
        $bin = Join-Path $work "target\$target\release"
        $cli = Join-Path $bin 'shirusu.exe'
        $dll = Join-Path $bin 'shirusu_agent_dll.dll'
        $summary.stage = 'build_fixture'
        $vswhere = Join-Path "${env:ProgramFiles(x86)}" 'Microsoft Visual Studio\Installer\vswhere.exe'
        $vsInfo = Invoke-PrivateProcess -File $vswhere -Directory $work -Seconds 20 -KeepOutput -Arguments @(
            '-latest', '-products', '*', '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
            '-property', 'installationPath')
        if ($vsInfo.code -ne 0) { throw 'vswhere_failed' }
        $dev = Join-Path $vsInfo.text.Trim() 'Common7\Tools\VsDevCmd.bat'
        $source = Join-Path $repo 'e2e\native\sustained-load.cpp'
        $buildCmd = Join-Path $work 'build.cmd'
        $exe = Join-Path $work 'sustained-load.exe'
        @('@echo off', ('call "{0}" -arch=x64 || exit /b 1' -f $dev),
          ('cl /nologo /W4 /WX /O2 /DSHIRUSU_CI_ATTRIBUTION /Fe:"{0}" /Fo:fixture.obj "{1}" /link kernel32.lib' -f $exe, $source)) |
            Set-Content -LiteralPath $buildCmd -Encoding ascii
        $built = Invoke-PrivateProcess -File $env:ComSpec -Directory $work -Seconds 120 -Arguments @('/d', '/c', 'build.cmd')
        if ($built.code -ne 0) { throw 'fixture_build_failed' }
        $summary.stage = 'capture'
        $trace = Join-Path $work 'capture.trace'
        $captured = Invoke-PrivateProcess -File $cli -Directory $work -Seconds 180 -KeepOutput -Arguments @(
            'capture', '--dll', $dll, '--mode', 'full', '--output', $trace, '--', $exe, '10', '200000', '4')
        if ($captured.code -notin @(0, 2)) { throw 'capture_failed' }
        $summary.stage = 'inspect'
        $inspected = Invoke-PrivateProcess -File $cli -Directory $work -Seconds 900 -KeepOutput -Arguments @('inspect', '--json', $trace)
        Remove-Item -LiteralPath $trace -ErrorAction Stop
        $summary.stage = 'validate'
        $m = Get-Content -LiteralPath (Join-Path $work 'measurement.json') -Raw | ConvertFrom-Json -AsHashtable
        $i = $inspected.text | ConvertFrom-Json -AsHashtable
        $data = Convert-ProbeSummary $m $i $inspected.code $captured.text
        $summary.stage = 'complete'
        foreach ($field in $data.Keys) { $summary[$field] = $data[$field] }
    } catch {
        # Only our stage name is reported. Never forward exception messages.
    } finally {
        if ($work -and (Test-Path -LiteralPath $work)) {
            try { Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction Stop }
            catch { $summary = [ordered]@{ schema = 'shirusu-sustained-attribution-v1'; fixture = '10s-200000-t4'; result = 'unknown'; stage = 'cleanup' } }
        }
    }
    $json = $summary | ConvertTo-Json -Depth 8 -Compress
    if ($env:GITHUB_STEP_SUMMARY) { Add-Content -LiteralPath $env:GITHUB_STEP_SUMMARY -Value $json }
    Write-Host ('SHIRUSU_ATTRIBUTION_V1=' + $json)
    if ($summary.result -ne 'existing_gates_passed') { exit 1 }
}

if ($MyInvocation.InvocationName -ne '.') { Invoke-Probe }
