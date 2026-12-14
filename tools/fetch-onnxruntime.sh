#!/usr/bin/env bash
# Linux counterpart of fetch-onnxruntime.ps1: ONNX Runtime (CPU build) into libs/onnxruntime and the Demucs models into
# Resources/models. Every download is pinned and checked against a SHA-256 kept here. Run once after cloning.
set -euo pipefail
cd "$(dirname "$0")/.."

get_pinned() {  # url dst sha256
    curl -sfL -o "$2" "$1"
    echo "$3  $2" | sha256sum -c --quiet - || { rm -f "$2"; exit 1; }
}

ver=1.24.4
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
get_pinned "https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime/$ver/microsoft.ml.onnxruntime.$ver.nupkg" \
    "$tmp/ort.nupkg" 4b978d5065b85e7004b6c6f60ca494bd978fbe6836cbf0a0b52d82b61ab99638
mkdir -p libs/onnxruntime/include libs/onnxruntime/lib
unzip -qjo "$tmp/ort.nupkg" 'build/native/include/*' -d libs/onnxruntime/include
unzip -qjo "$tmp/ort.nupkg" 'runtimes/linux-x64/native/*.so' -d libs/onnxruntime/lib
unzip -qjo "$tmp/ort.nupkg" LICENSE ThirdPartyNotices.txt -d libs/onnxruntime

[[ -n "${NO_MODELS:-}" ]] && exit 0   # NO_MODELS=1: the library only (CI: the self-check skips the stem model)

hf=9128f6ee0f1b8e333b5b8d12613aefb3bebc249a   # commit of HRSadeghi/demucs-onnx
for m in htdemucs:abaac48bc8fd55fa672268c8f13228b9b00f52f0c4cd10945048982eca4643bc \
         htdemucs_6s:8bf891f10eb208f6fd945f427c8e348ddddef38069d47b8afb7d4aabc24bc15f; do
    dst="Resources/models/${m%:*}.onnx"
    [[ -f "$dst" ]] || get_pinned "https://huggingface.co/HRSadeghi/demucs-onnx/resolve/$hf/${m%:*}.onnx" "$dst" "${m#*:}"
done
