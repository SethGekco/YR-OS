#pragma once

// A receiver of notices (YRpp Interfaces.h INoticeSink; the executable's
// RTTI names the class .?AVINoticeSink@@, its vtable 0x7E1FBC has the one
// slot, the shared "answer 0" stub 0x4C9150). The map object (TabClass)
// is one: its INoticeSink part at +0x5518 (vtable 0x7EDFAC) is what the
// map's constructor (0x6CFE20) hands to Planning::SetUnknown_AC4B80, and
// the planning mode tells it when the mode starts (0x11C7) and ends
// (0x11C8); its slot (0x6D1770) turns the planning-mode command button on
// and off and answers true for those two, false for anything else.
//
// YRpp declares the slot __stdcall with one argument; the executable calls
// it as a __thiscall with two (the callee returns 8 bytes) and the answer
// is a bool. The slot's name is YRpp's; the parameters are named by
// behavior.
class INoticeSink
{
public:
	// The notices the planning mode sends (?).
	enum : int
	{
		PlanningModeStarted = 0x11C7,
		PlanningModeEnded = 0x11C8,
	};

	// Slot 0: whether the notice was taken (the base answers false).
	virtual bool INoticeSink_Unknown(int notice, int param)
	{
		(void)notice;
		(void)param;
		return false;
	}

protected:
	~INoticeSink() = default;
};
