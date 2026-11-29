#!/bin/bash
# Instala o Ruby 73 (Audio Unit + VST3) na sua conta do Mac.
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"

echo "Instalando Ruby 73..."
mkdir -p "$AU_DIR" "$VST3_DIR"
rm -rf "$AU_DIR/Ruby 73.component" "$VST3_DIR/Ruby 73.vst3"
cp -R "$DIR/Ruby 73.component" "$AU_DIR/"
cp -R "$DIR/Ruby 73.vst3" "$VST3_DIR/"

# libera o plugin (baixado da internet) para o macOS abrir
xattr -dr com.apple.quarantine "$AU_DIR/Ruby 73.component" "$VST3_DIR/Ruby 73.vst3" 2>/dev/null || true

# faz o macOS reler a lista de Audio Units
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo ""
echo "Pronto! Feche e abra o Logic de novo."
echo "O plugin aparece em: Audio Units > Edem Audio > Ruby 73"
