# Análise do Castle Crashers — multiplayer, input e onde os bots entram

> Análise feita sobre a cópia local do jogo (Steam, app `204360`, build Windows x86
> rodada via Proton/GE-Proton), com `tools/analyze_exe.py` (strings do `castle.exe`),
> leitura dos `.pak`, e o estudo técnico público do projeto upstream em que este mod
> se baseia (Castle Bots, MIT — ver `docs/DESIGN-upstream-CastleBots.md`).

## 1. O que está no disco

```
CastleCrashers/
  castle.exe        PE32 (Windows, i386) — engine nativa, ~3,1 MB
  steam_api.dll     Steamworks
  steam_input_manifest.vdf
  data/
    game/*.pak      96 arquivos: MAIN, LOBBY, PLAYER, MENU... (um ZIP com 1 entrada)
    levels/*.pak    62 fases (LEVEL1...LEVEL61)
    bsps/*.pak      colisão BSP (não são SWF)
    fonts/, music/, sounds/, shaders/
```

Cada `.pak` de `game/`/`levels/` é um ZIP contendo **um único arquivo `.COK6.NREC`**
(entry com nome invertido, ex.: `PLAYER.COK6.NREC`), criptografado com Blowfish-ECB
(chave derivada de nome+tamanho; a comunidade decifra com a ferramenta de
`ethteck/castlecrashers`). Decifrado, é um **SWF (Flash)** com a lógica do jogo em
ActionScript (AS1/2): toda a gameplay (dano, IA dos inimigos, pets, armas, lojas,
seleção de personagem) roda na VM Flash da própria Behemoth dentro do executável.

## 2. Arquitetura de multiplayer (nativo)

O `castle.exe` expõe, nas strings/RTTI, uma camada de plataforma própria
(`Platform*`, herdada do porte para consoles) sobre a Steam:

- **Sessão/lobby**: `PlatformBNet`, `PlatformBNetSession`, `PlatformBNetP2P`,
  `PlatformNetMgr` — callbacks Steam de lobby (`LobbyCreated`, `LobbyEnter`,
  `LobbyChatMsg/Update`, `LobbyDataUpdate`, `GameLobbyJoinRequested`) e P2P
  (`P2PSessionRequest`, `P2PSessionConnectFail`), sobre `SteamNetworking006` /
  `SteamNetworkingMessages` / `SteamNetworkingSockets` + `SteamMatchMaking009`.
- **Estados da sessão** (`BNET_STATE_*`): `IDLE → SESSION_REGISTERING →
  SESSION_HOSTING/**JOINING**/SEARCHING → GAME_LOBBY → GAME_PLAY → SESSION_ENDING…`
- **4 portas de jogador (P1–P4)**, cada uma com três variáveis globais de script:

  | Global | Papel |
  |---|---|
  | `g_nPort{1..4}CharId` | personagem escolhido naquela porta |
  | `g_nPort{1..4}State` | estado da porta (livre/juntou/travou…) |
  | `g_nPort{1..4}NetworkMode` | local vs. porta remota de rede |
  | `g_nPlayer{1..4}Port` | mapa jogador (1–4) → porta física |

- **Flags de tela**: `g_bInLobby` (seleção de personagem), `g_bMap`, `g_bMenu`,
  `g_bLoading`, `g_bExitGame`.
- **Nativos expostos ao ActionScript** (nomes registrados na VM):
  `GetPlayerPort`, `GetPlayerCharacterType`, `GetPlayerCharacterSelected`,
  `SetLocalPlayerCharacterType`, `GetCharacterLevelForPlayer`,
  `IsCharacterUnlockedForPlayer`, `IsPlayerJoinComplete`, `GetPlayerPing`,
  `IsLocalPlayerInSession`, `SetLocalPlayerReady`, `GetLocalPortJoinState`…

Ou seja: **online, cada máquina sincroniza a sua porta** (personagem, estado e
inputs) com as portas remotas do host. Um "porta local" é, para o jogo, um jogador
que entrou por um dispositivo local — é exatamente essa a fresta por onde os bots
entram (seção 4), e também por que eles são **locais**: não há suporte/teste para
ses­sões online (o projeto upstream declara isso explicitamente; forçar em lobby
online risco desync, pois os outros clientes não esperam portas locais extras).

## 3. Pipeline de input (a peça-chave)

```
InputManager ── 4 × PlatformInputPad (pad i == porta i+1)
                 │  pad 3 (porta 4) ainda soma o teclado
                 ▼ driver (o primeiro livre, na ordem):
        1. Steam Input (SteamInput006)
        2. XInput 0..3 válido → PlatformInputPadDriverXInput   ← o mod entra aqui
        3. DirectInput (via WMI "IG_")
        4. HID puro
FlashPad converte os bits (A/X/Y/B, LT/RT, stick) nos Key.isDown do ActionScript.
```

O jogo carrega `xinput1_4.dll` (senão `1_3`) e faz polling de `XInputGetState`
para achar controles novos. **Um dispositivo que responde `XInputGetState` como um
controle Xbox 360 é reivindicado pela próxima porta livre** — indistinguível de um
controle real. É muito mais simples e robusto do que fingir DirectInput/HID/Steam
Input, e é o mecanismo que este mod usa: cada bot ligado (P2/P3/P4) "pluga" um
controle virtual (`dinput8.dll` é só o veículo de injeção; os ganchos reais são em
XInput + D3D9 `EndScene` para o menu/IA).

Consequência prática: o bot navega nos menus **como um jogador humano** — na
seleção de personagem ele aperta A para entrar, sobe/desperce ("up = +1" no lobby)
até o retrato do personagem desejado e confirma com A após o humano travar. Nada
de teleporte de personagem por memória.

