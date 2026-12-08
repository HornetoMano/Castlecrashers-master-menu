// Castle Bots - keyboard-driven, see-through settings menu.
#include <windows.h>
#include "imgui.h"
#include "botconfig.h"
#include "gamestate.h"
#include "menu.h"
#include "log.h"
#include "inputblock.h"
#include "botloadout.h" // Randomizer: LoadoutRerollSlot/All, PetNameForType
#include "weapons_names.h" // v0.9: nomes de armas do picker do P1

namespace castlebots {

// Selectable fields: for each slot, [0] = Bot ON/OFF, [1] = Character, [2] = Reroll (Randomizer).
static const int kFieldsPerSlot = 3;
static const int kRandBase    = kBotSlotCount * kFieldsPerSlot;  // primeira linha do Randomizer
static const int kItemRandOnJoin = kRandBase;
static const int kItemRandChar   = kRandBase + 1;
static const int kItemRandWeapon = kRandBase + 2;
static const int kItemRandPet    = kRandBase + 3;
static const int kItemRandLevel  = kRandBase + 4;
static const int kItemLevelMin   = kRandBase + 5;
static const int kItemLevelMax   = kRandBase + 6;
static const int kItemRerollAll  = kRandBase + 7;
// v0.8 extras:
static const int kItemP1LevelOn  = kRandBase + 8;                // "Nivel manual P1:" ON/OFF
static const int kItemP1Level    = kRandBase + 9;                // "Nivel do P1:" < n >
static const int kItemMobOn      = kRandBase + 10;               // "Mob Mode:" ON/OFF
static const int kItemMobExtra   = kRandBase + 11;               // "Mobs extras:" < n >
static const int kItemBobSkill   = kRandBase + 12;               // "IA BOB (skill):" < n >
// v0.9:
static const int kItemLevelLock  = kRandBase + 13;               // "Travar nivel (P1):" ON/OFF
static const int kItemUnlockAll  = kRandBase + 14;               // "Desbloquear armas:" ON/OFF
static const int kItemP1Weapon   = kRandBase + 15;               // "Arma do P1:" < #id nome >
static const int kItemDiag  = kRandBase + 16;                    // "Diagnostics" row
static const int kItemTest  = kItemDiag + 1;                     // "Test" row (debug: only while Diagnostics is ON)
static int ItemCount() { return g_BotConfig.diagnostics ? kItemTest + 1 : kItemDiag + 1; }
static int g_selected = 0;

// ---------------------------------------------------------------- keyboard
struct KeyState { bool down = false; DWORD pressedAt = 0; DWORD lastRepeat = 0; };

static bool GameIsForeground() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

// Edge-triggered press, with optional auto-repeat while held (400 ms delay, 110 ms rate).
static bool Pressed(int vk, KeyState& ks, bool repeat) {
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    DWORD now = GetTickCount();
    bool fire = false;
    if (down && !ks.down) { fire = true; ks.pressedAt = ks.lastRepeat = now; }
    else if (down && repeat && now - ks.pressedAt > 400 && now - ks.lastRepeat > 110) { fire = true; ks.lastRepeat = now; }
    ks.down = down;
    return fire;
}

static void LogSlot(int slot, const char* why) {
    const BotSlot& s = g_BotConfig.slot[slot];
    Log("menu: P%d %s -> bot %s, character '%s'", PlayerNumberForSlot(slot), why,
        s.enabled ? "ON" : "OFF", GameRosterName(s.character));
}

static void Activate(int item, int dir, bool enter = false) {   // dir: +1 next / toggle, -1 previous
    if (item == kItemTest) {
        if (enter) {
            g_BotConfig.testRunId++;
            Log("menu: run test '%s'", kTestModeNames[g_BotConfig.testMode]);
        } else {
            g_BotConfig.testMode = (g_BotConfig.testMode + dir + kTestModeCount) % kTestModeCount;
            Log("menu: test mode -> '%s'", kTestModeNames[g_BotConfig.testMode]);
        }
        return;
    }
    if (item == kItemDiag) {
        g_BotConfig.diagnostics = !g_BotConfig.diagnostics;
        Log("menu: diagnostics %s", g_BotConfig.diagnostics ? "ON" : "OFF");
        return;
    }
    if (item >= kItemP1LevelOn && item <= kItemP1Weapon) {   // v0.8/v0.9 globals
        BotConfig& C = g_BotConfig;
        switch (item) {
        case kItemP1LevelOn:
            C.p1LevelEnabled = !C.p1LevelEnabled;
            C.p1LevelDirty = true;
            Log("menu: nivel manual do P1 %s (nv %d)", C.p1LevelEnabled ? "ON" : "OFF", C.p1Level);
            return;
        case kItemP1Level: {
            int v = C.p1Level + dir;
            if (v < 1) v = 1; if (v > 99) v = 99;
            C.p1Level = v; C.p1LevelDirty = true;
            Log("menu: nivel do P1 -> %d %s", v, C.p1LevelEnabled ? "" : "(desligado: ligue 'Nivel manual P1') ");
            return;
        }
        case kItemMobOn:
            C.mobMode.enabled = !C.mobMode.enabled;
            Log("menu: mob mode %s (extras %d)", C.mobMode.enabled ? "ON" : "OFF", C.mobMode.extraTarget);
            return;
        case kItemMobExtra: {
            static const int kSteps[] = { 0, 2, 4, 6, 8, 12, 16 };
            int idx = 0;
            for (int i = 0; i < 7; ++i) if (C.mobMode.extraTarget >= kSteps[i]) idx = i;
            idx += dir;
            if (idx < 0) idx = 0; if (idx > 6) idx = 6;
            C.mobMode.extraTarget = kSteps[idx];
            Log("menu: mobs extras -> %d", C.mobMode.extraTarget);
            return;
        }
        case kItemBobSkill: {
            int v = C.bobSkill + dir * 5;
            if (v < 0) v = 0; if (v > 100) v = 100;
            C.bobSkill = v;
            Log("menu: IA do Back Off Barbarian (skill) -> %d", v);
            return;
        }
        case kItemLevelLock:
            C.levelLockEnabled = !C.levelLockEnabled;
            Log("menu: travar nivel do P1 %s (XP nao sobe mais)", C.levelLockEnabled ? "ON" : "OFF");
            return;
        case kItemUnlockAll:
            C.unlockAllWeapons = !C.unlockAllWeapons;
            C.unlockDirty = true;
            Log("menu: desbloquear todas as armas %s (beta/console inclusos)", C.unlockAllWeapons ? "ON" : "OFF");
            return;
        case kItemP1Weapon: {
            C.p1Weapon = P1WeaponCycle(C.p1Weapon, dir);
            C.p1WeaponDirty = true;
            Log("menu: arma do P1 -> #%d %s", C.p1Weapon, WeaponNameForId(C.p1Weapon));
            return;
        }
        }
        return;
    }
    if (item >= kRandBase && item <= kItemRerollAll) {
        RandomizerConfig& c = g_BotConfig.randomizer;
        switch (item) {
        case kItemRandOnJoin: c.onJoin = !c.onJoin; break;
        case kItemRandChar:   c.randomCharacter = !c.randomCharacter; break;
        case kItemRandWeapon: c.randomWeapon = !c.randomWeapon; break;
        case kItemRandPet:    c.randomPet = !c.randomPet; break;
        case kItemRandLevel:  c.randomLevel = !c.randomLevel; break;
        case kItemLevelMin: {
            int v = c.levelMin + dir;
            if (v < 1) v = 1; if (v > 99) v = 99; if (v > c.levelMax) v = c.levelMax;
            c.levelMin = v; break;
        }
        case kItemLevelMax: {
            int v = c.levelMax + dir;
            if (v < 1) v = 1; if (v > 99) v = 99; if (v < c.levelMin) v = c.levelMin;
            c.levelMax = v; break;
        }
        case kItemRerollAll:
            LoadoutRerollAll();
            return;
        }
        Log("menu: randomizer -> na-entrada %s, personagem %s, arma %s, pet %s, nivel %s %d..%d",
            c.onJoin ? "ON" : "OFF", c.randomCharacter ? "ON" : "OFF", c.randomWeapon ? "ON" : "OFF",
            c.randomPet ? "ON" : "OFF", c.randomLevel ? "ON" : "OFF", c.levelMin, c.levelMax);
        return;
    }
    int slot = item / kFieldsPerSlot, field = item % kFieldsPerSlot;
    BotSlot& s = g_BotConfig.slot[slot];
    if (field == 2) {   // Randomizer: sortear loadout deste bot (Enter ou clique)
        LoadoutRerollSlot(slot, false);
        return;
    }
    if (field == 0) {
        s.enabled = !s.enabled;
        LogSlot(slot, "bot toggled");
    } else {
        // Skip characters the game doesn't offer (locked), once character select has been read.
        const int total = GameRosterCount();   // 32 built-ins + the custom / downloaded characters the game offers
        if (s.character >= total) s.character = 0;
        for (int tries = 0; tries < total; ++tries) {
            s.character = (s.character + dir + total) % total;
            if (GameStateCharOffered(GameCharIdForMenuIndex(s.character))) break;
        }
        LogSlot(slot, "character changed");
    }
}

void MenuPollKeys() {
    static KeyState kF7, kUp, kDown, kLeft, kRight, kEnter;
    if (!GameIsForeground()) {
        // Keep states in sync so a key held while alt-tabbed doesn't fire on return.
        kF7.down   = (GetAsyncKeyState(VK_F7) & 0x8000) != 0;
        return;
    }
    if (Pressed(VK_F7, kF7, false)) {
        g_BotConfig.menuOpen = !g_BotConfig.menuOpen;
        Log("menu: %s (F7)", g_BotConfig.menuOpen ? "opened" : "closed");
        InputBlockOnMenuToggle(g_BotConfig.menuOpen);
        // Reset nav keys so the open press doesn't double as navigation.
        Pressed(VK_UP, kUp, false); Pressed(VK_DOWN, kDown, false);
        Pressed(VK_LEFT, kLeft, false); Pressed(VK_RIGHT, kRight, false); Pressed(VK_RETURN, kEnter, false);
        return;
    }
    if (!g_BotConfig.menuOpen) return;

    if (g_selected >= ItemCount()) g_selected = ItemCount() - 1;
    if (Pressed(VK_UP, kUp, true))      g_selected = (g_selected + ItemCount() - 1) % ItemCount();
    if (Pressed(VK_DOWN, kDown, true))  g_selected = (g_selected + 1) % ItemCount();
    if (Pressed(VK_LEFT, kLeft, true))  Activate(g_selected, -1);
    if (Pressed(VK_RIGHT, kRight, true)) Activate(g_selected, +1);
    if (Pressed(VK_RETURN, kEnter, false)) Activate(g_selected, +1, true);
}

// ---------------------------------------------------------------- drawing
static const ImVec4 kGold  = ImVec4(1.00f, 0.80f, 0.25f, 1.0f);
static const ImVec4 kOn    = ImVec4(0.35f, 0.95f, 0.35f, 1.0f);
static const ImVec4 kOff   = ImVec4(1.00f, 0.42f, 0.42f, 1.0f);
static const ImVec4 kDim   = ImVec4(0.75f, 0.75f, 0.75f, 1.0f);

void MenuDraw() {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float base = style.FontSizeBase;

    ImGui::SetNextWindowPos(ImVec2(30, 30), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.6f);   // see-through
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoNav;
    if (!ImGui::Begin("Castle Bots", nullptr, flags)) { ImGui::End(); return; }

    // Title + byline directly under it
    ImGui::PushFont(nullptr, 34.0f);            // title (was 26px)
    ImGui::TextColored(kGold, "Castle Bots");
    ImGui::PopFont();
    ImGui::PushFont(nullptr, 15.0f);            // byline
    ImGui::TextColored(kDim, "by MrRobotoDomoArigato");
    ImGui::PopFont();
    ImGui::Separator();
    ImGui::Spacing();

    // Column/row widths from the actual text so long names ("Open-Faced Gray Knight") fit.
    static float maxName = 0.0f; static int s_rosterN = 0;
    const int rosterN = GameRosterCount();
    if (maxName == 0.0f || rosterN != s_rosterN) {
        s_rosterN = rosterN; maxName = 0.0f;
        for (int i = 0; i < rosterN; ++i)
            { float w = ImGui::CalcTextSize(GameRosterName(i)).x; if (w > maxName) maxName = w; }
    }
    float labelCol = ImGui::CalcTextSize("> Sorteio ao entrar:").x + base * 1.2f;
    {   // coluna dos valores acomoda tambem os rotulos novos mais longos
        const char* labels[] = { "Sortear personagem:", "Sortear nivel:", "Nivel minimo:", "Nivel maximo:", "Nivel manual P1:", "Nivel do P1:", "Mob Mode:", "Mobs extras:", "IA BOB (skill):", "Travar nivel (P1):", "Desbloquear armas:", "Arma do P1:", "Diagnostics:" };
        for (const char* lb : labels) { float w = ImGui::CalcTextSize(lb).x + base * 1.2f; if (w > labelCol) labelCol = w; }
    }
    const float rowW = labelCol + maxName + ImGui::CalcTextSize("< >  32/32").x + base * 1.5f;
    for (int slot = 0; slot < kBotSlotCount; ++slot) {
        BotSlot& s = g_BotConfig.slot[slot];
        ImGui::PushID(slot);
        ImGui::TextColored(kGold, "Player %d", PlayerNumberForSlot(slot));
        ImGui::Indent(base * 0.8f);

        for (int field = 0; field < kFieldsPerSlot; ++field) {
            int item = slot * kFieldsPerSlot + field;
            bool sel = (item == g_selected);
            float x0 = ImGui::GetCursorPosX();
            ImGui::PushID(field);
            if (ImGui::Selectable("##row", sel, ImGuiSelectableFlags_AllowOverlap, ImVec2(rowW, 0))) {
                g_selected = item;          // mouse click also works when the menu has the cursor
                Activate(item, +1);
            }
            ImGui::PopID();
            ImGui::SameLine(x0 + 6.0f);
            ImGui::TextUnformatted(sel ? ">" : " ");
            ImGui::SameLine();
            if (field == 0) {
                ImGui::TextUnformatted("Bot:");
                ImGui::SameLine(x0 + labelCol);
                ImGui::TextColored(s.enabled ? kOn : kOff, s.enabled ? "ON" : "OFF");
            } else if (field == 2) {
                ImGui::TextUnformatted("Sortear loadout:");
                ImGui::SameLine(x0 + labelCol);
                ImGui::TextColored(kGold, "< Enter = sortear >");
            } else {
                ImGui::TextUnformatted("Character:");
                ImGui::SameLine(x0 + labelCol);
                if (s.character >= rosterN) s.character = 0;
                ImGui::Text("< %s >", GameRosterName(s.character));
                ImGui::SameLine();
                ImGui::TextColored(kDim, "%d/%d", s.character + 1, rosterN);
            }
        }
        {   // live controller status (small)
            const BotStatus& st = g_BotConfig.status[slot];
            ImGui::PushFont(nullptr, 14.0f);
            if (!s.enabled && st.xinputIndex < 0) ImGui::TextColored(kDim, "     controller: unplugged");
            else if (st.connected)
                ImGui::TextColored(kDim, "     controller: XInput #%d  %s", st.xinputIndex,
                                   st.gamePad >= 0 ? (st.gamePad == 0 ? "-> game port 1" : st.gamePad == 1 ? "-> game port 2" :
                                                      st.gamePad == 2 ? "-> game port 3" : "-> game port 4")
                                                   : "(waiting for game)");
            else ImGui::TextColored(kDim, "     controller: unplugged (XInput #%d reserved)", st.xinputIndex);
            ImGui::PopFont();
        }
        if (s.loadout.rolled) {   // Randomizer: resumo do ultimo sorteio (pequeno)
            const BotLoadout& lo = s.loadout;
            ImGui::PushFont(nullptr, 14.0f);
            ImGui::TextColored(kDim, "     sorteio #%u: arma #%d | pet %s | nv %d (F%d D%d M%d A%d)",
                lo.rollId, lo.weapon, PetNameForType(lo.pet), lo.level,
                lo.strength, lo.defense, lo.magic, lo.agility);
            ImGui::PopFont();
        }
        ImGui::Unindent(base * 0.8f);
        ImGui::Spacing();
        ImGui::PopID();
    }

    ImGui::Separator();
    ImGui::PushFont(nullptr, 15.0f);
    ImGui::TextColored(kGold, "Randomizer (sorteio)");
    ImGui::PopFont();
    ImGui::Indent(base * 0.8f);
    {   // linhas globais do Randomizer (teclas: esquerda/direita ajustam, Enter/click confirma)
        const RandomizerConfig& c = g_BotConfig.randomizer;
        struct Row { int item; const char* label; };
        static const Row rows[] = {
            { kItemRandOnJoin, "Sorteio ao entrar:" }, { kItemRandChar, "Sortear personagem:" },
            { kItemRandWeapon, "Sortear arma:" },      { kItemRandPet, "Sortear pet:" },
            { kItemRandLevel, "Sortear nivel:" },      { kItemLevelMin, "Nivel minimo:" },
            { kItemLevelMax, "Nivel maximo:" },        { kItemRerollAll, "Sortear tudo (P2-P4):" },
        };
        for (const Row& row : rows) {
            bool sel = (row.item == g_selected);
            float x0 = ImGui::GetCursorPosX();
            ImGui::PushID(200 + row.item);
            if (ImGui::Selectable("##row", sel, ImGuiSelectableFlags_AllowOverlap, ImVec2(rowW, 0))) {
                g_selected = row.item;
                Activate(row.item, +1);
            }
            ImGui::PopID();
            ImGui::SameLine(x0 + 6.0f);
            ImGui::TextUnformatted(sel ? ">" : " ");
            ImGui::SameLine();
            ImGui::TextUnformatted(row.label);
            ImGui::SameLine(x0 + labelCol);
            switch (row.item) {
            case kItemRandOnJoin: ImGui::TextColored(c.onJoin ? kOn : kOff, c.onJoin ? "ON" : "OFF"); break;
            case kItemRandChar:   ImGui::TextColored(c.randomCharacter ? kOn : kOff, c.randomCharacter ? "ON" : "OFF"); break;
            case kItemRandWeapon: ImGui::TextColored(c.randomWeapon ? kOn : kOff, c.randomWeapon ? "ON" : "OFF"); break;
            case kItemRandPet:    ImGui::TextColored(c.randomPet ? kOn : kOff, c.randomPet ? "ON" : "OFF"); break;
            case kItemRandLevel:  ImGui::TextColored(c.randomLevel ? kOn : kOff, c.randomLevel ? "ON" : "OFF"); break;
            case kItemLevelMin:   ImGui::Text("< %d >", c.levelMin); break;
            case kItemLevelMax:   ImGui::Text("< %d >", c.levelMax); break;
            case kItemRerollAll:  ImGui::TextColored(kGold, "< Enter = sortear >"); break;
            }
        }
    }
    ImGui::Spacing();
    ImGui::PushFont(nullptr, 15.0f);
    ImGui::TextColored(kGold, "Extras (P1 / mobs / BOB / armas)");
    ImGui::PopFont();
    ImGui::Indent(base * 0.8f);
    {   // linhas globais v0.8 (mesmo padrao de navegacao do Randomizer)
        const BotConfig& C = g_BotConfig;
        struct Row { int item; const char* label; };
        static const Row rows[] = {
            { kItemP1LevelOn, "Nivel manual P1:" }, { kItemP1Level, "Nivel do P1:" },
            { kItemMobOn, "Mob Mode:" },            { kItemMobExtra, "Mobs extras:" },
            { kItemBobSkill, "IA BOB (skill):" },
            { kItemLevelLock, "Travar nivel (P1):" }, { kItemUnlockAll, "Desbloquear armas:" },
            { kItemP1Weapon, "Arma do P1:" },
        };
        for (const Row& row : rows) {
            bool sel = (row.item == g_selected);
            float x0 = ImGui::GetCursorPosX();
            ImGui::PushID(300 + row.item);
            if (ImGui::Selectable("##row", sel, ImGuiSelectableFlags_AllowOverlap, ImVec2(rowW, 0))) {
                g_selected = row.item;
                Activate(row.item, +1);
            }
            ImGui::PopID();
            ImGui::SameLine(x0 + 6.0f);
            ImGui::TextUnformatted(sel ? ">" : " ");
            ImGui::SameLine();
            ImGui::TextUnformatted(row.label);
            ImGui::SameLine(x0 + labelCol);
            switch (row.item) {
            case kItemP1LevelOn: ImGui::TextColored(C.p1LevelEnabled ? kOn : kOff, C.p1LevelEnabled ? "ON" : "OFF"); break;
            case kItemP1Level:   ImGui::Text("< %d >", C.p1Level); break;
            case kItemMobOn:     ImGui::TextColored(C.mobMode.enabled ? kOn : kOff, C.mobMode.enabled ? "ON" : "OFF"); break;
            case kItemMobExtra:  ImGui::Text("< %d >", C.mobMode.extraTarget); break;
            case kItemBobSkill:  ImGui::Text("< %d >", C.bobSkill); break;
            case kItemLevelLock: ImGui::TextColored(C.levelLockEnabled ? kOn : kOff, C.levelLockEnabled ? "ON" : "OFF"); break;
            case kItemUnlockAll: ImGui::TextColored(C.unlockAllWeapons ? kOn : kOff, C.unlockAllWeapons ? "ON" : "OFF"); break;
            case kItemP1Weapon:
                if (C.p1Weapon <= 0) ImGui::TextColored(kDim, "< vanilla >");
                else ImGui::Text("< #%d %s >", C.p1Weapon, WeaponNameForId(C.p1Weapon));
                break;
            }
        }
    }
    ImGui::Unindent(base * 0.8f);
    for (int item = kItemDiag; item < ItemCount(); ++item) {
        bool sel = (item == g_selected);
        float x0 = ImGui::GetCursorPosX();
        ImGui::PushID(100 + item);
        if (ImGui::Selectable("##row", sel, ImGuiSelectableFlags_AllowOverlap, ImVec2(rowW, 0))) {
            g_selected = item;
            Activate(item, +1, item == kItemTest);
        }
        ImGui::PopID();
        ImGui::SameLine(x0 + 6.0f);
        ImGui::TextUnformatted(sel ? ">" : " ");
        ImGui::SameLine();
        if (item == kItemTest) {
            ImGui::TextUnformatted("Test:");
            ImGui::SameLine(x0 + labelCol);
            ImGui::Text("< %s >", kTestModeNames[g_BotConfig.testMode]);
            ImGui::SameLine();
            ImGui::TextColored(kDim, "debug, Enter = run");
        } else {
            ImGui::TextUnformatted("Diagnostics:");
            ImGui::SameLine(x0 + labelCol);
            ImGui::TextColored(g_BotConfig.diagnostics ? kOn : kOff, g_BotConfig.diagnostics ? "ON" : "OFF");
        }
    }
    ImGui::Unindent(base * 0.8f);

    ImGui::Separator();
    ImGui::PushFont(nullptr, 15.0f);            // footer
    ImGui::TextColored(kDim, "F7: close  Arrows: navigate  Enter: toggle");
    ImGui::PopFont();
    ImGui::End();
}

} // namespace castlebots
