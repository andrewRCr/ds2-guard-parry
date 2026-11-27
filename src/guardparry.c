// guardparry.c: Guard Parry for Dark Souls II: Scholar of the First Sin (1.0). Loaded by ModEngine through its
// chainDInput8DLLPath setting, so it is also a dinput8 proxy: DirectInput8Create forwards to the system dinput8.dll.
//
// Two things, both for the game build with PE timestamp 0x6322ef1d (anything else: nothing is changed):
//
// 1. The parry window. The mod's TAE gives each guard-raise animation an InvokeParry event (type 1220) marked by its
//    4th parameter (GP_MARKER), with the window's length in 30 fps frames as its 2nd. The game would open such an
//    event's parry window only for the last part of the event, sized from the right-hand weapon; this DLL instead
//    opens it on the raise's first frame and closes it once that many frames have passed in real time. One window per
//    raise: the raise clip keeps updating a second marked event during its hand-off to the hold, and that one does
//    nothing. The window is the game's own parry counter ([chr+0xb8]+0x550), raised and lowered through the event
//    handler's own held flag, so the handler's destructor cleans up a raise cut short. When the raise's event ends
//    before the window does (the event ends ~0.183 s in, a 6-frame window at 0.2 s), the player's window stays up
//    and the player's per-frame update closes it on time.
//
// 2. Guard recovery (lock=1): for lock_ms after the player raises their guard (533 ms, 16 frames, as in Elden Ring),
//    the game's guard action reads as held, so releasing block early doesn't lower the guard until then. It is forced
//    in the player's mapped actions (bit 1, after the key config: controller and keyboard alike, any binding), the
//    moment the pad manipulator maps the frame's input (FUN_140364e40, whose one call is redirected here), so all the
//    game's input handling that frame sees it. A roll, attack or anything else that takes over still does, as with the
//    button held down; if the guard drops while forced, the lock lets go at once. A raise during the guard's lowering
//    skips the raise animation; it is locked too, and gets a window of the last full raise's length.
//
// Reads of game memory go through ReadProcessMemory, so a bad pointer fails the read instead of the game. Settings
// and the log (guardparry.ini, guardparry.log) sit beside the DLL.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define VERSION "1.0"
#define EXPECT_TIMESTAMP 0x6322ef1du
#define GP_MARKER 0x47505259u           // "YRPG": the mod's guard-raise parry events
#define EV_INVOKE_PARRY 1220

#define RVA_PARRYCTRL_VT 0x10c2228u     // ChrMorphemeTimeActTrackParryCtrl
#define RVA_TRACK_UPDATE 0x16cd70u
#define SLOT_TRACK_UPDATE 2
#define RVA_PLAYER_ACT_VT 0x10e4968u    // PlayerActionCtrl
#define RVA_PLAYER_UPDATE 0x37d380u
#define SLOT_PLAYER_UPDATE 1
#define RVA_PAD_MANIP_VT 0x10e3f18u     // ChrPadManipulator: the locally controlled character's input
#define RVA_MAP 0x364e40u               // maps device input to actions through the key config
#define RVA_MAP_CALL 0x3677ceu          // its one call, in ChrPadManipulator::Update
#define ACT_GUARD 0x2u                  // mapped action 1: guard

// Character: +0xb8 state (+0x14 guard stance, nonzero while guarding; +0x550 parry counter), +0xc0 (+0x78 guard
// track), +0xe8 → +0x18 manipulator (+0x20 mapped actions: +0x128 pressed, +0x12c held, +0x130 released).
// PlayerActionCtrl +0x140: its character. Parry-track handler: +0x18 character, +0x20 held flag. Event: +0x8 type,
// +0x10 parameters, +0x18 time, +0x29 ends this frame.

static const uint8_t SIG_TRACK_UPDATE[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b,
                                           0xd9, 0x8b, 0x4a, 0x08, 0x48, 0x8b, 0xfa, 0x81, 0xe9, 0xc4, 0x04, 0x00};
