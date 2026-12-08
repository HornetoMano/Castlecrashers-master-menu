#pragma once
// v0.7.0: castlebots.ini next to the game exe (same folder as the proxy dinput8.dll).
#include <windows.h>
namespace castlebots {

struct BotIni {
    int   aggression = 50;        // 0..100, 50 = default behaviour
    int   magicUsage = 50;        // 0..100, 50 = default casting rate
    bool  airJuggles = true;      // boss air juggles on/off
    int   maxPotions = 5;         // 0..5 potions a bot buys up to when affordable (4-5)
    float mapWeaponWait = 2.0f;   // seconds a weapon on the map must lie there before a bot takes it
    bool  weaponPickup = true;    // bots pick up weapons (map + blacksmith wall) on/off
    float itemWait = 3.0f;        // v0.7.2: seconds between optional combat items (boomerang/bomb), 0..60
    int   bobHopDelayMs = 1000;   // v0.7.1: Back Off Barbarian, ms between a bot's hops (0..5000)
    // Randomizer (secao [randomizer]): sorteio de personagem/arma/pet/nivel dos bots.
    bool  randomOnJoin = true;            // sortear de novo a cada entrada na selecao de personagem
    bool  randomCharacter = true;         // personagem aleatorio entre os desbloqueados
    bool  randomWeapon = true;            // arma aleatoria (filtrada pelo nivel sorteado)
    bool  randomPet = true;               // animal orb aleatorio (meta quando aparece na fase)
    bool  randomLevel = true;             // nivel + stats aleatorios (em memoria, nao no save)
    int   randomLevelMin = 5;             // nivel minimo sorteado (1..99)
    int   randomLevelMax = 50;            // nivel maximo sorteado (1..99)
    bool  randomAvoidDuplicates = true;   // bots nao repetem personagem/arma/pet entre si
    bool  randomApplyWeapon = true;       // grava campos da arma em memoria ao entrar na fase
    bool  randomScaleHp = true;           // HP maximo acompanha nivel/DEF sorteados
    // v0.8 extras: nivel manual do P1, modo mobs extras e habilidade da IA do BOB.
    bool  p1LevelEnabled = false;         // aplicar o nivel manual no P1 ao entrar na fase
    int   p1Level = 50;                   // nivel alvo do P1 (1..99)
    bool  mobModeEnabled = false;         // manter mobs extras vivos (pool ressuscitado)
    int   mobExtraCount = 4;              // extras simultaneos (0..16)
    int   bobSkill = 70;                  // 0..100, IA do Back Off Barbarian
    // v0.9 extras: trava de nivel, desbloqueio de armas e arma forcada do P1.
    bool  levelLockEnabled = false;       // travar nivel/XP do P1 (nao upa mais)
    bool  unlockAllWeapons = false;       // liberar todas as armas (unlocks = true)
    int   p1Weapon = 0;                   // 0 = vanilla; 1..86 forca a arma do P1 ao entrar na fase
};
extern BotIni g_Ini;

// Reads <exe dir>\castlebots.ini; creates it with commented defaults when missing.
// Invalid / missing values fall back to the default (one Log line each).
void BotIniLoad();
// tests only
void BotIniTestSetPath(const char* path);
bool BotIniParse(const char* text, int len, BotIni& out, char* problems, int probCap);   // returns true if any problem

} // namespace castlebots
