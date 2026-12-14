// Library Gamma 6 (Ares 0.8): [InfantryType] Doggie=, Tiberian Fiends
// (Gamma6::Is_Doggie in gamma6.h). gamemd reads the key (+0xEC7) and
// does nothing with it.

#include "library/gamma6.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"

namespace Library {
namespace Gamma6 {

namespace {

unsigned short const SouthEast = 0x6000; // the facing a fiend sits down in

bool On_Ore(InfantryClass const * soldier)
{
	if (soldier->OnBridge) {
		return false;
	}
	CellStruct where;
	return MapClass::Instance.GetCellAt(*soldier->GetMapCoords(&where))->Land == LandType::Tiberium;
}

bool Guarding(Mission mission)
{
	return mission == Mission::Guard || mission == Mission::Area_Guard;
}

} // namespace

bool Is_Doggie(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr && techno->WhatAmI() == AbstractType::Infantry
		&& static_cast<InfantryClass const *>(techno)->Type->Doggie;
}

bool Doggie_Hurt(TechnoClass const * techno)
{
	return Is_Doggie(techno) && techno->IsRedHP();
}

bool Doggie_Retaliates(TechnoClass const * techno, bool retaliate)
{
	return retaliate || Is_Doggie(techno);
}

bool Doggie_Return_Fire(TechnoClass const * techno, bool returnFire)
{
	return returnFire || Is_Doggie(techno);
}

int Doggie_Update(InfantryClass * soldier)
{
	if (!Is_Doggie(soldier) || soldier->InLimbo || soldier->IsFallingDown || soldier->IsInDeploySequence()) {
		return 0;
	}
	Mission const mission = soldier->GetCurrentMission();
	bool const ore = On_Ore(soldier);
	if (soldier->IsRedHP()) {
		if (mission == Mission::Attack || mission == Mission::Hunt) {
			// Badly hurt: the attack is given up.
			soldier->SetTarget(nullptr);
			soldier->QueueMission(Mission::Guard, false);
			return 1;
		}
		if (!ore && soldier->Destination == nullptr && Guarding(mission)
			&& (Unsorted::CurrentFrame + soldier->UniqueID) % DoggieScanFrames == 0) {
			// It runs for the nearest ore, as a harvester looks for it.
			soldier->MoveToTiberium(RulesClass::Instance->TiberiumShortScan / 256, false);
			if (soldier->Destination != nullptr) {
				if (soldier->Crawling) {
					soldier->PlayAnim(Sequence::Up, false, false);
				}
				soldier->QueueMission(Mission::Move, false);
				return 2;
			}
		}
	}
	if (ore && Guarding(mission) && soldier->Destination == nullptr && soldier->Target == nullptr && !soldier->Crawling
		&& soldier->PanicDurationLeft == 0 && soldier->Type->Crawls && !soldier->PrimaryFacing.IsRotating()) {
		// Guarding on ore: it sits down, facing south-east.
		soldier->PrimaryFacing.SetDesired(DirStruct{SouthEast, 0});
		soldier->PlayAnim(Sequence::Down, false, false);
		return 3;
	}
	return 0;
}

} // namespace Gamma6
} // namespace Library
