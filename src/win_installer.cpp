// CastleCrashers Master Menu - instalador Windows (release v0.9.0).
// Win32 puro, sem dependencias alem do sistema. A dinput8.dll vai EMBUTIDA como
// recurso RCDATA #101 (gerado em tools/make-release.sh via windres).
//
// Uso GUI: clique duplo -> detecta a pasta do jogo, botoes Instalar/Desinstalar.
// Uso CLI (testavel/automatizavel):
//   CastleCrashersMasterMenu-v0.9.0-Windows-Installer.exe --detect
//   CastleCrashersMasterMenu-v0.9.0-Windows-Installer.exe --install ["<pasta do CastleCrashers>"]
//   CastleCrashersMasterMenu-v0.9.0-Windows-Installer.exe --uninstall ["<pasta ...>"]
// Codigos de saida: 0 ok, 2 pasta nao encontrada, 3 jogo rodando, 4 erro de E/S.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <initializer_list>

static const int kDllResId = 101;

static void Con(const char* fmt, ...) {
    char buf[1024];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    fputs(buf, stdout);
    fflush(stdout);
}

// ---------------------------------------------------------------- recurso embutido
static const BYTE* g_dllData = nullptr;
static DWORD       g_dllSize = 0;

static bool LoadEmbeddedDll(HMODULE inst) {
    HRSRC r = FindResourceA(inst, MAKEINTRESOURCEA(kDllResId), RT_RCDATA);
    if (!r) return false;
    HGLOBAL h = LoadResource(inst, r);
    if (!h) return false;
    g_dllSize = SizeofResource(inst, r);
    g_dllData = (const BYTE*)LockResource(h);
    return g_dllData && g_dllSize > 0;
}

// ---------------------------------------------------------------- deteccao do jogo
static bool FileExists2(const char* path) {
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}
static bool IsGameFolder(const char* folder) {
    if (!folder || !*folder) return false;
    char p[MAX_PATH];
    snprintf(p, sizeof(p), "%s\\castle.exe", folder);
    return FileExists2(p);
}
static bool TrySteamRoot(const char* root, char* out, int outCap) {
    // <root>\steamapps\common\CastleCrashers padrao
    char cand[MAX_PATH];
    snprintf(cand, sizeof(cand), "%s\\steamapps\\common\\CastleCrashers", root);
    if (IsGameFolder(cand)) { snprintf(out, outCap, "%s", cand); return true; }
    // libraryfolders.vdf: cada lib pode ter o jogo
    char vdf[MAX_PATH];
    snprintf(vdf, sizeof(vdf), "%s\\steamapps\\libraryfolders.vdf", root);
    FILE* f = fopen(vdf, "rb");
    if (!f) return false;
    char line[1024];
    bool found = false;
    while (fgets(line, sizeof(line), f)) {
        char* q1 = strchr(line, '"');
        if (!q1) continue;
        q1 = strchr(q1 + 1, '"');
        if (!q1) continue;
        const char* key = q1 + 1;
        char* q2 = strchr(key, '"');
        if (!q2) continue;
        if ((size_t)(q2 - key) != 4 || strncmp(key, "path", 4) != 0) continue;
        char* v1 = strchr(q2 + 1, '"');
        if (!v1) continue;
        char* v2 = strchr(v1 + 1, '"');
        if (!v2) continue;
        char lib[MAX_PATH];
        size_t n = (size_t)(v2 - v1 - 1);
        if (n >= sizeof(lib)) continue;
        memcpy(lib, v1 + 1, n); lib[n] = 0;
        // o vdf escapa barras como "\\"
        char clean[MAX_PATH]; int o = 0;
        for (size_t i = 0; lib[i] && o < MAX_PATH - 1; ++i) {
            if (lib[i] == '\\' && lib[i + 1] == '\\') { clean[o++] = '\\'; ++i; }
            else clean[o++] = lib[i];
        }
        clean[o] = 0;
        snprintf(cand, sizeof(cand), "%s\\steamapps\\common\\CastleCrashers", clean);
        if (IsGameFolder(cand)) { snprintf(out, outCap, "%s", cand); found = true; break; }
    }
    fclose(f);
    return found;
}
static bool RegString(HKEY root, const char* sub, const char* name, char* out, DWORD cap) {
    DWORD type = 0, bytes = cap;
    LSTATUS st = RegGetValueA(root, sub, name, RRF_RT_REG_SZ, &type, out, &bytes);
    return st == ERROR_SUCCESS && out[0];
}
static bool DetectGameFolder(char* out, int outCap) {
    char root[MAX_PATH] = {};
    const struct { HKEY hive; const char* sub; const char* val; } regs[] = {
        { HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath" },
        { HKEY_LOCAL_MACHINE, "SOFTWARE\\WOW6432Node\\Valve\\Steam", "InstallPath" },
        { HKEY_LOCAL_MACHINE, "SOFTWARE\\Valve\\Steam", "InstallPath" },
    };
    for (auto& r : regs) {
        if (RegString(r.hive, r.sub, r.val, root, sizeof(root)) && TrySteamRoot(root, out, outCap)) return true;
    }
    const char* fallbacks[] = {
        "C:\\Program Files (x86)\\Steam",
        "C:\\Program Files\\Steam",
        "D:\\Steam",
        "D:\\SteamLibrary",
        "C:\\SteamLibrary",
    };
    for (const char* fb : fallbacks) if (TrySteamRoot(fb, out, outCap)) return true;
    return false;
}

// ---------------------------------------------------------------- jogo rodando?
static bool GameRunning() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32 pe; pe.dwSize = sizeof(pe);
    bool run = false;
    if (Process32First(snap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, "castle.exe") == 0) { run = true; break; }
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);
    return run;
}

