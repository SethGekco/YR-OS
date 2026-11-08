#pragma once

// The base of every UI control (YRpp's GadgetClass.h). Only the virtual
// ToggleClass calls is declared: MarkRedraw (0x4E1960), slot 18 (+0x48) of
// the real vtable (LinkClass's 10 slots, then Input, DrawAll, DeleteList,
// ExtractGadget, MarkListToRedraw, Disable, Enable, GetID, MarkRedraw). The
// LinkClass base, the other virtuals and the fields are later conversions
// (MERGE: GadgetClass vtable and fields).
class GadgetClass
{
public:
	virtual ~GadgetClass() = default;
	virtual void MarkRedraw() = 0;
};
