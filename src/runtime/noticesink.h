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
// is a bool. Named by behavior. Every game object has one too: it is
// AbstractClass's base at +0x08 (abstract/abstractclass.h), and Aircraft,
// Unit and Infantry answer codes 0x117B and 0x117C through it.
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
	virtual bool Receive_Notice(int notice, int param)
	{
		(void)notice;
		(void)param;
		return false;
	}

protected:
	~INoticeSink() = default;
};

// The other notice interface (.?AVINoticeSource@@, vtable 0x7E1FB4, its
// one slot the shared stub 0x4C9150): every game object has one, its base
// at +0x0C (AbstractClass's slot is a thiscall with one argument that does
// nothing), and the loading screen (ProgressScreenClass) is one at +0x00,
// whose slot keeps the sink it is given (the loading manager, an
// INoticeSink). Named by that behavior (?).
class INoticeSource
{
public:
	virtual void Attach_Sink(INoticeSink * sink) = 0;

protected:
	~INoticeSource() = default;
};
