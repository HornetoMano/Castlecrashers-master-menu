# CastleCrashers Master Menu

Bots P2–P4 com sorteio de personagem, arma, pet e nível — mais nível manual e
trava do P1, Mob Mode, IA do Back Off Barbarian e todas as armas desbloqueadas.

Mod para **Castle Crashers (Steam/PC)** que adiciona companheiros de equipe
controlados pela CPU nas portas **P2, P3 e P4** do cooperativo local — com um
**ar de aleatoriedade**: a cada entrada na seleção de personagem (ou quando você
pedir no menu), cada bot recebe um **loadout sorteado e coerente**: personagem
aleatório entre os desbloqueados, arma aleatória que o nível permite equipar,
animal orb (pet) sorteado como meta e nível/stats sorteados com "personalidade"
(brutamontes FOR, tanque DEF, mago, arqueiro, equilibrado ou selvagem).

O menu **F7** controla tudo. O comportamento dos bots no jogo (lutar junto,
reviver, usar itens, montar, catapulta, ferreiro, lojas, arena, Back Off
Barbarian…) vem do projeto open-source **Castle Bots v0.7.2** (MIT, de
MrRobotoDomoArigato), sobre o qual este randomizer foi construído — crédito e
licença no fim. A análise de como o multiplayer/input do jogo funciona está em
[`docs/ANALISE_MULTIPLAYER.md`](docs/ANALISE_MULTIPLAYER.md).

> Projeto não-oficial de fã. Não é afiliado à The Behemoth. Use **só no
> cooperativo local** — online/lobby de rede não é suportado nem testado.

## Downloads (Releases)

