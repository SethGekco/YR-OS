#pragma once

#include "ui/gadgetclass.h"

// A gadget with an id and a peer to forward events to (YRpp
// ControlClass.h). The vtable (0x7E528C) is GadgetClass's 33 slots and one
// of its own (MERGE: PeerToPeer's override, if any).
class ControlClass : public GadgetClass
{
public:
	ControlClass(unsigned id, int x, int y, int width, int height, unsigned flags, bool sticky);
	ControlClass(ControlClass & other);
	// The loading path and the tests (as GadgetClass has).
	ControlClass() = default;
	// The executable's deleting destructor; nothing of its own to undo.
	~ControlClass() override;

	// Slot 17 (+0x44).
	// gamemd 0x48E610 ControlClass::GetID()
	unsigned GetID() override { return ID; }

	// Slot 27 (+0x6C): the peer is drawn (unforced) first.
	bool Draw(bool forced) override;

	// Slot 31 (+0x7C): any input turns into the key code ID | 0x8000 (0 for
	// an id of 0), or ID | 0xC000 on a right release of a gadget that
	// takes right presses; the peer hears of it; then GadgetClass's.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	// Slot 33 (+0x84), ControlClass's own (YRpp: MakePeer): sets SendTo.
	virtual void MakePeer(GadgetClass * peer);

	unsigned ID = 0;                // +0x24
	GadgetClass * SendTo = nullptr; // +0x28  YRpp: Peer
};