static const uint8_t SIG_PLAYER_UPDATE[] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x60, 0x80, 0xb9, 0xd0, 0x01, 0x00, 0x00,
                                            0x00, 0xf3, 0x0f, 0x10, 0x02, 0x48, 0x89, 0xac, 0x24, 0x80, 0x00, 0x00};
static const uint8_t SIG_MAP[] = {0x48, 0x85, 0xd2, 0x0f, 0x84, 0xe8, 0x04, 0x00,
                                  0x00, 0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89};
static const uint8_t SIG_MAP_CALL[] = {0xe8, 0x6d, 0xd6, 0xff, 0xff};

typedef void (*track_update_fn)(void *handler, void *ev);
typedef void (*player_update_fn)(void *self, float *dt);
typedef void (*map_fn)(void *mapped, void *device, void *config);
typedef HRESULT(WINAPI *di8create_fn)(HINSTANCE, DWORD, REFIID, LPVOID *, void *);

static HMODULE g_self;
static HANDLE g_log = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_cs;
static int g_loglevel = 1, g_lock = 1, g_lock_ms = 533;
static LONG g_lines;
static ULONGLONG g_t0;
static LARGE_INTEGER g_qpf;
static uint64_t g_base;
static track_update_fn o_track_update;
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
static uint8_t rb(uint64_t a) { uint8_t v; rd(a, &v, 1); return v; }

// Characters whose PlayerActionCtrl updates every frame (game thread only): their windows may outlive their event.
typedef struct {
    uint64_t chr;
    ULONGLONG tick_us;
} tick_t;
static tick_t g_ticks[8];
static int ticks_recent(uint64_t chr, ULONGLONG now) {
    for (int i = 0; i < 8; i++)
        if (g_ticks[i].chr == chr && now - g_ticks[i].tick_us < 100000) return 1;
    return 0;
}
static void ticks_note(uint64_t chr, ULONGLONG now) {
    tick_t *t = &g_ticks[0];
    for (int i = 0; i < 8; i++) {
        if (g_ticks[i].chr == chr) { t = &g_ticks[i]; break; }
        if (g_ticks[i].tick_us < t->tick_us) t = &g_ticks[i];
    }
    t->chr = chr, t->tick_us = now;
}

// One window per raise and character (game thread only). A raise starts at a marked event's first frame (t < 0.1 s)
// more than 300 ms after the last raise's start, or at a raise during the lowering (opened by the player's update).
typedef struct {
    uint64_t chr, owner;
    ULONGLONG start_us, len_us;
    int used, orphan;
} raise_t;
static raise_t g_raise[8];
static raise_t *raise_slot(uint64_t chr) {
    raise_t *r = NULL, *old = &g_raise[0];
    for (int i = 0; i < 8; i++) {
        if (g_raise[i].chr == chr) r = &g_raise[i];
        if (g_raise[i].start_us < old->start_us) old = &g_raise[i];
    }
    return r ? r : old;
}
static raise_t *raise_for(uint64_t chr, ULONGLONG now, float t) {
    raise_t *r = raise_slot(chr);
    if (r->chr == chr && (t >= 0.1f || now - r->start_us <= 300000)) return r;
    if (t >= 0.1f) return NULL;
    if (r->orphan) return r; // never drop a window that still holds the counter
    memset(r, 0, sizeof *r);
    r->chr = chr, r->start_us = now;
    return r;
}

// The player, and the lock (game thread).
static uint64_t g_local_chr;
static uint32_t g_local_frames;     // the last full raise's window length, for raises during the lowering
static int g_lock_on, g_forced;
static ULONGLONG g_lock_start, g_lock_until;

