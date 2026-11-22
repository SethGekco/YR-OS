// An owner-drawn dialog's DialogID looked up (wave 22a foundation):
// OwnerDraw::GetDialogID (0x60D320), the bucket walk of OwnerDraw::Dialogs
// (0xAC1B00) inline. Expected values by hand from the disassembly: the
// entry's +0x6C, 0 for a window the dictionary does not hold (also while
// it holds nothing, when the hash function is not called at all).
// VERIFIES 0x60D320
#include "ui/ownerdraw.h"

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

int Hashes = 0;
unsigned (*RealHash)(void * const &) = nullptr;
unsigned CountingHash(void * const & window)
{
	++Hashes;
	return RealHash(window);
}

} // namespace

int main()
{
	char lobby = 0;
	char other = 0;
	char absent = 0;
	RealHash = OwnerDraw::Dialogs.HashFunction;
	OwnerDraw::Dialogs.HashFunction = &CountingHash;

	// Nothing held: 0, no hashing (Count is 0).
	Check("empty: 0", OwnerDraw::Dialogs.Count == 0 && OwnerDraw::GetDialogID(&lobby) == 0 && Hashes == 0);

	OwnerDrawDialogElement entry;
	entry.DialogID = 0xBD;
	OwnerDraw::Dialogs.Insert(&lobby, entry);
	OwnerDraw::Dialogs.Insert(&other, OwnerDrawDialogElement{});
	OwnerDraw::SetDialogID(&other, 0x99); // 0x60D2C0
	Hashes = 0;
	Check("the lobby: 0xBD", OwnerDraw::GetDialogID(&lobby) == 0xBD && Hashes == 1);
	Check("another: its own", OwnerDraw::GetDialogID(&other) == 0x99);
	Check("not held: 0", OwnerDraw::GetDialogID(&absent) == 0 && OwnerDraw::GetDialogID(nullptr) == 0);

	OwnerDraw::Dialogs.HashFunction = RealHash;
	OwnerDrawDialogElement gone;
	OwnerDraw::Dialogs.Remove(&lobby, &gone);
	OwnerDraw::Dialogs.Remove(&other, &gone);
	Check("removed: 0", OwnerDraw::GetDialogID(&lobby) == 0);
	if (failures == 0) {
		std::printf("w22a dialogid: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