// ---------------------------------------------------------------- instalar / desinstalar
static bool ReadWholeFile(const char* path, BYTE** out, DWORD* outSize) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE) { CloseHandle(h); return false; }
    BYTE* buf = (BYTE*)HeapAlloc(GetProcessHeap(), 0, sz ? sz : 1);
    DWORD rd = 0;
    BOOL ok = ReadFile(h, buf, sz, &rd, nullptr) && rd == sz;
    CloseHandle(h);
    if (!ok) { HeapFree(GetProcessHeap(), 0, buf); return false; }
    *out = buf; *outSize = sz;
    return true;
}
static bool WriteWholeFile(const char* path, const BYTE* data, DWORD size) {
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    BOOL ok = WriteFile(h, data, size, &wr, nullptr) && wr == size;
    CloseHandle(h);
    return ok != FALSE;
}
static void BackupName(char* out, int cap, const char* folder) {
    SYSTEMTIME t; GetLocalTime(&t);
    snprintf(out, cap, "%s\\dinput8.dll.bak-%04d%02d%02d-%02d%02d%02d",
             folder, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
}
static int DoInstall(const char* folder, bool quiet) {
    char dllPath[MAX_PATH];
    snprintf(dllPath, sizeof(dllPath), "%s\\dinput8.dll", folder);
    if (FileExists2(dllPath)) {
        BYTE* cur = nullptr; DWORD curSize = 0;
        if (ReadWholeFile(dllPath, &cur, &curSize) && curSize == g_dllSize &&
            memcmp(cur, g_dllData, curSize) == 0) {
            HeapFree(GetProcessHeap(), 0, cur);
            if (!quiet) Con("instalado: %s (ja era esta versao)\n", dllPath);
            return 0;
        }
        if (cur) HeapFree(GetProcessHeap(), 0, cur);
        char bak[MAX_PATH]; BackupName(bak, sizeof(bak), folder);
        if (!CopyFileA(dllPath, bak, TRUE)) {
            if (!quiet) Con("erro: nao consegui fazer backup em %s\n", bak);
            return 4;
        }
        if (!quiet) Con("backup: %s\n", bak);
    }
    if (!WriteWholeFile(dllPath, g_dllData, g_dllSize)) {
        if (!quiet) Con("erro: nao consegui escrever %s\n", dllPath);
        return 4;
    }
    if (!quiet) Con("instalado: %s (%lu bytes)\nPronto: abra o Castle Crashers e aperte F7 no jogo.\n", dllPath, (unsigned long)g_dllSize);
    return 0;
}
static int DoUninstall(const char* folder, bool quiet) {
    char dllPath[MAX_PATH];
    snprintf(dllPath, sizeof(dllPath), "%s\\dinput8.dll", folder);
    if (!DeleteFileA(dllPath) && GetLastError() != ERROR_FILE_NOT_FOUND) {
        if (!quiet) Con("erro: nao consegui apagar %s\n", dllPath);
        return 4;
    }
    if (!quiet) Con("removido: %s\n", dllPath);
    // restaura o backup mais recente (nome tem timestamp: o maior lexicografico vence)
    char pat[MAX_PATH];
    snprintf(pat, sizeof(pat), "%s\\dinput8.dll.bak-*", folder);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    char best[MAX_PATH] = {};
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.cFileName[0] == '.') continue;
            char full[MAX_PATH];
            snprintf(full, sizeof(full), "%s\\%s", folder, fd.cFileName);
            if (!best[0] || strcmp(full, best) > 0) snprintf(best, sizeof(best), "%s", full);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
        if (best[0] && CopyFileA(best, dllPath, FALSE)) {
            if (!quiet) Con("restaurado backup: %s\n", best);
            return 0;
        }
    }
    if (!quiet) Con("Pronto: pasta do jogo limpa.\n");
    return 0;
}

