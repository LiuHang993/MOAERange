#include <windows.h>
#include <climits>

#include "syringe_abi.h"
using Object = const BYTE*;
static_assert(sizeof(void*) == 4 && sizeof(Registers) == 40, "Build for 32-bit Yuri's Revenge");

namespace {
constexpr int leptonsPerCell = 256;
constexpr char rangeBonusPrefix[] = "RangeBonus.Versus.";
constexpr unsigned effectNameCapacity = 32; // Phobos Enumerable::Name
// Only the two individually reviewed builds use the following callback contract.
// The build script checks full SHA-256 separately. Reject unknown in-memory builds.
struct Layout {
    DWORD timestamp, imageSize, cvRva;
    BYTE guid[16];
    unsigned technoExt, typeExt, effects, discarded, ammoPipXY;
};
constexpr Layout builds[] = {
    {0x6ab130a5,0x176000,0x14282c,
     {0x96,0x02,0xf5,0xc5,0x82,0xa3,0x5a,0x4a,0x82,0x26,0xa9,0x78,0x1d,0x6d,0x1c,0xb0},
     0x34c,0x0c,0x20,0x45,0x50c}, // project B48
    {0x6aca30a1,0x1c1000,0x1692e4,
     {0xb0,0x38,0x8d,0xab,0x32,0x82,0x6a,0x4a,0x9a,0xbc,0x49,0x16,0x7e,0x10,0xa5,0x97},
     0x18,0x18,0x2c,0x49,0x44c}, // 3.3.2 alpha2
};
const Layout* layout;
using RangeCheck = DWORD (__cdecl*)(Registers*);
RangeCheck rangeCheck;
Object game;
bool checkedVersion;

template <class T>
T field(Object object, unsigned offset) {
    return *reinterpret_cast<const T*>(object + offset);
}


bool supportedBuild() {
    if (!checkedVersion) {
        auto module = reinterpret_cast<Object>(GetModuleHandleA("Phobos.dll"));
        // All callbacks are reached after Syringe has loaded the other game extensions.
        if (!module) return false;
        auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(module + field<DWORD>(module, 0x3c));
        for (const Layout& candidate : builds) {
            if (nt->FileHeader.TimeDateStamp != candidate.timestamp ||
                nt->OptionalHeader.SizeOfImage != candidate.imageSize) continue;
            Object cv = module + candidate.cvRva;
            if (field<DWORD>(cv,0) != 0x53445352 || field<DWORD>(cv,20) != 1) continue;
            unsigned i = 0;
            while (i < sizeof(candidate.guid) && cv[4+i] == candidate.guid[i]) ++i;
            if (i != sizeof(candidate.guid)) continue;
            auto fn = GetProcAddress(reinterpret_cast<HMODULE>(const_cast<BYTE*>(module)),
                "AircraftClass_MissionAttack_WeaponRangeCheck2");
            if (!fn) break;
            rangeCheck = reinterpret_cast<RangeCheck>(reinterpret_cast<void*>(fn));
            game = reinterpret_cast<Object>(GetModuleHandleA(nullptr));
            if (game) layout = &candidate;
            break;
        }
        checkedVersion = true;
        if (!layout) OutputDebugStringA("MOAERange: unsupported Phobos build. Range bonus disabled.");
    }
    return layout != nullptr;
}

bool allied(Object house, Object other) {
    if (house == other) return true;
    const unsigned index = field<unsigned>(other, 0x30);
    return index < 32 && (field<unsigned>(house, 0x5788) & (1u << index));
}

Object technoType(Object techno) {
    Object ext = field<Object>(techno, layout->technoExt);
    Object typeExt = ext ? field<Object>(ext, layout->typeExt) : nullptr;
    return typeExt ? field<Object>(typeExt, 0x04) : nullptr;
}

const char* unitSection(Object firer) {
    Object type = technoType(firer);
    return type ? reinterpret_cast<const char*>(type + 0x24) : nullptr;
}


int configuredCells(Object rules, const char* section, const char* effectName) {
    char key[sizeof(rangeBonusPrefix) - 1 + effectNameCapacity];
    lstrcpyA(key, rangeBonusPrefix);
    lstrcpynA(key + sizeof(rangeBonusPrefix) - 1, effectName, effectNameCapacity);
    // Read from the game's loaded rules, including rulesmo2.ini.
    using ReadInteger = int (__thiscall*)(Object, const char*, const char*, int);
    auto readInteger = reinterpret_cast<ReadInteger>(game + 0x1276d0);
    return readInteger(rules, section, key, 0);
}

bool activeEffect(Object effect) {
    return effect && field<int>(effect, 0) != 0 && effect[0x33] && !effect[layout->discarded];
}

int targetBonus(Object firer, Object target) {
    if (!firer || !target || !(field<DWORD>(target, 0x14) & 1)) return 0;
    Object ext = field<Object>(target, layout->technoExt);
    if (!ext) return 0;
    auto first = field<Object const*>(ext, layout->effects);
    auto last = field<Object const*>(ext, layout->effects + sizeof(Object));
    if (!first || !last || reinterpret_cast<DWORD>(first) >= reinterpret_cast<DWORD>(last) ||
        ((reinterpret_cast<DWORD>(last) - reinterpret_cast<DWORD>(first)) % sizeof(Object))) return 0;
    Object owner = field<Object>(firer, 0x21c);
    Object enemy = field<Object>(target, 0x21c);
    if (!owner || !enemy || allied(owner, enemy)) return 0;
    const char* section = unitSection(firer);
    Object rules = field<Object>(game, 0x487048); // CCINIClass::INI_Rules
    if (!section || !rules) return 0;
    int bestCells = 0;
    for (auto it = first; it != last; ++it) {
        Object effect = *it;
        // A friendly designation on an enemy is an external AE. -1 means permanent.
        if (!activeEffect(effect)) continue;
        if (field<Object>(effect, 0x28) == target) continue;
        Object type = field<Object>(effect, 0x18);
        Object sourceHouse = field<Object>(effect, 0x20);
        if (!type || !sourceHouse || !allied(owner, sourceHouse) || allied(sourceHouse, enemy)) continue;
        int cells = configuredCells(rules, section, reinterpret_cast<const char*>(type));
        if (cells > bestCells && cells <= INT_MAX / leptonsPerCell) bestCells = cells;
    }
    return bestCells * leptonsPerCell;
}

int extendedRange(int range, int bonus) {
    return range > 0 && range <= INT_MAX - bonus ? range + bonus : range;
}
Object object(DWORD value) { return reinterpret_cast<Object>(value); }
Object currentTarget(Object firer) { return field<Object>(firer, 0x2b4); }

}

