// Teste host (Linux, g++ nativo) da IA do Back Off Barbarian (src/bobai.h, logica pura).
// Compilar: g++ -std=c++17 -I../src bobtest.cpp -o /tmp/bobtest && /tmp/bobtest
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bobai.h"

using namespace castlebots;

static int g_fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++g_fails; printf("FALHOU linha %d: ", __LINE__); printf(__VA_ARGS__); putchar('\n'); } } while (0)

// Fixture simples: tabuleiro todo bloqueado, a gente abre tiles com rect/open.
struct Fixture {
    unsigned char blocked[400] = {};
    unsigned char lava[400] = {};
    unsigned char button[400] = {};
    BobAiActor acts[8];
    int nActs = 0, meIdx = -1;
    BobAiDecision run(int w, int h, float elapsed = 10.f, float fatigue = 0.f, int skill = 70, int lookahead = 0) {
        BobAiInput in;
        in.minX = 0; in.minY = 0; in.w = w; in.h = h;
        in.blocked = blocked; in.lava = lava; in.button = button;
        in.actors = acts; in.actorCount = nActs; in.meIndex = meIdx;
        in.elapsedSec = elapsed; in.fatigue = fatigue; in.skill = skill; in.lookahead = lookahead;
        return BobDecide(in);
    }
    void openAll(int w, int h) { for (int i = 0; i < w * h; ++i) blocked[i] = 0; }
    void block(int w, int x, int y) { blocked[x + y * w] = 1; }
    int add(bool player, int x, int y, int port = -1, int px = 0, int py = 0, bool prev = false, bool moving = false) {
        BobAiActor& A = acts[nActs];
        A = BobAiActor{};
        A.player = player; A.enemy = !player; A.x = x; A.y = y; A.port = port;
        A.px = px; A.py = py; A.prevValid = prev; A.moving = moving;
        return nActs++;
    }
};

