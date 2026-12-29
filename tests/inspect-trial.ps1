# Read-only deployment checks. No PINs, keys or OTPs are requested.
# A manual filter can remain installed when the main window closes.
$ErrorActionPreference='Stop'
$auth = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Authentication'
$pin = '{D6886603-9D2F-4EB2-B667-1971041FA96B}'
$app = '{5C3DEEB4-4F2E-4198-A940-02815119B8CE}'
$policy = '{3E51F28B-6052-462F-8430-B5B546381415}'
$logon=Get-ItemProperty -LiteralPath "$auth\LogonUI"
$native=Test-Path -LiteralPath "$auth\Credential Providers\$pin"
$trial=Test-Path -LiteralPath "$auth\Credential Providers\$app"
$filter=Test-Path -LiteralPath "$auth\Credential Provider Filters\$policy"
$expected=Join-Path ([System.Environment]::GetFolderPath('ProgramFiles')) 'PinGate Offline\PinGate.dll'
$cls="HKLM:\SOFTWARE\Classes\CLSID\$app\InprocServer32"
$registered=(Test-Path -LiteralPath $cls) -and ((Get-Item -LiteralPath $cls).GetValue('') -eq $expected)
$tested=@{
    '79616A56B4DA103F74F41AAF832CA8EC1A449C88721E8BDDEA46552A73E4FEE5' = '0.9.0'
    '941185900DA5EC24FAFFE93C0DD735F2DC660FC7D75E064C10E678D6F613F701' = '0.9.1'
    '89FD412958D78EAD385F0FFC098860B050C5B958592E086C801BA08B8D7BD29B' = '0.9.2'
    '8D7A854C2E50FFA6C1448FAACC0349A1A0EFCD788587F527336DF8F19D561FB1' = '0.11.0'
}
$version=$null
if(Test-Path -LiteralPath $expected) {
    $version=$tested[(Get-FileHash -LiteralPath $expected -Algorithm SHA256).Hash]
}
$match=($null -ne $version)
$uiChecks=@{}
if($trial){
    $entry=Get-Item -LiteralPath "$auth\Credential Providers\$app"
    foreach($name in @('CheckTrialUI','UiAdvice','UiSelected','UiConnect','UiSubmit','UiResponse','UiOwner','UiDialog','UiRefresh')){
        $code=$entry.GetValue($name)
        if($null -ne $code){$uiChecks[$name]=('0x{0:X8}' -f $code)}
    }
}
$last=if($logon.LastLoggedOnProvider -eq $app){'PinGate'}elseif($logon.LastLoggedOnProvider -eq $pin){'Native PIN'}else{'Other or unavailable'}
$activeUser=$logon.LastLoggedOnUserSID -eq [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$nativeClass = "HKLM:\SOFTWARE\Classes\CLSID\$pin\InprocServer32"
$nativePath = Join-Path $env:SystemRoot 'System32\ngccredprov.dll'
$nativeDll = (Test-Path -LiteralPath $nativeClass) -and ((Get-Item -LiteralPath $nativeClass).GetValue('') -eq $nativePath) -and (Test-Path -LiteralPath $nativePath)
$bootKey='HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager\Memory Management\PrefetchParameters'
$bootId=Get-ItemPropertyValue -LiteralPath $bootKey -Name BootId -ErrorAction SilentlyContinue
$boot=$null
if($null -ne [Environment]::TickCount64) {
    $boot = ([DateTime]::UtcNow.AddMilliseconds(-[Environment]::TickCount64)).ToString("yyyy-MM-ddTHH:mm:ssZ")
}
$clsFilter=Test-Path -LiteralPath "HKLM:\SOFTWARE\Classes\CLSID\$policy"
$filterDll="HKLM:\SOFTWARE\Classes\CLSID\$policy\InprocServer32"
$policyMatches=$filter -and (Test-Path -LiteralPath $filterDll) -and ((Get-Item -LiteralPath $filterDll).GetValue('') -eq $expected) -and ((Get-Item -LiteralPath $filterDll).GetValue('ThreadingModel') -eq 'Apartment')
$threading=$registered -and ((Get-Item -LiteralPath $cls).GetValue('ThreadingModel') -eq 'Apartment')
$excluded=(Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\System' -Name ExcludedCredentialProviders -ErrorAction SilentlyContinue).ExcludedCredentialProviders
$pinExcluded=([string]$excluded -like "*$pin*")
$pgExcluded=([string]$excluded -like "*$app*")
$nativeReady=$native -and $nativeDll -and !$pinExcluded
$ready=$nativeReady -and $trial -and !$filter -and !$clsFilter -and $registered -and $threading -and $match -and !$pgExcluded
[pscustomobject]@{
    ObservedUtc=[DateTime]::UtcNow.ToString("yyyy-MM-ddTHH:mm:ssZ")
    ApproximateBootUtc=$boot
    BootMarker=$bootId
    NativePinRegistered=$native
    NativeModuleInPlace=$nativeDll
    NativePinExcluded=$pinExcluded
    TrialRegistered=$trial
    TrialExcluded=$pgExcluded
    PinGateFilterRegistered=$filter
    PinGateFilterComClass=$clsFilter
    PinGateFilterRegistrationMatches=$policyMatches
    RegistrationMatches=$registered
    ThreadingModelMatches=$threading
    FileMatchesTestedDll=$match
    InstalledBuild=$version
    UiChecks=$uiChecks
    LastReportedProvider=$last
    ReportedUserMatches=$activeUser
    RegistrationReadyForTrial=$ready
    ManualModeRegistrationReady=($version -eq '0.11.0' -and $nativeReady -and $trial -and $registered -and $threading -and !$pgExcluded -and $policyMatches)
} | ConvertTo-Json