CALLBACK_EXPORT HRESULT __cdecl SyringeHandshake(Handshake* h) {
    if (!h || h->size < static_cast<int>(sizeof(*h))) return E_FAIL;
    const bool ok = h->fileSize == 0x497fe0 && h->timestamp == 0x3bdf544e && h->crc == 0x1b499086;
    if (h->message && h->messageCapacity > 0)
        lstrcpynA(h->message, ok ? "MOAERange: AE-targeted range bonus." : "MOAERange: unsupported game executable.", h->messageCapacity);
    return ok ? S_OK : E_FAIL;
}

CALLBACK_EXPORT DWORD __cdecl LockRangeTarget(Registers* r) {
    if (supportedBuild())
        r->edi = extendedRange(r->edi, targetBonus(object(r->esi), field<Object>(object(r->ebp), 12)));
    return 0;
}

CALLBACK_EXPORT DWORD __cdecl LockRangeGroundApproach(Registers* r) {
    Object firer = object(r->ebx);
    if (supportedBuild())
        r->edi = extendedRange(r->edi, targetBonus(firer, currentTarget(firer)));
    return 0;
}

CALLBACK_EXPORT DWORD __cdecl LockRangeAirPosition(Registers* r) {
    if (supportedBuild())
        r->eax = extendedRange(r->eax, targetBonus(object(r->edi), object(r->esi)));
    return 0;
}

CALLBACK_EXPORT DWORD __cdecl LockRangeAirApproach(Registers* r) {
    Object plane = object(r->esi);
    int bonus = supportedBuild() ? targetBonus(plane, currentTarget(plane)) : 0;
    if (bonus) {
        // This branch is reached only after Phobos rejects its normal distance check.
        // Both builds use this named callback to compute modified range. Use a
        // private frame so the live distance and the original registers survive.
        Registers probe = *r;
        probe.origin = 0x418ba8;
        probe.eax = r->edi;
        if (rangeCheck(&probe) != 0x418bae) return 0;
        int range = static_cast<int>(probe.eax);
        if (range > 0 && static_cast<int>(r->eax) < extendedRange(range, bonus)) return 0x418117;
    }
    return 0;
}

CALLBACK_EXPORT DWORD __cdecl LockRangeAirTiming(Registers* r) {
    Object plane = object(r->esi);
    if (supportedBuild())
        r->eax = extendedRange(r->eax, targetBonus(plane, currentTarget(plane)));
    return 0;
}


struct Hook { DWORD address, length; const char* name; DWORD padding; };
static_assert(sizeof(Hook) == 16, "Unexpected Syringe record layout");
__attribute__((used, section(".syhks00"), aligned(16))) static const Hook hooks[] = {
    {0x6f72e3, 6, "LockRangeTarget", 0},
    {0x4d56e6, 6, "LockRangeGroundApproach", 0},
    {0x419808, 6, "LockRangeAirPosition", 0},
    {0x418131, 6, "LockRangeAirApproach", 0},
    {0x418bae, 5, "LockRangeAirTiming", 0},
};
