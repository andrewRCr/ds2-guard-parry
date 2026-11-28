// guardparry.c: Guard Parry for Dark Souls II: Scholar of the First Sin. Loaded by Mod Engine through its
// chainDInput8DLLPath setting, so it is also a dinput8 proxy: DirectInput8Create forwards to the system dinput8.dll.
//
// Two things, for the player's own character only, and only on the game build with PE timestamp 0x6322ef1d (anything
// else: nothing is changed). No game files are replaced.
//
// 1. The parry window. On the frame the player's guard stance goes up ([chr+0xb8]+0x14, set in PlayerActionCtrl's
//    update), the game has already chosen the guard animation: its ID is the character's guard ID ([chr+0xc0]+0x1c),
//    which the game also splits into the guard-animation inputs GuardID_Category and GuardID_Number. Tested in game
//    2026-11-28: on 65 of 65 raises (shields of all three sizes, 14 weapon classes) it named the raise animation that
//    played. The window is the game's own parry counter ([chr+0xb8]+0x550), raised on that frame for the raise
//    animation's frames (windows=standard: by its family; extended: 7) and lowered once they have passed in real time.
//    A rise counts as a raise at once if the player holds or presses guard on that frame; otherwise only if the
//    stance is still up on the next frame (window and lock then timed from the rise). The game raises the stance by
//    itself for a single frame as an attack ends, when the attack was pressed with guard held and guard was let go
//    during it (tested in game 2026-11-28, the same on an unmodded install: guard ID the raise animation, guard track
//    still 0, guard let go 0.9-1.1 s before; on screen a brief twitch of the shield); that gets neither a window nor
//    guard recovery. One window at a time: a raise while one is still open adds nothing. A raise with an animation
//    outside the 11 guard raises gets no window.
//
//    The window closes early when the player presses another action (an attack, a roll, an item: any mapped action
//    but guard), or when the guard stance drops while guard is still held or forced (a guard break, a stagger).
//    Letting go of guard alone keeps the full window.
//
// 2. Guard recovery (lock=1): for 533 ms after the player raises their guard (16 frames, as in Elden Ring), the game's
//    guard action reads as held, so releasing block early doesn't lower the guard until then. It is forced in the
//    player's mapped actions (bit 1, after the key config: controller and keyboard alike, any binding), the moment the
//    pad manipulator maps the frame's input (FUN_140364e40, whose one call is redirected here), so all the game's
//    input handling that frame sees it. Pressing any other action lets go of the lock in that same frame, before the
//    game reads it, so an attack or roll out of a raise plays as with the button released (an attack from a held
//    guard keeps the guard stance, so the lock would otherwise hold guard through it and after it). If the guard
//    drops while forced, the lock lets go too. A raise during the guard's lowering is locked as well.
//
// Reads of game memory go through ReadProcessMemory, so a bad pointer fails the read instead of the game. The DLL
// ships as DS2_GuardParry.dll; its settings and log (DS2_GuardParry.ini, DS2_GuardParry.log) sit beside it under
// those names whatever the DLL itself is called.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define VERSION "1.0-rc7"
#define EXPECT_TIMESTAMP 0x6322ef1du

#define RVA_PLAYER_ACT_VT 0x10e4968u    // PlayerActionCtrl
#define RVA_PLAYER_UPDATE 0x37d380u
#define SLOT_PLAYER_UPDATE 1
#define RVA_PAD_MANIP_VT 0x10e3f18u     // ChrPadManipulator: the locally controlled character's input
#define RVA_MAP 0x364e40u               // maps device input to actions through the key config
#define RVA_MAP_CALL 0x3677ceu          // its one call, in ChrPadManipulator::Update
#define ACT_GUARD 0x2u                  // mapped action 1: guard
#define LOCK_MS 533

// Character: +0xb8 state (+0x14 guard stance, nonzero while guarding; +0x550 parry counter), +0xc0 (+0x1c guard ID,
// the guard animation; +0x78 guard track, nonzero while the guard animation runs, lowering included), +0xe8 → +0x18 manipulator (+0x20 mapped actions: +0x128 pressed, +0x12c held, +0x130
// released, one frame each edge; bit 1 guard, bits 7, 8, 10-15 and others the other actions). PlayerActionCtrl
// +0x140: its character.

static const uint8_t SIG_PLAYER_UPDATE[] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x60, 0x80, 0xb9, 0xd0, 0x01, 0x00, 0x00,
                                            0x00, 0xf3, 0x0f, 0x10, 0x02, 0x48, 0x89, 0xac, 0x24, 0x80, 0x00, 0x00};
