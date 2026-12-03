#!/bin/sh
# Copyright (c) 2026 re-v0
# SPDX-License-Identifier: MPL-2.0
#
# ONNX Runtime for systems that have none (Ubuntu 24.04): Microsoft's own
# build from its NuGet package (MIT; it needs glibc 2.28), checked against a
# known SHA-256, laid out as CMake's TALLY_ONNXRUNTIME_DIR expects:
#   <dir>/include/*.h  <dir>/lib/libonnxruntime.so.1 (+ .so)  <dir>/LICENSE
#
#   sh packaging/fetch-onnxruntime.sh <dir>
set -eu

version=1.29.0
sha256=4557021fec4da3924e2e12ff44b1cc50b176de0d2c5c7daa89ab11c208b3a454
url="https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime/$version/microsoft.ml.onnxruntime.$version.nupkg"

dir=$1
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
curl -sSfL --retry 5 -o "$work/ort.nupkg" "$url"
echo "$sha256  $work/ort.nupkg" | sha256sum -c -
(cd "$work" && unzip -q ort.nupkg 'runtimes/linux-x64/native/libonnxruntime.so' 'build/native/include/*' \
    LICENSE ThirdPartyNotices.txt)
mkdir -p "$dir/include" "$dir/lib"
cp "$work"/build/native/include/* "$dir/include/"
cp "$work/runtimes/linux-x64/native/libonnxruntime.so" "$dir/lib/libonnxruntime.so.1"
ln -sf libonnxruntime.so.1 "$dir/lib/libonnxruntime.so"
cp "$work/LICENSE" "$dir/LICENSE"
cp "$work/ThirdPartyNotices.txt" "$dir/ThirdPartyNotices.txt"
echo "ONNX Runtime $version in $dir"
