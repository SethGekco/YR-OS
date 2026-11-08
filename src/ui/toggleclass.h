#pragma once

// MERGE: GadgetClass (and LinkClass/ControlClass between it and ToggleClass)
// belong to the 0x401000-0x5fffff conversion. Only the virtual ToggleClass
// calls is declared here: MarkRedraw, slot 18 (+0x48) of the real vtable
// (LinkClass's 10 slots, then Input, DrawAll, DeleteList, ExtractGadget,
// MarkListToRedraw, Disable, Enable, GetID, MarkRedraw).
class GadgetClass
{
public:
	virtual ~GadgetClass() = default;
	virtual void MarkRedraw() = 0;
};

// A two-state button. Names from YRpp's ToggleClass.h; converted from
// the functions at 0x723EA0 / 0x723EB0.
class ToggleClass : public GadgetClass
{
public:
	void TurnOn();
	void TurnOff();

	bool IsPressed;  // +0x2C
	bool IsOn;       // +0x2D
};
