// Teste host (Linux, g++ nativo) do planejador do Mob Mode (src/mobmode.h, logica pura).
// Compilar: g++ -std=c++17 -I../src mobtest.cpp -o /tmp/mobtest && /tmp/mobtest
#include <stdio.h>
#include "mobmode.h"

using namespace castlebots;

static int g_fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++g_fails; printf("FALHOU linha %d: ", __LINE__); printf(__VA_ARGS__); putchar('\n'); } } while (0)

static MobPlannerInput Base() {
    MobPlannerInput in;
    in.inLevel = true;
    in.playerAlive = true;
    in.aliveOnScreen = 2;
    in.aliveTotal = 3;
    in.trackedAlive = 0;
    in.deadAvailable = 5;
    return in;
}

int main() {
    MobModeConfig cfg;
    cfg.enabled = true; cfg.extraTarget = 4;

    CHECK(MobShouldSpawn(cfg, Base()), "cenario base deveria spawnar");

    MobModeConfig off = cfg; off.enabled = false;
    CHECK(!MobShouldSpawn(off, Base()), "modo desligado nao spawna");

    MobModeConfig zero = cfg; zero.extraTarget = 0;
    CHECK(!MobShouldSpawn(zero, Base()), "extraTarget=0 nao spawna");

    { MobPlannerInput in = Base(); in.bossFight = true;  CHECK(!MobShouldSpawn(cfg, in), "boss fight nao spawna"); }
    { MobPlannerInput in = Base(); in.bob = true;        CHECK(!MobShouldSpawn(cfg, in), "Back Off Barbarian nao spawna"); }
    { MobPlannerInput in = Base(); in.vsFight = true;    CHECK(!MobShouldSpawn(cfg, in), "vs/arena nao spawna"); }
    { MobPlannerInput in = Base(); in.playerAlive = false; CHECK(!MobShouldSpawn(cfg, in), "sem jogador vivo nao spawna"); }
    { MobPlannerInput in = Base(); in.playerInDoorway = true; CHECK(!MobShouldSpawn(cfg, in), "sobre portal nao spawna"); }
    { MobPlannerInput in = Base(); in.aliveOnScreen = 0; CHECK(!MobShouldSpawn(cfg, in), "sala vazia nao spawna"); }
    { MobPlannerInput in = Base(); in.deadAvailable = 0; CHECK(!MobShouldSpawn(cfg, in), "sem morto no pool nao spawna"); }
    { MobPlannerInput in = Base(); in.trackedAlive = 4;  CHECK(!MobShouldSpawn(cfg, in), "ja' tem os 4 extras"); }
    { MobPlannerInput in = Base(); in.trackedAlive = 3;  CHECK(MobShouldSpawn(cfg, in), "3 de 4 extras ainda spawna"); }
    { MobPlannerInput in = Base(); in.aliveTotal = cfg.maxAliveCap; CHECK(!MobShouldSpawn(cfg, in), "teto de vivos respeitado"); }

    // Ponto de nascimento: fora da tela, lados alternados, lanes ciclicas
    float x, y;
    MobSpawnPoint(100.f, 200.f, 848.f, +1, 0, x, y);
    CHECK(x > 613.f && x < 615.f && y == 155.f, "direita/lane0 = (614,155), deu (%.1f,%.1f)", x, y);
    MobSpawnPoint(100.f, 200.f, 848.f, -1, 4, x, y);
    CHECK(x > -415.f && x < -413.f && y == 245.f, "esquerda/lane4 = (-414,245), deu (%.1f,%.1f)", x, y);
    MobSpawnPoint(100.f, 200.f, 848.f, +1, 7, x, y);
    CHECK(y == 200.f, "lane 7 cicla para o centro (200), deu %.1f", y);
    MobSpawnPoint(100.f, 200.f, 848.f, +1, -1, x, y);
    CHECK(y == 245.f, "lane -1 cicla para a ultima (245), deu %.1f", y);

    if (g_fails) { printf("mobtest: %d verificacoes FALHARAM\n", g_fails); return 1; }
    printf("mobtest: todas as verificacoes passaram\n");
    return 0;
}