static void h_track_update(void *handler, void *ev) {
    uint64_t hd = (uint64_t)handler, e = (uint64_t)ev;
    uint32_t prm[4], probe;
    if (rdw(e + 8) != EV_INVOKE_PARRY || !rd(rq(e + 0x10), prm, sizeof prm) || prm[3] != GP_MARKER) {
        o_track_update(handler, ev);
        return;
    }
    uint64_t chr = rq(hd + 0x18), b8 = rq(chr + 0xb8);
    if (!rd(b8 + 0x550, &probe, 4) || !rd(hd + 0x20, &probe, 1)) return;
    volatile uint32_t *cnt = (volatile uint32_t *)(b8 + 0x550);
    volatile uint8_t *held = (volatile uint8_t *)(hd + 0x20);
    ULONGLONG now = now_us();
    float t;
    rd(e + 0x18, &t, 4);
    uint8_t ends = rb(e + 0x29);
    raise_t *r = raise_for(chr, now, t);
    if (r && !r->used && !*held && !ends) {
        r->used = 1;
        r->len_us = (ULONGLONG)prm[1] * 1000000ull / 30;
        if (chr == g_local_chr) g_local_frames = prm[1];
        if (r->len_us > 8000) {
            *cnt = *cnt + 1;
            *held = 1;
            r->owner = hd;
            log_line(2, "window open, %u frames", prm[1]);
        }
    }
    if (r && *held && r->owner == hd) {
        ULONGLONG el = now - r->start_us;
        if (el + 8000 >= r->len_us) { // close on the first frame past the window, less half a 60 fps frame
            if (*cnt) *cnt = *cnt - 1;
            *held = 0;
            log_line(2, "window closed at %llu ms", el / 1000);
        } else if (ends) {
            *held = 0;
            if (ticks_recent(chr, now)) {
                r->orphan = 1;
            } else {
                if (*cnt) *cnt = *cnt - 1;
                log_line(2, "window closed at %llu ms (event ended)", el / 1000);
            }
        }
    }
    if (*held && (!r || r->owner != hd)) { // a handler still holding a window from an earlier raise
        if (*cnt) *cnt = *cnt - 1;
        *held = 0;
    }
}

static void lock_start(ULONGLONG now) {
    if (!g_lock || !o_map || (g_lock_on && now - g_lock_start < 300000)) return;
    g_lock_start = now;
    g_lock_until = now + (ULONGLONG)g_lock_ms * 1000ull;
    g_lock_on = 1;
    log_line(2, "lock start");
}

