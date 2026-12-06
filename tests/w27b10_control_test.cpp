// ControlClass's own entries (wave 27b, batch 10), called by qualified
// name on recorder subclasses. Expected values by hand from the
// disassembly:
// - the copy constructor (0x48E570): GadgetClass's copy (0x4E1340: the
//   rectangle, the flags and states, unlinked), then ID (+0x24) and
//   SendTo (+0x28) copied, the vtable ControlClass's (0x7E528C);
// - Action (0x48E5A0, slot 31): with any event bit the key becomes 0 for
//   ID 0, else ID | 0x8000, and ID | 0xC000 when the events hold
//   RightRelease (0x40) and the gadget's Flags (+0x20) RightPress (0x10);
//   without events the key is left alone; then the peer's PeerToPeer
//   (slot 19: flags, key, the control); then GadgetClass::Action (0x4E1530)
//   called directly, whose answer is answered;
// - MakePeer (0x48E600, slot 33): SendTo stored;
// - GetID (0x48E610, slot 17): ID;
// - Draw (0x48E620, slot 27): the peer drawn first, never forced (slot 27
//   with 0); then GadgetClass::Draw (0x4E1550) with `forced`, answered;
// - the deleting destructor (0x48E660): GadgetClass's destructor
//   (0x4E1390) called directly (the statics that name it cleared, the
//   gadget off its list), then freed with bit 0.
// VERIFIES 0x48E570
// VERIFIES 0x48E5A0
// VERIFIES 0x48E600
// VERIFIES 0x48E610
// VERIFIES 0x48E620
// VERIFIES 0x48E660
#include "ui/controlclass.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<std::string> Log;

// A peer that logs what it is told and drawn with.
class Peer : public GadgetClass
{
public:
	Peer() : GadgetClass(0, 0, 1, 1, 0, false) {}
	void PeerToPeer(unsigned flags, unsigned * key, GadgetClass * from) override
	{
		Log.push_back("peer " + std::to_string(flags) + " " + std::to_string(*key));
		SeenKey = key;
		SeenFrom = from;
	}
	bool Draw(bool forced) override
	{
		Log.push_back(forced ? "peer draw forced" : "peer draw");
		return true;
	}
	unsigned * SeenKey = nullptr;
	GadgetClass * SeenFrom = nullptr;
};

// A control whose StickyProcess (slot 30, reached through GadgetClass::
// Action) is logged.
class Probe : public ControlClass
{
public:
	Probe(unsigned id, unsigned flags) : ControlClass(id, 1, 2, 3, 4, flags, false) {}
	void StickyProcess(unsigned flags) override { Log.push_back("sticky " + std::to_string(flags)); }
};

int destroyed = 0;

void TestCopy()
{
	ControlClass source(0x77, 5, 6, 7, 8, 0x45, true);
	Peer peer;
	source.SendTo = &peer;
	source.NeedsRedraw = true;
	source.Disabled = true;
	ControlClass neighbour(1, 0, 0, 1, 1, 0, false);
	source.Add(neighbour); // source linked after it
	ControlClass copy(source);
	Check("copy: the rectangle", copy.X == 5 && copy.Y == 6 && copy.Width == 7 && copy.Height == 8);
	Check("copy: flags and states", copy.Flags == 0x45 && copy.IsSticky && copy.NeedsRedraw && copy.Disabled);
	Check("copy: ID and peer", copy.ID == 0x77 && copy.SendTo == &peer);
	Check("copy: unlinked", copy.Next == nullptr && copy.Prev == nullptr);
	GadgetClass & asGadget = copy;
	Check("copy: a control (its GetID)", asGadget.GetID() == 0x77);
	source.Remove();
}

