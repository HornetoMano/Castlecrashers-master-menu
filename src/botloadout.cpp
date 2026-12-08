// Castle Bots Randomizer - camada ligada ao jogo.
// Sorteia personagem/arma/pet/nivel por bot (logica pura em botloadout.h) e:
//  * personagem: grava o indice sorteado no slot; o autopilot de selecao de
//    personagem que ja' existe (bots.cpp) anda ate' la' e trava, como um humano.
//  * arma: botai.cpp prefere a arma sorteada no ferreiro/pickups; alem disso os
//    campos da arma/stat do jogador sao escritos em memoria ao entrar na fase.
//  * pet: botai.cpp prefere o orb sorteado quando ele aparece na fase.
//  * nivel/stats: campos level/strength/defense/magic/agility (e health_max pela
//    formula do jogo) escritos em memoria ao entrar na fase, uma vez por sala.
// Nada aqui toca o cc_save.dat: o save do usuario fica intacto.
#include <windows.h>
#include <string.h>
#include "botloadout.h"
#include "botconfig.h"
#include "weapons_names.h" // v0.9: nomes de armas p/ log/picker
#include "botini.h"
#include "gamestate.h"
#include "log.h"

namespace castlebots {

static uint64_t g_rng = 0;
static bool     g_seeded = false;

static void SeedRng() {
    if (g_seeded) return;
    g_seeded = true;
    uint64_t s = (uint64_t)GetTickCount64()
               ^ ((uint64_t)(uintptr_t)&g_rng << 21)
               ^ ((uint64_t)GetCurrentProcessId() << 32)
               ^ (uint64_t)GetTickCount() * 0x9E3779B97F4A7C15ull;
    if (!s) s = 0x2545F4914F6CDD1Dull;
    g_rng = s;
    for (int i = 0; i < 16; ++i) (void)LoadoutRandNext(g_rng); // aquece o gerador
}

void LoadoutInitFromIni() {
    static bool done = false;
    if (done) return; // uma vez: depois disso quem manda e' o menu F7 (runtime)
    done = true;
    SeedRng();
    RandomizerConfig& c = g_BotConfig.randomizer;
    c.onJoin             = g_Ini.randomOnJoin;
    c.randomCharacter    = g_Ini.randomCharacter;
    c.randomWeapon       = g_Ini.randomWeapon;
    c.randomPet          = g_Ini.randomPet;
    c.randomLevel        = g_Ini.randomLevel;
    c.avoidDuplicates    = g_Ini.randomAvoidDuplicates;
    c.applyWeaponFields  = g_Ini.randomApplyWeapon;
    c.scaleHpOnLevel     = g_Ini.randomScaleHp;
    c.levelMin           = g_Ini.randomLevelMin;
    c.levelMax           = g_Ini.randomLevelMax;
    Log("randomizer: ligado (ao entrar no lobby: %s; personagem %s, arma %s, pet %s, nivel %s %d..%d%s)",
        c.onJoin ? "sortear" : "manter",
        c.randomCharacter ? "on" : "off", c.randomWeapon ? "on" : "off",
        c.randomPet ? "on" : "off", c.randomLevel ? "on" : "off", c.levelMin, c.levelMax,
        c.avoidDuplicates ? "; sem repeticoes entre bots" : "");
    // v0.8 extras do INI (o menu F7 pode mudar depois, ate' fechar o jogo)
    g_BotConfig.p1LevelEnabled = g_Ini.p1LevelEnabled;
    g_BotConfig.p1Level = g_Ini.p1Level < 1 ? 1 : g_Ini.p1Level > 99 ? 99 : g_Ini.p1Level;
    g_BotConfig.p1LevelDirty = true;
    g_BotConfig.mobMode.enabled = g_Ini.mobModeEnabled;
    g_BotConfig.mobMode.extraTarget = g_Ini.mobExtraCount < 0 ? 0 : g_Ini.mobExtraCount > 16 ? 16 : g_Ini.mobExtraCount;
    g_BotConfig.bobSkill = g_Ini.bobSkill < 0 ? 0 : g_Ini.bobSkill > 100 ? 100 : g_Ini.bobSkill;
    Log("extras v0.8: P1 nivel manual %s (nv %d), mob mode %s (extras %d), bob skill %d",
        g_BotConfig.p1LevelEnabled ? "ON" : "off", g_BotConfig.p1Level,
        g_BotConfig.mobMode.enabled ? "ON" : "off", g_BotConfig.mobMode.extraTarget, g_BotConfig.bobSkill);
    // v0.9 extras do INI
    g_BotConfig.levelLockEnabled = g_Ini.levelLockEnabled;
    g_BotConfig.unlockAllWeapons = g_Ini.unlockAllWeapons;
    g_BotConfig.unlockDirty = true;
    g_BotConfig.p1Weapon = g_Ini.p1Weapon < 0 ? 0 : g_Ini.p1Weapon > 86 ? 86 : g_Ini.p1Weapon;
    g_BotConfig.p1WeaponDirty = true;
    Log("extras v0.9: trava de nivel %s, desbloquear armas %s, arma do P1 #%d (%s)",
        g_BotConfig.levelLockEnabled ? "ON" : "off",
        g_BotConfig.unlockAllWeapons ? "ON" : "off", g_BotConfig.p1Weapon,
        WeaponNameForId(g_BotConfig.p1Weapon));
}

// Indices do roster que o jogo esta' oferecendo neste lobby (desbloqueados).
// Cego/desconhecido: GameStateCharOffered devolve true e o roster inteiro entra.
static int OfferedChars(int* out, int cap) {
    int total = GameRosterCount();
    if (total <= 0) total = kCharacterCount;
    int n = 0;
    for (int i = 0; i < total && n < cap; ++i)
        if (GameStateCharOffered(GameCharIdForMenuIndex(i))) out[n++] = i;
    if (!n) for (int i = 0; i < total && n < cap; ++i) out[n++] = i; // fallback total
    return n;
}

void LoadoutRerollSlot(int slot, bool characterOnly) {
    SeedRng();
    if (slot < 0 || slot >= kBotSlotCount) return;
    BotSlot& s = g_BotConfig.slot[slot];
    RandomizerConfig cfg = g_BotConfig.randomizer;
    if (characterOnly) { cfg.randomWeapon = cfg.randomPet = cfg.randomLevel = false; }

    int offered[256];
    int nOffered = OfferedChars(offered, 256);

    bool exclWep[87] = {};
    bool exclPet[32] = {};
    int  exclChar[kBotSlotCount], nExclChar = 0;
    if (cfg.avoidDuplicates) {
        for (int o = 0; o < kBotSlotCount; ++o) {
            if (o == slot) continue;
            const BotLoadout& lo = g_BotConfig.slot[o].loadout;
            if (lo.weapon >= 0 && lo.weapon <= 86) exclWep[lo.weapon] = true;
            if (lo.pet >= 0 && lo.pet < 32)       exclPet[lo.pet] = true;
            if (lo.character >= 0)               exclChar[nExclChar++] = lo.character;
        }
    }
    const BotLoadout* keep = s.loadout.rolled ? &s.loadout : nullptr;
    BotLoadout lo = RollLoadout(cfg, g_rng, offered, nOffered, exclWep, exclPet,
                                exclChar, nExclChar, keep);
    // Sem personagem sorteado/valido, o bot mantem o personagem escolhido no menu.
    if (lo.character < 0 || lo.character >= GameRosterCount()) lo.character = s.character;
    s.loadout = lo;
    if (cfg.randomCharacter) s.character = lo.character; // o autopilot do lobby le daqui
    s.loadoutDirty = true;
    s.appliedEntrySeq = -1;

    int ws = 0, wd = 0, wm = 0, wa = 0, wl = 1;
    if (lo.weapon >= 2 && lo.weapon <= 86)
        WeaponStats(lo.weapon, ws, wd, wm, wa, wl);
    Log("randomizer: P%d sorteio #%u: personagem '%s', arma #%d (FOR %+d DEF %+d MAG %+d AGI %+d, exige nv %d), pet %s (%d), nivel %d (FOR %d DEF %d MAG %d AGI %d)",
        PlayerNumberForSlot(slot), lo.rollId,
        GameRosterName(lo.character >= 0 ? lo.character : s.character),
        lo.weapon, ws, wd, wm, wa, wl,
        PetNameForType(lo.pet), lo.pet,
        lo.level, lo.strength, lo.defense, lo.magic, lo.agility);
}

void LoadoutRerollAll() {
    for (int slot = 0; slot < kBotSlotCount; ++slot) LoadoutRerollSlot(slot, false);
}

// Chamado por bots.cpp na transicao para a tela de selecao de personagem.
void LoadoutOnEnterLobby() {
    SeedRng();
    if (!g_BotConfig.randomizer.onJoin) return;
    for (int slot = 0; slot < kBotSlotCount; ++slot) {
        if (!g_BotConfig.slot[slot].enabled) continue;
        LoadoutRerollSlot(slot, false);
    }
}

// Aplica o loadout em memoria quando o bot nasce na fase (uma vez por entrada de sala).
// Campos que nao existem no objeto do jogador sao ignorados (escrita protegida em gamestate).
void LoadoutTick(const GameSnapshot& gs, unsigned long long /*now*/) {
    if (!gs.inLevel) return;
    const RandomizerConfig& cfg = g_BotConfig.randomizer;
    for (int slot = 0; slot < kBotSlotCount; ++slot) {
        BotSlot& s = g_BotConfig.slot[slot];
        if (!s.enabled || !s.loadout.rolled) continue;
        if (!s.loadoutDirty && s.appliedEntrySeq == gs.entrySeq) continue;
        int pad = g_BotConfig.status[slot].gamePad;
        if (pad < 0 || pad > 3) continue; // pad ainda nao claimado pelo jogo
        const GsPlayer* me = nullptr;
        for (int i = 0; i < 4; ++i) {
            const GsPlayer& p = gs.players[i];
            if (p.present && p.alive && p.port == pad + 1 && p.ptr) { me = &p; break; }
        }
        if (!me) continue;
        const BotLoadout& lo = s.loadout;
        int tried = 0, written = 0;
        auto W = [&](const char* name, double v) {
            ++tried;
            if (GameStateWritePlayerField(me->ptr, name, v)) ++written;
        };
        if (cfg.randomLevel) {
            W("level", lo.level);
            W("strength", lo.strength);
            W("defense", lo.defense);
            W("magic", lo.magic);
            W("agility", lo.agility);
        }
        int wepDef = 0;
        if (cfg.randomWeapon && lo.weapon >= 2 && lo.weapon <= 86) {
            int ws = 0, wd = 0, wm = 0, wa = 0, wl = 1;
            if (WeaponStats(lo.weapon, ws, wd, wm, wa, wl)) {
                wepDef = wd;
                if (cfg.applyWeaponFields) {
                    W("weapon", lo.weapon);
                    W("weapon_strength", ws);
                    W("weapon_defense", wd);
                    W("weapon_magic", wm);
                    W("weapon_agility", wa);
                    W("weapon_level", wl);
                    if (cfg.randomLevel) { /* HP abaixo usa wepDef */ }
                }
            }
        }
        if (cfg.randomLevel && cfg.scaleHpOnLevel && me->healthMax > 0) {
            int newMax = LoadoutMaxHp(lo.level, lo.defense + wepDef);
            float ratio = (float)(me->healthMax > 0 ? me->health / me->healthMax : 1.0);
            if (ratio < 0) ratio = 0;
            if (ratio > 1) ratio = 1;
            W("health_max", newMax);
            W("health", (int)(ratio * (float)newMax + 0.5f));
        }
        s.appliedEntrySeq = gs.entrySeq;
        s.loadoutDirty = false;
        Log("randomizer: P%d loadout #%u aplicado (nv %d, arma #%d, pet %s): %d/%d campos escritos",
            PlayerNumberForSlot(slot), lo.rollId, lo.level, lo.weapon,
            PetNameForType(lo.pet), written, tried);
    }
}

// v0.8/v0.9: jogador humano alvo das escritas (P1; fallback: qualquer humano).
static const GsPlayer* FindHumanPlayer(const GameSnapshot& gs) {
    for (int i = 0; i < 4; ++i)
        if (gs.players[i].present && gs.players[i].human && gs.players[i].num == 1 && gs.players[i].ptr) return &gs.players[i];
    for (int i = 0; i < 4; ++i)
        if (gs.players[i].present && gs.players[i].human && gs.players[i].ptr) return &gs.players[i];
    return nullptr;
}

// v0.8 Nivel manual do P1: o personagem que o humano escolheu entra na fase com o
// nivel do menu/INI. Stats redistribuidos na proporcao atual (ScaleStatsForLevel),
// derivados recalculados pelas formulas de f_UpdatePlayerAttributes, HP/magia
// escalados preservando a proporcao atual. Nada toca o cc_save.dat; desligar o
// recurso nao desfaz a sala atual (vale da proxima entrada se reativar).
void P1LevelTick(const GameSnapshot& gs, unsigned long long now) {
    BotConfig& C = g_BotConfig;
    if (!C.p1LevelEnabled || !gs.inLevel) return;
    if (gs.tick && (DWORD)now - gs.tick > 2000) return;   // snapshot velho: espera o novo
    if (!C.p1LevelDirty && C.p1AppliedEntrySeq == gs.entrySeq && C.p1AppliedLevel == C.p1Level) return;
    const GsPlayer* p = FindHumanPlayer(gs);
    if (!p || !p->alive) return;   // espera nascer/reviver; dirty continua armado
    const int cur[4] = { p->strength, p->defenseStat, p->magicStat, p->agilityStat };
    int out[4];
    ScaleStatsForLevel(cur, C.p1Level, out);
    int ws = 0, wd = 0, wm = 0, wa = 0, wl = 1;
    if (p->weapon >= 2 && p->weapon <= 86) WeaponStats(p->weapon, ws, wd, wm, wa, wl);
    PlayerDerived d = PlayerDerivedFor(C.p1Level, out[0], out[1], out[2], out[3], ws, wm, wa);
    int tried = 0, written = 0;
    auto W = [&](const char* name, double v) {
        ++tried;
        if (GameStateWriteFieldNum(p->ptr, name, v)) ++written;
    };
    W("level", C.p1Level);
    W("strength", out[0]); W("defense", out[1]); W("magic", out[2]); W("agility", out[3]);
    W("magic_pow", d.magicPow);
    W("punch_pow_low", d.punchLow); W("punch_pow_medium", d.punchMed);
    W("punch_pow_high", d.punchHigh); W("punch_pow_max", d.punchMax);
    W("arrow_pow", d.arrowPow); W("arrow_speed_x", d.arrowSpeedX);
    W("speed_x", d.speedX); W("speed_y", d.speedY);
    int newHpMax = 0;
    if (p->healthMax > 0) {
        newHpMax = LoadoutMaxHp(C.p1Level, out[1] + wd);
        float ratio = p->health / p->healthMax;
        if (ratio < 0) ratio = 0;
        if (ratio > 1) ratio = 1;
        W("health_max", newHpMax);
        W("health", (int)(ratio * (float)newHpMax + 0.5f));
    }
    if (p->magicMax > 0) {
        float ratio = p->magic / p->magicMax;
        if (ratio < 0) ratio = 0;
        if (ratio > 1) ratio = 1;
        W("magic_max", d.magicMax);
        W("magic_current", (int)(ratio * (float)d.magicMax + 0.5f));
    }
    C.p1AppliedLevel = C.p1Level;
    C.p1AppliedEntrySeq = gs.entrySeq;
    C.p1AppliedTick = gs.tick;   // v0.9: a trava de nivel captura so' no snapshot seguinte
    C.p1LevelDirty = false;
    Log("p1level: P1 (char %d) nivel %d aplicado: FOR %d DEF %d MAG %d AGI %d, HPmax %d: %d/%d campos escritos",
        p->charId, C.p1Level, out[0], out[1], out[2], out[3], newHpMax, written, tried);
}

// ---------------------------------------------------------------- v0.9 trava de nivel
static LevelLockState g_levelLock;

// Congela nivel/stats/XP do P1 na entrada da sala e restaura sempre que o jogo
// somar XP (f_Exp) — assim ele nunca upa nesta sala nem ganha pontos de atributo.
void LevelLockTick(const GameSnapshot& gs, unsigned long long now) {
    BotConfig& C = g_BotConfig;
    if (!C.levelLockEnabled) { g_levelLock.captured = false; return; }
    if (!gs.inLevel) return;
    if (gs.tick && (DWORD)now - gs.tick > 2000) return;
    const GsPlayer* p = FindHumanPlayer(gs);
    if (!p || !p->ptr || !p->expKnown) return;

    if (!g_levelLock.captured || g_levelLock.entrySeq != gs.entrySeq) {
        // Espera a aplicacao do nivel manual valer no snapshot (ela roda antes neste frame).
        if (C.p1LevelEnabled && C.p1AppliedEntrySeq != gs.entrySeq) return;
        if (C.p1LevelEnabled && gs.tick && gs.tick <= C.p1AppliedTick) return;
        g_levelLock = LevelLockState();
        g_levelLock.captured = true;
        g_levelLock.entrySeq = gs.entrySeq;
        g_levelLock.level = p->level;
        g_levelLock.strength = p->strength; g_levelLock.defense = p->defenseStat;
        g_levelLock.magic = p->magicStat; g_levelLock.agility = p->agilityStat;
        g_levelLock.exp = p->exp; g_levelLock.expNext = p->expNext;
        g_levelLock.expMod = p->expMod; g_levelLock.xpgained = p->xpgained;
        Log("levellock: P1 travado no nivel %d (FOR %d DEF %d MAG %d AGI %d, exp %d/%d)",
            g_levelLock.level, g_levelLock.strength, g_levelLock.defense, g_levelLock.magic,
            g_levelLock.agility, g_levelLock.exp, g_levelLock.expNext);
        return;
    }
    if (!LevelLockDiffers(g_levelLock, p->level, p->exp, p->expNext, p->expMod, p->xpgained,
                          p->strength, p->defenseStat, p->magicStat, p->agilityStat)) return;

    const bool leveled = (p->level != g_levelLock.level);
    int ws = 0, wd = 0, wm = 0, wa = 0, wl = 1;
    if (p->weapon >= 2 && p->weapon <= 86) WeaponStats(p->weapon, ws, wd, wm, wa, wl);
    PlayerDerived d = PlayerDerivedFor(g_levelLock.level, g_levelLock.strength, g_levelLock.defense,
                                       g_levelLock.magic, g_levelLock.agility, ws, wm, wa);
    auto W = [&](DWORD obj, const char* name, double v) { if (obj) GameStateWriteFieldNum(obj, name, v); };
    W(p->ptr, "level", g_levelLock.level);
    W(p->ptr, "strength", g_levelLock.strength); W(p->ptr, "defense", g_levelLock.defense);
    W(p->ptr, "magic", g_levelLock.magic); W(p->ptr, "agility", g_levelLock.agility);
    W(p->ptr, "exp", g_levelLock.exp); W(p->ptr, "exp_next", g_levelLock.expNext);
    W(p->ptr, "exp_mod", g_levelLock.expMod); W(p->ptr, "xpgained", g_levelLock.xpgained);
    W(p->ptr, "exp_start", g_levelLock.exp);
    W(p->ptr, "magic_pow", d.magicPow);
    W(p->ptr, "punch_pow_low", d.punchLow); W(p->ptr, "punch_pow_medium", d.punchMed);
    W(p->ptr, "punch_pow_high", d.punchHigh); W(p->ptr, "punch_pow_max", d.punchMax);
    W(p->ptr, "arrow_pow", d.arrowPow); W(p->ptr, "arrow_speed_x", d.arrowSpeedX);
    W(p->ptr, "speed_x", d.speedX); W(p->ptr, "speed_y", d.speedY);
    if (p->healthMax > 0) {
        int nm = LoadoutMaxHp(g_levelLock.level, g_levelLock.defense + wd);
        float r = p->health / p->healthMax; if (r < 0) r = 0; if (r > 1) r = 1;
        W(p->ptr, "health_max", nm); W(p->ptr, "health", (int)(r * (float)nm + 0.5f));
    }
    if (p->magicMax > 0) {
        float r = p->magic / p->magicMax; if (r < 0) r = 0; if (r > 1) r = 1;
        W(p->ptr, "magic_max", d.magicMax); W(p->ptr, "magic_current", (int)(r * (float)d.magicMax + 0.5f));
    }
    W(p->hudPtr, "xpgained", g_levelLock.xpgained);   // tela de stats le do hud
    if (leveled)
        Log("levellock: P1 upou para %d nesta sala; revertido para %d (XP travado)", p->level, g_levelLock.level);
}

// ---------------------------------------------------------------- v0.9 desbloquear armas
void UnlockWeaponsTick(const GameSnapshot& gs, unsigned long long now) {
    BotConfig& C = g_BotConfig;
    if (!C.unlockAllWeapons) { C.unlockDirty = true; return; }
    if (!gs.inLevel) return;
    if (gs.tick && (DWORD)now - gs.tick > 2000) return;
    static int s_entry = -1000000;
    static DWORD s_ptr[4] = {};
    static bool s_done[4] = {};
    if (s_entry != gs.entrySeq) { s_entry = gs.entrySeq; for (int i = 0; i < 4; ++i) { s_ptr[i] = 0; s_done[i] = false; } }
    for (int i = 0; i < 4; ++i) {
        const GsPlayer& p = gs.players[i];
        if (!p.present || !p.ptr) continue;
        if (!C.unlockDirty && s_done[i] && s_ptr[i] == p.ptr) continue;
        int n = GameStateUnlockAllWeapons(p.ptr);
        s_ptr[i] = p.ptr; s_done[i] = true;
        Log("unlock: P%d armas liberadas (%d celulas true; char %d)", p.num, n, p.charId);
    }
    C.unlockDirty = false;
}

// ---------------------------------------------------------------- v0.9 arma forcada do P1
void P1WeaponTick(const GameSnapshot& gs, unsigned long long now) {
    BotConfig& C = g_BotConfig;
    if (C.p1Weapon <= 0) return;
    if (!gs.inLevel) return;
    if (gs.tick && (DWORD)now - gs.tick > 2000) return;
    if (!C.p1WeaponDirty && C.p1AppliedWeapon == C.p1Weapon && C.p1AppliedWeaponEntry == gs.entrySeq) return;
    const GsPlayer* p = FindHumanPlayer(gs);
    if (!p || !p->alive) return;   // espera nascer; dirty continua armado

    int ws = 0, wd = 0, wm = 0, wa = 0, wl = 1, wc = 0, wmt = 0, wmc = 0;
    bool has = WeaponStats(C.p1Weapon, ws, wd, wm, wa, wl);
    if (has && C.p1Weapon >= 0 && C.p1Weapon <= 86) {
        const WeaponRow& r = kWeaponRows[C.p1Weapon];
        wc = r.crit; wmt = r.mtype; wmc = r.mchance;
    }
    PlayerDerived d = PlayerDerivedFor(p->level, p->strength, p->defenseStat, p->magicStat,
                                       p->agilityStat, ws, wm, wa);
    int tried = 0, written = 0;
    auto W = [&](const char* name, double v) {
        ++tried;
        if (GameStateWriteFieldNum(p->ptr, name, v)) ++written;
    };
    W("weapon", C.p1Weapon);
    W("weapon_strength", ws); W("weapon_defense", wd); W("weapon_magic", wm); W("weapon_agility", wa);
    W("weapon_critical", wc); W("weapon_magic_type", wmt); W("weapon_magic_chance", wmc);
    W("weapon_level", wl);
    W("magic_pow", d.magicPow);
    W("punch_pow_low", d.punchLow); W("punch_pow_medium", d.punchMed);
    W("punch_pow_high", d.punchHigh); W("punch_pow_max", d.punchMax);
    W("arrow_pow", d.arrowPow); W("arrow_speed_x", d.arrowSpeedX);
    W("speed_x", d.speedX); W("speed_y", d.speedY);
    if (p->healthMax > 0) {
        int nm = LoadoutMaxHp(p->level, p->defenseStat + wd);
        float r = p->health / p->healthMax; if (r < 0) r = 0; if (r > 1) r = 1;
        W("health_max", nm); W("health", (int)(r * (float)nm + 0.5f));
    }
    if (p->magicMax > 0) {
        float r = p->magic / p->magicMax; if (r < 0) r = 0; if (r > 1) r = 1;
        W("magic_max", d.magicMax); W("magic_current", (int)(r * (float)d.magicMax + 0.5f));
    }
    C.p1AppliedWeapon = C.p1Weapon;
    C.p1AppliedWeaponEntry = gs.entrySeq;
    C.p1WeaponDirty = false;
    const char* tag = WeaponSpecialTag(C.p1Weapon);
    Log("p1weapon: P1 arma #%d %s%s aplicada (FOR %+d DEF %+d MAG %+d AGI %+d): %d/%d campos",
        C.p1Weapon, WeaponNameForId(C.p1Weapon), tag[0] ? (tag[0] == 'b' ? " (beta)" : " (console)") : "",
        ws, wd, wm, wa, written, tried);
}

} // namespace castlebots