static void h_player_update(void *self, float *dt) {
    uint64_t chr = rq((uint64_t)self + 0x140);
    uint64_t b8 = rq(chr + 0xb8);
    uint32_t stance0 = rdw(b8 + 0x14), track0 = rdw(rq(chr + 0xc0) + 0x78);
    o_player_update(self, dt);
    if (!chr) return;
    uint32_t stance1 = rdw(b8 + 0x14);
    ULONGLONG now = now_us();
    ticks_note(chr, now);
    for (int i = 0; i < 8; i++) { // windows that outlived their event
        raise_t *r = &g_raise[i];
        if (!r->orphan || r->chr != chr) continue;
        ULONGLONG el = now - r->start_us;
        if (el + 8000 >= r->len_us) {
            uint32_t c;
            if (rd(b8 + 0x550, &c, 4) && c) *(volatile uint32_t *)(b8 + 0x550) = c - 1;
            r->orphan = 0;
            log_line(2, "window closed at %llu ms", el / 1000);
        }
    }
    // The locally controlled character is the one whose input comes from the pad manipulator.
    if (rq(rq(rq(chr + 0xe8) + 0x18)) != g_base + RVA_PAD_MANIP_VT) return;
    if (chr != g_local_chr) g_local_chr = chr, g_local_frames = 0, g_lock_on = 0;
    if (!stance0 && stance1) {
        if (track0 && g_local_frames) { // a raise during the lowering: no raise animation, so open its window here
            raise_t *r = raise_slot(chr);
            uint32_t c;
            if (!r->orphan && rd(b8 + 0x550, &c, 4)) {
                memset(r, 0, sizeof *r);
                r->chr = chr, r->start_us = now, r->used = 1, r->orphan = 1;
                r->len_us = (ULONGLONG)g_local_frames * 1000000ull / 30;
                *(volatile uint32_t *)(b8 + 0x550) = c + 1;
                log_line(2, "window open, %u frames (raise during the lowering)", g_local_frames);
            }
        }
        lock_start(now);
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

// After the pad manipulator maps the frame's input: while the lock runs, guard reads as held, with no release edge
// and no repeated press edge; when it ends with guard not held, the game gets the release edge then.
static void h_map(void *mapped, void *device, void *config) {
    o_map(mapped, device, config);
    uint64_t mp = (uint64_t)mapped;
    if (!g_lock || !g_local_chr || !mp || rq(rq(rq(g_local_chr + 0xe8) + 0x18) + 0x20) != mp) return;
    uint32_t prs, held, rel;
    if (!rd(mp + 0x128, &prs, 4) || !rd(mp + 0x12c, &held, 4) || !rd(mp + 0x130, &rel, 4)) return;
    int f = g_lock_on && now_us() < g_lock_until;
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
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    DWORD n = GetModuleFileNameW(g_self, dir, MAX_PATH);
    while (n && dir[n - 1] != L'\\' && dir[n - 1] != L'/') n--;
    dir[n] = 0;
    _snwprintf(path, MAX_PATH, L"%lsguardparry.ini", dir);
    g_lock = GetPrivateProfileIntW(L"main", L"lock", 1, path);
    g_lock_ms = GetPrivateProfileIntW(L"main", L"lock_ms", 533, path);
    g_loglevel = GetPrivateProfileIntW(L"main", L"log", 1, path);
    if (g_loglevel > 0) {
        _snwprintf(path, MAX_PATH, L"%lsguardparry.log", dir);
        g_log = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    g_t0 = GetTickCount64();
    QueryPerformanceFrequency(&g_qpf);
    uint8_t *base = (uint8_t *)GetModuleHandleW(NULL);
    uint64_t b = (uint64_t)base;
    g_base = b;
    uint32_t ts = *(uint32_t *)(base + *(uint32_t *)(base + 0x3c) + 8);
    log_line(1, "Guard Parry %s for DS2 SotFS: game timestamp %08x, lock=%d lock_ms=%d log=%d", VERSION, ts, g_lock,
             g_lock_ms, g_loglevel);
    if (ts != EXPECT_TIMESTAMP) {
        log_line(1, "not the supported game version (timestamp 6322ef1d); nothing changed");
        return 0;
    }
    uint64_t *tvt = (uint64_t *)(base + RVA_PARRYCTRL_VT), *avt = (uint64_t *)(base + RVA_PLAYER_ACT_VT);
    if (memcmp(base + RVA_TRACK_UPDATE, SIG_TRACK_UPDATE, sizeof SIG_TRACK_UPDATE) ||
        memcmp(base + RVA_PLAYER_UPDATE, SIG_PLAYER_UPDATE, sizeof SIG_PLAYER_UPDATE) ||
        tvt[SLOT_TRACK_UPDATE] != b + RVA_TRACK_UPDATE || avt[SLOT_PLAYER_UPDATE] != b + RVA_PLAYER_UPDATE) {
        log_line(1, "game code differs from the supported version; nothing changed");
        return 0;
    }
    // The player's update first: the windows rely on it to close on time.
    int okp = patch_slot(&avt[SLOT_PLAYER_UPDATE], (void *)h_player_update, (void **)&o_player_update, b + RVA_PLAYER_UPDATE);
    int okw = okp && patch_slot(&tvt[SLOT_TRACK_UPDATE], (void *)h_track_update, (void **)&o_track_update, b + RVA_TRACK_UPDATE);
    int okl = 0;
    if (okw && g_lock && memcmp(base + RVA_MAP, SIG_MAP, sizeof SIG_MAP) == 0 &&
        memcmp(base + RVA_MAP_CALL, SIG_MAP_CALL, sizeof SIG_MAP_CALL) == 0) {
        o_map = (map_fn)(void *)(base + RVA_MAP);
        okl = redirect_call(base + RVA_MAP_CALL, (void *)h_map);
        if (!okl) o_map = NULL;
    }
    log_line(1, "parry window %s; guard recovery %s", okw ? "on" : "FAILED",
             !g_lock ? "off (lock=0)" : okl ? "on" : "FAILED");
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
        // Only the system's own dinput8: ModEngine's dinput8.dll would call straight back into this function.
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
