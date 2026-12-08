// ticks_per_frame (engine tier): at the top speed the game runs one in-game hour per frame. Each frame
// FUN_1402068d0 (called from the in-game update FUN_140e44d40) posts a tick command when the speed's
// divisor says one is due (at the top speed always: the divisor is 0); the next frame's command pump
// (FUN_1422c9c20) runs it, FUN_140f88c10 (the command's execute: the hour FUN_1401f3670 on the game state
// [0x1433e3b30], then the multiplayer lag check). So every hour also pays for a whole frame outside the
// tick (NOTES.md V22). Frames inside a long tick are drawn by the game itself (FUN_1402bacd0, about 20 a
// second at the top speed) and stay.
//
// With [ticks_per_frame] budget_ms = N (0, the default, leaves the game's pacing), the hook on the hour
// (FUN_1401f3670; the execute itself is engine_events' hook) runs further hours while less than N ms have
// passed since this frame's first hour, up to max_ticks hours per frame, as long as the game is at its top
// speed, not paused, has at most one player (single player; multiplayer is left to the game) and the
// session is not in state 0xb (the execute's own check before an hour). The hours are the game's own, run
// one after the other as the game would over several frames, all inside the tick command; only the frames
// between them are left out.
#include <windows.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "loader.h"
#include "signatures.h"

namespace {

typedef void (*HourFn)(void* gameState);
typedef void* (*SessionGetFn)(void* session);
typedef int (*SessionStateFn)(void* object);
HourFn g_hour = nullptr;
SessionStateFn g_sessionState = nullptr;  // FUN_1407774c0

uint8_t** g_gameState = nullptr;  // [0x1433e3b30]
void** g_session = nullptr;       // [0x1433e3f88]
int* g_speedCount = nullptr;       // [0x1433ec50c]: entries of the speed divisor table, 0 = built-in table
float** g_speedTable = nullptr;    // [0x1433ec500]

const size_t kSpeedOffset = 0x4bc;   // int: speed index
const size_t kPausedOffset = 0x4c0;  // char: paused
const size_t kPlayersOffset = 0x104; // int: players in the game (multiplayer lag check, FUN_140f88c10)

int g_budgetMs = 0;
int g_maxTicks = 24;
LARGE_INTEGER g_qpcFreq;
int g_depth = 0;  // main thread only

volatile LONG64 g_frames = 0, g_hours = 0, g_extra = 0;
bool g_loggedPlayers = false;

bool TopSpeed(uint8_t* gs) {
    int speed = *(int*)(gs + kSpeedOffset);
    int count = *g_speedCount;
    float divisor;
    if (count == 0) {  // the game's built-in table
        static const float kBuiltIn[5] = {2.0f, 0.5f, 0.2f, 0.1f, 0.0f};
        int i = speed < 0 ? 0 : (speed > 4 ? 4 : speed);
        divisor = kBuiltIn[i];
    } else {
        int i = speed < 0 ? 0 : (speed > count - 1 ? count - 1 : speed);
        divisor = (*g_speedTable)[i];
    }
    return divisor <= 0.0f;
}

bool MayRunAnother(uint8_t* gs) {
    if (!gs || *g_gameState != gs) return false;
    if (*(char*)(gs + kPausedOffset) != 0) return false;
    int players = *(int*)(gs + kPlayersOffset);
    if (!g_loggedPlayers) {
        g_loggedPlayers = true;
        Log("ticks_per_frame: %d player(s) in the game", players);
    }
    if (players > 1) return false;
    if (!TopSpeed(gs)) return false;
    void* session = *g_session;
    if (!session) return false;
    void* object = (*(SessionGetFn*)(*(uint8_t**)session + 0x88))(session);
    return object && g_sessionState(object) != 0xb;
}

void HourDetour(void* gameState) {
    if (g_depth > 0) {  // a frame drawn inside the hour ran the pump again
        g_hour(gameState);
        return;
    }
    ++g_depth;
    LARGE_INTEGER start, now;
    QueryPerformanceCounter(&start);
    uint8_t* gs = (uint8_t*)gameState;
    g_hour(gameState);
    long long hours = 1;
    const long long budget = (long long)g_budgetMs * g_qpcFreq.QuadPart / 1000;
    while (hours < g_maxTicks && MayRunAnother(gs)) {
        QueryPerformanceCounter(&now);
        if (now.QuadPart - start.QuadPart >= budget) break;
        g_hour(gameState);
        ++hours;
    }
    --g_depth;
    g_frames += 1;
    g_hours += hours;
    g_extra += hours - 1;
}

}  // namespace

