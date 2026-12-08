#!/usr/bin/env python3
"""Analisa o castle.exe (só leitura): extrai strings e classifica os sinais de
multiplayer/input/save/personagens usados em docs/ANALISE_MULTIPLAYER.md.

Uso:  python3 tools/analyze_exe.py [caminho/do/castle.exe]
Sem argumento, procura o jogo via Steam (app 204360) nos libraryfolders.vdf.
"""
import re
import subprocess
import sys
from pathlib import Path


def find_game() -> Path | None:
    steam_roots = [Path.home() / ".local/share/Steam"]
    for vdf in steam_roots:
        vf = vdf / "steamapps/libraryfolders.vdf"
        if not vf.exists():
            continue
        for m in re.finditer(r'"path"\s*"([^"]+)"', vf.read_text(errors="ignore")):
            cand = Path(m.group(1)) / "steamapps/common/CastleCrashers/castle.exe"
            if cand.exists():
                return cand
    return None


def strings_of(exe: Path) -> list[str]:
    out = subprocess.check_output(["strings", "-a", "-n", "4", str(exe)],
                                  text=True, errors="ignore")
    return out.splitlines()


def main() -> int:
    exe = Path(sys.argv[1]) if len(sys.argv) > 1 else find_game()
    if not exe or not Path(exe).exists():
        print("castle.exe não encontrado; passe o caminho como argumento.", file=sys.stderr)
        return 1
    lines = strings_of(Path(exe))
    print(f"# {exe}\n# {len(lines)} strings\n")

    def show(title: str, pred, limit: int = 25):
        hits = [l for l in lines if pred(l)]
        print(f"## {title} ({len(hits)})")
        for h in hits[:limit]:
            print(" ", h[:160])
        print()

    show("Lobby / sessão", lambda l: any(k in l for k in
         ("Lobby", "IsNetLobby", "JoinSession", "BNET_STATE")))
    show("Ports P1..P4 (estado/char/rede)", lambda l: bool(re.match(
        r"g_[nba](Player|Port|InLobby)\w*$", l.strip())))
    show("Personagem", lambda l: "Character" in l and "AV" not in l)
    show("Arma", lambda l: l.strip().startswith("weapon_"))
    show("Steam Networking/MatchMaking", lambda l: "SteamNetworking" in l or "SteamMatchMaking" in l)
    show("Input (XInput/DInput/SteamInput)", lambda l: any(k in l for k in
         ("XInputGetState", "DirectInput8Create", "PlatformInputPad", "SteamInput006")))
    show("Classes RTTI de rede/plataforma", lambda l: "PlatformBNet" in l or "PlatformNetMgr" in l)
    show("Save", lambda l: "cc_save" in l or l.strip() in ("ReadSaveGame", "WriteSaveGame"))
    show("Funções nativas expostas ao script f_*", lambda l: bool(re.match(r"f_[A-Za-z_]+$", l.strip())))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
