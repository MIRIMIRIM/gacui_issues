#requires -Version 7.0
[CmdletBinding()]
param(
    [string] $Executable = 'build/RelWithDebInfo/gacui-repro.exe',
    [string] $ArtifactsRoot = 'build/artifacts',
    [string] $SdkDir = '',
    [ValidateRange(1, 60)] [int] $TimeoutSeconds = 20,
    [ValidateSet('nested-delay', 'combo-clear', 'extent', 'long-path', 'alt-shortcut', 'combo-enter', 'tooltip-cancel', 'markers', 'picker-absolute', 'tooltip-lifetime', 'tooltip-detach', 'tooltip-refit', 'tooltip-reuse')]
    [string[]] $Modes = @('nested-delay', 'combo-clear', 'extent', 'long-path', 'alt-shortcut', 'combo-enter', 'tooltip-cancel', 'markers', 'picker-absolute', 'tooltip-lifetime', 'tooltip-detach', 'tooltip-refit', 'tooltip-reuse')
)
$ErrorActionPreference = 'Stop'
$repo = (Get-Location).Path
$exe = (Resolve-Path -LiteralPath $Executable).Path
$run = Join-Path ([IO.Path]::GetFullPath($ArtifactsRoot, $repo)) ([Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run -Force | Out-Null
$sdk = $null
if ($SdkDir) {
    $sdkOutput = & git -C $SdkDir rev-parse HEAD
    if ($LASTEXITCODE -ne 0 -or $null -eq $sdkOutput) { throw 'Cannot identify the SDK checkout in -SdkDir.' }
    $sdk = ([string]$sdkOutput).Trim()
}
$cleanupTimeoutSeconds = 5
$results = @()
foreach ($mode in $Modes) {
    $stdout = Join-Path $run "$mode.stdout.txt"
    $stderr = Join-Path $run "$mode.stderr.txt"
    $process = Start-Process -FilePath $exe -ArgumentList $mode -WindowStyle Hidden -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    $timedOut = !$process.WaitForExit($TimeoutSeconds * 1000)
    $cleanupCompleted = $null
    $cleanupError = $null
    if ($timedOut) {
        $cleanupCompleted = $false
        try {
            $process.Kill($true)
            $cleanupCompleted = $process.WaitForExit($cleanupTimeoutSeconds * 1000)
            if (!$cleanupCompleted) { $cleanupError = 'Owned process did not exit within the cleanup deadline.' }
        }
        catch {
            $cleanupError = $_.Exception.Message
        }
    }
    $exitCode = $null
    if ($process.HasExited) { $exitCode = $process.ExitCode }
    $exitCodeAvailable = $null -ne $exitCode -and $exitCode -is [int]
    $results += [ordered]@{
        mode = $mode
        expected_fixed_exit = 0
        actual_exit = $exitCode
        exit_code_available = $exitCodeAvailable
        process_id = $process.Id
        cleanup_attempted = $timedOut
        cleanup_completed = $cleanupCompleted
        cleanup_error = $cleanupError
        timed_out = $timedOut
        scope = $(if ($mode -eq 'markers') { 'capability observation only' } else { 'stock SDK defect boundary' })
        stdout = [IO.Path]::GetRelativePath($repo, $stdout).Replace('\', '/')
        stderr = [IO.Path]::GetRelativePath($repo, $stderr).Replace('\', '/')
    }
    $process.Dispose()
    if ($timedOut -and !$cleanupCompleted) { break }
}
$receipt = [ordered]@{
    sdk_commit = $sdk
    configuration = 'Windows x64 RelWithDebInfo'
    executable = [IO.Path]::GetRelativePath($repo, $exe).Replace('\', '/')
    executable_sha256 = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant()
    deadline_seconds_per_process = $TimeoutSeconds
    cleanup_deadline_seconds = $cleanupTimeoutSeconds
    results = $results
    uia_quit = 'Not run by this script; use the documented CDB workflow.'
}
$path = Join-Path $run 'receipt.json'
$receipt | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $path
[IO.Path]::GetRelativePath($repo, $path)
if (@($results | Where-Object { $_.timed_out -or !$_.exit_code_available -or $null -eq $_.actual_exit -or $_.actual_exit -notin @(0, 2) }).Count) { throw 'A reproduction had an unexpected failure; inspect the receipt.' }
