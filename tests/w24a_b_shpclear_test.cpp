// SHP_Clear_Older (wave 24a, fork B): the loaded shapes of the references
// at or below a stamp unloaded, the scratch block freed.
// VERIFIES 0x69E320
//
// Expected values by hand from the disassembly.
#include "graphics/shpclearolder.h"
#include "graphics/shpstruct.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A reference on the heap, as the game's are (freed with operator delete).
SHPReference * NewReference(bool loaded, SHPStruct * data, unsigned stamp)
{
	SHPReference * const reference = new SHPReference;
	reference->Type = -1;
	reference->Loaded = loaded;
	reference->Data = data;
	reference->unknown_20 = stamp;
	return reference;
}

void Link(SHPReference * const * items, int count)
{
	SHPReference::First = count > 0 ? items[0] : nullptr;
	for (int i = 0; i < count; ++i) {
		items[i]->Prev = i > 0 ? items[i - 1] : nullptr;
		items[i]->Next = i + 1 < count ? items[i + 1] : nullptr;
	}
}

} // namespace

int main()
{
	SHPReference * const savedFirst = SHPReference::First;

	// A loaded shape that is itself a reference, linked after `neighbour`
	// (in no list): destroying it sets neighbour.Next back to null.
	SHPReference neighbour{};
	SHPReference * const nested = NewReference(false, nullptr, 0);
	nested->Filename = static_cast<char *>(std::malloc(8));
	std::strcpy(nested->Filename, "IN.SHP");
	nested->Prev = &neighbour;
	neighbour.Next = nested;

	SHPReference * items[4] = {
		NewReference(true, new SHPStruct{}, 0), // unloaded
		NewReference(true, new SHPStruct{}, 5), // above the stamp: kept
		NewReference(false, nullptr, 0),        // not loaded: nothing
		NewReference(true, nested, 3),          // at the stamp: its reference destroyed
	};
	Link(items, 4);
	SHPStruct::ScratchData = new SHPStruct{};
	SHPStruct::ScratchSize = 0x300000;
	SHPStruct::ScratchIndex = 2;

	SHP_Clear_Older(3);
	Check("stamp 0: unloaded", items[0]->Data == nullptr && !items[0]->Loaded);
	Check("stamp 5: kept", items[1]->Data != nullptr && items[1]->Loaded);
	Check("not loaded: untouched", items[2]->Data == nullptr && !items[2]->Loaded);
	Check("stamp 3: unloaded, its reference unlinked", items[3]->Data == nullptr && !items[3]->Loaded
		&& neighbour.Next == nullptr);
	Check("the list kept", SHPReference::First == items[0] && items[0]->Next == items[1] && items[1]->Next == items[2]
		&& items[2]->Next == items[3] && items[3]->Next == nullptr);
	Check("the scratch block freed, size and index 0", SHPStruct::ScratchData == nullptr
		&& SHPStruct::ScratchSize == 0 && SHPStruct::ScratchIndex == 0);

	// The highest stamp takes the rest; no scratch block: size and index
	// kept.
	SHPStruct::ScratchSize = 7;
	SHPStruct::ScratchIndex = 1;
	SHP_Clear_Older(0xFFFFFFFFu);
	Check("stamp 5 at the top stamp: unloaded", items[1]->Data == nullptr && !items[1]->Loaded);
	Check("no scratch block: size and index kept", SHPStruct::ScratchSize == 7 && SHPStruct::ScratchIndex == 1);
	SHPStruct::ScratchSize = 0;
	SHPStruct::ScratchIndex = 0;

	// An empty list.
	SHPReference::First = nullptr;
	SHP_Clear_Older(0);
	Check("empty list: nothing", SHPReference::First == nullptr);

	for (SHPReference * item : items) {
		item->Next = nullptr;
		item->Prev = nullptr;
		delete item;
	}
	SHPReference::First = savedFirst;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
