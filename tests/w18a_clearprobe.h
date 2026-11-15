#pragma once

// Where the tests see Game::Clear_All_Objects (0x534450) begin, now that
// the SHP references' clear (0x69E210) it used to be observed at is real
// (wave 18a): a probe object entered in the target index under the lowest
// id, so it is the first object the clear deletes (the index sorted by id,
// signed), after the destroyed list is emptied, the "scenario is being set
// up" counter raised and the SHP references cleared, before anything else
// is deleted. Its destructor takes it out of the index and calls the
// watch's callback.
//
// A probe is used up by the clear it reports, so Arm() is called before
// each load or clear the test means to see; Arm() adds one only when none
// is waiting, and the watch takes a probe that is still waiting out of the
// index when it goes.

#include "abstract/abstractclass.h"
#include "target/targetindex.h"

#include <functional>
#include <limits>
#include <utility>

namespace W18aClear {

class Watch
{
public:
	explicit Watch(std::function<void()> onClear) : OnClear(std::move(onClear)) {}
	~Watch() { Disarm(); }
	Watch(Watch const &) = delete;
	Watch & operator=(Watch const &) = delete;

	void Arm()
	{
		if (Waiting == nullptr) {
			Waiting = new Probe(this);
		}
	}

	void Disarm()
	{
		if (Waiting != nullptr) {
			Probe * const probe = Waiting;
			probe->Owner = nullptr;
			delete probe;
			Waiting = nullptr;
		}
	}

	// Whether a probe is still waiting (no clear since Arm).
	bool Armed() const { return Waiting != nullptr; }

	static constexpr int Id = std::numeric_limits<int>::min();

private:
	class Probe final : public AbstractClass
	{
	public:
		explicit Probe(Watch * owner) : Owner(owner) { TargetIndex.Add_Index(Id, this); }
		~Probe() override
		{
			TargetIndex.Remove_Index(Id);
			if (Owner != nullptr) {
				Owner->Waiting = nullptr;
				if (Owner->OnClear) {
					Owner->OnClear();
				}
			}
		}
		AbstractType WhatAmI() const override { return AbstractType::Abstract; }
		Watch * Owner;
	};

	std::function<void()> OnClear;
	Probe * Waiting = nullptr;
};

} // namespace W18aClear
