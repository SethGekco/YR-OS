// The SHP references' unload and the two list-wide clears (wave 18a,
// foundation pass): SHPStruct::Unload does nothing for a plain shape or an
// unloaded reference (its Data pointer left as it is), and for a loaded one
// destroys the loaded shape (seen when the shape is itself a reference: it
// is unlinked from its list) and clears Data and Loaded. Clear_All unloads
// every reference of the list, keeps the list, and frees the scratch block
// with its size and index zeroed only when there is one. Delete_All
// destroys every reference (each one's loaded shape destroyed, seen by a
// nested reference unlinking itself from a neighbour that is not in the
// list) and leaves the scratch block alone. Expected values by hand from
// the pseudocode and the disassembly.
// VERIFIES 0x69E100
// VERIFIES 0x69E210
// VERIFIES 0x69E180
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
// (A reference made on the stack is value-initialized, `{}`, so that its
// Type is 0 or set: the destructor looks at it.)
SHPReference * NewReference(bool loaded, SHPStruct * data)
{
	SHPReference * const reference = new SHPReference;
	reference->Type = -1;
	reference->Loaded = loaded;
	reference->Data = data;
	return reference;
}

// The list First -> items[0] -> items[1] -> ...
void Link(SHPReference * const * items, int count)
{
	SHPReference::First = count > 0 ? items[0] : nullptr;
	for (int i = 0; i < count; ++i) {
		items[i]->Prev = i > 0 ? items[i - 1] : nullptr;
		items[i]->Next = i + 1 < count ? items[i + 1] : nullptr;
	}
}

// A loaded shape that is itself a reference, linked after `neighbour`
// (which is in no list): destroying it sets neighbour.Next back to null.
SHPReference * Nested(SHPReference & neighbour)
{
	SHPReference * const nested = NewReference(false, nullptr);
	nested->Filename = static_cast<char *>(std::malloc(8));
	std::strcpy(nested->Filename, "IN.SHP");
	nested->Prev = &neighbour;
	neighbour.Next = nested;
	return nested;
}

void TestUnload()
{
	// A plain shape: nothing.
	SHPStruct plain{};
	plain.Width = 5;
	plain.Unload();
	Check("unload: a plain shape untouched", plain.Type == 0 && plain.Width == 5);

	// An unloaded reference: Data left as it is.
	SHPStruct elsewhere{};
	SHPReference unloaded{};
	unloaded.Type = -1;
	unloaded.Data = &elsewhere;
	unloaded.Unload();
	Check("unload: an unloaded reference untouched", !unloaded.Loaded && unloaded.Data == &elsewhere);
	unloaded.Data = nullptr;

	// A loaded reference without data: only the flag.
	SHPReference empty{};
	empty.Type = -1;
	empty.Loaded = true;
	empty.Unload();
	Check("unload: loaded without data, the flag cleared", !empty.Loaded && empty.Data == nullptr);

	// A loaded reference: its shape destroyed and freed.
	SHPReference neighbour{};
	SHPReference loaded{};
	loaded.Type = -1;
	loaded.Loaded = true;
	loaded.Data = Nested(neighbour);
	SHPReference * const savedFirst = SHPReference::First;
	loaded.Unload();
	Check("unload: the loaded shape destroyed (unlinked from its neighbour), Data and Loaded cleared",
		neighbour.Next == nullptr && loaded.Data == nullptr && !loaded.Loaded);
	Check("unload: the list's start untouched", SHPReference::First == savedFirst);
	Check("unload: the reference itself kept", loaded.Type == -1);
}

void TestClearAll()
{
	SHPReference neighbour{};
	SHPReference * items[3] = {NewReference(true, Nested(neighbour)), NewReference(false, nullptr),
		NewReference(true, nullptr)};
	Link(items, 3);
	SHPStruct::ScratchData = new SHPStruct{};
	SHPStruct::ScratchSize = 0x300000;
	SHPStruct::ScratchIndex = 2;
	SHPReference::Clear_All();
	Check("clear all: every reference unloaded", !items[0]->Loaded && items[0]->Data == nullptr && !items[1]->Loaded
		&& !items[2]->Loaded);
	Check("clear all: the first one's shape destroyed", neighbour.Next == nullptr);
	Check("clear all: the list kept", SHPReference::First == items[0] && items[0]->Next == items[1]
		&& items[1]->Next == items[2] && items[2]->Next == nullptr && items[2]->Prev == items[1]);
	Check("clear all: the scratch block freed, size and index 0", SHPStruct::ScratchData == nullptr
		&& SHPStruct::ScratchSize == 0 && SHPStruct::ScratchIndex == 0);

	// No scratch block: its size and index stay.
	SHPStruct::ScratchSize = 5;
	SHPStruct::ScratchIndex = 3;
	SHPReference::Clear_All();
	Check("clear all: no scratch block, size and index kept", SHPStruct::ScratchData == nullptr
		&& SHPStruct::ScratchSize == 5 && SHPStruct::ScratchIndex == 3);
	SHPStruct::ScratchSize = 0;
	SHPStruct::ScratchIndex = 0;

	// An empty list: only the scratch block.
	SHPReference::First = nullptr;
	SHPStruct::ScratchData = new SHPStruct{};
	SHPReference::Clear_All();
	Check("clear all: an empty list, the scratch block freed", SHPStruct::ScratchData == nullptr);

	for (SHPReference * item : items) {
		item->Prev = nullptr;
		item->Next = nullptr;
		delete item;
	}
	SHPReference::First = nullptr;
}

void TestDeleteAll()
{
	SHPReference neighbours[3]{};
	SHPReference * items[3] = {NewReference(true, Nested(neighbours[0])), NewReference(true, Nested(neighbours[1])),
		NewReference(true, Nested(neighbours[2]))};
	for (int i = 0; i < 3; ++i) {
		items[i]->Filename = static_cast<char *>(std::malloc(8));
		std::strcpy(items[i]->Filename, "A.SHP");
	}
	Link(items, 3);
	SHPStruct scratch{};
	SHPStruct::ScratchData = &scratch;
	SHPStruct::ScratchSize = 0x300000;
	SHPStruct::ScratchIndex = 1;
	SHPReference::Delete_All();
	Check("delete all: every reference destroyed (each loaded shape destroyed)", neighbours[0].Next == nullptr
		&& neighbours[1].Next == nullptr && neighbours[2].Next == nullptr);
	Check("delete all: the list empty", SHPReference::First == nullptr);
	Check("delete all: the scratch block left alone", SHPStruct::ScratchData == &scratch
		&& SHPStruct::ScratchSize == 0x300000 && SHPStruct::ScratchIndex == 1);
	SHPStruct::ScratchData = nullptr;
	SHPStruct::ScratchSize = 0;
	SHPStruct::ScratchIndex = 0;

	// An empty list: First stays null.
	SHPReference::Delete_All();
	Check("delete all: an empty list", SHPReference::First == nullptr);
}

} // namespace

int main()
{
	TestUnload();
	TestClearAll();
	TestDeleteAll();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
