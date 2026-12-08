// Teste host (Linux, g++ nativo) da logica pura do Randomizer: botloadout.h + tabelas.
// Compilar: g++ -std=c++17 -I../src loadouttest.cpp -o loadouttest && ./loadouttest
#include <stdio.h>
#include <string.h>
#include "botloadout.h"
#include "weapons_names.h" // v0.9

using namespace castlebots;

static int g_fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++g_fails; printf("FALHOU linha %d: ", __LINE__); printf(__VA_ARGS__); putchar('\n'); } } while (0)

int main() {
    // Pontos de atributo por nivel (regras do jogo)
    CHECK(LoadoutStatPointsForLevel(1) == 0, "nv1 deveria ter 0 pontos");
    CHECK(LoadoutStatPointsForLevel(2) == 2, "nv2 deveria ter 2 pontos");
    CHECK(LoadoutStatPointsForLevel(20) == 38, "nv20 deveria ter 38 pontos, tem %d", LoadoutStatPointsForLevel(20));
    CHECK(LoadoutStatPointsForLevel(78) == 96, "nv78 deveria ter 96 pontos, tem %d", LoadoutStatPointsForLevel(78));
    CHECK(LoadoutStatPointsForLevel(99) == 96, "nv99 deveria ter 96 pontos, tem %d", LoadoutStatPointsForLevel(99));
    // HP: 69 + 3*nv + 28*DEF ; nv1/DEF1 = 100 (comeco do jogo)
    CHECK(LoadoutMaxHp(1, 1) == 100, "HP nv1 DEF1 deveria ser 100, e' %d", LoadoutMaxHp(1, 1));

    uint64_t rng = 0x12345678abcdefULL;

    // Stats: soma = 4 + pontos, cada um em 1..25, em varios niveis/personalidades
    const int levels[] = { 1, 5, 13, 20, 37, 78, 99 };
    for (int li = 0; li < 7; ++li) {
        for (int t = 0; t < 200; ++t) {
            int st[4];
            int lv = levels[li];
            LoadoutRollStats(rng, lv, st);
            int sum = st[0] + st[1] + st[2] + st[3];
            int want = 4 + LoadoutStatPointsForLevel(lv);
            if (lv >= 78) want = 100; // tudo no teto 25
            CHECK(sum == want, "nv%d stats somam %d, esperado %d", lv, sum, want);
            for (int i = 0; i < 4; ++i)
                CHECK(st[i] >= 1 && st[i] <= 25, "nv%d stat[%d]=%d fora de 1..25", lv, i, st[i]);
        }
    }

    // Nivel sorteado dentro da faixa (e faixa invertida se corrige)
    for (int t = 0; t < 500; ++t) {
        int lv = LoadoutRollLevel(rng, 90, 10);
        CHECK(lv >= 10 && lv <= 90, "nivel %d fora de 10..90", lv);
    }

    // Arma: nunca exige nivel maior que o sorteado; exclusao e' respeitada quando possivel
    int seenWeapons[87] = {};
    for (int t = 0; t < 3000; ++t) {
        int lv = LoadoutRollLevel(rng, 5, 50);
        bool excl[87] = {};
        int w = LoadoutRollWeapon(rng, lv, excl);
        CHECK(w >= 2 && w <= 86, "arma %d invalida", w);
        CHECK(WeaponLevelReq(w) <= lv, "arma #%d exige nv%d > nv sorteado %d", w, WeaponLevelReq(w), lv);
        if (w >= 0 && w <= 86) seenWeapons[w]++;
    }
    int distinct = 0; for (int i = 2; i <= 86; ++i) if (seenWeapons[i]) ++distinct;
    CHECK(distinct >= 40, "so %d armas distintas em 3000 sorteios (esperado 40+)", distinct);

    bool exclAll[87] = {};
    for (int i = 0; i < 87; ++i) exclAll[i] = (i != 30);
    int w30 = LoadoutRollWeapon(rng, 50, exclAll);
    CHECK(w30 == 30, "exclusao total menos #30 deveria dar #30, deu #%d", w30);

    // Pet: 0 (nenhum) aparece as vezes; resto em 1..31; nome sempre nao-vazio
    int seenPets[32] = {};
    for (int t = 0; t < 3000; ++t) {
        int p = LoadoutRollPet(rng, nullptr);
        CHECK(p >= 0 && p <= 31, "pet %d invalido", p);
        if (p >= 0 && p < 32) seenPets[p]++;
        CHECK(PetNameForType(p) && PetNameForType(p)[0], "pet %d sem nome", p);
    }
    CHECK(seenPets[0] > 100 && seenPets[0] < 800, "pet nenhum em %d/3000 (esperado ~12%%)", seenPets[0]);

    // Loadout completo: coerencia arma x nivel, personagem so entre oferecidos, stats somam
    RandomizerConfig cfg;
    cfg.levelMin = 10; cfg.levelMax = 30;
    int offered[] = { 0, 1, 2, 3, 5, 7 };
    for (int t = 0; t < 1000; ++t) {
        bool eW[87] = {}; bool eP[32] = {};
        int eC[] = { 1 };
        BotLoadout lo = RollLoadout(cfg, rng, offered, 6, eW, eP, eC, 1, nullptr);
        CHECK(lo.rolled, "loadout nao marcado como sorteado");
        CHECK(lo.level >= 10 && lo.level <= 30, "nivel %d fora da faixa", lo.level);
        CHECK(WeaponLevelReq(lo.weapon) <= lo.level, "arma #%d (nv%d) com bot nv%d", lo.weapon, WeaponLevelReq(lo.weapon), lo.level);
        CHECK(lo.character != 1, "personagem excluido (1) foi sorteado");
        bool okc = false; for (int i = 0; i < 6; ++i) if (offered[i] == lo.character) okc = true;
        CHECK(okc, "personagem %d nao estava entre os oferecidos", lo.character);
        int sum = lo.strength + lo.defense + lo.magic + lo.agility;
        CHECK(sum == 4 + LoadoutStatPointsForLevel(lo.level), "stats somam %d no nv%d", sum, lo.level);
        CHECK(lo.pet >= 0 && lo.pet <= 31, "pet %d invalido", lo.pet);
    }

    // Aspecto desligado e' mantido de `keep`
    RandomizerConfig cfg2 = cfg;
    cfg2.randomWeapon = false; cfg2.randomPet = false; cfg2.randomLevel = false;
    BotLoadout keep; keep.weapon = 42; keep.pet = 7; keep.level = 33;
    keep.strength = 9; keep.defense = 8; keep.magic = 7; keep.agility = 6; keep.rolled = true;
    BotLoadout lo2 = RollLoadout(cfg2, rng, offered, 6, nullptr, nullptr, nullptr, 0, &keep);
    CHECK(lo2.weapon == 42 && lo2.pet == 7 && lo2.level == 33 && lo2.strength == 9,
          "keep nao preservado (arma %d pet %d nv %d for %d)", lo2.weapon, lo2.pet, lo2.level, lo2.strength);

    // v0.8 Nivel manual P1: ScaleStatsForLevel preserva a proporcao e a soma do nivel
    {
        const int cur[4] = { 10, 5, 1, 1 };
        int out[4];
        ScaleStatsForLevel(cur, 20, out);   // 38 pontos, pesos 10/5/1/1
        CHECK(out[0] == 24 && out[1] == 12 && out[2] == 3 && out[3] == 3,
              "nv20 proporcional 10/5/1/1 deveria dar 24/12/3/3, deu %d/%d/%d/%d", out[0], out[1], out[2], out[3]);
        const int lvls[] = { 1, 2, 20, 50, 78, 99 };
        for (int li = 0; li < 6; ++li) {
            ScaleStatsForLevel(cur, lvls[li], out);
            int sum = out[0] + out[1] + out[2] + out[3];
            int want = 4 + LoadoutStatPointsForLevel(lvls[li]);
            if (lvls[li] >= 78) want = 100;
            CHECK(sum == want, "escala nv%d soma %d, esperado %d", lvls[li], sum, want);
            for (int i = 0; i < 4; ++i) CHECK(out[i] >= 1 && out[i] <= 25, "escala nv%d stat fora de 1..25", lvls[li]);
        }
        const int zero[4] = { 0, 0, 0, 0 };
        const int maxed[4] = { 25, 25, 25, 25 };
        ScaleStatsForLevel(zero, 10, out);
        CHECK(out[0] + out[1] + out[2] + out[3] == 22, "nv10 sem stats soma deveria ser 22");
        ScaleStatsForLevel(maxed, 1, out);
        CHECK(out[0] == 1 && out[1] == 1 && out[2] == 1 && out[3] == 1, "nv1 tudo em 1");
        ScaleStatsForLevel(maxed, 99, out);
        CHECK(out[0] == 25 && out[1] == 25 && out[2] == 25 && out[3] == 25, "nv99 tudo no teto");
    }
    // v0.8 derivados (f_UpdatePlayerAttributes): formulas do jogo
    {
        CHECK(LoadoutMagicMax(1) == 40 && LoadoutMagicMax(25) == 160, "magic_max 35+5*MAG");
        PlayerDerived d = PlayerDerivedFor(50, 20, 10, 10, 10, 5, 0, 3);
        CHECK(d.magicMax == 85, "magicMax nv50 MAG10+0 = 85, deu %d", d.magicMax);
        CHECK(d.magicPow == 25, "magicPow = 0.1*50+2*10 = 25, deu %d", d.magicPow);
        CHECK(d.punchLow == 33, "punchLow = 3+5+25 = 33, deu %d", d.punchLow);
        CHECK(d.punchMed == 38, "punchMed = 5+5+28.75 = 38, deu %d", d.punchMed);
        CHECK(d.arrowPow == 15, "arrowPow = 2+13 = 15, deu %d", d.arrowPow);
        CHECK(d.arrowSpeedX > 35.9f && d.arrowSpeedX < 36.0f, "arrowSpeedX = 21+1.15*13, deu %f", d.arrowSpeedX);
        CHECK(d.speedX > 5.79f && d.speedX < 5.81f, "speedX = 13/10+4.5, deu %f", d.speedX);
        PlayerDerived capped = PlayerDerivedFor(78, 25, 25, 25, 25, 10, 10, 10);
        CHECK(capped.speedX > 6.99f && capped.speedX < 7.01f, "speedX trava em AGI 25, deu %f", capped.speedX);
        CHECK(capped.arrowPow == 37, "arrowPow sem trava = 2+35, deu %d", capped.arrowPow);
    }

    // v0.9 Trava de nivel: curvas de XP do spawn + deteccao de divergencia
    {
        int mod, next;
        ExpForLevel(1, mod, next);  CHECK(mod == 190 && next == 190, "XP nv1: mod %d next %d", mod, next);
        ExpForLevel(2, mod, next);  CHECK(mod == 210 && next == 400, "XP nv2: mod %d next %d", mod, next);
        ExpForLevel(20, mod, next); CHECK(mod == 570 && next == 7600, "XP nv20: mod %d next %d", mod, next);
        ExpForLevel(99, mod, next); CHECK(mod == 2150 && next == 115830, "XP nv99: mod %d next %d", mod, next);

        LevelLockState s;
        s.captured = true; s.level = 30; s.strength = 20; s.defense = 10; s.magic = 5; s.agility = 5;
        s.exp = 1000; s.expNext = 9000; s.expMod = 770; s.xpgained = 0;
        CHECK(!LevelLockDiffers(s, 30, 1000, 9000, 770, 0, 20, 10, 5, 5), "congelado igual nao diverge");
        CHECK(LevelLockDiffers(s, 31, 1005, 9770, 790, 2, 20, 10, 5, 5), "upou (nivel+exp) diverge");
        CHECK(LevelLockDiffers(s, 30, 1050, 9000, 770, 0, 20, 10, 5, 5), "so o exp somado ja diverge");
        LevelLockState empty;
        CHECK(!LevelLockDiffers(empty, 31, 0, 0, 0, 9, 1, 1, 1, 1), "nao capturado nunca diverge");
    }
    // v0.9 Armas: ciclo do picker, faixa de unlock e nomes/tabelas coerentes
    {
        CHECK(P1WeaponCycle(0, +1) == 1 && P1WeaponCycle(86, +1) == 0, "ciclo sobe e volta p/ vanilla");
        CHECK(P1WeaponCycle(0, -1) == 86 && P1WeaponCycle(5, -1) == 4, "ciclo desce");
        CHECK(WeaponUnlockIndexIncluded(50, false) && !WeaponUnlockIndexIncluded(49, false), "item_unlocks so' a partir de 50");
        CHECK(WeaponUnlockIndexIncluded(0, true) && WeaponUnlockIndexIncluded(200, true), "expansion inteiro");
        CHECK(!strcmp(WeaponNameForId(24), "Rubber-Handle Sword"), "id24 = console");
        CHECK(!strcmp(WeaponNameForId(81), "2x4"), "id81 = console");
        CHECK(!strcmp(WeaponNameForId(1), "Statless Skinny Sword"), "id1 = beta");
        CHECK(!strcmp(WeaponSpecialTag(1), "beta") && !strcmp(WeaponSpecialTag(24), "console") &&
              !strcmp(WeaponSpecialTag(81), "console") && WeaponSpecialTag(7)[0] == 0, "-tags especiais");
        for (int id = 1; id <= 86; ++id) {
            CHECK(WeaponNameForId(id)[0] != 0, "arma #%d sem nome", id);
            const WeaponRow& r = kWeaponRows[id];
            CHECK(WeaponLevelReq(id) >= 1 && WeaponLevelReq(id) <= 35, "arma #%d nivel impossivel", id);
            CHECK(r.crit == 0 || r.crit == 20 || r.crit == 25 || r.crit == 33 || r.crit == 50 || r.crit == 100,
                  "arma #%d crit invalido %d", id, r.crit);
            CHECK(r.mchance == 0 || r.mchance == 25 || r.mchance == 33 || r.mchance == 50 || r.mchance == 100,
                  "arma #%d magia chance invalida %d", id, r.mchance);
        }
        // beta #1 existe na tabela com tudo zero (graca do jogo: nao ganha nada)
        CHECK(WeaponLevelReq(1) == 1 && WeaponNet(1) == 0, "id1 statless");
    }

    // Determinismo: mesma semente -> mesma sequencia
    uint64_t a = 42, b = 42;
    for (int t = 0; t < 50; ++t)
        CHECK(LoadoutRandNext(a) == LoadoutRandNext(b), "RNG nao deterministico");

    if (g_fails) { printf("%d verificacoes FALHARAM\n", g_fails); return 1; }
    printf("loadouttest: todas as verificacoes passaram\n");
    return 0;
}
