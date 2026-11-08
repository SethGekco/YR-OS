// Checks a handful of the generated initial values (src/game/initialvalues.h,
// made by tools/initializers.py) against numbers read directly from the
// executable's bytes, independently of the generator:
//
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
#include "game/initialvalues.h"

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

} // namespace

int main()
{
    using namespace InitialValues;

    // The three angle constants: pi/180 times 45, 60 and 90 degrees, multiplied
    // in IEEE double as the x87 does at 53-bit precision.
    check(std::bit_cast<std::uint64_t>(g_87e260) == 0x3fe921fb54442d18ull, "0x87e260 = 45 degrees in radians (pi/4)");
    check(std::bit_cast<std::uint64_t>(g_87e1a8) == 0x3ff0c152382d7365ull, "0x87e1a8 = 60 degrees in radians");
    check(std::bit_cast<std::uint64_t>(g_87e190) == 0x3ff921fb54442d18ull, "0x87e190 = 90 degrees in radians (pi/2)");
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

    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::puts("initialvalues_test: ok");
    return 0;
}
