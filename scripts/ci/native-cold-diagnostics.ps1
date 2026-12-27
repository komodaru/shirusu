# Bounded versioned numeric sidecar decoder, shared by native fixtures.
function Read-ColdDiagnostics([string]$dir, $stats) {
    $identities = @($stats | Select-Object session_id, process_id, raw_pid -Unique)
    if ($identities.Count -ne 1) { throw "cold diagnostic needs one observed process identity" }
    [uint64]$session = $identities[0].session_id
    [uint64]$rawPid = $identities[0].raw_pid
    $mapping = Join-Path $dir "writers-$session.bin"
    # A target may be reattached with the same session number (e.g. the
    # abandonment helper uses a fixed ID). Never choose a plausible older file.
    $coldFiles = @(Get-ChildItem -LiteralPath $dir -File -Filter "cold-$session-$rawPid-*.bin")
    if ($coldFiles.Count -ne 1) { throw "missing or ambiguous cold diagnostic session" }
    if ($coldFiles[0].Name -cmatch "^cold-$session-$rawPid-([0-9]|1[0-5])\.bin$") {
        [uint64]$reservation = $Matches[1]
    } else { throw "invalid cold diagnostic reservation" }
    $cold = $coldFiles[0].FullName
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
    return [ordered]@{ version=1; session_id=$session; raw_pid=$rawPid; reservation=$reservation
        owner_overflow=($overflow -ne 0); owner_complete=$ownerComplete; owners=$owners; reserved=$h[5]
        attempt_records_complete=($h[6] -eq 0 -and $partial -eq 0)
        overflow_or_contention=($h[6] -ne 0); partial=$partial; attempts=$rows }
}

# Reattach must not use a prior mapping even if its identity happens to match
# the final trace (e.g. the final mapping failed to initialize).
function Read-ReattachColdDiagnostics([string]$dir, $stats, [uint64]$targetId, [string[]]$priorColdFiles) {
    $cold = Read-ColdDiagnostics $dir $stats
    if ($cold.raw_pid -ne $targetId) { throw "reattach diagnostic target mismatch" }
    $finalName = "cold-$($cold.session_id)-$targetId-$($cold.reservation).bin"
    if ($priorColdFiles -ccontains $finalName) { throw "reattach diagnostic belongs to an earlier session" }
    return $cold
}
