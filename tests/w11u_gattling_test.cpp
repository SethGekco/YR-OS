// VERIFIES 0x70DE70 (TechnoClass::GattlingRateUp)
// VERIFIES 0x70E000 (TechnoClass::GattlingRateDown)
// Expected values worked out by hand from the disassembly: the thresholds
// are the type's WeaponStage (EliteStage when elite) entries, the next
// stage is decided by the value before the step (up) or after it (down).
// The firing sound's pick is not observable here (no sound device; the
// voices are off): that one was started is seen through
// IsGattlingSoundPlaying and the game-wide generator having drawn once,
// compared with a copy of it.
#include "fakes.h"
#include "w13a_lastingrules.h"

#include "audio/vocclass.h"
#include "runtime/randomizer.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Records the weapon slots asked for (slot 254); the answer is
// TechnoClass's own.
struct Gun : FakeTechno
{
	WeaponStruct * GetWeapon(int index) override
	{
		asked.push_back(index);
		return TechnoClass::GetWeapon(index);
	}
	std::vector<int> asked;
};

bool Asked(Gun const & gun, std::vector<int> const & slots)
{
	return gun.asked == slots;
}

// Whether the game-wide generator drew `draws` numbers since `before`.
bool Drew(Randomizer const & before, int draws)
{
	Randomizer twin = before;
	for (int i = 0; i < draws; ++i) {
		twin.Random();
	}
	Randomizer now = Randomizer::Global;
	return now.Random() == twin.Random();
}

void TestUp(Gun & gun)
{
	// Up from stage 0 below its threshold (100): the value grows, the
	// stage stays; the first stage's weapon has no sounds.
	gun.CurrentGattlingStage = 0;
	gun.GattlingValue = 95;
	gun.IsUnusedGattlingSoundPlaying = true;
	gun.IsGattlingSoundPlaying = false;
	gun.asked.clear();
	Randomizer before = Randomizer::Global;
	gun.GattlingRateUp(1);
	Check("up: below the stage's threshold the value grows by RateUp", gun.GattlingValue == 105
		&& gun.CurrentGattlingStage == 0 && Asked(gun, {0}));
	Check("up: the second sound is stopped, no sound without Report", !gun.IsUnusedGattlingSoundPlaying
		&& !gun.IsGattlingSoundPlaying && Drew(before, 0));

	// The value before the step (105) has reached 100: stage 1, whose
	// weapon has two sounds: one starts.
	gun.asked.clear();
	before = Randomizer::Global;
	gun.GattlingRateUp(1);
	Check("up: the value before the step reaches the threshold: the next stage", gun.GattlingValue == 115
		&& gun.CurrentGattlingStage == 1 && Asked(gun, {0, 2}));
	Check("up: a firing sound of the new weapon starts", gun.IsGattlingSoundPlaying && Drew(before, 1));

	// A sound playing: no new one; `count` multiplies the step.
	gun.asked.clear();
	before = Randomizer::Global;
	gun.GattlingRateUp(3);
	Check("up: three steps, below 200 the stage stays", gun.GattlingValue == 145 && gun.CurrentGattlingStage == 1
		&& Asked(gun, {2}));
	Check("up: no new sound while one plays", gun.IsGattlingSoundPlaying && Drew(before, 0));

	// At the last stage's threshold (300) the value stops growing; the
	// stage still follows (200 reached), but no further than the last.
	gun.GattlingValue = 300;
	gun.asked.clear();
	gun.GattlingRateUp(1);
	Check("up: at the last threshold the value stays, the stage moves on", gun.GattlingValue == 300
		&& gun.CurrentGattlingStage == 2 && Asked(gun, {2, 4}));
	gun.asked.clear();
	gun.GattlingRateUp(1);
	Check("up: never past the last stage", gun.GattlingValue == 300 && gun.CurrentGattlingStage == 2
		&& Asked(gun, {4}));

	// Elite: the EliteStage thresholds (50 for stage 0).
	gun.Veterancy.SetElite(true);
	gun.CurrentGattlingStage = 0;
	gun.GattlingValue = 60;
	gun.asked.clear();
	gun.GattlingRateUp(1);
	Check("up: elite, EliteStage decides", gun.GattlingValue == 70 && gun.CurrentGattlingStage == 1);
	gun.Veterancy.SetElite(false);
}

