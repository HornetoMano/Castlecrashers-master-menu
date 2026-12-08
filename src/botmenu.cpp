// v0.7.0: bots outside levels - world map (Insane node), arena select menu (AMENU), Back Off Barbarian.
#include <windows.h>
#include <math.h>
#include <string.h>
#include "botmenu.h"
#include "botconfig.h"
#include "botini.h"
#include "bobai.h"
#include "log.h"

namespace castlebots {

// Which hud (1..4) belongs to this bot's game pad; 0 if unknown. _root.hudN.port is 1-based.
static int HudForPad(const GameSnapshot& gs, int gamePad) {
    if (gamePad < 0) return 0;
    for (int n = 0; n < 4; ++n) if (gs.hud[n].present && gs.hud[n].active && gs.hud[n].port == gamePad + 1) return n + 1;
    return 0;
}

// ---------------------------------------------------------------- world map: Insane node
struct MapOv { ULONGLONG pressAt = 0, nextAt = 0; int presses = 0; bool wasOn = false; ULONGLONG logAt = 0; };
static MapOv g_map[kBotSlotCount];

static bool MapDrive(int slot, int gamePad, const GameSnapshot& gs, ULONGLONG now, VPadState& out) {
    MapOv& m = g_map[slot];
    const int pn = slot + 2;
    bool on = gs.mapKnown && gs.mapAtGoal && gs.mapAction && gs.mapGoalInsane && !gs.mapSelected;
    if (!on) { if (m.wasOn) { m = MapOv(); } return false; }
    int hud = HudForPad(gs, gamePad);
    if (!hud) {
        if (now - m.logAt > 3000) {
            m.logAt = now;
            Log("bots: P%d on the Insane node but can't find its hud (game pad %d; huds:%s%s%s%s)", pn, gamePad,
                gs.hud[0].present ? (gs.hud[0].active ? " 1=active" : " 1=inactive") : " 1=missing",
                gs.hud[1].present ? (gs.hud[1].active ? " 2=active" : " 2=inactive") : " 2=missing",
                gs.hud[2].present ? (gs.hud[2].active ? " 3=active" : " 3=inactive") : " 3=missing",
                gs.hud[3].present ? (gs.hud[3].active ? " 4=active" : " 4=inactive") : " 4=missing");
        }
        return false;
    }
    if (!m.wasOn) { m = MapOv(); m.wasOn = true; Log("bots: P%d is on the Insane node (hud%d)", pn, hud); }
    if (gs.mapIconInsane[hud - 1]) return true;          // already pressed A once (a second press would toggle it off)
    out = VPadState();
    if (now < m.nextAt) return true;
    if (m.presses >= 4) return true;
    // fresh edge: 100 ms down, then release for 400 ms
    ++m.presses;
    m.pressAt = now; m.nextAt = now + 600;
    out.buttons = kPadA;   // 100 ms down (MapHold keeps it), then released: one fresh edge
    Log("bots: P%d presses A on the Insane node (hud%d, try %d)", pn, hud, m.presses);
    return true;
}

const char* BotMenuMapWhy(const GameSnapshot& gs, int gamePad) {
    if (!gs.mapKnown) return gs.mapScan == 2 ? "map clip found but its cursor isn't readable" : gs.mapScan == 1 ? "no world map clip" : "map cursor not read";
    if (!gs.mapGoalInsane) return "cursor isn't on the Insane node";
    if (gs.mapSelected) return "node already selected";
    if (!gs.mapAction) return "map isn't taking input yet (action off)";
    if (!gs.mapAtGoal) return "cursor still walking to the node";
    int hud = HudForPad(gs, gamePad);
    if (!hud) return "no active hud for this game pad";
    if (gs.mapIconInsane[hud - 1]) return "already pressed (icon is Insane)";
    return nullptr;
}

struct BlindOv { long seenA = 0; bool init = false; ULONGLONG pressAt = 0; };
static BlindOv g_blind[kBotSlotCount];
bool BotMenuMapUncertain(const GameSnapshot& gs, int gamePad) {
    const char* why = BotMenuMapWhy(gs, gamePad);
    if (!why) return false;                                               // detection sure: the normal driver presses
    if (gs.mapKnown && (gs.mapSelected || !gs.mapAction)) return false;   // node chosen / map not taking input
    if (gs.mapKnown && gs.mapGoalInsane && !gs.mapAtGoal) return false;   // still walking onto the node
    return true;
}
int BotMenuMapOwnFlag(const GameSnapshot& gs, int gamePad) {
    if (!gs.mapKnown) return -1;
    int hud = HudForPad(gs, gamePad);
    if (!hud) return -1;
    return gs.mapIconInsane[hud - 1] ? 1 : 0;
}
bool BotMenuMapBlind(int slot, bool active, long humanA, int ownFlag, ULONGLONG now, VPadState& out) {
    BlindOv& b = g_blind[slot];
    out = VPadState();
    if (!active) { b.init = false; return false; }
    if (!b.init) { b.init = true; b.seenA = humanA; b.pressAt = 0; }
    if (humanA > b.seenA) {
        b.seenA = humanA;
        if (ownFlag == 1) {   // our Insane flag is already up: a press would toggle it off
            b.pressAt = 0;
            Log("bots: P%d you pressed A on the map; its Insane flag is already set, not pressing", slot + 2);
        } else {
            b.pressAt = now + 120 + (ULONGLONG)slot * 100;
            Log("bots: P%d you pressed A on the map; copying it (map detection %s, its flag %s)", slot + 2,
                ownFlag < 0 ? "unreadable" : "uncertain", ownFlag < 0 ? "unknown" : "not set");
        }
    }
    if (ownFlag == 1 && b.pressAt && now < b.pressAt) b.pressAt = 0;   // flag came up meanwhile (e.g. the normal driver pressed)
    if (b.pressAt && now >= b.pressAt && now < b.pressAt + 120) { out.buttons = kPadA; return true; }
    return active;
}

// We need to release after 100 ms. Track in m.pressAt: if within 100 ms keep pressed.
static bool MapHold(int slot, ULONGLONG now, VPadState& out) {
    MapOv& m = g_map[slot];
    if (m.pressAt && now - m.pressAt < 100) { out.buttons = kPadA; return true; }
    return false;
}

// ---------------------------------------------------------------- arena select menu
struct ArenaMenuOv { ULONGLONG holdUntil = 0, nextAt = 0; VPadState hold; int tries = 0; bool logged = false; ULONGLONG logAt = 0; };
static ArenaMenuOv g_am[kBotSlotCount];

static bool ArenaMenuDrive(int slot, int gamePad, const GameSnapshot& gs, ULONGLONG now, VPadState& out) {
    ArenaMenuOv& m = g_am[slot];
    if (!gs.arenaMenu) { if (m.logged) m = ArenaMenuOv(); return false; }
    int hud = HudForPad(gs, gamePad);
    if (!hud) {
        if (now - m.logAt > 3000) {
            m.logAt = now;
            Log("bots: P%d arena menu: can't find its hud (game pad %d; slots %d/%d/%d/%d)", slot + 2, gamePad,
                gs.arenaSlot[0], gs.arenaSlot[1], gs.arenaSlot[2], gs.arenaSlot[3]);
        }
        return false;
    }
    // the human: first active hud that isn't a bot
    int humanHud = 0;
    for (int n = 1; n <= 4 && !humanHud; ++n) {
        if (!gs.hud[n - 1].present || !gs.hud[n - 1].active) continue;
        bool bot = false;
        for (int k = 0; k < kBotSlotCount; ++k)
            if (g_BotConfig.slot[k].enabled && g_BotConfig.status[k].gamePad >= 0 && gs.hud[n - 1].port == g_BotConfig.status[k].gamePad + 1) bot = true;
        if (!bot) humanHud = n;
    }
    if (!humanHud || humanHud == hud) return false;
    int target = gs.arenaSlot[humanHud - 1];
    int mine = gs.arenaSlot[hud - 1];
    if (target < 1 || target > 5 || mine < 1) return false;
    if (!m.logged) { m.logged = true; Log("bots: P%d arena menu: following hud%d's choice (slot %d, mine %d)", slot + 2, humanHud, target, mine); }
    out = VPadState();
    if (now < m.holdUntil) { out = m.hold; return true; }
    if (now < m.nextAt) return true;
    auto press = [&](WORD b) {   // v0.7.1: up/down also on the stick (like the stat screen), 120 ms down, fresh edge each time
        m.hold = VPadState(); m.hold.buttons = b;
        if (b & kPadUp) m.hold.ly = 30000; else if (b & kPadDown) m.hold.ly = -30000;
        m.holdUntil = now + 120; m.nextAt = now + 400; out = m.hold; };
    bool meSel = gs.arenaSel[hud - 1], huSel = gs.arenaSel[humanHud - 1];
    if (meSel && !huSel) { press(kPadB); return true; }        // human un-readied: undo ours (B = back toggles off)
    if (meSel) return true;                                    // both ready: wait
    if (mine != target) {
        // v0.7.1: straight up/down (works whether or not the list wraps around)
        press(target > mine ? kPadDown : kPadUp);
        return true;
    }
    if (huSel) { press(kPadA); return true; }                  // same slot and the human is ready: ready too
    return true;
}

// ---------------------------------------------------------------- Back Off Barbarian
// Tile button index n_button 0..3 = DIR_UP / DIR_RIGHT / DIR_DOWN / DIR_LEFT. Tile icons (buttons_pc): 0 yellow Y,
// 1 red B, 2 green A, 3 blue X. The KEY_BUTTON_* bindings on PC are the arrow keys (port 0) / WASD etc., and the
// engine turns pad d-pad/stick bits into those Key.isDown codes. We press the matching face button AND d-pad.
// v0.7.2f: the decision itself moved to bobai.h (pure, host-tested): 6-hop survival lookahead against an
// expanding enemy wavefront (faster late in the round), predicted enemy next hops, staying put while calm
// (rapid hops fatigue the knight in game: slower hops/longer cooldown, ~1 s idle recovers), compact-team
// cohesion instead of spreading out, lava as a near-hard avoid, potion fetch only when closest/in time and
// not camped. This driver keeps only presentation: the tap, the pacing between hops (bob_hop_delay_ms is
// the normal interval, shortened when a barbarian is close), the fatigue estimate, the mid-hop wait and logs.
static WORD BobButtons(int button) {
    switch (button & 3) {
    case 0: return kPadY | kPadUp;
    case 1: return kPadB | kPadRight;
    case 2: return kPadA | kPadDown;
    default: return kPadX | kPadLeft;
    }
}

struct BobOv { ULONGLONG holdUntil = 0, nextAt = 0, logAt = 0, diagAt = 0; VPadState hold;
               int lastTx = -999, lastTy = -999; ULONGLONG idleSince = 0, lastHopAt = 0;
               float heat[GameSnapshot::kBobMaxTiles] = {}; ULONGLONG heatAt = 0;
               float fatigue = 0.f; ULONGLONG fatigueAt = 0;         // estimate: +0.30/hop, gone after ~1.5 s idle-ish
               ULONGLONG roundStartAt = 0, movingSince = 0;
               int lastDirX = 0, lastDirY = 0, hops = 0, stays = 0;
               bool roundStarted = false, staying = false, stuckLogged = false; };
static BobOv g_bob[kBotSlotCount];

static int BobIdx(const GameSnapshot& gs, int x, int y) {
    int ix = x - gs.bobMinX, iy = y - gs.bobMinY;
    if (ix < 0 || iy < 0 || ix >= gs.bobW || iy >= gs.bobH) return -1;
    return ix + iy * gs.bobW;
}

static bool BobDrive(int slot, int gamePad, const GameSnapshot& gs, ULONGLONG now, VPadState& out) {
    BobOv& b = g_bob[slot];
    if (!gs.bob) { b = BobOv(); return false; }
    out = VPadState();
    if (now < b.holdUntil) { out = b.hold; return true; }
    if (gs.bobOver || gs.bobW <= 0) return true;
    if (!gs.bobStarted) {   // PC lobby: any key tapped joins the round (f_UpdateJoinGameMonitor)
        b.roundStarted = false; b.roundStartAt = 0;
        if (now >= b.nextAt) { b.hold = VPadState(); b.hold.buttons = kPadA; b.holdUntil = now + 80; b.nextAt = now + 900; out = b.hold; }
        return true;
    }
    if (!b.roundStarted) { b.roundStarted = true; b.roundStartAt = now; }
    // our player actor (port index 0-based = game pad)
    const GameSnapshot::BobActor* me = nullptr; int meIdx = -1;
    for (int i = 0; i < gs.bobActorCount; ++i) { const auto& A = gs.bobActors[i];
        if (A.player && A.port == gamePad) { me = &A; meIdx = i; break; } }
    if (!me) return true;
    if (me->tx != b.lastTx || me->ty != b.lastTy) { b.lastTx = me->tx; b.lastTy = me->ty; b.idleSince = now; b.stuckLogged = false; }
    if (!b.idleSince) b.idleSince = now;
    if (me->moving) { if (!b.movingSince) b.movingSince = now; } else b.movingSince = 0;
    const int mi = BobIdx(gs, me->tx, me->ty);
    // ---- where have we been: a heat map that cools over ~8 s (roaming = prefer tiles we haven't stood on lately)
    if (b.heatAt) {
        float dt = (float)(now - b.heatAt);
        if (dt > 0) {
            if (dt >= 8000.f) memset(b.heat, 0, sizeof(b.heat));
            else { float k = 1.f - dt / 8000.f; for (int i = 0; i < GameSnapshot::kBobMaxTiles; ++i) b.heat[i] *= k; }
            if (mi >= 0) b.heat[mi] += dt / 1000.f * 2.f;
        }
    }
    b.heatAt = now;
    // ---- fatigue estimate: each hop costs, not hopping earns it back (recovered in ~1 s of quiet in game)
    if (b.fatigueAt && now > b.fatigueAt) {
        b.fatigue -= (float)(now - b.fatigueAt) / 1500.f;
        if (b.fatigue < 0) b.fatigue = 0;
    }
    b.fatigueAt = now;
    // ---- translate the snapshot and let the pure core decide
    BobAiActor acts[32]; int nActs = gs.bobActorCount < 32 ? gs.bobActorCount : 32;
    for (int i = 0; i < nActs; ++i) {
        const auto& A = gs.bobActors[i];
        acts[i].x = A.tx; acts[i].y = A.ty; acts[i].px = A.ptx; acts[i].py = A.pty;
        acts[i].prevValid = A.prev; acts[i].player = A.player; acts[i].enemy = A.enemy;
        acts[i].moving = A.moving; acts[i].port = A.port;
    }
    BobAiInput in;
    in.minX = gs.bobMinX; in.minY = gs.bobMinY; in.w = gs.bobW; in.h = gs.bobH;
    in.blocked = gs.bobBlocked; in.lava = gs.bobLava; in.button = gs.bobButton;
    in.heat = b.heat; in.actors = acts; in.actorCount = nActs; in.meIndex = meIdx;
    in.potion = gs.bobPotion; in.potionX = gs.bobPotionX; in.potionY = gs.bobPotionY;
    in.potionLife = gs.bobPotionLife;
    in.elapsedSec = (float)(now - b.roundStartAt) / 1000.f;
    in.idleSec = (float)(now - b.idleSince) / 1000.f;
    in.lastDirX = b.lastDirX; in.lastDirY = b.lastDirY;
    in.hopDelayMs = g_Ini.bobHopDelayMs;
    in.fatigue = b.fatigue;                 // v0.8: cansado = fica e recupera (nucleo decide)
    in.skill = g_BotConfig.bobSkill;        // v0.8: INI bob_skill / menu F7
    BobAiDecision dec = BobDecide(in);
    if (now - b.logAt > 5000) {   // essential, rate limited: proves the driver is running and shows what it decided
        b.logAt = now;
        Log("bots: P%d back off barbarian: at (%d,%d), nearest %d hops, potion %s, %s (hops %d, stays %d, tired %d%%, relogio %.0f)",
            slot + 2, me->tx, me->ty, dec.enemyDistHere,
            gs.bobPotion ? "on the board" : "none", BobReasonName(dec.reason), b.hops, b.stays, (int)(b.fatigue * 100.f), (double)gs.bobTimeSec);
    }
    if (!dec.hop) {
        if (!b.staying) { b.staying = true; ++b.stays; }
        return true;
    }
    if (me->moving && b.movingSince && now - b.movingSince < 700) return true;   // still in the air: don't queue the next hop (it would only add fatigue)
    // pacing: bob_hop_delay_ms is the calm interval; danger shortens it (capped), emergency ignores it
    const int base = g_Ini.bobHopDelayMs;
    ULONGLONG interval;
    if (dec.danger >= 3 || base <= 0) interval = 200;
    else if (dec.danger == 2) interval = (ULONGLONG)(base < 220 ? 220 : base > 500 ? 500 : base);
    else if (dec.danger == 1) interval = (ULONGLONG)(base < 300 ? 300 : base > 900 ? 900 : base);
    else interval = (ULONGLONG)(base < 400 ? 400 : base);
    // v0.8 destravamento: parado ha' mais de 4 s no mesmo tile com barbaro a <=2 hops =
    // travou (vizinho ocupado, tile lido errado...). Forca o pulo que o nucleo escolheu,
    // ignorando ritmo/fadiga desta vez. (Visto no log real: bot preso em (7,-1).)
    bool stuck = dec.danger >= 2 && b.idleSince && now - b.idleSince > 4000;
    if (stuck) {
        interval = 0;
        if (!b.stuckLogged) {
            b.stuckLogged = true;
            Log("bots: P%d back off barbarian: travado ha %d ms com inimigo a %d hops; forcando pulo para (%d,%d)",
                slot + 2, (int)(now - b.idleSince), dec.enemyDistHere, dec.toX, dec.toY);
        }
    }
    if (!stuck && dec.danger < 2 && b.fatigue > 0.65f && b.lastHopAt && now - b.lastHopAt < 1000) return true;   // tired: take the second to recover
    if (!stuck && b.lastHopAt && now - b.lastHopAt < interval) return true;                                      // wait between hops
    b.staying = false;
    b.lastHopAt = now; ++b.hops;
    b.fatigue += 0.30f; if (b.fatigue > 1.f) b.fatigue = 1.f;
    b.lastDirX = dec.toX > me->tx ? 1 : dec.toX < me->tx ? -1 : 0;
    b.lastDirY = dec.toY > me->ty ? 1 : dec.toY < me->ty ? -1 : 0;
    b.hold = VPadState(); b.hold.buttons = BobButtons(dec.button);
    b.holdUntil = now + 70; b.nextAt = now + 160;    // tap = fresh edge
    out = b.hold;
    if (now - b.diagAt > 4000 || b.hops == 1) { b.diagAt = now; LogDiag("bots: P%d back off barbarian: hop to (%d,%d) button %d (score %d, danger %d, %s)", slot + 2, dec.toX, dec.toY, dec.button, (int)dec.score, dec.danger, BobReasonName(dec.reason)); }
    return true;
}

bool BotMenuDrive(int slot, int gamePad, const GameSnapshot& gs, ULONGLONG now, VPadState& out) {
    out = VPadState();
    if (gs.bob) return BobDrive(slot, gamePad, gs, now, out);
    if (gs.inLevel) return false;
    if (MapHold(slot, now, out)) return true;
    if (MapDrive(slot, gamePad, gs, now, out)) { MapHold(slot, now, out); return true; }
    if (ArenaMenuDrive(slot, gamePad, gs, now, out)) return true;
    return false;
}

} // namespace castlebots
