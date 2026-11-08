#pragma once

#include "ui/gadgetclass.h"

// A gadget with an id and a peer to forward events to (YRpp
// ControlClass.h). Only the constructor is converted (MERGE: Action, Draw,
// GetID, PeerToPeer, the vtable at 0x7E528C).
class ControlClass : public GadgetClass
{
public:
	ControlClass(unsigned id, int x, int y, int width, int height, unsigned flags, bool sticky);

	unsigned ID = 0;                // +0x24
	GadgetClass * SendTo = nullptr; // +0x28  YRpp: Peer
};