void TicksPerFrameReadConfig(const wchar_t* iniPath) {
    if (!iniPath) return;
    g_budgetMs = (int)GetPrivateProfileIntW(L"ticks_per_frame", L"budget_ms", 0, iniPath);
    g_maxTicks = (int)GetPrivateProfileIntW(L"ticks_per_frame", L"max_ticks", 24, iniPath);
    if (g_budgetMs < 0) g_budgetMs = 0;
    if (g_budgetMs > 1000) g_budgetMs = 1000;
    if (g_maxTicks < 1) g_maxTicks = 1;
    if (g_maxTicks > 240) g_maxTicks = 240;
}

void TicksPerFrameStats(char* buf, size_t size) {
    long long frames = g_frames, hours = g_hours, extra = g_extra;
    g_frames = g_hours = g_extra = 0;
    if (g_budgetMs == 0) {
        buf[0] = 0;
        return;
    }
    sprintf_s(buf, size, "; ticks per frame: %lld hours in %lld frames (%lld without a frame between)", hours, frames,
              extra);
}

bool TicksPerFrameInit() {
    if (g_budgetMs == 0) {
        Log("ticks_per_frame: [ticks_per_frame] budget_ms is 0; the game's pacing (one hour per frame at the top speed)");
        return true;
    }
    uint8_t* site = SigFindUnique("ticks_per_frame_execute", kSigTickExecuteHour);
    uint8_t* poster = SigFindUnique("ticks_per_frame_poster", kSigTickPoster);
    if (!site || !poster) {
        Log("ticks_per_frame: the tick command or its poster was not found as analysed; off");
        return false;
    }
    uint8_t* fn = site - kTickExecuteHourFromStart;
    static const uint8_t kStart[] = {0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x5B, 0x08};
    if (memcmp(fn, kStart, sizeof kStart) != 0) {
        Log("ticks_per_frame: the tick command's start is not as analysed; off");
        return false;
    }
    g_gameState = (uint8_t**)SigRipTarget(site, 3, 7);                             // mov rbp,[game state]
    g_speedCount = (int*)SigRipTarget(poster + kTickPosterSpeedCount, 2, 6);       // mov ecx,[count]
    g_speedTable = (float**)SigRipTarget(poster + kTickPosterSpeedTable, 3, 7);    // mov rax,[table]
    g_session = (void**)SigRipTarget(site + 7, 3, 7);                                // mov rcx,[session]
    g_sessionState = (SessionStateFn)SigFollowRel32(site + kTickExecuteStateCall);  // call: the state
    uint8_t* hour = SigFollowRel32(site + kTickExecuteHourCall);                    // call: the hour
    if (!g_gameState || !g_speedCount || !g_speedTable || !g_session || !g_sessionState || !hour) {
        Log("ticks_per_frame: the game state or speed table address is not as analysed; off");
        return false;
    }
    QueryPerformanceFrequency(&g_qpcFreq);
    if (!HookQueue(hour, (void*)&HourDetour, (void**)&g_hour, "ticks_per_frame")) {
        Log("ticks_per_frame: hook failed; off");
        return false;
    }
    Log("ticks_per_frame: at the top speed, in single player, hours run one after the other for up to %d ms, at most "
        "%d per frame (%s)",
        g_budgetMs, g_maxTicks, DescribeAddress(hour).c_str());
    return true;
}