static const uint8_t SIG_MAP[] = {0x48, 0x85, 0xd2, 0x0f, 0x84, 0xe8, 0x04, 0x00,
                                  0x00, 0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89};
static const uint8_t SIG_MAP_CALL[] = {0xe8, 0x6d, 0xd6, 0xff, 0xff};

// The 11 guard-raise animations (AABB0010: AA the family, BB 32/33/34) and their Standard windows in 30 fps frames.
// 25 spears, halberds, lances, scythes, twinblades, staffs; 29 swords, daggers, katanas, and the weapons with no raise
// of their own (axes, hammers; in game 2026-11-28 also the caestus and whip, whose WeaponTypeParam family is 20);
// 36 greatswords, greataxes, great hammers; 44/45/46 small shields, medium shields, greatshields. Extended gives each
// 7.
static const struct { uint32_t anim; uint8_t standard; } RAISES[] = {
    {20320010, 6}, {20330010, 6}, {25330010, 5}, {29330010, 6}, {36330010, 4}, {44320010, 6},
    {44340010, 6}, {45320010, 4}, {45340010, 4}, {46320010, 0}, {46340010, 0},
};
#define EXTENDED_FRAMES 7

typedef void (*player_update_fn)(void *self, float *dt);
typedef void (*map_fn)(void *mapped, void *device, void *config);
typedef HRESULT(WINAPI *di8create_fn)(HINSTANCE, DWORD, REFIID, LPVOID *, void *);

static HMODULE g_self;
static HANDLE g_log = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_cs;
static int g_loglevel = 1, g_lock = 1, g_extended;
static LONG g_lines;
static ULONGLONG g_t0;
static LARGE_INTEGER g_qpf;
static uint64_t g_base;
static player_update_fn o_player_update;
static map_fn o_map;

static ULONGLONG now_us(void) {
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (ULONGLONG)(c.QuadPart / g_qpf.QuadPart) * 1000000ull +
           (ULONGLONG)(c.QuadPart % g_qpf.QuadPart) * 1000000ull / (ULONGLONG)g_qpf.QuadPart;
}

// level 1: start-up and problems; level 2: also every window and lock.
static void log_line(int level, const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    if (level > g_loglevel || g_log == INVALID_HANDLE_VALUE || InterlockedIncrement(&g_lines) > 20000) return;
    int n = snprintf(buf, sizeof buf, "%9llu ", (unsigned long long)(GetTickCount64() - g_t0));
    va_start(ap, fmt);
    n += vsnprintf(buf + n, sizeof buf - n - 2, fmt, ap);
    va_end(ap);
    if (n > (int)sizeof buf - 2) n = sizeof buf - 2;
    buf[n++] = '\n';
    DWORD w;
    EnterCriticalSection(&g_cs);
    WriteFile(g_log, buf, (DWORD)n, &w, NULL);
    LeaveCriticalSection(&g_cs);
}

static int rd(uint64_t addr, void *out, size_t n) {
    SIZE_T got = 0;
    memset(out, 0, n);
    if (addr < 0x10000) return 0;
    return ReadProcessMemory(GetCurrentProcess(), (LPCVOID)addr, out, n, &got) && got == n;
}
static uint64_t rq(uint64_t a) { uint64_t v; rd(a, &v, 8); return v; }
static uint32_t rdw(uint64_t a) { uint32_t v; rd(a, &v, 4); return v; }

// The player, their input and the lock (game thread). g_in_held: the mapped actions the player holds, before the
// lock forces guard; g_in_other: other actions pressed since the player's last update.
static uint64_t g_local_chr;
static uint32_t g_in_held, g_in_other, g_win_track;
static uint32_t g_in_guard_prs;      // guard pressed since the player's last update
static int g_rise_pending;          // the stance rose last frame without guard input; a raise if still up this frame
static uint32_t g_rise_other;       // other actions pressed by that frame
static ULONGLONG g_guard_let_go_us; // when the player last let go of guard (their own input)
static ULONGLONG g_rise_us;
static int g_lock_on, g_forced;
static ULONGLONG g_lock_start, g_lock_until;

// The player's window (game thread): open while it holds one count of the parry counter at b8 + 0x550.
static struct {
    int open;
    uint64_t chr, b8;
    ULONGLONG start_us, len_us;
} g_win;

