#pragma once

// What the tests of the message queue's readers share (not a game
// function): Peek_Message (0x53E770, converted in wave 15a) asks Windows'
// PeekMessageA, Platform::Peek_Window_Message, while it neither records
// nor plays back; a Queue puts any callable in as that call's handler for
// its lifetime (the one before is put back after). It stands for the
// queue the game function reads, so the platform's collapse of the host's
// key repeat (Platform::CollapseHostKeyRepeat), which reads it again
// after a key's release, is off meanwhile: the tests count the game's
// own reads.

#include "platform/window.h"

#include <functional>
#include <utility>

namespace W15aPeek {

struct Queue
{
	using Function = std::function<int(Platform::Message *, void *, unsigned, unsigned, unsigned)>;

	template<class F>
	explicit Queue(F handler)
		: Saved(Platform::PeekWindowMessageHandler), SavedFunction(std::move(Slot())),
		  SavedCollapse(Platform::CollapseHostKeyRepeat)
	{
		Slot() = Function(std::move(handler));
		Platform::CollapseHostKeyRepeat = false;
		Platform::PeekWindowMessageHandler = [](Platform::Message * message, void * window, unsigned first,
			unsigned last, unsigned remove) { return Slot()(message, window, first, last, remove); };
	}

	~Queue()
	{
		Slot() = std::move(SavedFunction);
		Platform::PeekWindowMessageHandler = Saved;
		Platform::CollapseHostKeyRepeat = SavedCollapse;
	}

	Queue(Queue const &) = delete;
	Queue & operator=(Queue const &) = delete;

	static Function & Slot()
	{
		static Function slot;
		return slot;
	}

	int (*Saved)(Platform::Message *, void *, unsigned, unsigned, unsigned) = nullptr;
	Function SavedFunction;
	bool SavedCollapse = true;
};

} // namespace W15aPeek
