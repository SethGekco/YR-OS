// VERIFIES 0x625070 (Dictionary::KeyHash)
// VERIFIES 0x624760 (Dictionary::FindValue)
// VERIFIES 0x60A330 (OwnerDraw::ClassifyLayoutBand)
// The owner-drawn dialogs' dictionary's out-of-line lookups and the layout
// band of a dialog's button (wave 15a). Expected values by hand from the
// disassembly; which dialog/control pairs the three predicates pick out is
// taken from w14u_layoutbuttons_test (0xE2: A 0x686, B 0x3EE; 0xEA: C
// 0x645, neither A nor B).
#include "platform/dialogcontrol.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "session/sessionclass.h"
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

using DialogDict = Dictionary<void *, OwnerDrawDialogElement>;
DialogDict::Node Nodes[2];
DialogDict::Node * Buckets[2];

unsigned HashWindow(void * const & window)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window) >> 4);
}

void * const Dialog = reinterpret_cast<void *>(0x100);   // bucket 0
void * const Button = reinterpret_cast<void *>(0x110);   // bucket 1
void * const Stranger = reinterpret_cast<void *>(0x130); // bucket 1, not there

int ControlId = 0;
int ControlIdOf(void * window)
{
	return window == Button ? ControlId : -1;
}

std::intptr_t Style = 0;
std::intptr_t StyleOf(void * window, int index)
{
	return window == Button && index == -16 ? Style : 0;
}

void * ParentOf(void * window)
{
	return window == Button ? Dialog : nullptr;
}

void TestLookups(DialogDict & dict)
{
	Check("KeyHash: the hash masked to one bit", dict.KeyHash(Button) == 1 && dict.KeyHash(Dialog) == 0
		&& dict.KeyHash(Stranger) == 1);
	dict.TableBits = 33; // shl by cl: 33 counts as 1
	Check("KeyHash: the bit count masked to five bits", dict.KeyHash(Button) == 1);
	dict.TableBits = 0;
	Check("KeyHash: no bits, bucket 0", dict.KeyHash(Button) == 0);
	dict.TableBits = 1;

	OwnerDrawDialogElement * found = nullptr;
	Check("FindValue: found", dict.FindValue(Button, &found) && found == &Nodes[1].Value);
	OwnerDrawDialogElement sentinel;
	found = &sentinel;
	Check("FindValue: not there, the answer left alone", !dict.FindValue(Stranger, &found) && found == &sentinel);
	dict.Count = 0;
	Check("FindValue: an empty dictionary", !dict.FindValue(Button, &found) && found == &sentinel);
	dict.Count = 2;
}

void TestClassify()
{
	Platform::WindowLongHandler = &StyleOf;
	Platform::ParentHandler = &ParentOf;
	Platform::DialogControlIdHandler = &ControlIdOf;
	OwnerDrawDialogElement & button = Nodes[1].Value;
	bool & inGame = SessionClass::Instance.InGameFrameActive;
	auto band = [&](int dialogId, int controlId, std::intptr_t style, int type, bool game) {
		Nodes[0].Value.DialogID = dialogId;
		ControlId = controlId;
		Style = style;
		button.ControlType = type;
		inGame = game;
		button.SetLayoutBand(7);
		int const answer = OwnerDraw::ClassifyLayoutBand(Button, 0);
		return answer == 1 ? button.LayoutBand() : -1;
	};

	Check("band: A out of the game", band(0xE2, 0x686, 0xB, 0, false) == 1);
	Check("band: B out of the game", band(0xE2, 0x3EE, 0x5001000B, 0, false) == 1);
	Check("band: A in the game", band(0xE2, 0x686, 0xB, 0, true) == 2);
	Check("band: B in the game", band(0xE2, 0x3EE, 0xB, 0, true) == 2);
	Check("band: C", band(0xEA, 0x645, 0xB, 0, false) == 3 && band(0xEA, 0x645, 0xB, 0, true) == 3);
	Check("band: C needs no style or type", band(0xEA, 0x645, 0x9, 4, false) == 3);
	Check("band: A not owner-drawn", band(0xE2, 0x686, 0xA, 0, false) == 7 && band(0xE2, 0x686, 0x9, 0, true) == 7);
	Check("band: A of another control type", band(0xE2, 0x686, 0xB, 2, false) == 7 && band(0xE2, 0x686, 0xB, 2, true) == 7);
	Check("band: listed on another dialog only", band(0xB6, 0x694, 0xB, 0, false) == 7);
	Check("band: an unlisted control", band(0xE2, 0x7777, 0xB, 0, true) == 7);

	// A window not in Dialogs: nothing asked, 1.
	Style = 0xB;
	ControlId = 0x686;
	Nodes[0].Value.DialogID = 0xE2;
	button.SetLayoutBand(7);
	Check("band: unknown window", OwnerDraw::ClassifyLayoutBand(Stranger, 0) == 1 && button.LayoutBand() == 7);

	inGame = false;
	Platform::WindowLongHandler = nullptr;
	Platform::ParentHandler = nullptr;
	Platform::DialogControlIdHandler = nullptr;
}

} // namespace

int main()
{
	DialogDict & dict = OwnerDraw::Dialogs;
	dict.Table = Buckets;
	dict.TableSize = 2;
	dict.TableBits = 1;
	dict.HashFunction = &HashWindow;
	Nodes[0].Key = Dialog;
	Nodes[1].Key = Button;
	Buckets[0] = &Nodes[0];
	Buckets[1] = &Nodes[1];
	dict.Count = 2;

	TestLookups(dict);
	TestClassify();

	Unstage_Table(dict); // no table left for the destructor at exit
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