static uint32_t raise_frames(uint32_t guard_id, int *known) {
    for (size_t i = 0; i < sizeof RAISES / sizeof RAISES[0]; i++)
        if (RAISES[i].anim == guard_id) return *known = 1, g_extended ? EXTENDED_FRAMES : RAISES[i].standard;
    return *known = 0, 0;
}

static void window_open(uint64_t chr, uint64_t b8, ULONGLONG start) {
    uint32_t id = rdw(rq(chr + 0xc0) + 0x1c), c;
    int known;
    uint32_t frames = raise_frames(id, &known);
    if (!known) {
        log_line(2, "guard raised with animation %u: not a guard raise, no window", id);
        return;
    }
    if (!frames) {
        log_line(2, "guard raised with %u: no window (0 frames)", id);
        return;
    }
    if (!rd(b8 + 0x550, &c, 4)) return;
    *(volatile uint32_t *)(b8 + 0x550) = c + 1;
    uint32_t c1 = rdw(b8 + 0x550);
    g_win.open = 1, g_win.chr = chr, g_win.b8 = b8, g_win.start_us = start;
    g_win.len_us = (ULONGLONG)frames * 1000000ull / 30;
    g_win_track = rdw(rq(chr + 0xc0) + 0x78);
    log_line(2, "window open, %u frames (%u), parry counter %u>%u", frames, id, c, c1);
}

static void window_close(ULONGLONG now, const char *why) {
    uint32_t c = 0, c1 = 0;
    g_win.open = 0;
    // Only on the same character's state, still in place: after a load the old character is gone.
    if (rq(g_win.chr + 0xb8) == g_win.b8 && rd(g_win.b8 + 0x550, &c, 4) && c) {
        *(volatile uint32_t *)(g_win.b8 + 0x550) = c - 1;
        c1 = rdw(g_win.b8 + 0x550);
    }
    log_line(2, "window closed at %llu ms%s, parry counter %u>%u", (now - g_win.start_us) / 1000, why, c, c1);
}

static void lock_start(ULONGLONG now) {
    if (!g_lock || !o_map || (g_lock_on && now - g_lock_start < 300000)) return;
    g_lock_start = now;
    g_lock_until = now + (ULONGLONG)LOCK_MS * 1000ull;
    g_lock_on = 1;
    log_line(2, "lock start");
}

static void raise_at(uint64_t chr, uint64_t b8, ULONGLONG at, uint32_t other) {
    if (!g_win.open) window_open(chr, b8, at);
    if (!other) lock_start(at);
    else log_line(2, "no lock: another action pressed with the raise (%x)", other);
}

static void h_player_update(void *self, float *dt) {
    uint64_t chr = rq((uint64_t)self + 0x140);
    uint64_t b8 = rq(chr + 0xb8);
    uint32_t stance0 = rdw(b8 + 0x14);
    o_player_update(self, dt);
    if (!chr) return;
    // The locally controlled character is the one whose input comes from the pad manipulator.
    if (rq(rq(rq(chr + 0xe8) + 0x18)) != g_base + RVA_PAD_MANIP_VT) return;
    if (chr != g_local_chr) {
        g_local_chr = chr, g_lock_on = 0, g_rise_pending = 0;
        g_win.open = 0; // a new character: the old one's window went with it
    }
    uint32_t stance1 = rdw(b8 + 0x14), other = g_in_other, guard_in = (g_in_held | g_in_guard_prs) & ACT_GUARD;
    g_in_other = 0, g_in_guard_prs = 0;
    ULONGLONG now = now_us();
    int forced = g_lock_on && now < g_lock_until;
    int held = (g_in_held & ACT_GUARD) || forced;
    if (g_rise_pending) {
        g_rise_pending = 0;
        if (stance1) {
            log_line(2, "guard up without guard held, and still up a frame later: counted from the rise");
            raise_at(chr, b8, g_rise_us, other | g_rise_other);
        } else {
            log_line(2, "guard up for one frame only without guard held (%u; let go %llu ms before): no window, no lock",
                     rdw(rq(chr + 0xc0) + 0x1c), g_guard_let_go_us ? (g_rise_us - g_guard_let_go_us) / 1000 : 0ull);
        }
    }
    if (!stance0 && stance1) {
        if (guard_in) raise_at(chr, b8, now, other);
        else g_rise_pending = 1, g_rise_us = now, g_rise_other = other;
    }
    if (g_win.open) {
        uint32_t track = rdw(rq(chr + 0xc0) + 0x78);
        if (now - g_win.start_us + 8000 >= g_win.len_us) { // the first frame past the window, less half a 60 fps frame
            window_close(now, "");
        } else if (other) {
            char why[48];
            snprintf(why, sizeof why, " (another action pressed: %x)", other);
            window_close(now, why);
        } else if (stance0 && !stance1 && held) {
            window_close(now, " (taken over)");
        } else {
            // For finding a takeover after letting go (lock=0): how the guard comes down inside a window.
            if (stance0 && !stance1)
                log_line(2, "  guard let go at %llu ms, track %u", (now - g_win.start_us) / 1000, track);
            else if (!stance1 && track != g_win_track)
                log_line(2, "  guard track %u>%u at %llu ms", g_win_track, track, (now - g_win.start_us) / 1000);
        }
        g_win_track = track;
    }
    if (g_lock_on) {
        if (now >= g_lock_until) {
            g_lock_on = 0;
            log_line(2, "lock end at %llu ms", (now - g_lock_start) / 1000);
        } else if (stance0 && !stance1) {
            g_lock_on = 0;
            log_line(2, "lock let go at %llu ms (another action took over)", (now - g_lock_start) / 1000);
        }
    }
}

