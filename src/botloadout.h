#pragma once
// Castle Bots Randomizer - logica pura de sorteio de loadout de bot.
// Sem windows.h de proposito: compila no host (testes) e no mingw (DLL).
// Um loadout sorteado reune: personagem (indice do roster do menu), arma (id 2..86,
// filtrada pelo nivel minimo da arma), pet/animal orb (tipo 1..31, 0 = nenhum),
// nivel (1..99) e distribuicao de FOR/DEF/MAG/AGI coerente com o nivel:
//   comeco 1 em cada atributo; +2 pontos por nivel de 2..20; +1 por nivel de 21..78;
//   teto base 25 por atributo (96 pontos no total, nivel 78 maximiza a base).
#include <stdint.h>
#include "weapons_table.h" // kWeaponRows[87] {str,def,mag,agi,crit,mtype,mchance,level}
#include "pets_table.h"

namespace castlebots {

struct BotLoadout {
    int      character = -1;  // indice do roster do menu (GameRosterName); -1 = manter o do slot
    int      weapon    = 0;   // id da arma (2..86; 0/1 = nenhuma/placeholder)
    int      pet       = 0;   // tipo do animal orb (0 = nenhum, 1..31)
    int      level     = 1;
    int      strength = 1, defense = 1, magic = 1, agility = 1; // base (sem arma/pet)
    unsigned rollId    = 0;   // contador do sorteio (diagnostico)
    bool     rolled    = false;
};

struct RandomizerConfig {
    bool onJoin          = true;  // sortear de novo a cada entrada na selecao de personagem
    bool randomCharacter = true;
    bool randomWeapon    = true;
    bool randomPet       = true;
    bool randomLevel     = true;
    bool avoidDuplicates = true;  // bots nao repetem personagem/arma/pet entre si
    bool applyWeaponFields = true; // grava arma+atributos em memoria ao nascer na fase
    bool scaleHpOnLevel    = true; // HP maximo pela formula 69 + 3*nivel + 28*DEFtotal
    int  levelMin = 5;
    int  levelMax = 50;
};

// ---------------------------------------------------------------- RNG (xorshift64*)
inline uint64_t LoadoutRandNext(uint64_t& s) {
    if (!s) s = 0x9E3779B97F4A7C15ull;
    s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
    return s * 0x2545F4914F6CDD1Dull;
}
inline int LoadoutRandInt(uint64_t& s, int lo, int hi) { // inclusivo nos dois lados
    if (hi <= lo) return lo;
    return lo + (int)(LoadoutRandNext(s) % (uint64_t)(hi - lo + 1));
}
inline bool LoadoutRandChance(uint64_t& s, int pct) { // 0..100
    if (pct <= 0) return false;
    if (pct >= 100) return true;
    return LoadoutRandInt(s, 1, 100) <= pct;
}

// Pontos de atributo acumulados ate `level` (2..20: +2/nivel; 21..78: +1/nivel; teto 96).
inline int LoadoutStatPointsForLevel(int level) {
    int p = 0;
    for (int l = 2; l <= level; ++l) p += (l <= 20 ? 2 : (l <= 78 ? 1 : 0));
    return p;
}
// HP maximo conhecido do jogo: 69 + 3*nivel + 28*defesa (defesa aqui = base + arma).
inline int LoadoutMaxHp(int level, int defenseTotal) {
    if (level < 1) level = 1;
    if (defenseTotal < 1) defenseTotal = 1;
    return 69 + 3 * level + 28 * defenseTotal;
}

// v0.8 Nivel manual (P1): redistribui os pontos do nivel alvo preservando a proporcao
// atual dos atributos (quem investiu tudo em FOR continua brutamontes no nivel novo).
// Pesos zero/ausentes viram 1 (equilibrado). Soma = 4 + pontos do nivel (teto 25/attr).
inline void ScaleStatsForLevel(const int cur4[4], int level, int out4[4]) {
    if (level < 1) level = 1;
    if (level > 99) level = 99;
    const int points = LoadoutStatPointsForLevel(level);
    double w[4], W = 0;
    for (int i = 0; i < 4; ++i) { w[i] = (cur4 && cur4[i] > 0) ? (double)cur4[i] : 1.0; W += w[i]; }
    int alloc[4] = { 0, 0, 0, 0 };
    double frac[4];
    int used = 0;
    for (int i = 0; i < 4; ++i) {
        double ideal = (double)points * w[i] / W;
        alloc[i] = (int)ideal;
        frac[i] = ideal - (double)alloc[i];
        used += alloc[i];
    }
    while (used < points) {           // resto pelos maiores restos fracionarios
        int best = -1;
        for (int i = 0; i < 4; ++i) if (alloc[i] < 24 && frac[i] >= 0 && (best < 0 || frac[i] > frac[best])) best = i;
        if (best < 0) break;
        ++alloc[best]; ++used; frac[best] = -1;
    }
    for (int i = 0; i < 4; ++i) {     // teto base 25: excesso vai para o atributo mais pesado com vaga
        while (alloc[i] > 24) {
            int excess = alloc[i] - 24; alloc[i] = 24;
            while (excess > 0) {
                int best = -1;
                for (int j = 0; j < 4; ++j) if (j != i && alloc[j] < 24 && (best < 0 || w[j] > w[best])) best = j;
                if (best < 0) break;
                ++alloc[best]; --excess;
            }
            break;
        }
    }
    for (int i = 0; i < 4; ++i) out4[i] = 1 + alloc[i];
}

// v0.8 Derivados do jogador (MAIN.f_UpdatePlayerAttributes / f_UpdatePlayerAgility):
// magic_max, poderes de soco/magia e velocidade da flecha/movimento a partir dos
// atributos base + arma (pet ignorado, como no restante do mod).
inline int LoadoutMagicMax(int magicTotal) {
    if (magicTotal < 1) magicTotal = 1;
    return 35 + 5 * magicTotal;
}
struct PlayerDerived {
    int   magicMax = 0, magicPow = 0;
    int   punchLow = 0, punchMed = 0, punchHigh = 0, punchMax = 0, arrowPow = 0;
    float arrowSpeedX = 0, speedX = 0, speedY = 0;
};
inline PlayerDerived PlayerDerivedFor(int level, int str, int /*def*/, int mag, int agi,
                                      int wepStr, int wepMag, int wepAgi) {
    PlayerDerived d;
    int magTot = mag + wepMag; if (magTot < 1) magTot = 1;
    int strTot = str + wepStr; if (strTot < 1) strTot = 1;
    int agiTot = agi + wepAgi; if (agiTot < 1) agiTot = 1;
    d.magicMax = LoadoutMagicMax(magTot);
    d.magicPow = (int)(0.1 * level + 2.0 * magTot);
    d.punchLow  = (int)(3 + 0.1 * level + strTot);
    d.punchMed  = (int)(5 + 0.1 * level + strTot * 1.15);
    d.punchHigh = (int)(10 + 0.1 * level + strTot * 1.2);
    d.punchMax  = (int)(12 + 0.1 * level + strTot * 1.25);
    d.arrowPow = 2 + agiTot;
    d.arrowSpeedX = 21.f + 1.15f * agiTot;
    int agiCap = agiTot > 25 ? 25 : agiTot;
    d.speedX = agiCap / 10.f + 4.5f;
    d.speedY = d.speedX * 0.6f;
    return d;
}
// v0.9 Trava de nivel: curvas de XP do spawn (MAIN f_LoadCharacterData):
// exp_mod = 190 + 20*(nivel-1); exp_next = 190*nivel + 10*nivel*(nivel-1).
inline void ExpForLevel(int level, int& expMod, int& expNext) {
    if (level < 1) level = 1;
    if (level > 99) level = 99;
    expMod = 190 + 20 * (level - 1);
    expNext = 190 * level + 10 * level * (level - 1);
}

// Estado congelado do jogador travado (capturado na entrada da sala).
struct LevelLockState {
    bool captured = false;
    int  level = 0, strength = 0, defense = 0, magic = 0, agility = 0;
    int  exp = 0, expNext = 0, expMod = 0, xpgained = 0;
    int  entrySeq = -1;
};
// true se algum campo vivo divergiu do congelado (o jogo somou XP / upou).
inline bool LevelLockDiffers(const LevelLockState& s, int level, int exp, int expNext,
                             int expMod, int xpgained, int str, int def, int mag, int agi) {
    return s.captured && (level != s.level || exp != s.exp || expNext != s.expNext ||
                          expMod != s.expMod || xpgained != s.xpgained || str != s.strength ||
                          def != s.defense || mag != s.magic || agi != s.agility);
}

// v0.9 Picker de arma do P1: ciclo 0 (vanilla) -> 1..86 -> 0 ...
inline int P1WeaponCycle(int cur, int dir) {
    int v = cur + dir;
    if (v > 86) v = 0;
    if (v < 0) v = 86;
    return v;
}

// v0.9 Desbloquear armas: quais indices preencher por array.
// item_unlocks: armas moram em [weapon_offset(50)+id]; abaixo disso sao os
// relics (arco/pa/...) e nao sao tocados. item_unlocks_expansion: so' armas.
inline bool WeaponUnlockIndexIncluded(int idx, bool expansionArray) {
    return expansionArray ? (idx >= 0) : (idx >= 50);
}

inline int WeaponLevelReq(int id) {
    if (id < 0 || id > 86) return 1;
    return kWeaponRows[id].level ? (int)kWeaponRows[id].level : 1;
}
inline int WeaponNet(int id) { // soma dos bonus liquidos da arma
    if (id < 0 || id > 86) return 0;
    const WeaponRow& r = kWeaponRows[id];
    return (int)r.str + (int)r.def + (int)r.mag + (int)r.agi;
}

// Distribui os pontos do nivel entre FOR/DEF/MAG/AGI com "personalidade":
// equilibrado, bruto (FOR), tanque (DEF), mago (MAG), arqueiro (AGI) ou selvagem
// (pesos aleatorios). Teto base de 25 por atributo, como no jogo.
inline void LoadoutRollStats(uint64_t& rng, int level, int out4[4]) {
    out4[0] = out4[1] = out4[2] = out4[3] = 1;
    int points = LoadoutStatPointsForLevel(level);
    if (points <= 0) return;
    static const int kArch[5][4] = { // equilibrado, bruto, tanque, mago, arqueiro
        {2, 2, 2, 2}, {5, 1, 1, 1}, {1, 5, 1, 1}, {1, 1, 5, 1}, {1, 1, 1, 5},
    };
    int w[4];
    int arch = LoadoutRandInt(rng, 0, 5); // 5 = selvagem
    for (int i = 0; i < 4; ++i) {
        if (arch >= 5) w[i] = LoadoutRandInt(rng, 1, 6);
        else {
            w[i] = kArch[arch][i] + LoadoutRandInt(rng, -1, 1); // jitter de aleatoriedade
            if (w[i] < 1) w[i] = 1;
        }
    }
    for (int p = 0; p < points; ++p) {
        int total = 0;
        for (int i = 0; i < 4; ++i) if (out4[i] < 25) total += w[i];
        if (!total) break; // tudo no teto (nivel 78+): pontos sobrando sao ignorados pelo jogo
        int r = LoadoutRandInt(rng, 0, total - 1);
        for (int i = 0; i < 4; ++i) {
            if (out4[i] >= 25) continue;
            if (r < w[i]) { ++out4[i]; break; }
            r -= w[i];
        }
    }
}

// Arma aleatoria cujo nivel minimo cabe no nivel sorteado (regra do jogo p/ equipar).
// excluded[id] (pode ser nullptr) tira ids do sorteio; se sobrar nada, relaxa a exclusao.
inline int LoadoutRollWeapon(uint64_t& rng, int level, const bool* excluded) {
    if (level < 1) level = 1;
    int cand[85], n = 0;
    for (int relax = 0; relax < 2 && !n; ++relax) {
        n = 0;
        for (int id = 2; id <= 86; ++id) {
            if (WeaponLevelReq(id) > level) continue;
            if (!relax && excluded && excluded[id]) continue;
            cand[n++] = id;
        }
    }
    if (!n) return 0;
    if (LoadoutRandChance(rng, 60))            // 60%: uniforme (variedade)
        return cand[LoadoutRandInt(rng, 0, n - 1)];
    int weights[85], total = 0;                // 40%: ponderado por poder/critico
    for (int i = 0; i < n; ++i) {
        int net = WeaponNet(cand[i]);
        if (net > 8) net = 8;
        if (net < -3) net = -3;
        int wt = 6 + net + (kWeaponRows[cand[i]].crit ? 4 : 0);
        if (wt < 1) wt = 1;
        weights[i] = wt; total += wt;
    }
    int r = LoadoutRandInt(rng, 0, total - 1);
    for (int i = 0; i < n; ++i) { if (r < weights[i]) return cand[i]; r -= weights[i]; }
    return cand[n - 1];
}

// Pet aleatorio: ~12% nenhum (0), senao uniforme em 1..31 (a faixa que a engine usa).
inline int LoadoutRollPet(uint64_t& rng, const bool* excludedTypes) {
    if (LoadoutRandChance(rng, 12)) return 0;
    for (int tries = 0; tries < 16; ++tries) {
        int t = LoadoutRandInt(rng, 1, kPetTypeCount);
        if (!excludedTypes || !excludedTypes[t]) return t;
    }
    return LoadoutRandInt(rng, 1, kPetTypeCount);
}

inline int LoadoutRollLevel(uint64_t& rng, int levelMin, int levelMax) {
    if (levelMin < 1) levelMin = 1;
    if (levelMax > 99) levelMax = 99;
    if (levelMin > levelMax) { int t = levelMin; levelMin = levelMax; levelMax = t; }
    if (levelMax < 1) levelMax = 1;
    return LoadoutRandInt(rng, levelMin, levelMax);
}

// Personagem aleatorio entre os indices do roster oferecidos na selecao.
// Retorna -1 se nada foi oferecido (a camada da DLL usa a lista real do jogo).
inline int LoadoutRollCharacter(uint64_t& rng, const int* offered, int nOffered,
                                const int* excluded, int nExcluded) {
    if (!offered || nOffered <= 0) return -1;
    for (int tries = 0; tries < 32; ++tries) {
        int c = offered[LoadoutRandInt(rng, 0, nOffered - 1)];
        bool bad = false;
        for (int i = 0; i < nExcluded; ++i) if (excluded && excluded[i] == c) bad = true;
        if (!bad) return c;
    }
    return offered[LoadoutRandInt(rng, 0, nOffered - 1)];
}

// Sorteia um loadout completo respeitando os toggles; aspectos desligados sao
// mantidos de `keep` (pode ser nullptr). Exclusoes sao mascaras indexadas por id
// (armas 0..86, pets 0..31) ou indices de personagem do roster.
inline BotLoadout RollLoadout(const RandomizerConfig& cfg, uint64_t& rng,
                              const int* offeredChars, int nOfferedChars,
                              const bool* excludeWeapons, const bool* excludePets,
                              const int* excludeChars, int nExcludeChars,
                              const BotLoadout* keep) {
    BotLoadout out = keep ? *keep : BotLoadout();
    if (cfg.randomLevel) {
        out.level = LoadoutRollLevel(rng, cfg.levelMin, cfg.levelMax);
        int st[4];
        LoadoutRollStats(rng, out.level, st);
        out.strength = st[0]; out.defense = st[1]; out.magic = st[2]; out.agility = st[3];
    }
    if (cfg.randomCharacter) {
        int c = LoadoutRollCharacter(rng, offeredChars, nOfferedChars, excludeChars, nExcludeChars);
        if (c >= 0) out.character = c;
    }
    if (cfg.randomWeapon)
        out.weapon = LoadoutRollWeapon(rng, out.level, cfg.avoidDuplicates ? excludeWeapons : nullptr);
    if (cfg.randomPet)
        out.pet = LoadoutRollPet(rng, cfg.avoidDuplicates ? excludePets : nullptr);
    out.rollId = (unsigned)(LoadoutRandNext(rng) & 0xffffffffu);
    out.rolled = true;
    return out;
}

} // namespace castlebots

#ifdef _WIN32
namespace castlebots {
struct GameSnapshot;
// Camada ligada ao jogo (botloadout.cpp): semente + INI, sorteio por bot usando o
// roster real/travas do lobby, aplicacao em memoria dos campos do jogador ao nascer.
void LoadoutInitFromIni();
void LoadoutRerollSlot(int slot, bool characterOnly);
void LoadoutRerollAll();
void LoadoutOnEnterLobby();
void LoadoutTick(const GameSnapshot& gs, unsigned long long now);
// v0.8: nivel manual do P1 (menu F7 / INI p1_level): grava nivel+stats proporcionais
// e os derivados (HP/magia/poderes) em memoria ao entrar na sala ou ao mudar no menu.
void P1LevelTick(const GameSnapshot& gs, unsigned long long now);
// v0.9: travar nivel/XP do P1, desbloquear todas as armas e forcar arma do P1.
void LevelLockTick(const GameSnapshot& gs, unsigned long long now);
void UnlockWeaponsTick(const GameSnapshot& gs, unsigned long long now);
void P1WeaponTick(const GameSnapshot& gs, unsigned long long now);
} // namespace castlebots
#endif
