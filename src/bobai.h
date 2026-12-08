#pragma once
// v0.7.2f: pure Back Off Barbarian decision core (host-testable, no windows.h / game types).
// botmenu.cpp translates the GameSnapshot into BobAiInput and applies the result (pacing,
// fatigue, button taps); everything about *where* to hop lives here so tests/bobtest.cpp
// can exercise real scenarios on the host.
//
// What changed vs the old 1-step greedy scorer (v0.7.0-v0.7.2):
//  - Multi-hop survival lookahead: the candidate tile must have a continuation for up to
//    6 hops against an expanding enemy wavefront (enemy speed grows with round time, like
//    the game's star timer). Dead-end pockets that a 1-step score loves are rejected.
//  - Enemy intent: each enemy's next hop is predicted (neighbour closest to the nearest
//    player) and tiles it is heading for are penalised; the previous-tile map of a moving
//    enemy is kept as a smaller term.
//  - Non-linear safety: enemy distance 1/2 is far worse than 3/4 (a missed stomp speeds
//    that enemy up permanently, and distance 2 is where stomps get set up).
//  - Staying put is a first-class move while calm (distance >= 3 and no clearly better
//    tile): rapid hops fatigue the knight (slower hops, longer cooldown in game), the
//    energy comes back after ~1 s idle, so wandering when nobody is near only tires the
//    bot and can lap the enemy train. The caller tracks the fatigue estimate.
//  - Team cohesion instead of spreading out: tiles 2-3 hops from a teammate get a small
//    bonus (a compact group keeps the barbarian horde compact too); only stepping right
//    next to a teammate (blocking their hops) is penalised.
//  - Lava is a near-hard avoid (only taken if every alternative is worse/deadly).
//  - No pull to the board centre: top play circles the edges; the lookahead, not a centre
//    bias, keeps the bot out of corners.
// v0.8 additions:
//  - Fatigue-aware patience: the driver tracks the knight's hop fatigue; tired bots favour
//    staying (recovering) and need a clearly better tile before spending a hop when merely
//    cautious (enemy 3 hops away).
//  - Two-hop enemy intent + momentum: late in the round barbarians keep pace, so tiles an
//    enemy can reach in 2 hops while closing on a player (and the straight continuation of
//    a moving enemy's hop) are penalised below the already-feared next-hop tiles.
//  - Skill-scaled lookahead: depth 5..8 by skill (and round time); low-skill bots also skip
//    contested potion fetches. The driver can force a hop when a bot is stuck (see botmenu).
namespace castlebots {

static const int kBobAiMaxTiles = 400;   // must match GameSnapshot::kBobMaxTiles
static const int kBobAiLookahead = 6;    // player hops evaluated per candidate

struct BobAiActor {
    int x = 0, y = 0;          // tile (destination while moving, as read from the game)
    int px = 0, py = 0;        // previous tile (origin while moving)
    bool prevValid = false;
    bool player = false, enemy = false, moving = false;
    int port = -1;
};

struct BobAiInput {
    int minX = 0, minY = 0, w = 0, h = 0;
    const unsigned char* blocked = nullptr;   // w*h, 1 = no tile / collision
    const unsigned char* lava = nullptr;      // w*h, 1 = lava graphic
    const unsigned char* button = nullptr;    // w*h, tile n_button 0..3
    const float* heat = nullptr;              // w*h per-bot visit heat (optional)
    const BobAiActor* actors = nullptr;
    int actorCount = 0;
    int meIndex = -1;                         // index into actors
    bool potion = false; int potionX = 0, potionY = 0; float potionLife = -1.f;
    float elapsedSec = -1.f;                  // round time (caller-tracked), -1 unknown
    float idleSec = 0.f;                      // seconds standing on the current tile
    int lastDirX = 0, lastDirY = 0;           // last hop direction (inertia), 0 = none
    int hopDelayMs = 1000;                    // ini pacing, only for potion timing here
    float fatigue = 0.f;                      // driver estimate 0..1 (v0.8: tired = stay & recover)
    int skill = 70;                           // 0..100 (ini bob_skill / menu): lookahead depth & caution
    int lookahead = 0;                        // 0 = auto (skill/elapsed), else forced 4..8 player hops
};

enum BobAiReason {
    kBobStayCalm = 0,      // safe where it stands; no reason to spend energy hopping
    kBobStayNowhere,       // no walkable neighbour at all
    kBobStayUnsafe,        // every hop lands next to a barbarian; standing is as good
    kBobFlee,              // barbarian 2 hops away: move now
    kBobFetch,             // heading for the revive potion
    kBobCaution,           // barbarian 3 hops away and a clearly better tile exists
    kBobEmergency          // barbarian on/next to our tile: hop at once
};

struct BobAiDecision {
    bool hop = false;
    int toX = 0, toY = 0, button = 0;
    int danger = 0;                 // 0 calm, 1 caution, 2 danger, 3 emergency (for pacing)
    int reason = kBobStayCalm;
    float score = 0.f, stayScore = 0.f;
    int enemyDistHere = 99;         // BFS hops from the nearest barbarian to our tile
    bool fetching = false;
};

inline const char* BobReasonName(int r) {
    switch (r) {
    case kBobStayNowhere: return "standing (nowhere to hop)";
    case kBobStayUnsafe: return "standing (every hop unsafe)";
    case kBobFlee: return "fleeing";
    case kBobFetch: return "fetching the potion";
    case kBobCaution: return "moving early";
    case kBobEmergency: return "emergency hop";
    default: return "standing (calm)";
    }
}

namespace bobai_detail {
static const int kDX[4] = { 0, 1, 0, -1 };
static const int kDY[4] = { -1, 0, 1, 0 };

inline int Idx(const BobAiInput& in, int x, int y) {
    int ix = x - in.minX, iy = y - in.minY;
    if (ix < 0 || iy < 0 || ix >= in.w || iy >= in.h) return -1;
    return ix + iy * in.w;
}
inline bool Walkable(const BobAiInput& in, int i) {
    return i >= 0 && i < kBobAiMaxTiles && in.blocked && !in.blocked[i];
}
inline void Bfs(const BobAiInput& in, int sx, int sy, int* dist) {
    for (int i = 0; i < kBobAiMaxTiles; ++i) dist[i] = -1;
    int s = Idx(in, sx, sy);
    if (!Walkable(in, s)) return;
    int q[kBobAiMaxTiles]; int h = 0, t = 0;
    q[t++] = s; dist[s] = 0;
    while (h < t) {
        int c = q[h++];
        int cx = c % in.w + in.minX, cy = c / in.w + in.minY;
        for (int d = 0; d < 4; ++d) {
            int n = Idx(in, cx + kDX[d], cy + kDY[d]);
            if (!Walkable(in, n) || dist[n] >= 0) continue;
            dist[n] = dist[c] + 1; q[t++] = n;
        }
    }
}
inline void BfsMulti(const BobAiInput& in, const int* srcIdx, int nSrc, int* dist) {
    for (int i = 0; i < kBobAiMaxTiles; ++i) dist[i] = -1;
    int q[kBobAiMaxTiles]; int h = 0, t = 0;
    for (int i = 0; i < nSrc; ++i) {
        int s = srcIdx[i];
        if (Walkable(in, s) && dist[s] < 0) { dist[s] = 0; q[t++] = s; }
    }
    while (h < t) {
        int c = q[h++];
        int cx = c % in.w + in.minX, cy = c / in.w + in.minY;
        for (int d = 0; d < 4; ++d) {
            int n = Idx(in, cx + kDX[d], cy + kDY[d]);
            if (!Walkable(in, n) || dist[n] >= 0) continue;
            dist[n] = dist[c] + 1; q[t++] = n;
        }
    }
}
} // namespace bobai_detail

inline BobAiDecision BobDecide(const BobAiInput& in) {
    using namespace bobai_detail;
    BobAiDecision dec;
    if (in.w <= 0 || in.h <= 0 || !in.blocked || in.meIndex < 0 || !in.actors ||
        in.meIndex >= in.actorCount) return dec;
    const BobAiActor& me = in.actors[in.meIndex];
    const int meI = Idx(in, me.x, me.y);
    if (meI < 0) return dec;

    // Enemy speed vs our hop cadence grows over the round (the game's timer stars:
    // faster after ~1:05, much faster from ~1:45). enemyAdvance = enemy hops per our hop.
    float adv = 0.85f;
    if (in.elapsedSec >= 105.f) adv = 1.05f;
    else if (in.elapsedSec >= 60.f) adv = 0.85f;
    else if (in.elapsedSec >= 0.f) adv = 0.65f;

    // v0.8: lookahead depth from skill/round time (forced value wins when given).
    const int skill = in.skill < 0 ? 0 : in.skill > 100 ? 100 : in.skill;
    int laMax = in.lookahead;
    if (laMax <= 0) {
        laMax = skill >= 85 ? 8 : skill >= 50 ? 6 : 5;
        if (in.elapsedSec >= 90.f && laMax < 6) laMax = 6;
    }
    if (laMax < 4) laMax = 4;
    if (laMax > 8) laMax = 8;

    int dE[kBobAiMaxTiles], dEp[kBobAiMaxTiles], dPot[kBobAiMaxTiles];
    int dPall[kBobAiMaxTiles], dOther[kBobAiMaxTiles];
    for (int i = 0; i < kBobAiMaxTiles; ++i) { dE[i] = 99; dEp[i] = 99; dPot[i] = -1; }
    int tmp[kBobAiMaxTiles];
    int playerSrc[kBobAiMaxTiles]; int nPlayerSrc = 0;
    int otherSrc[kBobAiMaxTiles]; int nOtherSrc = 0;
    bool occPlayer[kBobAiMaxTiles] = {};
    bool threatNext[kBobAiMaxTiles] = {};
    bool threat2[kBobAiMaxTiles] = {};         // v0.8: enemy can hop here in 2 hops, closing in
    bool threatMomentum[kBobAiMaxTiles] = {};  // v0.8: straight continuation of a moving enemy
    for (int i = 0; i < in.actorCount; ++i) {
        const BobAiActor& A = in.actors[i];
        int ai = Idx(in, A.x, A.y);
        if (A.player) {
            if (ai >= 0) {
                occPlayer[ai] = true;
                playerSrc[nPlayerSrc++] = ai;
                if (i != in.meIndex) otherSrc[nOtherSrc++] = ai;
            }
            continue;
        }
        if (!A.enemy) continue;
        if (Walkable(in, ai)) {
            Bfs(in, A.x, A.y, tmp);
            for (int k = 0; k < kBobAiMaxTiles; ++k) if (tmp[k] >= 0 && tmp[k] < dE[k]) dE[k] = tmp[k];
        }
        if (A.prevValid && (A.px != A.x || A.py != A.y)) {
            Bfs(in, A.px, A.py, tmp);
            for (int k = 0; k < kBobAiMaxTiles; ++k) if (tmp[k] >= 0 && tmp[k] < dEp[k]) dEp[k] = tmp[k];
        }
    }
    BfsMulti(in, playerSrc, nPlayerSrc, dPall);
    BfsMulti(in, otherSrc, nOtherSrc, dOther);
    occPlayer[meI] = false;   // our own tile is free to move back onto in the lookahead

    // Predicted next hop per enemy: the neighbour (or staying) closest to the nearest
    // player. Ties mark every equally good tile.
    for (int i = 0; i < in.actorCount; ++i) {
        const BobAiActor& A = in.actors[i];
        if (!A.enemy) continue;
        int opts[5]; int nOpts = 0;
        int ai = Idx(in, A.x, A.y);
        if (ai < 0) continue;
        opts[nOpts++] = ai;
        for (int d = 0; d < 4; ++d) {
            int n = Idx(in, A.x + kDX[d], A.y + kDY[d]);
            if (Walkable(in, n)) opts[nOpts++] = n;
        }
        int best = 1 << 30;
        for (int o = 0; o < nOpts; ++o) { int v = dPall[opts[o]] >= 0 ? dPall[opts[o]] : 99; if (v < best) best = v; }
        for (int o = 0; o < nOpts; ++o) { int v = dPall[opts[o]] >= 0 ? dPall[opts[o]] : 99; if (v == best) threatNext[opts[o]] = true; }
    }

    // v0.8: second-order intent. Late in the round enemies hop about as often as we do
    // (adv >= 0.85), so a tile an enemy reaches in 2 hops *while closing at least 3 hops
    // on the nearest player* is already dangerous ground to commit to.
    if (adv >= 0.85f) {
        for (int i = 0; i < in.actorCount; ++i) {
            const BobAiActor& A = in.actors[i];
            if (!A.enemy) continue;
            int ai = Idx(in, A.x, A.y);
            if (ai < 0 || !Walkable(in, ai)) continue;
            int eClose = dPall[ai] >= 0 ? dPall[ai] : 99;
            Bfs(in, A.x, A.y, tmp);
            for (int k = 0; k < kBobAiMaxTiles; ++k) {
                if (tmp[k] != 2 || threatNext[k] || !Walkable(in, k)) continue;
                int dp = dPall[k];
                if (dp >= 0 && dp + 2 < eClose) threat2[k] = true;
            }
        }
    }
    // v0.8: a moving enemy tends to keep its line; the tile straight ahead of its hop is
    // where it lands next when that tile also advances it (already covered when it is the
    // unique best tile, hence the smaller penalty in tileScore).
    for (int i = 0; i < in.actorCount; ++i) {
        const BobAiActor& A = in.actors[i];
        if (!A.enemy || !A.prevValid || (A.px == A.x && A.py == A.y)) continue;
        int mi = Idx(in, A.x + (A.x - A.px), A.y + (A.y - A.py));
        if (Walkable(in, mi)) threatMomentum[mi] = true;
    }

    // ---- potion fetch: only if we are the closest player, can arrive before it
    //      expires, and nobody is camping its tile.
    const int deHere = dE[meI];
    dec.enemyDistHere = deHere;
    bool fetch = false; int potDist = -1;
    if (in.potion) {
        int pi = Idx(in, in.potionX, in.potionY);
        if (Walkable(in, pi)) {
            Bfs(in, in.potionX, in.potionY, dPot);
            potDist = dPot[meI];
            if (potDist > 0 && dE[pi] >= 2) {
                int best = 1 << 30;
                for (int i = 0; i < in.actorCount; ++i) {
                    const BobAiActor& A = in.actors[i];
                    if (!A.player || i == in.meIndex) continue;
                    int ti = Idx(in, A.x, A.y);
                    if (ti < 0 || dPot[ti] < 0) continue;
                    int dv = dPot[ti] * 2 + (A.port < me.port ? 1 : 0);
                    if (dv < best) best = dv;
                }
                bool closest = potDist * 2 + 1 <= best + 1;
                int hopMs = in.hopDelayMs < 300 ? 300 : in.hopDelayMs;
                if (hopMs > 1000) hopMs = 1000;
                float hopSec = hopMs / 1000.f + 0.3f;
                bool inTime = in.potionLife < 0 || in.potionLife > potDist * hopSec - 0.2f;
                fetch = closest && inTime;
            }
        }
    }
    if (fetch && skill < 25 && deHere < 4) fetch = false;   // v0.8: low skill doesn't contest potions at arm's reach

    auto safeAtStep = [&](int i, int step) -> bool {
        if (!Walkable(in, i) || occPlayer[i]) return false;
        if (in.lava && in.lava[i]) return false;
        return (float)dE[i] > (float)step * adv;
    };
    // Deepest step (1..kBobAiLookahead) reachable from tile (x,y) through tiles an
    // expanding enemy wavefront cannot have reached yet; mobility = tiles on that frontier.
    // margin = best achievable (enemy distance - wavefront) at the deepest frontier: a path
    // that merely dances at 2-3 hops from a barbarian has margin ~0 even when it "survives";
    // a path that breaks away into open space has margin several hops. Rewarding the margin
    // (not just survival) is what stops the bot pacing in place in front of the horde.
    auto lookahead = [&](int x, int y, int& depth, int& mobility, float& margin) {
        depth = 0; mobility = 0; margin = -3.f;
        int s = Idx(in, x, y);
        if (s < 0) return;
        auto deC = [&](int i) { return dE[i] > 12 ? 12.f : (float)dE[i]; };
        margin = deC(s) - adv;
        if (!safeAtStep(s, 1)) return;
        bool cur[kBobAiMaxTiles] = {}, nxt[kBobAiMaxTiles] = {};
        float curM[kBobAiMaxTiles], nxtM[kBobAiMaxTiles];
        for (int i = 0; i < kBobAiMaxTiles; ++i) { curM[i] = -1e9f; nxtM[i] = -1e9f; }
        cur[s] = true; curM[s] = margin; depth = 1; mobility = 1;
        for (int step = 2; step <= laMax; ++step) {
            for (int i = 0; i < kBobAiMaxTiles; ++i) { nxt[i] = false; nxtM[i] = -1e9f; }
            int cnt = 0;
            for (int c = 0; c < kBobAiMaxTiles; ++c) if (cur[c]) {
                int cx = c % in.w + in.minX, cy = c / in.w + in.minY;
                for (int d = -1; d < 4; ++d) {   // d=-1: staying put also counts as a step
                    int nx = d < 0 ? cx : cx + kDX[d], ny = d < 0 ? cy : cy + kDY[d];
                    int ni = Idx(in, nx, ny);
                    if (ni < 0 || !safeAtStep(ni, step)) continue;
                    float m = curM[c] < deC(ni) - (float)step * adv ? curM[c] : deC(ni) - (float)step * adv;
                    if (m > nxtM[ni]) nxtM[ni] = m;
                    if (!nxt[ni]) { nxt[ni] = true; ++cnt; }
                }
            }
            if (!cnt) break;
            depth = step; mobility = cnt;
            float bestM = -1e9f;
            for (int i = 0; i < kBobAiMaxTiles; ++i) { cur[i] = nxt[i]; curM[i] = nxtM[i]; if (nxt[i] && nxtM[i] > bestM) bestM = nxtM[i]; }
            margin = bestM;
        }
    };
    // Open room around a tile: walkable tiles within 3 hops. Corners/pockets score low even
    // when today's (early-round, slow) wavefront would let the bot out again: enemies speed
    // up as the round goes on, and a corner that is escapable now is a trap later.
    auto roomAround = [&](int x, int y) -> int {
        int s = Idx(in, x, y);
        if (s < 0) return 0;
        int dist[kBobAiMaxTiles]; int q[kBobAiMaxTiles]; int h = 0, t = 0, cnt = 0;
        for (int i = 0; i < kBobAiMaxTiles; ++i) dist[i] = -1;
        dist[s] = 0; q[t++] = s;
        while (h < t) {
            int c = q[h++];
            if (dist[c] > 3) continue;
            ++cnt;
            if (dist[c] == 3) continue;
            int cx = c % in.w + in.minX, cy = c / in.w + in.minY;
            for (int d = 0; d < 4; ++d) {
                int n = Idx(in, cx + kDX[d], cy + kDY[d]);
                if (!Walkable(in, n) || (in.lava && in.lava[n]) || dist[n] >= 0) continue;
                dist[n] = dist[c] + 1; q[t++] = n;
            }
        }
        return cnt;
    };

    auto tileScore = [&](int x, int y, bool isStay, int dirX, int dirY) -> float {
        int i = Idx(in, x, y);
        if (i < 0) return -1e9f;
        int de = dE[i];
        float sc = 0.f;
        if (de == 0) sc -= 600.f;
        else if (de == 1) sc -= 280.f;
        else if (de == 2) sc -= 120.f;
        else if (de == 3) sc -= 35.f;
        else if (de == 4) sc -= 8.f;
        else sc += (float)(de > 8 ? 8 : de) * 3.f;
        if (dEp[i] <= 1) sc -= 35.f;              // a moving barbarian just came from here
        if (threatNext[i]) sc -= 170.f;           // a barbarian is predicted to hop here next
        else if (threat2[i]) sc -= 55.f;          // v0.8: reachable in 2 enemy hops, closing fast
        if (threatMomentum[i] && !threatNext[i]) sc -= 30.f;  // v0.8: enemy keeps its line
        if (in.lava && in.lava[i]) sc -= 240.f;   // near-hard avoid; last resort only
        int exits = 0;
        for (int e = 0; e < 4; ++e) if (Walkable(in, Idx(in, x + kDX[e], y + kDY[e]))) ++exits;
        sc -= (float)(4 - exits) * 7.f;
        if (exits <= 1) sc -= 18.f;
        int laDepth = 0, laMob = 0; float laMargin = -3.f;
        lookahead(x, y, laDepth, laMob, laMargin);
        if (laDepth >= laMax) sc += 90.f + (float)(laMob > 8 ? 8 : laMob) * 2.f;
        else sc -= (float)(laMax - laDepth) * 85.f;
        float mg = laMargin < -3.f ? -3.f : laMargin > 6.f ? 6.f : laMargin;
        sc += mg * 7.f;                            // break away into space, don't dance in place
        sc += (float)roomAround(x, y) * 1.0f;      // open tiles over corners/pockets
        if (in.heat) sc -= in.heat[i] * 6.f;
        int nd = dOther[i] >= 0 ? dOther[i] : 99;
        if (nd == 1) sc -= 10.f;                  // right beside a teammate: blocks their hops
        else if (nd == 2 || nd == 3) sc += 6.f;   // compact group keeps the horde compact
        else if (nd >= 7) sc -= 4.f;              // drifting far from everyone splits the horde
        if (!isStay && (dirX != 0 || dirY != 0) && dirX == in.lastDirX && dirY == in.lastDirY) sc += 6.f;
        if (fetch && dPot[i] >= 0) {
            int closing = potDist - dPot[i];
            if (closing > 0) {
                float term = (float)closing * (de >= 3 ? 34.f : 8.f);
                sc += term > 140.f ? 140.f : term;
            }
            if (x == in.potionX && y == in.potionY) sc += de >= 3 ? 130.f : de == 2 ? 70.f : 0.f;
        }
        return sc;
    };

    // v0.8: a tired knight recovers by standing; the longer it has already stood here,
    // the less wandering is worth. (The driver estimates fatigue from hop cadence.)
    float stayScore = tileScore(me.x, me.y, true, 0, 0) - in.idleSec * 20.f + in.fatigue * 35.f;
    dec.stayScore = stayScore;

    int bestBtn = -1; float bestScore = -1e9f; int bestX = 0, bestY = 0, bestDe = 0;
    for (int d = 0; d < 4; ++d) {
        int nx = me.x + kDX[d], ny = me.y + kDY[d];
        int ni = Idx(in, nx, ny);
        if (!Walkable(in, ni) || dE[ni] == 0) continue;
        bool occupied = false;
        for (int i = 0; i < in.actorCount; ++i) {
            const BobAiActor& A = in.actors[i];
            if (i == in.meIndex) continue;
            if (A.x == nx && A.y == ny) occupied = true;
            if (A.prevValid && A.px == nx && A.py == ny) occupied = true;
        }
        if (occupied) continue;
        float score = tileScore(nx, ny, false, kDX[d], kDY[d]);
        if (score > bestScore) {
            bestScore = score; bestX = nx; bestY = ny; bestDe = dE[ni];
            bestBtn = in.button ? in.button[ni] : 0;
        }
    }

    dec.danger = deHere <= 1 ? 3 : deHere == 2 ? 2 : deHere == 3 ? 1 : 0;
    if (bestBtn < 0) { dec.reason = kBobStayNowhere; dec.score = stayScore; return dec; }
    dec.score = bestScore;

    auto chooseHop = [&](int reason, int danger) {
        dec.hop = true; dec.toX = bestX; dec.toY = bestY; dec.button = bestBtn;
        dec.reason = reason; dec.danger = danger;
        dec.fetching = fetch && potDist > 0 && dPot[Idx(in, bestX, bestY)] >= 0 &&
                       dPot[Idx(in, bestX, bestY)] < potDist;
    };
    bool allUnsafe = bestDe <= 1;
    if (deHere <= 1) {   // on or next to our tile: always move. Even a tile next to a barbarian
        chooseHop(kBobEmergency, 3); return dec;   // beats standing still: our hops are much
    }                                              // faster than theirs, so keep hopping between theirs.
    if (fetch && potDist > 0) { chooseHop(kBobFetch, dec.danger == 0 ? 1 : dec.danger); return dec; }
    if (deHere == 2) {
        if (allUnsafe && stayScore >= bestScore - 25.f) { dec.reason = kBobStayUnsafe; return dec; }
        chooseHop(kBobFlee, 2); return dec;
    }
    // v0.8: caution needs a clearly better tile; the bar drops with skill and rises with
    // fatigue (hopping tired only makes the next hops slower).
    float cautionNeed = (float)(40 - skill / 4) + in.fatigue * 45.f;
    if (deHere == 3 && bestScore > stayScore + cautionNeed) { chooseHop(kBobCaution, 1); return dec; }
    dec.reason = kBobStayCalm;   // danger 0 (de>=4 / no enemy) or de==3 with no better tile
    if (deHere >= 4) dec.danger = 0;
    dec.score = stayScore;
    return dec;
}

} // namespace castlebots
