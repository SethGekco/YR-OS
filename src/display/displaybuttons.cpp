#include "display/displayclass.h"

#include "ui/gadgetclass.h"

GadgetClass * DisplayClass::Buttons = nullptr; // 0xA8EF54

// gamemd 0x4F43F0 GScreenClass::IsButtonListed(GadgetClass *) (?)
bool DisplayClass::IsButtonListed(GadgetClass * gadget)
{
	return gadget->HeadOfList() == Buttons; // slot 6
}

// gamemd 0x4F4410 GScreenClass::AddButton(GadgetClass *)
bool DisplayClass::AddButton(GadgetClass * gadget)
{
	if (IsButtonListed(gadget)) { // slot 11, called through the vtable
		return false;
	}
	if (Buttons != nullptr) {
		gadget->AddTail(*Buttons); // slot 4; its result is dropped
		return true;
	}
	Buttons = gadget;
	return true;
}

// gamemd 0x4F4450 GScreenClass::RemoveButton(GadgetClass *)
bool DisplayClass::RemoveButton(GadgetClass * gadget)
{
	if (!IsButtonListed(gadget)) {
		return false;
	}
	Buttons = static_cast<GadgetClass *>(gadget->Remove()); // slot 9
	return true;
}