// After the pad manipulator maps the frame's input: note what the player pressed and held; while the lock runs, guard
// reads as held, with no release edge and no repeated press edge; when it ends with guard not held, the game gets the
// release edge then. Another action pressed ends it here, in the frame the game reads that press.
static void h_map(void *mapped, void *device, void *config) {
    o_map(mapped, device, config);
    uint64_t mp = (uint64_t)mapped;
    if (!g_local_chr || !mp || rq(rq(rq(g_local_chr + 0xe8) + 0x18) + 0x20) != mp) return;
    uint32_t prs, held, rel;
    if (!rd(mp + 0x128, &prs, 4) || !rd(mp + 0x12c, &held, 4) || !rd(mp + 0x130, &rel, 4)) return;
    // Other actions pressed in the guard press's own frame count as part of it (a binding that sets two bits).
    uint32_t other = prs & ACT_GUARD ? 0 : prs & ~ACT_GUARD;
    g_in_held = held, g_in_other |= other, g_in_guard_prs |= prs & ACT_GUARD;
    ULONGLONG now = now_us();
    if (rel & ACT_GUARD) g_guard_let_go_us = now;
    if (!g_lock) return;
    int f = g_lock_on && now < g_lock_until;
    if (f && other) {
        g_lock_on = 0, f = 0;
        log_line(2, "lock let go at %llu ms (another action pressed: %x)", (now - g_lock_start) / 1000, other);
    }
    if (f) {
        *(volatile uint32_t *)(mp + 0x12c) = held | ACT_GUARD;
        *(volatile uint32_t *)(mp + 0x130) = rel & ~ACT_GUARD;
        if (g_forced) *(volatile uint32_t *)(mp + 0x128) = prs & ~ACT_GUARD;
    } else if (g_forced && !(held & ACT_GUARD)) {
        *(volatile uint32_t *)(mp + 0x130) = rel | ACT_GUARD;
    }
    g_forced = f;
}

static int patch_slot(uint64_t *slot, void *fn, void **orig, uint64_t expect) {
    DWORD old;
    if (*slot != expect || !VirtualProtect(slot, 8, PAGE_READWRITE, &old)) return 0;
    *orig = (void *)*slot;
    InterlockedExchange64((volatile LONG64 *)slot, (LONG64)(uint64_t)fn);
    VirtualProtect(slot, 8, old, &old);
    return 1;
}

