#pragma once
// Castle Bots v0.8 - Mob Mode: logica pura do planejador de spawn extra.
// Sem windows.h de proposito: compila no host (tests/mobtest.cpp) e no mingw (DLL).
//
// Como funciona (camada ligada ao jogo em mobmode.cpp):
//  Os inimigos humanoides usam um pool de clips e_human1..e_humanN criado pela
//  fase (f_CreateEnemies em MAIN.swf). Ao morrer, o clip fica inativo mas
//  conserva todos os campos do spawn (fp_* de IA, arma, resists, e_type...).
//  O Mob Mode ressuscita esses mortos recentes na borda da tela e os reinsere
//  num slot livre game["e"+i] (o mesmo que f_InsertEnemy faz), ate' manter
//  `extraTarget` extras vivos ao mesmo tempo. Nada e' criado do zero: o pool
//  e' o da propria fase, entao nao consome slots que a fase ainda vai usar
//  para spawns roteirizados (inimigos nunca spawnados nao sao tocados).
#include <stdint.h>

namespace castlebots {

struct MobModeConfig {
    bool enabled = false;        // modo ligado (menu F7 ou mob_mode_enabled no INI)
    int  extraTarget = 4;        // extras vivos ao mesmo tempo (0..16)
    int  spawnIntervalMs = 1200; // intervalo minimo entre ressurreicoes
    int  maxAliveCap = 24;       // teto de inimigos vivos simultaneos (seguranca)
};

// Teto de HP do pool elegivel: acima disso era boss (barbarao chefe etc.), nao
// vale a pena clonar como mob comum.
inline const int kMobMaxPoolHealth = 300;

struct MobPlannerInput {
    bool inLevel = false;
    bool bossFight = false;
    bool bob = false;            // Back Off Barbarian tem snapshot proprio
    bool vsFight = false;        // arena/princesa: nada de mobs extras
    bool playerAlive = false;
    bool playerInDoorway = false; // jogador sobre portal (ground 400): trocando de sala
    int  aliveOnScreen = 0;       // inimigos naturais na tela (so spawna com acao rolando)
    int  aliveTotal = 0;
    int  trackedAlive = 0;        // extras do mod vivos agora
    int  deadAvailable = 0;       // mortos do pool elegiveis (spawnedBefore)
};

inline bool MobShouldSpawn(const MobModeConfig& cfg, const MobPlannerInput& in) {
    return cfg.enabled && cfg.extraTarget > 0 && in.inLevel && !in.bossFight && !in.bob &&
           !in.vsFight && in.playerAlive && !in.playerInDoorway && in.aliveOnScreen > 0 &&
           in.trackedAlive < cfg.extraTarget && in.deadAvailable > 0 &&
           in.aliveTotal < cfg.maxAliveCap;
}

// Ponto de entrada: logo fora da tela, do lado `side` do jogador, numa faixa de
// profundidade (lane) ciclica em volta da profundidade dele.
inline void MobSpawnPoint(float playerX, float playerY, float screenW, int side, int laneIdx,
                          float& outX, float& outY) {
    static const float kLanes[5] = { -45.f, -18.f, 0.f, 18.f, 45.f };
    outX = playerX + (side >= 0 ? 1.f : -1.f) * (screenW * 0.5f + 90.f);
    int li = laneIdx % 5; if (li < 0) li += 5;
    outY = playerY + kLanes[li];
}

} // namespace castlebots

#ifdef _WIN32
namespace castlebots {
struct GameSnapshot;
// Chamado uma vez por frame (BotsTick, mesma thread do jogo que le/escreve o AS).
void MobModeTick(const GameSnapshot& gs, unsigned long long now);
} // namespace castlebots
#endif