void TestAction()
{
	Peer peer;
	Probe control(5, 0);
	unsigned key = 0x1234;

	// No events: the key kept, the peer told, GadgetClass's answer false.
	Log.clear();
	control.SendTo = &peer;
	bool answer = control.ControlClass::Action(0, &key, KeyModifier::Shift);
	Check("no events: false, the key kept", !answer && key == 0x1234 && !control.NeedsRedraw);
	Check("no events: only the peer", Log == (std::vector<std::string>{"peer 0 4660"}) && peer.SeenKey == &key
		&& peer.SeenFrom == &control);

	// A left press: ID | 0x8000, the peer told it, then the sticky process.
	Log.clear();
	answer = control.ControlClass::Action(1, &key, KeyModifier::None);
	Check("press: true, redraw", answer && control.NeedsRedraw);
	Check("press: key then peer then sticky", key == 0x8005
		&& Log == (std::vector<std::string>{"peer 1 32773", "sticky 1"}));

	// A right release without RightPress in Flags: still 0x8000.
	key = 0;
	Log.clear();
	control.ControlClass::Action(0x40, &key, KeyModifier::None);
	Check("right release, no right press: 0x8005", key == 0x8005);

	// With RightPress in Flags: 0xC000.
	control.Flags = 0x10;
	control.ControlClass::Action(0x40, &key, KeyModifier::None);
	Check("right release with right press: 0xC005", key == 0xC005);
	control.ControlClass::Action(0x41, &key, KeyModifier::None);
	Check("press and right release: 0xC005", key == 0xC005);
	control.ControlClass::Action(0x01, &key, KeyModifier::None);
	Check("press only with right press: 0x8005", key == 0x8005);

	// The high bits of the id stay.
	control.ID = 0x10005;
	control.ControlClass::Action(0x40, &key, KeyModifier::None);
	Check("a wide id: 0x1C005", key == 0x1C005);

	// ID 0: the key cleared.
	control.ID = 0;
	key = 0x99;
	control.ControlClass::Action(0x40, &key, KeyModifier::None);
	Check("id 0: key 0", key == 0);

	// No peer: nothing told.
	control.ID = 5;
	control.SendTo = nullptr;
	Log.clear();
	answer = control.ControlClass::Action(4, &key, KeyModifier::None);
	Check("no peer: only sticky", answer && key == 0x8005 && Log == (std::vector<std::string>{"sticky 4"}));
}

void TestPeerAndId()
{
	Peer peer;
	ControlClass control(0x1234, 0, 0, 1, 1, 0, false);
	control.MakePeer(&peer); // virtual: slot 33
	Check("make peer", control.SendTo == &peer);
	control.ControlClass::MakePeer(nullptr);
	Check("make peer: none", control.SendTo == nullptr);
	Check("get id", control.ControlClass::GetID() == 0x1234);
	control.ID = 0xFFFFFFFFu;
	Check("get id: all bits", control.ControlClass::GetID() == 0xFFFFFFFFu);
}

void TestDraw()
{
	Peer peer;
	ControlClass control(1, 0, 0, 1, 1, 0, false);
	control.SendTo = &peer;

	Log.clear();
	control.NeedsRedraw = false;
	Check("draw: unforced and clean, false", !control.ControlClass::Draw(false));
	Check("draw: the peer drawn unforced", Log == (std::vector<std::string>{"peer draw"}));

	Log.clear();
	Check("draw: forced, true", control.ControlClass::Draw(true));
	Check("draw: the peer still unforced", Log == (std::vector<std::string>{"peer draw"}));

	control.NeedsRedraw = true;
	Check("draw: marked, true and cleared", control.ControlClass::Draw(false) && !control.NeedsRedraw);

	control.SendTo = nullptr;
	Log.clear();
	control.NeedsRedraw = true;
	Check("draw: no peer", control.ControlClass::Draw(false) && Log.empty() && !control.NeedsRedraw);
}

void TestDestructor()
{
	ControlClass head(1, 0, 0, 1, 1, 0, false);
	ControlClass tail(3, 0, 0, 1, 1, 0, false);
	tail.Add(head);
	GadgetClass * middle = new ControlClass(2, 0, 0, 1, 1, 0x100, false);
	middle->Add(head); // head, middle, tail
	GadgetClass::Focused = middle;
	GadgetClass::StuckOn = middle;
	GadgetClass::LastList = middle;
	delete middle; // the deleting destructor, through the base
	Check("destructor: the statics forgotten", GadgetClass::Focused == nullptr && GadgetClass::StuckOn == nullptr
		&& GadgetClass::LastList == nullptr);
	Check("destructor: off the list", head.Next == &tail && tail.Prev == &head);

	// Another gadget's statics are left alone.
	GadgetClass * other = new ControlClass(4, 0, 0, 1, 1, 0, false);
	GadgetClass::Focused = &head;
	GadgetClass::StuckOn = &tail;
	delete other;
	Check("destructor: others' statics kept", GadgetClass::Focused == &head && GadgetClass::StuckOn == &tail);
	GadgetClass::Focused = nullptr;
	GadgetClass::StuckOn = nullptr;
	tail.Remove();
	(void)destroyed;
}

} // namespace

int main()
{
	TestCopy();
	TestAction();
	TestPeerAndId();
	TestDraw();
	TestDestructor();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
