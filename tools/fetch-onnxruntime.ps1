# Downloads ONNX Runtime (DirectML build) into libs\onnxruntime: headers, onnxruntime.lib/.dll. Run once after cloning.
# Every download is pinned (an exact package version, a Hugging Face commit) and checked against a SHA-256 kept here;
# a file that does not match is deleted and the script stops.
param([switch]$NoModels)   # -NoModels: ONNX Runtime only (the stem models are downloaded by the app on first use)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)

function Get-Pinned($url, $dst, $sha256) {
    Invoke-WebRequest $url -OutFile $dst
    $actual = (Get-FileHash $dst -Algorithm SHA256).Hash
    if ($actual -ne $sha256) {
        Remove-Item $dst -Force
        throw "SHA-256 mismatch for $url`n  expected $sha256`n  got      $actual"
    }
}

$ortVersion = '1.24.4'
$pkg = "$env:TEMP\ortdml-$ortVersion.nupkg"
Get-Pinned "https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime.directml/$ortVersion/microsoft.ml.onnxruntime.directml.$ortVersion.nupkg" $pkg '57E9F11B73437BEF7A309496135D4C1F96B1A8E9DDBA60013FA27BFC1D788681'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead($pkg)
foreach ($e in $zip.Entries) {
    $dst = if ($e.FullName -like 'build/native/include/*') { "libs\onnxruntime\include\$($e.Name)" }
           elseif ($e.FullName -like 'runtimes/win-x64/native/*') { "libs\onnxruntime\lib\$($e.Name)" }
           elseif ($e.FullName -in 'LICENSE', 'ThirdPartyNotices.txt') { "libs\onnxruntime\$($e.Name)" }
           else { continue }
    if (-not $e.Name) { continue }
    New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
    [IO.Compression.ZipFileExtensions]::ExtractToFile($e, $dst, $true)
}
$zip.Dispose()

# The Demucs models (not in git, about 280 MB). The licence of their weights is unclear, so they are not part of the installer.
if ($NoModels) { return }
$hf = '9128f6ee0f1b8e333b5b8d12613aefb3bebc249a'   # commit of HRSadeghi/demucs-onnx
$models = @{
    'htdemucs'    = 'ABAAC48BC8FD55FA672268C8F13228B9B00F52F0C4CD10945048982ECA4643BC'
    'htdemucs_6s' = '8BF891F10EB208F6FD945F427C8E348DDDDEF38069D47B8AFB7D4AABC24BC15F'
}
foreach ($m in $models.Keys) {
    $dst = "Resources\models\$m.onnx"
    if (-not (Test-Path $dst)) { Get-Pinned "https://huggingface.co/HRSadeghi/demucs-onnx/resolve/$hf/$m.onnx" $dst $models[$m] }
}
