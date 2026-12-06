// Checks a handful of the generated initial values (src/game/initialvalues.h
// and .cpp, made by tools/initializers.py) against numbers read directly from
// the executable's bytes, independently of the generator.
//
// Constants (the header):
//   0x403d50: dd 05 00 17 7e 00  fld  qword [0x7e1700]   = 0.017453292519943295 (pi/180)
//             dc 0d 20 17 7e 00  fmul qword [0x7e1720]   = 45.0
//             dd 1d 60 e2 87 00  fstp qword [0x87e260]
//   0x403d70: same with [0x7e1728] = 60.0  -> [0x87e1a8]
//   0x403d90: same with [0x7e1730] = 90.0  -> [0x87e190]
//   0x403eb0: b8 80 00 00 00           mov eax, 0x80
//             c7 05 78 e2 87 00 00 00 00 00  mov dword [0x87e278], 0
//             a3 70 e2 87 00           mov [0x87e270], eax
//             a3 74 e2 87 00           mov [0x87e274], eax
//   0x403e80: 33 c0 66 a3 98 e1 87 00 66 a3 9a e1 87 00   xor eax,eax; mov word [0x87e198], ax; mov word [0x87e19a], ax
//   0x4e8140: b0 7f a2 d4 3c a8 00 ...  mov al, 0x7f; mov [0xa83cd4], al; [0xa83cd5]; [0xa83cd6]
//   0x49f2f0: 33 d2 83 c9 ff 66 89 54 24 00 66 89 4c 24 02 8b 44 24 00 ... a3 88 f6 89 00
//             xor edx,edx; or ecx,-1; mov word [esp],dx; mov word [esp+2],cx; mov eax,[esp]; mov [0x89f688], eax
//             (the words 0 and 0xffff composed into the dword 0xffff0000); the last of its
//             eight stores puts 0xffffffff at 0x89f6a4.
//
// Constants folded from other globals (the header, `from ...` in the TSV):
//   0x77ce10: a1 c8 a1 84 00  mov eax,[0x84a1c8]   .data: 0xd2
//             8b 0d c4 a1 84 00  mov ecx,[0x84a1c4]  .data: 0x4
//             2b c1  sub eax,ecx;  83 e8 04  sub eax,4;  a3 f0 65 b7 00  mov [0xb765f0],eax  -> 202
//   0x77ce30: the same over [0x84a1d8] = 0x9f and [0x84a1d4] = 0x4 -> [0xb73e3c] = 155
//   0x539560: a1 f8 f9 a9 00  mov eax,[0xa9f9f8];  a3 cc f9 a9 00  mov [0xa9f9cc],eax
//             0xa9f9f8 was set by 0x5394f0 as two words, 0 and 0 -> 0 (YRpp: LightningStorm::Coords)
//   0x53ca50: the two dwords of the double at 0xa9ff80 (set by 0x53ca30: 7.1125,
//             bits 0x401c733333333333, computed toward zero: the first _ftol, in
//             0x403db0, left the x87 rounding toward zero; the executable's own
//             run in tests/w27a_initializers_oracle_test.cpp stores these bits)
//             copied to 0xa9ffa8 -> one double
//
// Computed values (the .cpp, dynamic initializers), first translation unit:
//   0x403ce0: fld [0x7e1710]=256.0; fld [0x7e1708]=2.0; call _CIpow -> 65536; fadd st,st -> 131072;
//             call Math::sqrt (0x4cac40); fstp [0x87e1a0]
//             The game's sqrt reads its 16,384-word table at 0x8650BC: 131072 = 2^17, odd
//             exponent, so entry 0x2000 (sqrt 2's mantissa bits, 0x3504f3) + exponent 8 -> the
//             float 362.03866577148438 = 0x4076a09e60000000 as a double.
//   0x403d10: [0x87e280] = [0x87e1a0] / [0x7e16f8]=60.0 -> 6.033977762858073  (0x401822cb11111111)
//   0x403d30: [0x87e268] = [0x7e1718]=1.0 / [0x87e280] -> 0.16572815467691362 (0x3fc53694862e9021)
//   0x403db0: [0x87e288] = _ftol(Math::tan([0x87e190] - [0x87e1a8]) * [0x87e1a0] * [0x7e1738]=0.5)
//             tan(pi/6): index _ftol(chop(0.5235987755982988 * 651.8986469044033)) = 341 of the
//             table at 0x85D0A4 -> 0.5766686797142029f; * 362.0386657714844 * 0.5 = 104.39 -> 104
//   0x403df0: [0x87e1b0] = Math::atan((double)[0x87e288] * [0x7e1740]=0.00390625)
//             atan(0.40625): index _ftol(chop(0.40625 / 0.024413354694843292f)) = 16 of the table
//             at 0x8610B4 -> 0.3723885416984558f (0x3fd7d536c0000000)
//   0x403e20: [0x87e248] = Math::atan((double)(2 * [0x87e288]) / [0x87e1a0])
//             atan(208 / 362.0386657714844): index 23 -> 0.5116347670555115f (0x3fe05f4fe0000000)
//   0x403e50: [0x87e27c] = _ftol((double)([0x87e288] * 4) + 0.5) -> 416
//
//   0x4a6cf0: DiskLaserClass::DrawCoords (0x8a0180): 16 points of _ftol(cos(a) * 240) and
//             _ftol(sin(a) * 240); the first angle is [0x7e5ed0] * [0x7e5f80] = pi/180 * 270:
//             cos index 0x1800 + 0x800 of the sin table at 0x84F084 -> -0.0f -> 0;
//             sin index 0x1800 -> -1.0f * 240 -> -240.
//   0x6d1bb0: [0xb0ce18] = 60.0 / [0xb0cd78] (the cell diagonal of 0x6d1830) -> 0.16572815467691362;
//             [0xb0cd48] = Math::sin([0xb0cd88]=pi/3) * that: sin index 1365 -> 0.8659265041351318f
//             -> 0.14350360082660085 (0x3fc25e5374344960; YRpp: TacticalClass height-to-pixel factor)
//
// Constructed globals (the .cpp):
//   0x7786e0: push 0x849f58 ("_Default_" in .data); mov ecx,0xb73590; call Wstring::Wstring(char const *)
//   0x77b8d0: mov ecx,0xb73ae0; call Wstring::Wstring()  (a null string)
//   0x77d1a0: mov ecx,0xb76230; call WideWstring::WideWstring()
//   0x4c1d90: EBolt::Array (0x8a0e88): the inlined DynamicVectorClass<EBolt *> constructor stores
//             the vtable, Items 0, Capacity 0, IsInitialized 1, IsAllocated 0, Count 0,
//             CapacityIncrement 10.
//
// VERIFIES 0x403CE0
// VERIFIES 0x403D10
// VERIFIES 0x403D30
// VERIFIES 0x403DB0
// VERIFIES 0x403DF0
// VERIFIES 0x403E20
// VERIFIES 0x403E50
// VERIFIES 0x4A6CF0
// VERIFIES 0x6D1BB0
// VERIFIES 0x77CE10
// VERIFIES 0x77CE30
// VERIFIES 0x539560
// VERIFIES 0x53CA50
// VERIFIES 0x7786E0
// VERIFIES 0x77B8D0
// VERIFIES 0x77D1A0
// VERIFIES 0x4C1D90
#include "game/initialvalues.h"

