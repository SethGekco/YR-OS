#pragma once

// What the wave 13a flight tests share (not a game function): the wave 10a
// world, and an aircraft whose threat search, target, radio sends, landing
// question and cell question the test scripts and records.

#include "w12n_common.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "house/houseclass.h"

#include <functional>
#include <vector>

namespace W13f {

using namespace W12n;

struct Plane : FakeAircraft
{
	// Slot 241: the threat scripted for the kind asked (0x40 or anything
	// else), recorded.
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override
	{
		ThreatsAsked.push_back(threat);
		LastThreatCoords = *coords;
		(void)onlyTargetHouseEnemy;
		return threat == 0x40 ? AirThreat : Threat;
	}
	// Slot 242: the target is taken (and counted).
	void SetTarget(AbstractClass * target) override
	{
		++TargetsSet;
		LastTargetSet = target;
		Target = target;
	}
	// Slots 157 and 158: recorded; SendCommand answers SendAnswer.
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		FirstLinkSends.push_back(command);
		return RadioCommand::AnswerPositive;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Sends.push_back(command);
		LastSendTarget = target;
		return SendAnswer;
	}

	// FootClass slot 340: LandZone's answer when the test set one (the
	// flight tests script the landing question), else FootClass's body
	// (0x4DDC60, pinned in w13l_footguard_test).
	bool IsLandZoneClear(AbstractClass * destination) override
	{
		if (LandZone) {
			return LandZone(destination);
		}
		return FootClass::IsLandZoneClear(destination);
	}

	std::function<bool(AbstractClass *)> LandZone;
	std::vector<unsigned> ThreatsAsked;
	CoordStruct LastThreatCoords{};
	AbstractClass * Threat = nullptr;
	AbstractClass * AirThreat = nullptr;
	std::vector<RadioCommand> FirstLinkSends;
	std::vector<RadioCommand> Sends;
	TechnoClass * LastSendTarget = nullptr;
	RadioCommand SendAnswer = RadioCommand::AnswerPositive;
};

// A passenger whose cell question (slot 107) answers from a script: the
// n-th question answers Answers[n] (0 once the script runs out), each
// recorded.
struct Passenger : FakeUnit
{
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		Asked.push_back(destination);
		LastFacing = static_cast<int>(facing);
		LastLevel = level;
		LastSource = source;
		LastAlt = alt;
		std::size_t const n = Asked.size() - 1;
		return n < Answers.size() ? Answers[n] : 0;
	}
	std::vector<int> Answers;
	mutable std::vector<CellClass *> Asked;
	mutable int LastFacing = 0;
	mutable int LastLevel = 0;
	mutable CellClass * LastSource = nullptr;
	mutable bool LastAlt = false;
};

} // namespace W13f