// Point one rel32 call at fn, through a 14-byte absolute jump placed within the call's reach.
static int redirect_call(uint8_t *call, void *fn) {
    uint8_t *stub = NULL;
    uint64_t start = ((uint64_t)call + 0x2000000ull) & ~0xffffull;
    for (uint64_t a = start; a < (uint64_t)call + 0x70000000ull && !stub; a += 0x10000)
        stub = VirtualAlloc((void *)a, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!stub) return 0;
    int64_t rel = (int64_t)(stub - (call + 5));
    if (rel > 0x7fffffffLL || rel < -0x80000000LL) return 0;
    uint64_t target = (uint64_t)fn;
    stub[0] = 0xff, stub[1] = 0x25;
    memset(stub + 2, 0, 4);
    memcpy(stub + 6, &target, 8);
    FlushInstructionCache(GetCurrentProcess(), stub, 14);
    DWORD old;
    if (!VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    int32_t r32 = (int32_t)rel;
    memcpy(call + 1, &r32, 4);
    VirtualProtect(call, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
    return 1;
}

static DWORD WINAPI worker(LPVOID unused) {
    (void)unused;
    wchar_t dir[MAX_PATH], path[MAX_PATH], win[32];
    DWORD n = GetModuleFileNameW(g_self, dir, MAX_PATH);
    while (n && dir[n - 1] != L'\\' && dir[n - 1] != L'/') n--;
    dir[n] = 0;
    _snwprintf(path, MAX_PATH, L"%lsDS2_GuardParry.ini", dir);
    GetPrivateProfileStringW(L"main", L"windows", L"standard", win, 32, path);
    int bad_windows = _wcsicmp(win, L"standard") && _wcsicmp(win, L"extended");
    g_extended = !_wcsicmp(win, L"extended");
    g_lock = GetPrivateProfileIntW(L"main", L"lock", 1, path) != 0;
    g_loglevel = GetPrivateProfileIntW(L"main", L"log", 1, path);
    if (g_loglevel > 0) {
        _snwprintf(path, MAX_PATH, L"%lsDS2_GuardParry.log", dir);
        g_log = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    g_t0 = GetTickCount64();
    QueryPerformanceFrequency(&g_qpf);
    uint8_t *base = (uint8_t *)GetModuleHandleW(NULL);
    uint64_t b = (uint64_t)base;
    g_base = b;
    uint32_t ts = *(uint32_t *)(base + *(uint32_t *)(base + 0x3c) + 8);
    log_line(1, "Guard Parry %s for DS2 SotFS: game timestamp %08x, windows=%s lock=%d log=%d", VERSION, ts,
             g_extended ? "extended" : "standard", g_lock, g_loglevel);
    if (bad_windows) log_line(1, "windows=%ls isn't standard or extended; using standard", win);
    if (ts != EXPECT_TIMESTAMP) {
        log_line(1, "not the supported game version (timestamp 6322ef1d); nothing changed");
        return 0;
    }
    uint64_t *avt = (uint64_t *)(base + RVA_PLAYER_ACT_VT);
    if (memcmp(base + RVA_PLAYER_UPDATE, SIG_PLAYER_UPDATE, sizeof SIG_PLAYER_UPDATE) ||
        avt[SLOT_PLAYER_UPDATE] != b + RVA_PLAYER_UPDATE || memcmp(base + RVA_MAP, SIG_MAP, sizeof SIG_MAP) ||
        memcmp(base + RVA_MAP_CALL, SIG_MAP_CALL, sizeof SIG_MAP_CALL)) {
        log_line(1, "game code differs from the supported version; nothing changed");
        return 0;
    }
    // The input first: the windows and the lock read it.
    o_map = (map_fn)(void *)(base + RVA_MAP);
    if (!redirect_call(base + RVA_MAP_CALL, (void *)h_map)) {
        o_map = NULL;
        log_line(1, "couldn't hook the input mapping; nothing changed");
        return 0;
    }
    int okp = patch_slot(&avt[SLOT_PLAYER_UPDATE], (void *)h_player_update, (void **)&o_player_update, b + RVA_PLAYER_UPDATE);
    log_line(1, "parry window %s; guard recovery %s", okp ? "on" : "FAILED",
             !okp ? "FAILED" : !g_lock ? "off (lock=0)" : "on");
    return 0;
}

__declspec(dllexport) HRESULT WINAPI DirectInput8Create(HINSTANCE inst, DWORD ver, REFIID riid, LPVOID *out,
                                                        void *outer) {
    static di8create_fn real;
    if (!real) {
        wchar_t sys[MAX_PATH], p[MAX_PATH], got[MAX_PATH];
        UINT ns = GetSystemDirectoryW(sys, MAX_PATH);
        _snwprintf(p, MAX_PATH, L"%ls\\dinput8.dll", sys);
        HMODULE m = LoadLibraryW(p);
        DWORD ng = m ? GetModuleFileNameW(m, got, MAX_PATH) : 0;
        // Only the system's own dinput8: Mod Engine's dinput8.dll would call straight back into this function.
        if (m && ng > ns && _wcsnicmp(got, sys, ns) == 0 && m != g_self)
            real = (di8create_fn)(void *)GetProcAddress(m, "DirectInput8Create");
        if (!real) log_line(1, "system dinput8.dll not found");
    }
    if (!real) return E_FAIL;
    return real(inst, ver, riid, out, outer);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = inst;
        DisableThreadLibraryCalls(inst);
        InitializeCriticalSection(&g_cs);
        HANDLE t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
