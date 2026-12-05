// The getters and setters of a dialog's entry in OwnerDraw::Dialogs no
// call reaches (wave 25b, in ui/odextras): Unknown0D4 cleared 0x6084A0,
// StaticShapeDrawer read 0x60C4E0, HasButtonAnimation read, set and
// cleared 0x60C8D0 0x60C9D0 0x60CA30, HasTopPanelAnimation,
// HasMainScreenAnimation and FlagD8 read 0x60CA90 0x60CC60 0x60CD50, the
// background shapes read 0x60CE40 0x60CEA0. A window not in Dialogs gets
// nothing set and false or null answered. Dialogs is a four-bucket
// dictionary of the test's, as tests/w13u_tooltip_test.cpp stages it.
// Expected values by hand from the disassembly.
// VERIFIES 0x6084A0
// VERIFIES 0x60C4E0
// VERIFIES 0x60C8D0
// VERIFIES 0x60C9D0
// VERIFIES 0x60CA30
// VERIFIES 0x60CA90
// VERIFIES 0x60CC60
// VERIFIES 0x60CD50
// VERIFIES 0x60CE40
// VERIFIES 0x60CEA0
#include "ui/odextras.h"
#include "ui/ownerdraw.h"
#include "w26d01_unstage.h"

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

alignas(16) char Windows[16 * 16];

void * Window(int index)
{
	return &Windows[index * 16];
}

Dict::Node Nodes[4];
Dict::Node * Buckets[4];
int NodesUsed = 0;

OwnerDrawDialogElement & Add(void * window)
{
	Dict::Node & node = Nodes[NodesUsed++];
	node.Key = window;
	unsigned const bucket = Hash(window) & 3u;
	node.Next = Buckets[bucket];
	Buckets[bucket] = &node;
	++OwnerDraw::Dialogs.Count;
	return node.Value;
}

alignas(8) char Drawer[16];
alignas(8) char Shapes[2][16];

} // namespace

int main()
{
	Dict & dialogs = OwnerDraw::Dialogs;
	dialogs.Table = Buckets;
	Unstage_Dialogs_At_Exit(); // the staged nodes are not freed at exit
	dialogs.TableSize = 4;
	dialogs.TableBits = 2;
	dialogs.HashFunction = &Hash;

	void * const dialog = Window(0);
	void * const second = Window(4); // the same bucket as the first
	void * const other = Window(5);  // not in Dialogs
	OwnerDrawDialogElement & element = Add(dialog);
	OwnerDrawDialogElement & next = Add(second);

	// Unknown0D4 cleared on the entry, only on it.
	element.SetUnknown0D4(true);
	next.SetUnknown0D4(true);
	OwnerDraw::UnmarkDialog(dialog);
	Check("unmark: cleared", !element.Unknown0D4() && next.Unknown0D4());
	OwnerDraw::UnmarkDialog(other);
	Check("unmark: no entry, nothing", next.Unknown0D4());

	// StaticShapeDrawer read.
	element.StaticShapeDrawer = reinterpret_cast<ConvertClass *>(&Drawer[0]);
	Check("shape drawer: the entry's", OwnerDraw::GetStaticShapeDrawer(dialog) == element.StaticShapeDrawer);
	Check("shape drawer: no entry, null", OwnerDraw::GetStaticShapeDrawer(other) == nullptr);

	// HasButtonAnimation set, read, cleared.
	Check("button animation: off at first", !OwnerDraw::IsButtonAnimationEnabled(dialog));
	OwnerDraw::EnableButtonAnimation(dialog);
	Check("button animation: set", element.HasButtonAnimation() && OwnerDraw::IsButtonAnimationEnabled(dialog)
		&& !next.HasButtonAnimation());
	OwnerDraw::EnableButtonAnimation(other);
	OwnerDraw::DisableButtonAnimation(other);
	Check("button animation: no entry, false and nothing set", !OwnerDraw::IsButtonAnimationEnabled(other)
		&& element.HasButtonAnimation());
	OwnerDraw::DisableButtonAnimation(dialog);
	Check("button animation: cleared", !element.HasButtonAnimation() && !OwnerDraw::IsButtonAnimationEnabled(dialog));

	// The three flags read, each its own byte.
	next.SetHasTopPanelAnimation(true);
	Check("top panel: read", OwnerDraw::IsTopPanelAnimationEnabled(second) && !OwnerDraw::IsTopPanelAnimationEnabled(dialog)
		&& !OwnerDraw::IsTopPanelAnimationEnabled(other));
	element.SetHasMainScreenAnimation(true);
	Check("main screen: read", OwnerDraw::IsMainScreenAnimationEnabled(dialog)
		&& !OwnerDraw::IsMainScreenAnimationEnabled(second) && !OwnerDraw::IsMainScreenAnimationEnabled(other));
	next.SetFlagD8(true);
	Check("flag D8: read", OwnerDraw::GetFlagD8(second) && !OwnerDraw::GetFlagD8(dialog) && !OwnerDraw::GetFlagD8(other));
	Check("the flags stay apart", !next.HasMainScreenAnimation() && !element.HasTopPanelAnimation()
		&& !element.FlagD8() && !next.HasButtonAnimation());

	// The background shapes.
	element.DialogBackground = reinterpret_cast<SHPStruct *>(&Shapes[0][0]);
	element.DialogBackgroundEx = reinterpret_cast<SHPStruct *>(&Shapes[1][0]);
	Check("background: the entry's", OwnerDraw::GetDialogBackground(dialog) == element.DialogBackground
		&& OwnerDraw::GetDialogBackgroundEx(dialog) == element.DialogBackgroundEx);
	Check("background: another entry's null", OwnerDraw::GetDialogBackground(second) == nullptr
		&& OwnerDraw::GetDialogBackgroundEx(second) == nullptr);
	Check("background: no entry, null", OwnerDraw::GetDialogBackground(other) == nullptr
		&& OwnerDraw::GetDialogBackgroundEx(other) == nullptr);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_oddialog: all checks passed\n");
	return 0;
}
