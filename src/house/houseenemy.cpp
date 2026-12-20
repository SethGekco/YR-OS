#include "house/houseclass.h"

#include "game/globals.h"
#include "library/beta4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

// gamemd 0x509BD0 HouseClass::FireAtEnemy(SuperClass *) (?)
void HouseClass::FireAtEnemy(SuperClass * super)
{
	if (EnemyHouseIndex == -1) { // +0x5600
		return;
	}
	int const index = Supers.FindItemIndex(super); // +0x254, slot 4
	if constexpr (Fixes::Enabled) {
		// FIX HouseFireAtEnemyNotOwned: the executable fires index -1 for a
		// weapon not in Supers (Fire_SW reads before the list); this fires
		// nothing.
		if (index == -1) {
			return;
		}
	}
	// The zero cell at 0xA8EF98.
	Fire_SW(index, CellStruct{0, 0}); // 0x4FAE50, its answer unused
}

namespace {

// The enemy's worth of one kind plus 3000 and the random amount the
// prediction allows it.
int Predicted(int worth, int fudge)
{
	int const base = worth + 3000;
	// fild fudge, fmul DWORD 0.01f (0x7EAAE0), fimul base, _ftol: each
	// product chopped (the game's 53-bit, toward-zero rounding).
	double const spread = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(fudge), static_cast<double>(0.01f)),
		static_cast<double>(base));
	int const r = FPU::Ftol(spread); // 0x7C5F00
	return base + ScenarioClass::Instance->Random.RandomRanged(-r, r); // 0xA8B230 +0x218, 0x65C7E0
}

float Share(int part, int total)
{
	return FPU::Chop_To_Float(FPU::Chop_Divide(static_cast<double>(part), static_cast<double>(total)));
}

} // namespace

// gamemd 0x508150 HouseClass::UpdateEnemyPrediction() (?)
void HouseClass::UpdateEnemyPrediction()
{
	if (EnemyHouseIndex != -1) { // +0x5600
		HouseClass const * const enemy = ArrayItems[EnemyHouseIndex]; // 0xA8022C, unchecked
		// The rules' fudge for this house's difficulty, read anew for each
		// kind (the original reloads it; nothing changes it meanwhile).
		auto fudge = [this] {
			return RulesClass::Instance->AIForcePredictionFudge.Items[AIDifficulty]; // 0x8871E0 +0x9AC, +0x184
		};
		int const aircraft = Predicted(enemy->TotalOwnedAircraftCost, fudge()); // +0x160B0
		int const vehicles = Predicted(enemy->TotalOwnedVehicleCost, fudge());  // +0x160AC
		int const infantry = Predicted(enemy->TotalOwnedInfantryCost, fudge()); // +0x160A8
		int const total = aircraft + vehicles + infantry;
		if (total > 0) {
			PredictionEnemyArmor = Share(vehicles, total);    // +0x1609C
			PredictionEnemyAir = Share(aircraft, total);      // +0x160A0
			PredictionEnemyInfantry = Share(infantry, total); // +0x160A4
			return;
		}
	}
	// 0x3EA8F5C3.
	PredictionEnemyInfantry = 0.33f;
	PredictionEnemyAir = 0.33f;
	PredictionEnemyArmor = 0.33f;
}

// gamemd 0x505180 HouseClass::PlanBaseOnDeploy() (?)
void HouseClass::PlanBaseOnDeploy()
{
	bool const campaign = SessionClass::Instance.GameMode == 0; // 0xA8B238
	bool human = IsHumanPlayer; // +0x1EC
	if (campaign) {
		human = IsHumanPlayer || IsInPlayerControl; // +0x1ED
	}
	if (!human && !campaign) {
		AllyAIHouses(); // 0x501640
	}
	// LIBRARY Beta4 fix 60 (NPatch Extended): none for a passive house.
	if (Base.BaseNodes.Count == 0 && !(Library::Points && Library::Beta4::No_Base_Plan(this))) { // +0x5714
		int const saved = Unsorted::ScenarioInit; // 0xA8E7AC
		Unsorted::ScenarioInit = 0;
		GenerateBaseNodes(); // 0x5054B0
		Unsorted::ScenarioInit = saved;
	}
}
