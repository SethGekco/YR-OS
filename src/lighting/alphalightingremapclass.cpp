#include "lighting/alphalightingremapclass.h"

#include <new>

DynamicVectorClass<AlphaLightingRemapClass *> AlphaLightingRemapClass::Array;

// gamemd 0x4202F0 AlphaLightingRemapClass::AlphaLightingRemapClass(int)
AlphaLightingRemapClass::AlphaLightingRemapClass(int intensityCount)
	: IntensityCount(intensityCount)
	, RefCount(0)
{
	int const top = intensityCount - 1;
	for (int index = 0; index < 0x10000; ++index) {
		// The product is formed unsigned and divided signed (32258 is
		// 254 * 127); the values stay far below the sign bit.
		int level = static_cast<int>((index & 0xFF) * static_cast<unsigned>(index >> 8) * static_cast<unsigned>(top)) / 0x7E02;
		if (top < level) {
			level = top;
		}
		Table[index >> 8][index & 0xFF] = static_cast<unsigned short>(static_cast<unsigned char>(level)) << 8;
	}
}

// gamemd 0x420140 AlphaLightingRemapClass::FindOrAllocate(int)
AlphaLightingRemapClass * AlphaLightingRemapClass::FindOrAllocate(int intensityCount)
{
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i]->IntensityCount == intensityCount) {
			++Array.Items[i]->RefCount;
			return Array.Items[i];
		}
	}

	// The constructor, inlined: raw storage of 0x20008 bytes, the count,
	// a reference count of 0 and the table.
	AlphaLightingRemapClass * remap = static_cast<AlphaLightingRemapClass *>(::operator new(sizeof(AlphaLightingRemapClass), std::nothrow));
	if (remap == nullptr) {
		// The original goes on to add the null to Array and then writes its
		// reference count through it (memory-unsafe); it stops here instead.
		return nullptr;
	}
	remap->IntensityCount = intensityCount;
	remap->RefCount = 0;
	int const top = intensityCount - 1;
	for (int index = 0; index < 0x10000; ++index) {
		// Entry [intensity][alpha] = alpha * intensity * top / 32258 (which
		// is 254 * 127), capped at top; only the low byte is kept, in the
		// high byte of the word. The product is a signed 32-bit int.
		int level = ((index & 0xFF) * (index >> 8) * top) / 0x7E02;
		if (top < level) {
			level = top;
		}
		remap->Table[index >> 8][index & 0xFF] = static_cast<unsigned short>(static_cast<unsigned char>(level)) << 8;
	}

	Array.AddItem(remap); // inlined in the original; a failure to grow is ignored
	++remap->RefCount;
	return remap;
}

// gamemd 0x420270 AlphaLightingRemapClass::Release(AlphaLightingRemapClass *)
void AlphaLightingRemapClass::Release(AlphaLightingRemapClass * remap)
{
	if (remap == nullptr) {
		return;
	}
	--remap->RefCount;
	if (remap->RefCount == 0) {
		// FindItemIndex through the vtable, then RemoveItem inlined.
		int const index = Array.FindItemIndex(remap);
		if (index != -1 && index < Array.Count) {
			Array.RemoveItem(index);
		}
		::operator delete(remap);
	}
}