## 4. Estado do jogo para a IA

A gameplay em ActionScript expõe objetos legíveis na thread do jogo
(`_root.loader.game.game["p1".."p4"]` jogadores, `e1..eN` inimigos, pickups,
`_root.pickupArrayOb`, `loader.selectscreen["portrait"+n]` no lobby etc.) com
campos como `alive, x, y, body_y, health/max, level, strength, weapon,
weapon_strength/defense/magic/agility, p_type, port, pet` (objeto) e
`hud_pt.animal_unlocks[1..31]`. O mod lê esse mundo por introspecção da VM
(tabelas de propriedades/células `{obj, type, payload}`, nomes internados da VM)
por RTTI/AOB — **sem endereços fixos** (o exe roda com ASLR sob o stub da Steam).

É dessa leitura que a IA dos bots (herdada do upstream) decide: seguir o P1,
atacar (melee/pulo/magia/arco), reviver (Y), usar poções/bombas/sanduíche, roubar
a porta de sanduíche beefy, pegar armas melhores, furar a fila do ferreiro, etc.

## 5. Save (`cc_save.dat`) — e por que o randomizer NÃO mexe nele

`Steam/userdata/<id>/204360/remote/cc_save.dat` guarda, **por personagem**
(estrutura pública documentada em A1rPun/castle-crashers-resource):

```
bool desbloqueado(0x80) | byte nível | int32 XP | byte arma | byte pet |
byte FOR | byte DEF | byte MAG | byte AGI | 3× progresso de fases |
poções/bombas/sanduíches | coletáveis | int32 ouro | modo insano… (+ padding)
```

Antes dos personagens há os vetores de desbloqueio de **pets, itens e armas**.
O arquivo é ofuscado/chaveado pelo SteamID do usuário.

O randomizer deste mod **não altera esse arquivo**: o pedido era bots com ar
aleatório *na sessão de jogo*, não corromper (nem "re-quantizar") o progresso.
Em vez disso:

| Aspecto | Como o sorteio é aplicado |
|---|---|
| **Personagem** | sorteado entre os **oferecidos/desbloqueados** no lobby; o bot anda até o retrato e trava (navegação real, via controle virtual) |
| **Arma** | preferida no ferreiro (parede de armas) e em pickups idênticos no mapa; e, opcional, campos `weapon`/`weapon_*` escritos em memória ao nascer na fase |
| **Pet** | orb daquele tipo vira a meta quando aparece na sala (respeitando os unlocks do bot — orb travado deixa o bot bravo no jogo); se o tipo não está na sala, vale a regra normal |
| **Nível/stats** | campos `level/strength/defense/magic/agility` escritos em memória ao entrar na sala, com HP máximo pela fórmula do jogo; save intacto |

Limitações honestas disso (ver também o README):

- O sprite da arma em campo vem do spawn — a escrita em memória troca
  **atributos/HUD**; a troca visual completa acontece equipando de verdade
  (ferreiro/pickup), caminho que o bot também prioriza para a arma sorteada.
- Pet não pode ser "spawnado": órbs só existem onde a fase os coloca (Chicken/Mr.
  Buddy são de dig spot, Cardinal de boss etc.). O sorteio define *qual* orb o bot
  procura; fases sem esse orb = bot sem pet naquela fase (como um humano).
- `magic_max` e o XP não são ressorteados; ao voltar ao mapa, o próximo spawn
  relê o save — e o randomizer reaplica o sorteio na nova fase/sala.

## 6. Regras do sorteio (coerência com o jogo)

- **Nível**: uniforme na faixa configurada (menu F7 ou INI, padrão 5–50).
- **Stats**: como no jogo — base 1 em cada atributo; +2 pontos/nível (2–20),
  +1/nível (21–78); teto base 25/atributo (96 pontos, nível 78 maximiza a base).
  A distribuição tem "personalidade" sorteada: equilibrado, bruto (FOR), tanque
  (DEF), mago (MAG), arqueiro (AGI) ou selvagem (pesos aleatórios), com jitter.
- **Arma**: ids 2–86 da tabela `f_WeaponStats` do próprio jogo, filtradas pelo
  **nível mínimo da arma ≤ nível sorteado** (regra de equipar do jogo); 60%
  uniforme, 40% ponderado por poder/crítico. Sem repetição entre bots (opcional).
- **Pet**: tipos 1–31 (`animal_unlocks[1..31]`), ~12% "nenhum".
- **Personagem**: só índices **oferecidos no lobby** (desbloqueados para aquela
  conta, incluindo DLC/custom da oficina quando presentes). Sem repetição entre
  bots (opcional).
- **Quando sortear**: a cada entrada na seleção de personagem (padrão), botões no
  menu F7 (por bot ou todos), e no INI.

## 7. Como reproduzir esta análise

```bash
python3 tools/analyze_exe.py            # procura o jogo via Steam e classifica as strings
strings -a castle.exe | grep -E "g_nPort|BNET_STATE|SteamNetworking"
# .pak = ZIP com 1 entry .COK6.NREC (Blowfish-ECB) -> SWF/ActionScript:
#   ferramentas públicas: ethteck/castlecrashers (decrypt_asset.py + blowfish)
```

## Referências

- Castle Bots (upstream deste mod, MIT) — `docs/DESIGN-upstream-CastleBots.md`
- ethteck/castlecrashers — descriptografia dos `.pak` (Blowfish)
- A1rPun/castle-crashers-resource — estrutura do save e tabelas
- GLITCHKISS/Castle-Crashers-Recomp — reimplementação de engine (leitura dos SWFs)