int main() {
    // 1) Longe do perigo: fica parado (recupera fadiga; vagabundear so cansa e pode dar a volta no trem).
    {
        Fixture f; f.openAll(7, 7);
        f.meIdx = f.add(true, 3, 3, 0);
        f.add(false, 0, 0);
        BobAiDecision d = f.run(7, 7);
        CHECK(!d.hop, "de=6 deveria ficar parado, pulou para (%d,%d) reason %d", d.toX, d.toY, d.reason);
        CHECK(d.reason == kBobStayCalm, "esperava stay calm, reason %d", d.reason);
    }
    // Sem inimigos: parado tambem.
    {
        Fixture f; f.openAll(7, 7);
        f.meIdx = f.add(true, 3, 3, 0);
        BobAiDecision d = f.run(7, 7);
        CHECK(!d.hop, "sem inimigos nao deveria pular");
    }
    // 2) Inimigo a 2 hops: foge para tile a >=3 hops dele (nunca para cima do inimigo nem fica).
    {
        Fixture f; f.openAll(9, 5);
        for (int i = 0; i < 45; ++i) f.button[i] = (unsigned char)(i & 3);
        f.meIdx = f.add(true, 4, 2, 0);
        f.add(false, 4, 0);
        BobAiDecision d = f.run(9, 5);
        int manh = abs(d.toX - 4) + abs(d.toY - 0);
        CHECK(d.hop, "de=2 deveria fugir");
        CHECK(manh >= 3, "fuga deveria terminar a >=3 hops do inimigo, foi (%d,%d) manh=%d reason=%d", d.toX, d.toY, manh, d.reason);
        CHECK(d.button == f.button[d.toX + d.toY * 9], "button retornado %d != button do tile %d", d.button, f.button[d.toX + d.toY * 9]);
        CHECK(d.danger == 2, "danger em fuga de de=2 deveria ser 2, foi %d", d.danger);
    }
    // 3) Pocket sem saida ao sul (corredor ate o fim): inimigo a nordeste a 2 hops, sul e oeste
    //    empatam na distancia imediata (3), mas no fim de round so o oeste sobrevive a 6 hops
    //    de onda expansiva; o corredor morre no 4o hop. O bot nao pode entrar no pocket.
    {
        Fixture f; f.openAll(7, 6);
        for (int y = 3; y < 6; ++y) { f.block(7, 2, y); f.block(7, 4, y); }   // corredor x=3, y3..5 sem saida
        f.meIdx = f.add(true, 3, 2, 0);
        f.add(false, 4, 1);
        BobAiDecision early = f.run(7, 6, 10.f);
        BobAiDecision late = f.run(7, 6, 120.f);
        CHECK(late.hop, "de=2 deveria fugir no fim do round");
        CHECK(!(late.toX == 3 && late.toY == 3), "fim de round nao pode entrar no pocket: (%d,%d)", late.toX, late.toY);
        CHECK(!(early.hop && early.toX == 3 && early.toY == 3), "inicio tambem nao entra no pocket: (%d,%d)", early.toX, early.toY);
    }
    // 4) Previsao do proximo pulo: um inimigo ja caiu no nosso tile (de=0, emergencia).
    //    Norte e sul sao ambos de=1, mas o inimigo do norte esta previsto para pular para o
    //    tile do norte; o do sul esta indo para o companheiro ao lado dele, e o de cima de nos
    //    esta indo para o companheiro a leste. Entre os tiles ruins, foge para o sul.
    {
        Fixture f;
        for (int i = 0; i < 25; ++i) f.blocked[i] = 1;
        for (int y = 0; y < 5; ++y) f.blocked[2 + y * 5] = 0;   // coluna x=2
        f.blocked[3 + 2 * 5] = 0;                               // (3,2): companheiro a leste
        f.blocked[3 + 4 * 5] = 0;                               // (3,4): companheiro a sudeste
        f.meIdx = f.add(true, 2, 2, 0);
        f.add(false, 2, 2);                                     // em cima de nos
        f.add(false, 2, 0);                                     // norte: proximo pulo = (2,1)
        f.add(false, 2, 4);                                     // sul: proximo pulo = (3,4) (companheiro)
        f.add(true, 3, 2, 1);
        f.add(true, 3, 4, 2);
        BobAiDecision d = f.run(5, 5);
        CHECK(d.hop && d.reason == kBobEmergency, "de=0 deveria ser emergencia; hop=%d reason=%d", (int)d.hop, d.reason);
        CHECK(d.toX == 2 && d.toY == 3, "deveria escolher o sul (2,3) nao previsto; foi (%d,%d)", d.toX, d.toY);
    }
    // 5a) Pocao livre e segura a 3 hops, sozinho como mais proximo: vai buscar (pula em direcao a ela).
    {
        Fixture f; f.openAll(9, 5);
        f.meIdx = f.add(true, 2, 2, 0);
        f.add(false, 0, 0);
        BobAiInput dummy; (void)dummy;
        // potion via run(): refaz com potion preenchida
        BobAiInput in;
        in.minX = 0; in.minY = 0; in.w = 9; in.h = 5;
        in.blocked = f.blocked; in.lava = f.lava; in.button = f.button;
        in.actors = f.acts; in.actorCount = f.nActs; in.meIndex = f.meIdx;
        in.elapsedSec = 10.f; in.potion = true; in.potionX = 5; in.potionY = 2; in.potionLife = 20.f;
        BobAiDecision d = BobDecide(in);
        CHECK(d.fetching, "deveria estar buscando a pocao (closest, no tempo, tile seguro)");
        CHECK(d.hop && d.toX == 3 && d.toY == 2, "deveria pular para leste em direcao a pocao; foi hop=%d (%d,%d)", (int)d.hop, d.toX, d.toY);
    }
    // 5b) Pocao colada num inimigo (tile da pocao a 1 hop dele): nao busca.
    {
        Fixture f; f.openAll(9, 5);
        f.meIdx = f.add(true, 2, 2, 0);
        f.add(false, 4, 3);   // do lado da pocao (4,2)
        BobAiInput in;
        in.minX = 0; in.minY = 0; in.w = 9; in.h = 5;
        in.blocked = f.blocked; in.lava = f.lava; in.button = f.button;
        in.actors = f.acts; in.actorCount = f.nActs; in.meIndex = f.meIdx;
        in.elapsedSec = 10.f; in.potion = true; in.potionX = 4; in.potionY = 2; in.potionLife = 20.f;
        BobAiDecision d = BobDecide(in);
        CHECK(!d.fetching, "pocao vigiada a 1 hop nao pode ser buscada");
        CHECK(!(d.hop && d.toX == 3 && d.toY == 2), "nem pular para a tile vizinha da pocao vigiada");
    }
    // 5c) Companheiro mais perto da pocao: este bot nao busca (quem busca e o mais perto).
    {
        Fixture f; f.openAll(9, 5);
        f.meIdx = f.add(true, 1, 2, 0);
        f.add(true, 4, 2, 1);
        f.add(false, 0, 0);
        BobAiInput in;
        in.minX = 0; in.minY = 0; in.w = 9; in.h = 5;
        in.blocked = f.blocked; in.lava = f.lava; in.button = f.button;
        in.actors = f.acts; in.actorCount = f.nActs; in.meIndex = f.meIdx;
        in.elapsedSec = 10.f; in.potion = true; in.potionX = 5; in.potionY = 2; in.potionLife = 20.f;
        BobAiDecision d = BobDecide(in);
        CHECK(!d.fetching, "companheiro mais perto busca a pocao, nao este bot");
    }
    // 6) Lava: com a mesma distancia do inimigo, nunca prefere o tile de lava.
    {
        Fixture f; f.openAll(9, 5);
        f.lava[3 + 2 * 9] = 1;   // (3,2) leste, de=3
        f.meIdx = f.add(true, 2, 2, 0);
        f.add(false, 2, 0);      // norte a 2 hops: foge
        BobAiDecision d = f.run(9, 5);
        CHECK(d.hop, "de=2 deveria pular");
        CHECK(!(d.toX == 3 && d.toY == 2), "nao pode escolher o tile de lava (3,2); foi (%d,%d)", d.toX, d.toY);
    }
    // 7) Coesao: empate norte/sul em distancia do inimigo; o norte fica a 2 hops do companheiro
    //    (grupo compacto mantem a horda compacta) e o sul a 4. Escolhe o norte.
    {
        Fixture f; f.openAll(9, 5);
        f.block(9, 5, 2);        // leste bloqueado para nao vencer no de=5
        f.meIdx = f.add(true, 4, 2, 0);
        f.add(true, 6, 1, 1);
        f.add(false, 1, 2);      // oeste a 3 hops: caution move se houver tile melhor
        BobAiDecision d = f.run(9, 5);
        CHECK(d.hop && d.toX == 4 && d.toY == 1, "empate norte/sul: coesao manda ir para o norte (4,1); foi hop=%d (%d,%d)", (int)d.hop, d.toX, d.toY);
    }
    // 8) Emergencia: inimigo no tile vizinho (de=1) pula na hora, para o tile mais longe possivel.
    {
        Fixture f; f.openAll(9, 5);
        f.meIdx = f.add(true, 4, 2, 0);
        f.add(false, 4, 3);
        BobAiDecision d = f.run(9, 5);
        CHECK(d.hop && d.reason == kBobEmergency && d.danger == 3, "de=1 deveria ser pulo de emergencia; hop=%d reason=%d danger=%d", (int)d.hop, d.reason, d.danger);
        int manh = abs(d.toX - 4) + abs(d.toY - 3);
        CHECK(manh >= 2 && !(d.toX == 4 && d.toY == 2), "fuga de emergencia deveria sair do tile e do alcance imediato; manh=%d para (%d,%d)", manh, d.toX, d.toY);
    }
    // 9) Inimigo em movimento: o tile de tras dele (prev) perde pontos; a fuga nao vai para tras dele.
    {
        Fixture f; f.openAll(9, 5);
        f.meIdx = f.add(true, 4, 2, 0);
        f.add(false, 4, 3, -1, 4, 4, true, true);   // vindo de (4,4) para (4,3)
        BobAiDecision d = f.run(9, 5);
        CHECK(d.hop, "inimigo colado em movimento: deveria pular");
        CHECK(!(d.toX == 4 && d.toY == 3), "nunca para o tile do inimigo");
    }

    // 10) v0.8 Fadiga: inimigo a 3 hops; descansado o bot pula cedo (caution) para tile
    //     melhor, cansado (fatigue=1) ele fica e recupera em vez de gastar o pulo.
    {
        auto setup = [](Fixture& f) {
            f.openAll(9, 5);
            f.meIdx = f.add(true, 4, 2, 0);
            f.add(false, 3, 0);   // a 3 hops (de=3: caution, nao fuga)
        };
        Fixture descansado; setup(descansado);
        BobAiDecision d0 = descansado.run(9, 5, 10.f, 0.f);
        Fixture cansado; setup(cansado);
        BobAiDecision d1 = cansado.run(9, 5, 10.f, 1.f);
        CHECK(d0.hop && d0.reason == kBobCaution,
              "descansado com de=3 deveria pular cedo; hop=%d reason=%d (score %d stay %d)",
              (int)d0.hop, d0.reason, (int)d0.score, (int)d0.stayScore);
        CHECK(!d1.hop, "cansado (fatigue=1) com de=3 nao deveria gastar pulo; foi (%d,%d) score %d stay %d",
              d1.toX, d1.toY, (int)d1.score, (int)d1.stayScore);
    }
    // 11) v0.8 Ameaca em 2 hops no fim do round: inimigo do sul alcanca (4,3) em 2 pulos
    //     fechando no jogador; a fuga nao pode ir para o sul.
    {
        Fixture f; f.openAll(9, 5);
        f.meIdx = f.add(true, 4, 2, 0);
        f.add(false, 4, 0);
        f.add(false, 3, 4);
        BobAiDecision d = f.run(9, 5, 120.f);
        CHECK(d.hop, "fim de round com de=2 deveria fugir");
        CHECK(!(d.toX == 4 && d.toY == 3), "nao pode ir para (4,3): ameaca em 2 hops do sul; foi (%d,%d)", d.toX, d.toY);
    }
    // 12) v0.8 Lookahead forcado=8 continua evitando o pocket (cenario 3 no fim do round).
    {
        Fixture f; f.openAll(7, 6);
        for (int y = 3; y < 6; ++y) { f.block(7, 2, y); f.block(7, 4, y); }
        f.meIdx = f.add(true, 3, 2, 0);
        f.add(false, 4, 1);
        BobAiDecision d = f.run(7, 6, 120.f, 0.f, 70, 8);
        CHECK(d.hop && !(d.toX == 3 && d.toY == 3), "lookahead 8 nao pode entrar no pocket; foi hop=%d (%d,%d)", (int)d.hop, d.toX, d.toY);
    }
    // 13) v0.8 Skill baixa nao disputa pocao com barbaro colado (de=1).
    {
        Fixture f; f.openAll(9, 5);
        f.meIdx = f.add(true, 2, 2, 0);
        f.add(false, 1, 2);
        BobAiInput in;
        in.minX = 0; in.minY = 0; in.w = 9; in.h = 5;
        in.blocked = f.blocked; in.lava = f.lava; in.button = f.button;
        in.actors = f.acts; in.actorCount = f.nActs; in.meIndex = f.meIdx;
        in.elapsedSec = 10.f; in.potion = true; in.potionX = 5; in.potionY = 2; in.potionLife = 20.f;
        in.skill = 10;
        BobAiDecision d = BobDecide(in);
        CHECK(!d.fetching, "skill 10 com barbaro a 1 hop nao pode ir buscar a pocao");
    }

    if (g_fails) { printf("bobtest: %d verificacoes FALHARAM\n", g_fails); return 1; }
    printf("bobtest: todas as verificacoes passaram\n");
    return 0;
}