// ---------------------------------------------------------------- GUI
static HWND g_hPath, g_hStatus;
static char g_folder[MAX_PATH] = {};

static void SetStatus(const char* s) {
    if (g_hStatus) SetWindowTextA(g_hStatus, s);
}
static void RefreshDetected() {
    char det[MAX_PATH] = {};
    if (DetectGameFolder(det, sizeof(det))) {
        snprintf(g_folder, sizeof(g_folder), "%s", det);
        SetStatus("Pasta do jogo detectada. Clique em Instalar.");
    } else {
        SetStatus("Jogo nao detectado: use 'Procurar pasta...'.");
    }
    SetWindowTextA(g_hPath, g_folder);
}
static void PickFolder(HWND hwnd) {
    char dir[MAX_PATH] = {};
    BROWSEINFOA bi; memset(&bi, 0, sizeof(bi));
    bi.hwndOwner = hwnd;
    bi.pszDisplayName = dir;
    bi.lpszTitle = "Pasta do CastleCrashers (onde esta castle.exe)";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderA(&bi);
    if (!pidl) return;
    if (SHGetPathFromIDListA(pidl, g_folder)) {
        SetWindowTextA(g_hPath, g_folder);
        SetStatus(IsGameFolder(g_folder) ? "Pasta OK (castle.exe encontrado)." : "Atencao: castle.exe nao esta nessa pasta.");
    }
    CoTaskMemFree(pidl);
}
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        HWND t = CreateWindowA("STATIC", "CastleCrashers Master Menu v0.9.0\n"
            "Instala a dinput8.dll do mod na pasta do jogo (Steam/PC).\n"
            "Feche o jogo antes de instalar. Backup automatico e criado.\n"
            "Depois e so abrir o Castle Crashers e apertar F7.",
            WS_CHILD | WS_VISIBLE, 12, 10, 500, 66, hwnd, nullptr, nullptr, nullptr);
        SendMessageA(t, WM_SETFONT, (WPARAM)font, TRUE);
        HWND lab = CreateWindowA("STATIC", "Pasta do jogo:", WS_CHILD | WS_VISIBLE, 12, 84, 110, 22, hwnd, nullptr, nullptr, nullptr);
        SendMessageA(lab, WM_SETFONT, (WPARAM)font, TRUE);
        g_hPath = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                  124, 82, 300, 24, hwnd, nullptr, nullptr, nullptr);
        SendMessageA(g_hPath, WM_SETFONT, (WPARAM)font, TRUE);
        HWND b1 = CreateWindowA("BUTTON", "Procurar pasta...", WS_CHILD | WS_VISIBLE, 430, 82, 105, 24, hwnd, (HMENU)1, nullptr, nullptr);
        HWND b2 = CreateWindowA("BUTTON", "Instalar mod", WS_CHILD | WS_VISIBLE, 12, 118, 160, 32, hwnd, (HMENU)2, nullptr, nullptr);
        HWND b3 = CreateWindowA("BUTTON", "Desinstalar", WS_CHILD | WS_VISIBLE, 180, 118, 160, 32, hwnd, (HMENU)3, nullptr, nullptr);
        HWND b4 = CreateWindowA("BUTTON", "Fechar", WS_CHILD | WS_VISIBLE, 380, 118, 155, 32, hwnd, (HMENU)4, nullptr, nullptr);
        for (HWND b : { b1, b2, b3, b4 }) SendMessageA(b, WM_SETFONT, (WPARAM)font, TRUE);
        g_hStatus = CreateWindowA("STATIC", "", WS_CHILD | WS_VISIBLE, 12, 162, 520, 40, hwnd, nullptr, nullptr, nullptr);
        SendMessageA(g_hStatus, WM_SETFONT, (WPARAM)font, TRUE);
        RefreshDetected();
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 1) { PickFolder(hwnd); return 0; }
        if (id == 4) { DestroyWindow(hwnd); return 0; }
        char folder[MAX_PATH] = {};
        GetWindowTextA(g_hPath, folder, sizeof(folder));
        if (id == 2 || id == 3) {
            if (!IsGameFolder(folder)) {
                MessageBoxA(hwnd, "Castle.exe nao encontrado nessa pasta.\nUse 'Procurar pasta...' e escolha a pasta do CastleCrashers.",
                            "CastleCrashers Master Menu", MB_ICONWARNING | MB_OK);
                return 0;
            }
            if (GameRunning()) {
                MessageBoxA(hwnd, "O Castle Crashers esta aberto. Feche o jogo e tente de novo.",
                            "CastleCrashers Master Menu", MB_ICONWARNING | MB_OK);
                return 0;
            }
            if (id == 2) {
                int rc = DoInstall(folder, true);
                if (rc == 0) {
                    SetStatus("Mod instalado! Abra o Castle Crashers e aperte F7.");
                    MessageBoxA(hwnd, "Mod instalado com sucesso!\n\nAbra o Castle Crashers e aperte F7 no jogo para abrir o menu.",
                                "CastleCrashers Master Menu", MB_ICONINFORMATION | MB_OK);
                } else {
                    SetStatus("Erro ao instalar (veja permissoes da pasta).");
                    MessageBoxA(hwnd, "Nao consegui escrever dinput8.dll nessa pasta.\nRode como administrador ou escolha outra pasta.",
                                "CastleCrashers Master Menu", MB_ICONERROR | MB_OK);
                }
            } else {
                int rc = DoUninstall(folder, true);
                SetStatus(rc == 0 ? "Mod desinstalado (backup restaurado, se havia)." : "Erro ao desinstalar.");
                MessageBoxA(hwnd, rc == 0 ? "Mod desinstalado." : "Nao consegui concluir a desinstalacao.",
                            "CastleCrashers Master Menu", rc == 0 ? MB_ICONINFORMATION : MB_ICONERROR | MB_OK);
            }
            return 0;
        }
        break;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static int RunGui(HINSTANCE inst) {
    WNDCLASSA wc; memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = "CastleCrashersMasterMenuInstaller";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    if (!RegisterClassA(&wc)) return 4;
    HWND hwnd = CreateWindowA(wc.lpszClassName, "CastleCrashers Master Menu - Instalador v0.9.0",
                              WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                              CW_USEDEFAULT, CW_USEDEFAULT, 560, 245, nullptr, nullptr, inst, nullptr);
    if (!hwnd) return 4;
    ShowWindow(hwnd, SW_SHOW);
    MSG m;
    while (GetMessageA(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageA(&m); }
    return 0;
}

// ---------------------------------------------------------------- CLI + main
static int RunCli(const char* cmd, const char* argFolder) {
    char folder[MAX_PATH] = {};
    if (argFolder && argFolder[0]) snprintf(folder, sizeof(folder), "%s", argFolder);
    else if (!DetectGameFolder(folder, sizeof(folder))) {
        Con("erro: pasta do CastleCrashers nao encontrada. Passe o caminho: --install \"<pasta>\"\n");
        return 2;
    }
    if (!strcmp(cmd, "--detect")) { Con("%s\n", folder); return 0; }
    if (!IsGameFolder(folder)) {
        Con("erro: castle.exe nao encontrado em %s\n", folder);
        return 2;
    }
    if (GameRunning()) { Con("erro: o Castle Crashers esta rodando; feche o jogo primeiro.\n"); return 3; }
    if (!strcmp(cmd, "--install")) return DoInstall(folder, false);
    if (!strcmp(cmd, "--uninstall")) return DoUninstall(folder, false);
    return 4;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR cmdLine, int) {
    if (!LoadEmbeddedDll(inst)) {
        MessageBoxA(nullptr, "A DLL do mod nao esta embutida neste instalador (build quebrado).",
                    "CastleCrashers Master Menu", MB_ICONERROR | MB_OK);
        return 4;
    }
    // tokeniza a linha de comando (aspas simples: --install "C:\pasta X")
    char buf[4096];
    snprintf(buf, sizeof(buf), "%s", cmdLine ? cmdLine : "");
    char* args[8]; int nArgs = 0;
    for (char* p = buf; *p && nArgs < 8;) {
        while (*p && isspace((unsigned char)*p)) ++p;
        if (!*p) break;
        if (*p == '"') { ++p; args[nArgs++] = p; while (*p && *p != '"') ++p; if (*p) *p++ = 0; }
        else { args[nArgs++] = p; while (*p && !isspace((unsigned char)*p)) ++p; if (*p) *p++ = 0; }
    }
    if (nArgs > 0) {
        AttachConsole(ATTACH_PARENT_PROCESS);
        if (!strcmp(args[0], "--help") || !strcmp(args[0], "-h")) {
            Con("CastleCrashers Master Menu - Instalador v0.9.0\n"
                "  (sem argumentos)      abre a janela de instalacao\n"
                "  --detect              imprime a pasta do jogo detectada\n"
                "  --install [pasta]     instala o mod (detecta a pasta se omitido)\n"
                "  --uninstall [pasta]   remove o mod e restaura o backup\n");
            return 0;
        }
        if (!strcmp(args[0], "--detect") || !strcmp(args[0], "--install") || !strcmp(args[0], "--uninstall")) {
            return RunCli(args[0], nArgs > 1 ? args[1] : nullptr);
        }
        Con("argumento desconhecido: %s (use --help)\n", args[0]);
        return 4;
    }
    return RunGui(inst);
}
