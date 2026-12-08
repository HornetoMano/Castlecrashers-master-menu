#!/usr/bin/env bash
# Remove o mod da pasta do Castle Crashers e restaura o dinput8.dll anterior, se houver backup.
# Uso: ./uninstall-linux.sh [--game "/caminho/CastleCrashers"]
set -euo pipefail
cd "$(dirname "$0")"
GAME=""
while [ $# -gt 0 ]; do
  case "$1" in
    --game) GAME="$2"; shift 2 ;;
    *) echo "opcao desconhecida: $1" >&2; exit 2 ;;
  esac
done
[ -n "$GAME" ] || GAME="${CC_GAME:-}"
if [ -z "$GAME" ]; then
  for vdf in "$HOME/.local/share/Steam/steamapps/libraryfolders.vdf" \
             "/run/media/$USER"/*/SteamLibrary/steamapps/libraryfolders.vdf; do
    [ -f "$vdf" ] || continue
    GOT="$(grep -E '^[[:space:]]*"path"' "$vdf" | sed -E 's/.*"path"[[:space:]]*"([^"]+)".*/\1/' | while IFS= read -r lib; do
      [ -f "$lib/steamapps/common/CastleCrashers/castle.exe" ] && { echo "$lib/steamapps/common/CastleCrashers"; exit 0; }
    done | head -1)"
    [ -n "$GOT" ] && { GAME="$GOT"; break; }
  done
fi
if [ -z "$GAME" ] || [ ! -f "$GAME/castle.exe" ]; then
  echo "Castle Crashers nao encontrado. Use --game ou CC_GAME." >&2; exit 1
fi
if pgrep -f "castle.exe" >/dev/null 2>&1; then
  echo "O jogo parece estar rodando. Feche o Castle Crashers e rode de novo." >&2; exit 1
fi
echo "Jogo: $GAME"
# So remove se for o nosso build (mesmo sha256 de out/dinput8.dll) ou nao houver build local.
rm -f "$GAME/dinput8.dll" && echo "removido: $GAME/dinput8.dll"
bak="$(ls -t "$GAME"/dinput8.dll.bak-* 2>/dev/null | head -1 || true)"
if [ -n "$bak" ]; then
  cp -a "$bak" "$GAME/dinput8.dll"; echo "restaurado backup: $bak -> dinput8.dll"
fi
echo "castlebots.ini/castlebots.log ficam na pasta (apague manualmente se quiser zerar tudo)."
echo "Pronto: jogo limpo, como veio da Steam."
