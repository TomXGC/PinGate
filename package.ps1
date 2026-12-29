# Package the already tested build. The release folder contains no keys, QR data or test state.
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$exe = Join-Path $PSScriptRoot 'release\PinGate.exe'
$dll = Join-Path $PSScriptRoot 'build\PinGate.dll'
$archive = Join-Path $PSScriptRoot 'PinGate-Manual-0.11.0-x64.zip'
$expected = @{
    'qrcodegen.h' = 'E82DF4BFF37D18B5863B9E7486FE6BDA1B6CDA8C3B9ECEBFEC473907265CB589'
    'qrcodegen.c' = '300EFF07EE25BAAA7578F20284411638154716379437391E7E689C0E6CE81403'
}
foreach ($entry in $expected.GetEnumerator()) {
    $hash = (Get-FileHash -LiteralPath (Join-Path 'third_party' $entry.Key) -Algorithm SHA256).Hash
    if ($entry.Value -ne $hash) {throw "Unexpected third party file: $($entry.Key)"}
}
$binary = [IO.File]::ReadAllBytes($exe)
$module = [IO.File]::ReadAllBytes($dll)
$latin = [Text.Encoding]::GetEncoding(28591)
if (!$latin.GetString($binary).Contains($latin.GetString($module))) {throw 'Embedded provider does not match tested DLL.'}
if ((Get-Item -LiteralPath $exe).VersionInfo.FileVersion -ne '0.11.0') {throw 'Wrong build'}
$credit = Get-Content -LiteralPath '.\third_party\qrcodegen.h' -TotalCount 22
$notice = @('QR Code generator (C) version 1.8.0', 'https://github.com/nayuki/QR-Code-generator/tree/v1.8.0/c','') + $credit
[IO.File]::WriteAllLines((Join-Path $PSScriptRoot 'release\THIRD-PARTY.txt'),[string[]]$notice,[Text.Encoding]::ASCII)
$files = @('PinGate.exe','先读我.txt','THIRD-PARTY.txt')
$hashLines = foreach ($file in $files) {
    $digest = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path 'release' $file)).Hash
    "$($digest.ToLowerInvariant())  $file"
}
[IO.File]::WriteAllLines((Join-Path $PSScriptRoot 'release\SHA256.txt'),[string[]]$hashLines,[Text.UTF8Encoding]::new($false))
$files += 'SHA256.txt'
$paths = $files | ForEach-Object { Join-Path 'release' $_ }
Compress-Archive -LiteralPath $paths -DestinationPath $archive -CompressionLevel Optimal -Force
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead($archive)
try {
    if ($zip.Entries.Count -ne $files.Count) {throw 'Unexpected ZIP contents.'}
    foreach ($name in $files) {
        $item = $zip.GetEntry($name)
        if (!$item) {throw "Missing $name"}
        $stream = $item.Open()
        try {
            $stored = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash
            $actual = (Get-FileHash -LiteralPath (Join-Path 'release' $name) -Algorithm SHA256).Hash
            if ($stored -ne $actual) {throw "Incorrect ZIP entry $name"}
        } finally { $stream.Dispose() }
    }
} finally { $zip.Dispose() }
Get-FileHash -LiteralPath $exe,$dll,$archive -Algorithm SHA256 | Format-List Hash,Path
