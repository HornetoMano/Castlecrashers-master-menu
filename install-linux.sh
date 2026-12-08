#!/usr/bin/env bash
# Instala o mod Castle Bots + Randomizer na pasta do Castle Crashers (Steam/Proton).
# - Localiza o jogo sozinho (CC_GAME, ou libraryfolders.vdf app 204360, ou caminhos conhecidos).
# - Faz backup de um dinput8.dll existente (dinput8.dll.bak-<data>) antes de copiar.
# - Nao sobrescreve um castlebots.ini existente.
# Uso: ./install-linux.sh [--game "/caminho/CastleCrashers"]
set -euo pipefail
cd "$(dirname "$0")"

GAME=""
while [ $# -gt 0 ]; do
  case "$1" in
    --game) GAME="$2"; shift 2 ;;
    *) echo "opcao desconhecida: $1" >&2; exit 2 ;;
  esac
done

find_game() {
  if [ -n "${CC_GAME:-}" ] && [ -f "$CC_GAME/castle.exe" ]; then echo "$CC_GAME"; return; fi
  # libraryfolders.vdf de todas as bibliotecas Steam conhecidas
  for vdf in "$HOME/.local/share/Steam/steamapps/libraryfolders.vdf" \
             "/run/media/$USER"/*/SteamLibrary/steamapps/libraryfolders.vdf; do
    [ -f "$vdf" ] || continue
    # caminho da biblioteca: linhas "path" seguidas de "..."
    while IFS= read -r lib; do
      if [ -f "$lib/steamapps/common/CastleCrashers/castle.exe" ]; then
        echo "$lib/steamapps/common/CastleCrashers"; return 0
      fi
    done < <(grep -E '^[[:space:]]*"path"' "$vdf" | sed -E 's/.*"path"[[:space:]]*"([^"]+)".*/\1/')
  done
  for cand in "$HOME/.steam/steam/steamapps/common/CastleCrashers" \
              "$HOME/.local/share/Steam/steamapps/common/CastleCrashers"; do
    [ -f "$cand/castle.exe" ] && { echo "$cand"; return; }
  done
}

[ -n "$GAME" ] || GAME="$(find_game)"
if [ -z "$GAME" ] || [ ! -f "$GAME/castle.exe" ]; then
  echo "Castle Crashers nao encontrado. Use: CC_GAME='/caminho/CastleCrashers' ./install-linux.sh" >&2
  exit 1
fi
# Aceita o pacote de release (dinput8.dll ao lado do script) e o layout do repo (out/).
DLL_SRC=""
for cand in "$PWD/dinput8.dll" "$PWD/out/dinput8.dll" "./dinput8.dll" "./out/dinput8.dll"; do
  if [ -f "$cand" ]; then DLL_SRC="$cand"; break; fi
done
[ -n "$DLL_SRC" ] || { echo "dinput8.dll nao encontrado (nem ao lado do script, nem em out/). Baixe o pacote de release ou rode ./build.sh." >&2; exit 1; }

if pgrep -x "castle.exe" >/dev/null 2>&1; then
  echo "O jogo parece estar rodando. Feche o Castle Crashers e rode de novo." >&2; exit 1
fi

echo "Jogo: $GAME"
if [ -f "$GAME/dinput8.dll" ]; then
  bak="$GAME/dinput8.dll.bak-$(date +%Y%m%d-%H%M%S)"
  # nao faz backup de novo se for o nosso proprio build ja instalado
  if ! cmp -s "$DLL_SRC" "$GAME/dinput8.dll"; then
    cp -a "$GAME/dinput8.dll" "$bak"; echo "backup do dinput8.dll anterior: $bak"
  fi
fi
cp -f "$DLL_SRC" "$GAME/dinput8.dll"
echo "instalado: $GAME/dinput8.dll ($(stat -c %s "$GAME/dinput8.dll") bytes)"

if [ -f "$GAME/castlebots.ini" ]; then
  echo "castlebots.ini existente mantido (adicione a secao [randomizer] se faltar;"
  echo "  o mod tambem anexa os defaults na primeira abertura)."
else
  echo "castlebots.ini sera criado pelo mod na primeira abertura do jogo."
fi
echo "Pronto: abra o Castle Crashers, aperte F7 no jogo para o menu (bots P2/P3/P4 + Randomizer)."