Baixe da página de **[Releases](https://github.com/HornetoMano/Castlecrashers-master-menu/releases)**
(sem compilar nada):

| Arquivo | Para quem | Como instala |
|---|---|---|
| `CastleCrashersMasterMenu-v0.9.0-Windows-Installer.exe` | Windows | Clique duplo: detecta o jogo, instala/desinstala com backup |
| `CastleCrashersMasterMenu-v0.9.0-windows.zip` | Windows (manual) | `dinput8.dll` + `instalar.bat`/`desinstalar.bat` |
| `CastleCrashersMasterMenu-v0.9.0-linux.tar.gz` | Linux (Steam/Proton) | `./install-linux.sh` (acha o jogo, backup, instala) |
| `SHA256SUMS.txt` | todos | hashes dos arquivos acima |

Pré-requisito em qualquer caso: jogar **uma vez sem o mod** (criar o save).
Feche o jogo antes de instalar. Depois, abra o jogo e aperte **F7**.

## Instalação rápida (do código-fonte, Linux + Proton)

```bash
./build.sh              # requer g++-mingw-w64-i686  (sudo apt install g++-mingw-w64-i686)
./install-linux.sh      # acha o jogo pela Steam, faz backup de dinput8.dll existente e instala
```

No Windows o caminho é o mesmo conceito: copie `out/dinput8.dll` para a pasta do
jogo (`...\Steam\steamapps\common\CastleCrashers`). Para desinstalar:
`./uninstall-linux.sh` (restaura o backup anterior, se havia).
Para montar os assets de release: `./tools/make-release.sh v0.9.0 --rebuild`.

Se o mod carregou, aparece `castlebots.log` na pasta do jogo. **F7** abre o menu.

## Como usar o menu (F7)

Setas navegam, `←/→` ajustam, `Enter` confirma (mouse também funciona). No jogo:

- **Player 2/3/4 → Bot:** ON/OFF de cada bot (o controle virtual "pluga" na hora).
- **Character:** personagem do bot (`< nome >` e contador `n/total`, incluindo
  personagens da oficina/Character Creator que o jogo oferecer).
- **Sortear loadout:** `Enter` sorteia na hora personagem+arma+pet+nível daquele bot
  (conforme as chaves abaixo). Abaixo, uma linha `sorteio #…: arma #…, pet …, nv …`
  mostra o último sorteio.
- **Randomizer (global):**
  - `Sorteio ao entrar:` — sortear de novo a cada entrada na seleção de personagem.
  - `Sortear personagem/arma/pet/nível:` — liga/desliga cada aspecto do sorteio.
  - `Nível mínimo/máximo:` — faixa do nível sorteado (1–99, padrão 5–50).
  - `Sortear tudo (P2–P4):` — `Enter` sorteia os três bots de uma vez.
- **Extras v0.8 (P1 / mobs / BOB):**
  - `Nivel manual P1:` ON/OFF e `Nivel do P1:` **1–99** — ver seção *Extras v0.8*.
  - `Mob Mode:` ON/OFF e `Mobs extras:` **0–16** mobs extras simultâneos.
  - `IA BOB (skill):` **0–100** — habilidade dos bots no Back Off Barbarian.
  - `Travar nivel (P1):` ON/OFF — congela nível/XP do P1 (não upa mais).
  - `Desbloquear armas:` ON/OFF — libera todas as armas (beta/console inclusas).
  - `Arma do P1:` **vanilla ou #1–86** — força a arma do P1 ao entrar na sala.
- **Diagnostics:** log verboso (e o menu de testes de input). Desligado por padrão.

Os bots entram na seleção de personagem sozinhos, andam até o retrato sorteado
escolhido e travam depois que você travar o seu. Na fase, seguem você e lutam ao
seu lado — preferindo a **arma sorteada** no ferreiro/pickups e o **pet sorteado**
quando o orb aparece na sala. No **Back Off Barbarian**, eles sobrevivem com
lookahead de 6 pulos contra a onda de bárbaros (que acelera ao longo do round),
previsão do próximo pulo do inimigo, espera quando estão seguros (pular sem
parar cansa o cavaleiro), grupo compacto e busca da poção de reviver só quando
são o jogador mais perto e o tile não está vigiado.

A **v0.8** adiciona, no mesmo menu F7: **nível manual do P1** (o personagem que
você escolhe entra com o nível escolhido, 1–99), o **Mob Mode** experimental
(mantém mobs extras vivos ressuscitando mortos do pool da própria sala) e uma
**IA do Back Off Barbarian** mais esperta (fadiga no núcleo, ameaça em 2 pulos,
lookahead por habilidade e destravamento). Detalhes na seção *Extras v0.8*.

A **v0.9** soma a **trava de nível do P1** (XP congelado: não upa mais na sala),
o **desbloqueio de todas as armas** para todo mundo — inclusive a beta
`#1 Statless Skinny Sword` e as de console `#24 Rubber-Handle Sword` /
`#81 2x4` — e um **picker de arma do P1** para equipar qualquer uma das 86
na hora. Detalhes na seção *Extras v0.9*.

## O sorteio (regras)

Definições completas em `docs/ANALISE_MULTIPLAYER.md` §6. Resumo do que muda:

- **Personagem:** aleatório só entre os que o jogo oferece naquela seleção
  (desbloqueados/DLC/custom). Sem repetição entre bots (padrão, desligável no INI).
- **Arma:** id 2–86 filtrado por `weapon_level ≤ nível sorteado`. É *preferida* no
  ferreiro e em pickups; além disso os campos da arma são gravados em memória ao
  nascer (pode desligar com `random_apply_weapon = 0` — o sprite troca ao equipar
  de verdade).
- **Pet:** tipo 1–31 (com ~12% de chance de "nenhum"). O bot procura *aquele* orb
  quando ele está na sala; orb que não está na fase não aparece (mecânica do jogo).
- **Nível/stats:** faixa configurável; pontos como no jogo (+2/nível até 20,
  +1/nível até 78, teto base 25/atributo) distribuídos por uma "personalidade"
  sorteada (equilibrado/bruto/tanque/mago/arqueiro/selvagem). HP máximo acompanha
  pela fórmula `69 + 3·nível + 28·DEF`. **Nada disso toca o `cc_save.dat`.**

## Extras v0.8: nível do P1, Mob Mode e IA do BOB

### Nível manual do P1

`Nivel manual P1: ON` + `Nivel do P1: <n>` (ou `p1_level_enabled`/`p1_level` no
INI): o seu personagem entra em cada sala (e a troca vale na hora, se você
mudar no menu no meio da fase) com o nível escolhido. Os pontos são
redistribuídos **na mesma proporção** dos atributos atuais (brutamontes
continua brutamontes), teto base 25/atributo como no jogo, e os derivados são
recalculados pelas fórmulas de `f_UpdatePlayerAttributes` do MAIN.swf:
`magic_max = 35 + 5·(MAG+arma)`, poderes de soco/magia, velocidade de flecha e
de movimento por AGI, e HP máximo `69 + 3·nível + 28·DEF` — HP e magia atuais
escalam preservando a proporção. Como o randomizer dos bots, **não toca o
`cc_save.dat`**: desligar o recurso não desfaz a sala atual; o nível volta ao
do save na próxima entrada (se reativar, reaplica). Bônus de pet nos derivados
é ignorado (mesma simplificação do randomizer).

### Mob Mode (experimental)

`Mob Mode: ON` + `Mobs extras: <0–16>` mantém até N inimigos extras vivos: ao
morrerem, mobs humanoides da sala voltam **pela borda da tela** e voltam a
lutar, usando o pool `e_human1…e_humanN` que a própria fase criou
(`f_CreateEnemies` no MAIN.swf) — nenhum clip novo é criado e inimigos que a
fase ainda vai spawnar pelo roteiro não são tocados. Só age com ação rolando
(inimigo natural na tela), pausa em boss/arena/Back Off Barbarian e sobre
portais, e compensa o `_root.kills` da sala a cada extra que morre de novo
(para não abrir o portão de `kills_goal` fora de hora). Log: linhas `mobmode:`.

Limitações honestas da v1 (implementada só com escrita de campos AS):

- O sprite pode demorar a aparecer: `gotoAndStop("stand")` e `_x/_y` são
  builtin da VM e ainda não são chamados da DLL — dependem do próprio tick do
  inimigo. A sombra (`shadow_pt`) do morto não é restaurada.
- O extra luta com os campos do spawn original (arma/tipo/HP da primeira vida).
- Salas com pool pequeno esgotam rápido; slots `e<N>` ocupados pausam o modo
  (aviso no log). Use com no máximo 3 bots em co-op local — online nunca.

A fundação da v2 está no log: na subida, o mod despeja os primeiros bytes do
`MovieClip::CallMethod` e a vizinhança da vtable (`state[v2-probe]: …`) para
mapear a assinatura de chamada e passar a usar os `f_Spawn<Type>(x, y)` do
próprio jogo (assinaturas conferidas no MAIN.swf descompilado).

### IA do Back Off Barbarian (skill)

O núcleo puro (`src/bobai.h`) ganhou: **fadiga** de verdade na decisão (cansado
prefere ficar e recuperar; o driver já estimava, agora o núcleo usa),
**ameaça em 2 pulos** + momentum do inimigo no fim do round, **lookahead por
habilidade** (5–8 pulos; `bob_skill` baixo também desiste de poção vigiada) e
**destravamento** no driver (parado >4 s com bárbaro a ≤2 pulos força o pulo
escolhido — caso real visto no log). O log mostra ainda o relógio do jogo
(`o_game.n_time`, campo `relógio`) para calibrar a aceleração da onda.

## Extras v0.9: trava de nível e todas as armas

### Travar nível (P1)

`Travar nivel (P1): ON` (ou `level_lock_enabled = 1`) congela nível, stats e XP
do P1 na entrada de cada sala: se o jogo somar XP (`f_Exp` no MAIN.swf) ou
tentar upar, o mod restaura `level/exp/exp_next/exp_mod/xpgained` e os
derivados no snapshot seguinte (log `levellock:`). Funciona junto com o nível
manual — a captura espera o nível aplicado valer antes de congelar. Desligar
libera o XP normalmente (o que foi revertido não volta).

### Desbloquear todas as armas

`Desbloquear armas: ON` (ou `unlock_all_weapons = 1`) preenche com `true`, para
**todos os jogadores presentes**, os arrays `hud_pt.item_unlocks[50+id]`
(`weapon_offset = 50` no MAIN.swf) e `item_unlocks_expansion` a cada entrada
de sala — ferreiro, frog e pickups passam a aceitar qualquer arma, incluindo as
sem fonte no jogo: **`#1 Statless Skinny Sword`** (beta, sem bônus),
**`#24 Rubber-Handle Sword`** e **`#81 2x4`** (exclusivas dos consoles
originais), além das de DLC. Índices de relíquias (< 50) não são tocados. Só
memória: ao fechar o jogo, o save volta ao normal (nada é gravado nele).

### Arma do P1

`Arma do P1: < #id nome >` (ou `p1_weapon = <id>`) força a arma-base do P1 ao
entrar na sala — id + bônus completos de `f_WeaponStats` e derivados
recalculados (log `p1weapon:`). É o caminho para usar beta/console na hora,
sem depender de fonte no mapa. Como no loadout dos bots, **os atributos valem
imediatamente; o sprite troca ao equipar de verdade** (ferreiro/pickup da
mesma arma, que o desbloqueio acima habilita). `vanilla` (0) desliga.

## Configuração (`castlebots.ini`)

Criado na pasta do jogo na primeira abertura (com a seção `[randomizer]` já
incluída; INIs antigos ganham a seção automaticamente). Edite com o jogo fechado.
Exemplo completo em [`castlebots.ini.example`](castlebots.ini.example).

| Chave | Padrão | Efeito |
|---|---|---|
| `random_on_join` | 1 | sortear a cada entrada na seleção de personagem |
| `random_character` / `random_weapon` / `random_pet` / `random_level` | 1 | aspectos sorteados |
| `random_level_min` / `random_level_max` | 5 / 50 | faixa de nível (1–99) |
| `random_avoid_duplicates` | 1 | bots não repetem personagem/arma/pet |
| `random_apply_weapon` | 1 | grava arma+atributos em memória ao entrar na fase |
| `random_scale_hp` | 1 | HP máximo acompanha nível/DEF sorteados |
| `p1_level_enabled` / `p1_level` | 0 / 50 | nível manual do P1 (1–99), em memória |
| `mob_mode_enabled` / `mob_extra_count` | 0 / 4 | mobs extras simultâneos (0–16), experimental |
| `bob_skill` | 70 | habilidade da IA do Back Off Barbarian (0–100) |
| `level_lock_enabled` | 0 | trava nível/XP do P1 (não upa) |
| `unlock_all_weapons` | 0 | libera todas as armas (em memória) |
| `p1_weapon` | 0 | arma forçada do P1 (0=vanilla, 1–86=id) |

As chaves de bot do upstream (`aggression`, `magic_usage`, `air_juggles`,
`max_potions`, `map_weapon_wait_seconds`, `weapon_pickup`, `bob_hop_delay_ms`,
`item_wait_seconds`) continuam iguais — ver o próprio arquivo gerado.

> Mudanças pelo menu F7 valem até fechar o jogo; pelo INI, até a próxima abertura.

## Problemas comuns

- **F7 não abre:** o jogo precisa ser a janela em primeiro plano (o menu lê o
  teclado do processo do jogo).
- **Bot não entra / personagem errado:** confira o `castlebots.log` na pasta do jogo
  (linhas `randomizer: P… sorteio #…` e `bots: P…`). Personagem sorteado fora dos
  oferecidos é remapeado para os oferecidos; cego de leitura, ele trava no atual.
- **Arma “errada” no sprite:** ver `random_apply_weapon` acima — atributos/HUD
  mudam na hora; o modelo troca ao equipar no ferreiro/pickup (o bot prioriza).
- **Antivírus pode chiar** de um `dinput8.dll` proxy — compare o hash:
  `sha256sum out/dinput8.dll` (build reproduzível com `./build.sh`).
- **Online:** não use em lobby de rede — bots são portas *locais*; não há suporte.

## Build e testes

```bash
./build.sh                                   # -> out/dinput8.dll (i686, mingw-w64)
g++ -std=c++17 -I src tests/loadouttest.cpp -o /tmp/loadouttest && /tmp/loadouttest
g++ -std=c++17 -I src tests/bobtest.cpp -o /tmp/bobtest && /tmp/bobtest
g++ -std=c++17 -I src tests/mobtest.cpp -o /tmp/mobtest && /tmp/mobtest
```

Os testes de host cobrem a lógica pura do sorteio (pontos por nível, teto de
stats, arma × nível, exclusões, pets, determinismo), a escala de nível do P1 e
seus derivados, a IA do Back Off Barbarian (fuga, pocket, poção, fadiga, skill)
e o planejador do Mob Mode. O smoke test em jogo (Proton)
confirmou: carga do proxy, hooks XInput/D3D9, menu ImGui, geração do INI com
`[randomizer]` e a linha `randomizer: ligado …` no log.

## Estrutura

```
src/botloadout.h/.cpp   sorteio (lógica pura testável) + aplicação em memória; nível manual do P1
src/mobmode.h/.cpp      Mob Mode: planejador puro + ressurreição do pool e_human da sala
src/bobai.h             núcleo puro da IA do Back Off Barbarian (host-testável)
src/weapons_names.h     nomes das armas 1..86 (picker do P1; beta/console marcados)
src/pets_table.h        nomes dos animal orbs (tipos 1..31)
src/gamestate.*         leitura (e escrita pontual) do mundo ActionScript
src/botai.cpp           IA dos bots (preferência pela arma/pet sorteados)
src/bots.cpp            lobby/mapas/arena (sorteia ao entrar no lobby)
src/menu.cpp            menu F7 (bots + seção Randomizer)
src/xinput_virtual.*    controles virtuais Xbox 360 (P2/P3/P4)
install-linux.sh        instala (com backup) achando o jogo pela Steam
src/win_installer.cpp   instalador Windows (.exe, DLL embutida; GUI + CLI --install/--uninstall/--detect)
packaging/              LEIA-ME.txt + instalar.bat/desinstalar.bat dos pacotes de release
tools/make-release.sh   monta dist/ (installer.exe + windows.zip + linux.tar.gz + SHA256SUMS)
tools/analyze_exe.py    análise de strings do castle.exe (multiplayer/input)
docs/ANALISE_MULTIPLAYER.md   engenharia reversa resumida do multiplayer
```

## Créditos e licença

Base: **Castle Bots** de MrRobotoDomoArigato (MIT) — IA completa dos bots,
proxy `dinput8.dll`, menu ImGui/MinHook e o estudo do binário em
`docs/DESIGN-upstream-CastleBots.md` (ver `LICENSE-upstream-MIT.txt`).
Este randomizer (sorteio de personagem/arma/pet/nível, integração ao menu/INI/IA,
scripts e docs em português) é distribuído sob a mesma licença MIT.
Castle Crashers é marca da The Behemoth; projeto de fã, sem afiliação.
