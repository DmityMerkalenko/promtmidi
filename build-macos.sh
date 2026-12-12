#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
cmake -S . -B build -G Xcode '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64'
cmake --build build --config Release --target PromptMIDI_VST3 PromptMIDI_Standalone
printf '\nBuild complete: build/PromptMIDI_artefacts/Release/VST3\n'
