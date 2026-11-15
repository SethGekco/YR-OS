#pragma once

#include "ui/dialogcontrolclass.h"

// OwnerDraw::SimpleDialogControl (RTTI name; vtable 0x7EF738, 12 bytes):
// the DialogControl that is done once End is called and answers End's
// result; it never asks the run to stop. Wave 17a, shell pass.
namespace OwnerDraw {

class SimpleDialogControl : public DialogControl
{
public:
	// No result, not done.
	SimpleDialogControl();

	// Slot 0. Nothing of its own (the vtable put back to DialogControl's).
	~SimpleDialogControl() override;

	// Slot 1, (?): the result kept; the element OwnerDraw::Dialogs keeps
	// for `dialog`, when there is one, gets Unknown_0D4 set; done.
	void End(void * dialog, int result) override;

	// Slot 2, (?): Done.
	bool IsDone() const override;

	// Slot 3, (?): ResultValue.
	int GetResult() const override;

	// Slot 4, (?): never.
	bool ShouldStop() override;

	int ResultValue; // +0x04
	bool Done;       // +0x08
};

} // namespace OwnerDraw
