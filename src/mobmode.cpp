// Castle Bots v0.8 - Mob Mode (camada ligada ao jogo; logica pura em mobmode.h).
//
// Ressuscita inimigos humanoides ja' mortos do pool e_humanN da sala: o clip
// conserva fp_* de IA/arma/resists do spawn original (f_EnemyDie so' desliga
// active/alive, limpa o slot e<N> e para no frame "blank"). Aqui religamos:
//   x/y na borda da tela, health cheio, alive/active, timers zerados, slot
//   game["e"+n] (f_InsertEnemy) e e_pt - tudo escrita de campo AS via gamestate.
// Limites honestos da v1 (sem chamar AS nativo):
//  * _x/_y e gotoAndStop("stand") sao propriedades/metodos builtin da VM; a
//    sincronia _x=x acontece no proximo tick de walk do proprio inimigo, mas o
//    frame "blank" pode deixar o sprite invisivel ate' o primeiro gotoAndStop
//    dele. O probe [v2-probe] no log existe para a v2 chamar f_Spawn* de verdade.
//  * shadow_pt do morto fica undefined (sombra some; gameplay usa x/y).
//  * Ao morrer de novo, f_EnemyDie soma _root.kills outra vez; compensamos
//    decrementando kills para nao abrir o kills_goal da sala fora de hora.
#include <windows.h>
#include <string.h>
#include "mobmode.h"
#include "botconfig.h"
#include "gamestate.h"
#include "log.h"

namespace castlebots {

static DWORD g_tracked[32];          // ptrs dos extras ressuscitados nesta sala
static int   g_trackedN = 0;
static ULONGLONG g_lastSpawnAt = 0;
static int   g_entrySeq = -1000000;
static int   g_spawnCount = 0;
static DWORD g_noSlotEntry = 0xFFFFFFFFu;

static bool InTracked(DWORD ptr) {
    for (int i = 0; i < g_trackedN; ++i) if (g_tracked[i] == ptr) return true;
    return false;
}

void MobModeTick(const GameSnapshot& gs, unsigned long long now) {
    const MobModeConfig& cfg = g_BotConfig.mobMode;
    if (!cfg.enabled) { g_trackedN = 0; g_entrySeq = -1000000; return; }
    if (!gs.inLevel || gs.bob) { g_trackedN = 0; return; }
    if (gs.tick && (DWORD)now - gs.tick > 2000) return;   // snapshot velho

    if (gs.entrySeq != g_entrySeq) {   // sala nova: extras da anterior nao existem mais
        g_entrySeq = gs.entrySeq;
        g_trackedN = 0;
        g_lastSpawnAt = 0;
    }

    // --- casa: quem continua vivo? quem morreu de novo (compensa kills)?
    int killsNow = gs.rootKills;
    int aliveExtras = 0;
    for (int i = 0; i < g_trackedN;) {
        DWORD ptr = g_tracked[i];
        bool alive = false, dead = false;
        for (int k = 0; k < gs.enemyCount; ++k) if (gs.enemies[k].ptr == ptr) { alive = true; break; }
        if (!alive) for (int k = 0; k < gs.deadEnemyCount; ++k) if (gs.deadEnemies[k].ptr == ptr) { dead = true; break; }
        if (alive) { ++aliveExtras; ++i; continue; }
        if (dead && gs.rootPtr && killsNow > 0) {
            --killsNow;   // desfaz o kills++ do f_EnemyDie deste extra
            GameStateWriteFieldNum(gs.rootPtr, "kills", killsNow);
            Log("mobmode: extra morreu de novo; kills compensado para %d", killsNow);
        }
        g_tracked[i] = g_tracked[--g_trackedN];   // troca com o ultimo e reavalia
    }

    // --- jogador referencia (spawna perto dele)
    const GsPlayer* ref = nullptr;
    for (int i = 0; i < 4 && !ref; ++i)
        if (gs.players[i].present && gs.players[i].alive && gs.players[i].num == 1) ref = &gs.players[i];
    for (int i = 0; i < 4 && !ref; ++i)
        if (gs.players[i].present && gs.players[i].alive) ref = &gs.players[i];

    int deadAvailable = 0, candIdx = -1;
    for (int k = 0; k < gs.deadEnemyCount; ++k) {
        const GsDeadEnemy& D = gs.deadEnemies[k];
        if (!D.spawnedBefore || D.healthMax <= 0 || D.healthMax > kMobMaxPoolHealth) continue;
        if (InTracked(D.ptr)) continue;
        ++deadAvailable;
        if (candIdx < 0) candIdx = k;
    }

    MobPlannerInput pian;
    pian.inLevel = gs.inLevel;
    pian.bossFight = gs.bossFight;
    pian.bob = gs.bob;
    pian.vsFight = gs.vsFight;
    pian.playerAlive = ref != nullptr;
    pian.playerInDoorway = ref && ref->ground == 400;
    pian.aliveOnScreen = gs.enemiesOnScreen;
    pian.aliveTotal = gs.enemyCount;
    pian.trackedAlive = aliveExtras;
    pian.deadAvailable = deadAvailable;
    if (!MobShouldSpawn(cfg, pian)) return;
    if (g_lastSpawnAt && now - g_lastSpawnAt < (ULONGLONG)cfg.spawnIntervalMs) return;
    if (candIdx < 0 || !ref || !gs.gamePtr) return;

    const GsDeadEnemy& D = gs.deadEnemies[candIdx];
    int slot = GameStateInsertEnemySlot(gs.gamePtr, D.ptr, gs.totalEnemies > 0 ? gs.totalEnemies : 200);
    if (slot < 0) {
        if (g_noSlotEntry != (DWORD)gs.entrySeq) {
            g_noSlotEntry = (DWORD)gs.entrySeq;
            Log("mobmode: sem slot e<N> livre nesta sala (total_enemies %d); extras pausados", gs.totalEnemies);
        }
        g_lastSpawnAt = now;
        return;
    }

    float sx, sy;
    int side = (g_spawnCount % 2 == 0) ? (ref->facing >= 0 ? 1 : -1) : (ref->facing >= 0 ? -1 : 1);
    MobSpawnPoint(ref->x, ref->y, gs.screenW, side, g_spawnCount, sx, sy);
    ++g_spawnCount;

    int tried = 0, written = 0;
    auto W = [&](const char* name, double v) {
        ++tried;
        if (GameStateWriteFieldNum(D.ptr, name, v)) ++written;
    };
    W("x", sx); W("y", sy);
    W("body_y", 0);
    W("health", (int)D.healthMax);
    W("alive", 1); W("active", 1);
    W("punching", 0); W("blocking", 0); W("jumping", 0); W("nohit", 0);
    W("stun_timer", 0); W("shot_timer", 0);
    W("poison_timer", 0); W("fire_timer", 0);
    W("e_pt", slot);

    g_lastSpawnAt = now;
    if (g_trackedN < (int)(sizeof(g_tracked) / sizeof(g_tracked[0]))) g_tracked[g_trackedN++] = D.ptr;
    Log("mobmode: ressuscitou e_human%d (tipo %d, HP %d) em (%.0f,%.0f) slot e%d extras %d/%d: %d/%d campos",
        D.poolIndex, D.eType, (int)D.healthMax, sx, sy, slot, aliveExtras + 1, cfg.extraTarget, written, tried);
}

} // namespace castlebots