void TestDown(Gun & gun)
{
	// Stage 1, above the threshold under it (100): the value drops by
	// RateDown times the count, the stage stays.
	gun.CurrentGattlingStage = 1;
	gun.GattlingValue = 115;
	gun.IsGattlingSoundPlaying = true;
	gun.IsUnusedGattlingSoundPlaying = true;
	gun.asked.clear();
	gun.GattlingRateDown(2);
	Check("down: the value drops, the stage stays at or above 100", gun.GattlingValue == 107
		&& gun.CurrentGattlingStage == 1 && Asked(gun, {2}));
	Check("down: the firing sound is no longer marked, the second one is", !gun.IsGattlingSoundPlaying
		&& gun.IsUnusedGattlingSoundPlaying);

	// Below 100: stage 0, the second sound stopped.
	gun.GattlingValue = 103;
	gun.asked.clear();
	gun.GattlingRateDown(2);
	Check("down: below the threshold under it, the stage drops", gun.GattlingValue == 95
		&& gun.CurrentGattlingStage == 0 && Asked(gun, {2, 0}) && !gun.IsUnusedGattlingSoundPlaying);

	// Below 0 the value is 0; at value and stage 0 the sounds stop and no
	// weapon is asked for.
	gun.GattlingValue = 3;
	gun.IsUnusedGattlingSoundPlaying = true;
	gun.asked.clear();
	gun.GattlingRateDown(1);
	Check("down: never below 0; at the bottom both sounds stop", gun.GattlingValue == 0
		&& gun.CurrentGattlingStage == 0 && gun.asked.empty() && !gun.IsUnusedGattlingSoundPlaying
		&& !gun.IsGattlingSoundPlaying);

	// Nothing taken (count 0): the value is 0 all the same.
	gun.CurrentGattlingStage = 1;
	gun.GattlingValue = 150;
	gun.asked.clear();
	gun.GattlingRateDown(0);
	Check("down: a count of 0 empties the value", gun.GattlingValue == 0 && gun.CurrentGattlingStage == 0
		&& Asked(gun, {2, 0}));

	// Elite: EliteStage[0] (50) is the threshold under stage 1.
	gun.Veterancy.SetElite(true);
	gun.CurrentGattlingStage = 1;
	gun.GattlingValue = 60;
	gun.GattlingRateDown(1);
	Check("down: elite, EliteStage decides", gun.GattlingValue == 56 && gun.CurrentGattlingStage == 1);
	gun.GattlingRateDown(2);
	Check("down: elite, below 50", gun.GattlingValue == 48 && gun.CurrentGattlingStage == 0);
	gun.Veterancy.SetElite(false);
}

} // namespace

int main()
{
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	static UnitTypeClass type;
	type.WeaponStages = 3;
	int const stages[6] = {100, 200, 300, 0, 0, 0};
	int const elite[6] = {50, 150, 250, 0, 0, 0};
	for (int i = 0; i < 6; ++i) {
		type.WeaponStage[i] = stages[i];
		type.EliteStage[i] = elite[i];
	}
	type.RateUp = 10;
	type.RateDown = 4;
	static WeaponTypeClass quiet, loud, last;
	static int sounds[2] = {7, 8};
	loud.Report.Items = sounds;
	loud.Report.Count = 2;
	last.Report.Items = sounds;
	last.Report.Count = 1;
	type.Weapon[0].WeaponType = &quiet;
	type.Weapon[2].WeaponType = &loud;
	type.Weapon[4].WeaponType = &last;
	VocClass::SetVoicesEnabled(false);

	static Gun gun;
	gun.TypePtr = &type;
	gun.Location = CoordStruct{1000, 2000, 0};

	TestUp(gun);
	TestDown(gun);

	loud.Report.Items = nullptr;
	loud.Report.Count = 0;
	last.Report.Items = nullptr;
	last.Report.Count = 0;
	W13a::UseLastingRules();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
