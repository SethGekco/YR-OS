// VERIFIES 0x608380
// VERIFIES 0x6083E0
// VERIFIES 0x608440
// The three flag setters over OwnerDraw's dialog dictionary (wave 21b
// upper pass): EnableOpenAnimation and DisableOpenAnimation (+0xBD) and
// MarkDialog (+0xD4), each a lookup of the window and one byte. Expected
// values by hand from the disassembly: the entry found through its
// bucket's chain is changed, a window not in the dictionary (or an empty
// dictionary) changes nothing.
#include "runtime/dictionary.h"
#include "ui/ownerdraw.h"

#include <cstdint>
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

using Dict = Dictionary<void *, OwnerDrawDialogElement>;

unsigned Hash(void * const & key)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(key) >> 4);
}

// Window i is &Windows[i * 16]: windows 0 and 2 share a bucket.
alignas(16) char Windows[16 * 4];

void * Window(int index)
{
	return &Windows[index * 16];
}

Dict::Node Nodes[2];
Dict::Node * Buckets[2];

} // namespace

int main()
{
	Dict & dialogs = OwnerDraw::Dialogs;
	// The staged fields saved and put back (a dictionary is not copied).
	Dict::Node ** const savedTable = dialogs.Table;
	unsigned const savedSize = dialogs.TableSize;
	unsigned const savedBits = dialogs.TableBits;
	auto const savedHash = dialogs.HashFunction;
	unsigned const savedCount = dialogs.Count;
	dialogs.Table = Buckets;
	dialogs.TableSize = 2;
	dialogs.TableBits = 1;
	dialogs.HashFunction = &Hash;
	dialogs.Count = 0;

	// An empty dictionary: nothing is looked at.
	OwnerDraw::EnableOpenAnimation(Window(0));
	OwnerDraw::MarkDialog(Window(0));

	// Window 2 first in their bucket, window 0 behind it.
	Nodes[0].Key = Window(0);
	Nodes[0].Next = nullptr;
	Nodes[1].Key = Window(2);
	Nodes[1].Next = &Nodes[0];
	unsigned const shared = Hash(Window(0)) & 1u; // windows 0 and 2; window 1 the other bucket
	Buckets[shared] = &Nodes[1];
	Buckets[shared ^ 1u] = nullptr;
	dialogs.Count = 2;
	OwnerDrawDialogElement & behind = Nodes[0].Value;
	OwnerDrawDialogElement & first = Nodes[1].Value;
	Check("start: clear", !behind.HasOpenAnimation() && !behind.Unknown0D4() && !first.HasOpenAnimation());

	OwnerDraw::EnableOpenAnimation(Window(0));
	Check("enable: the entry behind", behind.HasOpenAnimation() && !first.HasOpenAnimation());
	Check("enable: only +0xBD", !behind.Unknown0D4() && !behind.HasTopPanelAnimation());
	OwnerDraw::EnableOpenAnimation(Window(1)); // the other bucket, empty
	OwnerDraw::EnableOpenAnimation(Window(2));
	Check("enable: the first entry", first.HasOpenAnimation());

	OwnerDraw::DisableOpenAnimation(Window(0));
	Check("disable: cleared", !behind.HasOpenAnimation() && first.HasOpenAnimation());

	OwnerDraw::MarkDialog(Window(0));
	Check("mark: +0xD4 set", behind.Unknown0D4() && !first.Unknown0D4());
	Check("mark: the neighbours untouched", !behind.HasTopPanelAnimation() && !behind.HasOpenAnimation());
	OwnerDraw::MarkDialog(Window(1));
	Check("mark: a window not there", !first.Unknown0D4());

	dialogs.Table = savedTable;
	dialogs.TableSize = savedSize;
	dialogs.TableBits = savedBits;
	dialogs.HashFunction = savedHash;
	dialogs.Count = savedCount;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