#include "runtime/vectorclass.h"
#include "runtime/wstring.h"

#include <bit>
#include <cstdint>
#include <cstdio>

namespace {

int failures = 0;

void check(bool ok, char const *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

std::uint64_t bits(double value)
{
    return std::bit_cast<std::uint64_t>(value);
}

} // namespace

int main()
{
    using namespace InitialValues;

    // The three angle constants: pi/180 times 45, 60 and 90 degrees, multiplied
    // in IEEE double as the x87 does at 53-bit precision.
    check(bits(g_87e260) == 0x3fe921fb54442d18ull, "0x87e260 = 45 degrees in radians (pi/4)");
    check(bits(g_87e1a8) == 0x3ff0c152382d7365ull, "0x87e1a8 = 60 degrees in radians");
    check(bits(g_87e190) == 0x3ff921fb54442d18ull, "0x87e190 = 90 degrees in radians (pi/2)");
    check(g_87e260 == 0.017453292519943295 * 45.0, "0x87e260 is the product of the two .rdata doubles");

    // Integer stores through a register and as an immediate.
    static_assert(g_87e270 == 128, "0x87e270: mov eax, 0x80");
    static_assert(g_87e274 == 128, "0x87e274: same register");
    static_assert(g_87e278 == 0, "0x87e278: immediate 0");

    // 16-bit stores.
    static_assert(sizeof(g_87e198) == 2, "0x87e198 is a word store");
    static_assert(g_87e198 == 0 && g_87e19a == 0, "0x87e198, 0x87e19a: ax = 0");

    // Byte stores of 0x7f through al.
    static_assert(sizeof(g_a83cd4) == 1, "0xa83cd4 is a byte store");
    static_assert(g_a83cd4 == 0x7f && g_a83cd5 == 0x7f && g_a83cd6 == 0x7f, "0xa83cd4..6 = 0x7f");

    // A dword composed from two words on the stack (YRpp: Unsorted::AdjacentCell).
    static_assert(Unsorted_AdjacentCell == static_cast<int>(0xffff0000), "0x89f688: words 0 and 0xffff");
    static_assert(g_89f6a4 == -1, "0x89f6a4: words 0xffff and 0xffff");

    // Constants folded from other globals: .data bytes nothing wrote, two words
    // read as a dword, a double copied as two dwords.
    static_assert(g_b765f0 == 202, "0xb765f0 = [0x84a1c8] - [0x84a1c4] - 4 from the file's .data");
    static_assert(g_b73e3c == 155, "0xb73e3c = [0x84a1d8] - [0x84a1d4] - 4 from the file's .data");
    static_assert(LightningStorm_Coords == 0, "0xa9f9cc copies the two zero words at 0xa9f9f8");
    static_assert(sizeof(g_a9ffa8) == 8, "0xa9ffa8 is the double copied from 0xa9ff80");
    check(bits(g_a9ffa8) == 0x401c733333333333ull, "0xa9ffa8 = 7.1125, the double at 0xa9ff80");

    // Computed at startup with the game's own math (first translation unit).
    check(bits(g_87e1a0) == 0x4076a09e60000000ull, "0x87e1a0 = Math::sqrt(131072) = 362.0386657714844 (table 0x8650BC)");
    check(bits(g_87e280) == 0x401822cb11111111ull, "0x87e280 = 0x87e1a0 / 60");
    check(bits(g_87e268) == 0x3fc53694862e9021ull, "0x87e268 = 1 / 0x87e280");
    check(g_87e288 == 104, "0x87e288 = ftol(tan(pi/6) * 362.04 * 0.5) = 104 (tan table 0x85D0A4 entry 341)");
    check(bits(g_87e1b0) == 0x3fd7d536c0000000ull, "0x87e1b0 = atan(104 / 256) (atan table 0x8610B4 entry 16)");
    check(bits(g_87e248) == 0x3fe05f4fe0000000ull, "0x87e248 = atan(208 / 362.04) (atan table entry 23)");
    check(g_87e27c == 416, "0x87e27c = ftol(104 * 4 + 0.5)");

    // The disk laser's 16 drawing points: the first is at 270 degrees.
    check(DiskLaserClass_DrawCoords == 0, "0x8a0180 = ftol(cos(270 deg) * 240) = 0");
    check(g_8a0184 == -240, "0x8a0184 = ftol(sin(270 deg) * 240) = -240");

    // A chain across translation units of the same shape: the tactical view's
    // pixels per lepton of height, sin(60 deg) of the game's table times 60 /
    // the cell diagonal (the second store re-reads the first within one
    // initializer).
    check(bits(g_b0ce18) == 0x3fc53694862e9021ull, "0xb0ce18 = 60 / 0xb0cd78");
    check(bits(g_b0cd48) == 0x3fc25e5374344960ull, "0xb0cd48 = Math::sin(pi/3) * 0xb0ce18 (sin table 0x84F084 entry 1365)");

    // Constructed globals: one per constructor kind generated.
    check(g_b73590 == "_Default_", "0xb73590 = Wstring(\"_Default_\"), the .data string at 0x849f58");
    check(g_b73590.Length() == 9, "0xb73590 has the nine characters");
    check(g_b73ae0.Buffer == nullptr, "0xb73ae0 = Wstring(): a null string");
    check(g_b76230.Buffer == nullptr, "0xb76230 = WideWstring(): a null string");
    check(EBolt_Array.Items == nullptr && EBolt_Array.Capacity == 0, "0x8a0e88 EBolt::Array has no storage");
    check(EBolt_Array.IsInitialized && !EBolt_Array.IsAllocated, "0x8a0e88 EBolt::Array is initialized, owns nothing");
    check(EBolt_Array.Count == 0 && EBolt_Array.CapacityIncrement == 10, "0x8a0e88 EBolt::Array: Count 0, grows by 10");

    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::puts("initialvalues_test: ok");
    return 0;
}
