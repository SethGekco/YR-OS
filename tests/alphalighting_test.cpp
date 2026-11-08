// VERIFIES 0x420140 (AlphaLightingRemapClass::FindOrAllocate),
// VERIFIES 0x420270 (AlphaLightingRemapClass::Release) and VERIFIES 0x4202F0
// (the constructor). Table entries worked out by
// hand: level = alpha * intensity * (count - 1) / 32258, capped at
// count - 1, its low byte in the high byte of the word.
#include "lighting/alphalightingremapclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	AlphaLightingRemapClass * sixteen = AlphaLightingRemapClass::FindOrAllocate(16);
	Check("allocated", sixteen != nullptr && sixteen->IntensityCount == 16 && sixteen->RefCount == 1);
	Check("in the array", AlphaLightingRemapClass::Array.Count == 1 && AlphaLightingRemapClass::Array.Items[0] == sixteen);
	Check("table [0][x] is 0", sixteen->Table[0][200] == 0 && sixteen->Table[200][0] == 0);
	Check("table [1][1]: 15 / 32258 is 0", sixteen->Table[1][1] == 0);
	// 128 * 128 * 15 = 245760; / 32258 = 7.6 -> 7
	Check("table [128][128] is 7", sixteen->Table[128][128] == 0x0700);
	// 255 * 254 * 15 = 971550; / 32258 = 30.1 -> 30, capped at 15
	Check("table [255][254] is capped at 15", sixteen->Table[255][254] == 0x0F00);
	Check("table [255][255] is capped at 15", sixteen->Table[255][255] == 0x0F00);
	// 200 * 100 * 15 = 300000; / 32258 = 9.3 -> 9
	Check("table [200][100] is 9", sixteen->Table[200][100] == 0x0900 && sixteen->Table[100][200] == 0x0900);

	AlphaLightingRemapClass * again = AlphaLightingRemapClass::FindOrAllocate(16);
	Check("the same table is shared", again == sixteen && sixteen->RefCount == 2 && AlphaLightingRemapClass::Array.Count == 1);

	AlphaLightingRemapClass * eight = AlphaLightingRemapClass::FindOrAllocate(8);
	Check("another count gets its own table", eight != sixteen && eight->IntensityCount == 8 && AlphaLightingRemapClass::Array.Count == 2);
	// 255 * 255 * 7 = 455175; / 32258 = 14.1 -> 14, capped at 7
	Check("eight levels cap at 7", eight->Table[255][255] == 0x0700);

	// A count above 256: the level's low byte is kept.
	AlphaLightingRemapClass * big = AlphaLightingRemapClass::FindOrAllocate(300);
	// 255 * 255 * 299 = 19442475; / 32258 = 602.7 -> 602, capped at 299 = 0x12B -> 0x2B
	Check("quirk: a level above 255 keeps its low byte", big->Table[255][255] == 0x2B00);
	AlphaLightingRemapClass::Release(big);

	AlphaLightingRemapClass::Release(sixteen);
	Check("release drops one reference", sixteen->RefCount == 1 && AlphaLightingRemapClass::Array.Count == 2);
	AlphaLightingRemapClass::Release(sixteen);
	Check("the last release frees it", AlphaLightingRemapClass::Array.Count == 1 && AlphaLightingRemapClass::Array.Items[0] == eight);
	AlphaLightingRemapClass::Release(nullptr);
	Check("release of null does nothing", AlphaLightingRemapClass::Array.Count == 1);
	AlphaLightingRemapClass::Release(eight);
	Check("all gone", AlphaLightingRemapClass::Array.Count == 0);

	// The constructor builds the same table FindOrAllocate does, with a
	// reference count of 0 and no registration.
	{
		int const before = AlphaLightingRemapClass::Array.Count;
		AlphaLightingRemapClass * built = new AlphaLightingRemapClass(16);
		AlphaLightingRemapClass * found = AlphaLightingRemapClass::FindOrAllocate(16);
		Check("constructor: count and no references", built->IntensityCount == 16 && built->RefCount == 0
			&& AlphaLightingRemapClass::Array.Count == before + (found->RefCount == 1 ? 1 : 0));
		bool same = true;
		for (int intensity = 0; intensity < 256 && same; ++intensity) {
			for (int alpha = 0; alpha < 256; ++alpha) {
				if (built->Table[intensity][alpha] != found->Table[intensity][alpha]) {
					same = false;
					break;
				}
			}
		}
		Check("constructor: the same table", same);
		// 255 * 255 * 15 / 32258 = 30, capped at 15; 255 * 128 * 15 / 32258 =
		// 15; 128 * 128 * 15 / 32258 = 7.
		Check("constructor: spot values", built->Table[255][255] == 0x0F00 && built->Table[128][255] == 0x0F00
			&& built->Table[128][128] == 0x0700 && built->Table[0][255] == 0 && built->Table[255][0] == 0
			&& built->Table[1][1] == 0);
		AlphaLightingRemapClass * two = new AlphaLightingRemapClass(2);
		Check("constructor: capped at count - 1", two->Table[255][255] == 0x0100 && two->Table[100][100] == 0);
		AlphaLightingRemapClass::Release(found);
		delete built;
		delete two;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
