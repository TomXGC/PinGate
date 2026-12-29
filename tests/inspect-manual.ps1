# Current window and deployment status only. This script never opens PinGate,
# changes policy or requests a credential. Run under the signed-in desktop user.
$ErrorActionPreference='Stop'
$gate = & (Join-Path $PSScriptRoot 'inspect-trial.ps1') | ConvertFrom-Json
$probe = Join-Path $PSScriptRoot '..\build\session.exe'
if (!(Test-Path -LiteralPath $probe)) {throw 'Build the read-only session probe with test.cmd first.'}
& $probe --state
$flags=$LASTEXITCODE
if ($flags -notin @(0,1,2,5,6,8)) { throw 'Unexpected session state.' }
$session=if($flags -band 1){'Desktop'}elseif($flags -band 2){'Locked'}else{'Unknown or different account'}
$active = [bool]($flags -band 4)
$mode = if($gate.InstalledBuild -ne '0.11.0'){'Unknown build'}elseif($gate.ManualModeRegistrationReady){'Manual'}elseif($gate.RegistrationReadyForTrial){'Trial'}else{'Check deployment'}
$expected = if($session -eq 'Unknown or different account'){'Unknown'}elseif(!$active){'Windows PIN'}elseif($mode -eq 'Trial'){'Windows PIN plus optional phone tile'}elseif($mode -eq 'Manual'){'PinGate PIN and phone code'}else{'Unknown'}
[pscustomobject]@{
    ObservedUtc=$gate.ObservedUtc
    Installed=$gate.InstalledBuild
    Registration=$mode
    Session=$session
    ManualSignal=$active
    ExpectedLockScreen=$expected
    LastReportedProvider=$gate.LastReportedProvider
    NativePinRegistered=$gate.NativePinRegistered
    NativePinExcluded=$gate.NativePinExcluded
    FilterMatches=$gate.PinGateFilterRegistrationMatches
    FileMatches=$gate.FileMatchesTestedDll
    BootMarker=$gate.BootMarker
} | ConvertTo-Json
$global:LASTEXITCODE=0
