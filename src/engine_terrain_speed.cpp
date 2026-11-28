// terrain_speed (engine tier): a ship's travel speed in a terrain, by its design's modules (NOTES.md
// U24). The game's speed of a task force (or a ship) in a province, FUN_140c90120 on 1.20.1: the
// stats' naval speed (the task force's: its slowest ship's) times its modifiers. Hooked: for a task
// force, the slowest ship again, each ship's speed times its factor in the province's terrain.
#include <windows.h>

#include <atomic>
#include <stdint.h>

#include "engine.h"
#include "loader.h"
#include "signatures.h"

namespace Engine {
namespace {

template <typename T>
T Rd(const void* p, size_t off) {
    return *(const T*)((const uint8_t*)p + off);
}

using Speed_t = int64_t*(__fastcall*)(int64_t* out, uint8_t* taskForce, uint8_t* ship, uint8_t* stats, void* fleet,
                                      uint8_t* province, char flag);
uint8_t* g_speed = nullptr;
Speed_t g_speedOrig = nullptr;
uint32_t g_statSpeed = 0;     // stats -> naval speed (fixed point, 1/100000)
uint32_t g_tfProvince = 0;    // task force -> the province it is in
TerrainSpeedHooks g_hooks = {};
std::atomic<bool> g_off{false};

const size_t kTfStats = 0x138, kTfShips = 0x348, kTfShipCount = 0x354, kShipStats = 0x80, kShipEquipment = 0x40,
             kEquipData = 0x8, kEquipCount = 0x14, kEquipEntry = 0x18;
void** g_vtTaskForce = nullptr;
void** g_vtShip = nullptr;

bool IsA(const void* p, void** vt) { return p && vt && *(void** const*)p == vt; }

void** g_vtVariant = nullptr;
void** g_vtModule = nullptr;
std::atomic<int> g_layoutLogged{0};
const size_t kEquipDesigns = 0x20, kEquipDesignCount = 0x2c, kDesignSlots = 0xb8, kDesignSlotCount = 0xc4, kModuleToken = 0x8,
             kModuleCategory = 0x40;
const int64_t kOne = 100000;

void Layout(const char* what) {
    if (g_layoutLogged.fetch_add(1) < 5) Log("terrain_speed: %s; this speed is the game's", what);
}

// A ship's factor in a terrain (1/100000) by its design's modules (the ship's equipment: its design
// and amount, ship +0x40 +0x20; the design's slots +0xb8, a module each).
int64_t ShipFactor(const uint8_t* ship, const void* terrain) {
    const uint8_t* equip = ship + kShipEquipment;
    int n = Rd<int>(equip, kEquipDesignCount);
    const uint8_t* list = Rd<const uint8_t*>(equip, kEquipDesigns);
    if (n < 1 || n > 16 || !list) return kOne;
    const uint8_t* design = Rd<const uint8_t*>(list, 0);
    if (!IsA(design, g_vtVariant)) {
        Layout("a ship's design is not a CEquipmentVariant");
        return kOne;
    }
    int slots = Rd<int>(design, kDesignSlotCount);
    const uint8_t* data = Rd<const uint8_t*>(design, kDesignSlots);
    if (slots < 0 || slots > 64 || (slots && !data)) {
        Layout("a design's module slots are not as analysed");
        return kOne;
    }
    int names[64], cats[64], m = 0;
    for (int i = 0; i < slots; ++i) {
        const uint8_t* mod = Rd<const uint8_t*>(data, (size_t)i * 16 + 8);
        if (!mod) continue;
        if (!IsA(mod, g_vtModule)) {
            Layout("a design's module is not a CEquipmentModule");
            return kOne;
        }
        names[m] = Rd<int>(mod, kModuleToken), cats[m] = Rd<int>(mod, kModuleCategory), ++m;
    }
    return g_hooks.factor(terrain, names, cats, m);
}

// The task force's speed again with each ship's factor: the slowest ship's speed times its factor,
// over the slowest ship's (the stats') speed; the game's modifiers stay as they were applied.
void Adjust(int64_t* out, uint8_t* tf, uint8_t* ship, uint8_t* stats, uint8_t* province) {
    if (!province) province = Rd<uint8_t*>(tf, g_tfProvince);
    int id = province ? ProvinceIdOf(province) : 0;
    const void* terrain = id > 0 ? ProvinceTerrain(id) : nullptr;
    if (!terrain) return;
    if (ship) {  // one ship
        if (!IsA(ship, g_vtShip)) return;
        int64_t f = ShipFactor(ship, terrain);
        if (f != kOne) *out = *out * f / kOne;
        return;
    }
    if (!IsA(tf, g_vtTaskForce) || stats != Rd<uint8_t*>(tf, kTfStats)) return;
    int64_t base = Rd<int64_t>(stats, g_statSpeed);
    int n = Rd<int>(tf, kTfShipCount);
    uint8_t* const* ships = Rd<uint8_t* const*>(tf, kTfShips);
    if (base <= 0 || n < 1 || n > 10000 || !ships) return;
    int64_t slowest = -1;
    bool changed = false;
    for (int i = 0; i < n; ++i) {
        if (!IsA(ships[i], g_vtShip)) {
            Layout("a task force's ship is not a CShip");
            return;
        }
        int64_t f = ShipFactor(ships[i], terrain);
        int64_t v = Rd<int64_t>(ships[i], kShipStats + g_statSpeed) * f / kOne;
        changed = changed || f != kOne;
        if (slowest < 0 || v < slowest) slowest = v;
    }
    if (changed && slowest > 0) *out = *out * slowest / base;
}

void AdjustSafe(int64_t* out, uint8_t* tf, uint8_t* ship, uint8_t* stats, uint8_t* province) {
    __try {
        Adjust(out, tf, ship, stats, province);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: terrain_speed: fault while computing a ship's speed; terrain speeds are off for this session");
    }
}

int64_t* __fastcall HookSpeed(int64_t* out, uint8_t* tf, uint8_t* ship, uint8_t* stats, void* fleet, uint8_t* province, char flag) {
    int64_t* r = g_speedOrig(out, tf, ship, stats, fleet, province, flag);
    if (!g_off && g_hooks.factor && out && tf && stats) AdjustSafe(out, tf, ship, stats, province);
    return r;
}

}  // namespace

void ResolveTerrainSpeed() {
    uint8_t* p = SigFindUnique("naval_speed", kSigNavalSpeed);
    if (!p) return;
    uint32_t stat = Rd<uint32_t>(p, kSigNavalSpeedStat), prov = Rd<uint32_t>(p, kSigNavalSpeedProvince);
    if (stat < 0x40 || stat > 0x1000 || prov < 0x40 || prov > 0x1000) {
        Log("terrain_speed: the naval speed function reads unexpected offsets (+0x%x, +0x%x)", stat, prov);
        return;
    }
    size_t n = 0;
    g_vtTaskForce = FindVtableByRtti(".?AVCTaskForce@@", &n);
    g_vtShip = FindVtableByRtti(".?AVCShip@@", &n);
    g_vtVariant = FindVtableByRtti(".?AVCEquipmentVariant@@", &n);
    g_vtModule = FindVtableByRtti(".?AVCEquipmentModule@@", &n);
    if (!g_vtTaskForce || !g_vtShip || !g_vtVariant || !g_vtModule) return;
    g_speed = p, g_statSpeed = stat, g_tfProvince = prov;
    Log("terrain_speed: naval speed %s, stats speed +0x%x, task force province +0x%x", SigDescribe(p).c_str(), stat, prov);
}

bool HaveTerrainSpeed() { return g_speed != nullptr && HaveTerrain(); }

bool HookTerrainSpeed(const TerrainSpeedHooks& hooks) {
    if (!HaveTerrainSpeed()) return false;
    g_hooks = hooks;
    return HookQueue(g_speed, (void*)&HookSpeed, (void**)&g_speedOrig, "terrain_speed");
}

}  // namespace Engine
