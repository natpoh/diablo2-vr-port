// flat_lob_cells.cpp - [input] flat_potion_walls, the game's side (vr/flat_lob_cells.h): the server's collision mask of the cells under a thrown potion's arc,
// read with the game's own calls on its thread (single player or the host), kept for the mouse thread's arc (vr/input/flat_click.cpp FlatLobTick).
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>

#include <D2RLPlugin/api.h>

#include "flat_lob_cells.h"
#include "melee_touch.h"
#include "sigscan.h"

using namespace D2RL;

namespace gamestate {
uint64_t LocalPlayer();
}

namespace lobcells {
namespace {

// The game's (3.3.93787), as vr/unleashed_wall_cells.cpp has them: the hero's server room, the room holding a cell, a cell's collision mask.
constexpr uint64_t RVA_ROOM_OF = 0x34B440, RVA_ROOM_POINT = 0x38DFB0, RVA_CELL_MASK = 0x364D50;
using RoomOfFn = uintptr_t (*)(uintptr_t unit);
using RoomPointFn = uintptr_t (*)(uintptr_t room, int x, int y);
using MaskFn = uint16_t (*)(uintptr_t room, int x, int y, int size, int mask);
using LookupFn = uintptr_t (*)(uintptr_t game, int type, uint32_t id);

constexpr uint64_t kGapMs = 40;       // batches no closer than this
constexpr uint64_t kQueuedMs = 2000;  // a batch queued and not run in this long is given up (the loader drops queued work at a session change)

const PluginContext* g_ctx = nullptr;
const ThreadService* g_threads = nullptr;
std::atomic<bool> g_on{false}, g_faulted{false};
std::atomic<int> g_state{0};
std::atomic<uint32_t> g_hero{0};
std::mutex g_mutex;            // the cache, the batch
Cache g_cache;
uint64_t g_session = 0;
Ask g_batch;
uint64_t g_batchSession = 0;
bool g_queued = false;
uint64_t g_queuedAt = 0, g_lastAt = 0;

void Log(const char* t) {
    if (g_ctx) g_ctx->LogInfo(t);
}
void Fault(const char* where) {
    if (g_faulted.exchange(true)) return;
    g_state.store(4);
    char b[200];
    snprintf(b, sizeof b, "flat potion walls: a fault in the game's %s - the cells are off for this session, a thrown potion's arc passes walls", where);
    Log(b);
}
bool Read(void* d, uintptr_t s, size_t n) noexcept {
    if (s < 0x10000) return false;
    __try { memcpy(d, reinterpret_cast<const void*>(s), n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool CallLookup(uintptr_t fn, uintptr_t game, uint32_t id, uintptr_t* out) noexcept {
    __try { *out = reinterpret_cast<LookupFn>(fn)(game, 0, id); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool CallRoomOf(uintptr_t fn, uintptr_t unit, uintptr_t* out) noexcept {
    __try { *out = reinterpret_cast<RoomOfFn>(fn)(unit); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool CallRoomPoint(uintptr_t fn, uintptr_t room, int x, int y, uintptr_t* out) noexcept {
    __try { *out = reinterpret_cast<RoomPointFn>(fn)(room, x, y); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool CallMask(uintptr_t fn, uintptr_t room, int x, int y, uint16_t* out) noexcept {
    __try { *out = reinterpret_cast<MaskFn>(fn)(room, x, y, 1, 0xFFFF); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// On the game's thread: the batch's cells, each from the room of the one before (a path's cells are neighbours).
void __cdecl Sample(const PluginContext*, void*) noexcept {
    Ask ask;
    uint64_t session = 0;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        ask = g_batch;
        session = g_batchSession;
        g_queued = false;
    }
    if (g_faulted.load() || ask.n == 0) return;
    const uintptr_t roomOf = d2rsig::Addr(RVA_ROOM_OF), roomPoint = d2rsig::Addr(RVA_ROOM_POINT), mask = d2rsig::Addr(RVA_CELL_MASK);
    if (!roomOf || !roomPoint || !mask) { g_state.store(2); return; }
    uintptr_t game = 0, lookup = 0;
    if (!meleetouch::ServerLookup(&game, &lookup)) { g_state.store(3); return; }
    const uint32_t heroId = g_hero.load();
    if (!heroId || !session || session != gamestate::LocalPlayer()) return;
    uintptr_t hero = 0, room = 0;
    uint32_t head[3] = {};
    if (!CallLookup(lookup, game, heroId, &hero)) { Fault("unit lookup"); return; }
    if (!hero || !Read(head, hero, sizeof head) || head[0] != 0 || head[2] != heroId) return;
    if (!CallRoomOf(roomOf, hero, &room)) { Fault("room of the hero"); return; }
    if (!room) return;
    Kind kinds[kMaxAsk];
    for (int i = 0; i < ask.n; ++i) {
        const int cx = ask.x[i], cz = ask.z[i];
        const bool offMap = cx < 1 || cz < 1 || cx > 65534 || cz > 65534;
        uintptr_t next = 0;
        uint16_t bits = 0;
        if (!offMap) {
            if (!CallRoomPoint(roomPoint, room, cx, cz, &next)) { Fault("room of a cell"); return; }
            if (next && !CallMask(mask, next, cx, cz, &bits)) { Fault("cell's collision bits"); return; }
            if (next) room = next;
        }
        kinds[i] = Classify(offMap, next != 0, bits);
    }
    const uint64_t now = GetTickCount64();
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_session != session) { g_cache.Clear(); g_session = session; }
        for (int i = 0; i < ask.n; ++i) g_cache.Put(ask.x[i], ask.z[i], kinds[i], now);
    }
    if (g_state.exchange(1) != 1) {
        char b[160];
        snprintf(b, sizeof b, "flat potion walls: the game's collision cells answer (%d under the arc) - walls, closed doors and solid objects stop a thrown potion", ask.n);
        Log(b);
    }
}

}  // namespace

void Init(const PluginContext* ctx) {
    g_ctx = ctx;
    const ThreadService* t = nullptr;
    g_threads = ctx && ctx->QueryService(&t) == ServiceQueryResult::Success ? t : nullptr;
}

void Configure(bool on) {
    g_on.store(on);
    meleetouch::SetLobWanted(on);
    if (!on) {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_cache.Clear();
    }
}
bool On() { return g_on.load(); }

void SetHero(uint32_t id) {
    g_hero.store(id);
    meleetouch::SetLobHero(id);
}

Kind At(int x, int z, uint64_t now, bool* again) {
    if (!g_on.load() || g_faulted.load()) { if (again) *again = false; return kUnknown; }
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_session != gamestate::LocalPlayer()) { if (again) *again = true; return kUnknown; }
    return g_cache.Get(x, z, now, again);
}

void Want(const Ask& a, uint64_t now) {
    if (!g_on.load() || g_faulted.load() || a.n == 0 || !g_ctx || !g_threads || !g_threads->runOnGameThread) return;
    const uint64_t session = gamestate::LocalPlayer();
    if (!session) return;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_queued && now - g_queuedAt < kQueuedMs) return;
        if (now - g_lastAt < kGapMs) return;
        if (g_session != session) { g_cache.Clear(); g_session = session; }
        g_batch = a;
        g_batchSession = session;
        g_queued = true;
        g_queuedAt = g_lastAt = now;
    }
    if (g_threads->runOnGameThread(g_ctx, &Sample, nullptr) != Threads::Result::Success) {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_queued = false;
    }
}

int State() { return g_state.load(); }

}  // namespace lobcells
