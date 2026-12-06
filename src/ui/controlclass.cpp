#include "ui/controlclass.h"

// gamemd 0x48E520 ControlClass::ControlClass(unsigned int, int, int, int, int, GadgetFlag, bool)
ControlClass::ControlClass(unsigned id, int x, int y, int width, int height, unsigned flags, bool sticky)
	: GadgetClass(x, y, width, height, flags, sticky)
	, ID(id)
	, SendTo(nullptr)
{
}

// gamemd 0x48E570 ControlClass::ControlClass(ControlClass&)
ControlClass::ControlClass(ControlClass & other)
	: GadgetClass(other), ID(other.ID), SendTo(other.SendTo)
{
}

// gamemd 0x48E660 ControlClass::~ControlClass()
ControlClass::~ControlClass() = default;

// gamemd 0x48E620 ControlClass::Draw(bool)
bool ControlClass::Draw(bool forced)
{
	if (SendTo != nullptr) {
		SendTo->Draw(false); // slot 27
	}
	return GadgetClass::Draw(forced);
}

// gamemd 0x48E5A0 ControlClass::Action(unsigned int, unsigned int *, KeyModifier)
bool ControlClass::Action(unsigned flags, unsigned * key, KeyModifier modifier)
{
	if (flags != 0) {
		if (ID == 0) {
			*key = 0;
		} else {
			*key = ID | 0x8000;
			if ((flags & static_cast<unsigned>(GadgetFlag::RightRelease)) != 0
				&& (Flags & static_cast<unsigned>(GadgetFlag::RightPress)) != 0) {
				*key = ID | 0x8000 | 0x4000;
			}
		}
	}
	if (SendTo != nullptr) {
		SendTo->PeerToPeer(flags, key, this); // slot 19
	}
	// The executable hands the base a modifier of 0, not its own (push 0).
	(void)modifier;
	return GadgetClass::Action(flags, key, static_cast<KeyModifier>(0));
}

// gamemd 0x48E600 ControlClass::MakePeer(GadgetClass *)
void ControlClass::MakePeer(GadgetClass * peer)
{
	SendTo = peer;
}
