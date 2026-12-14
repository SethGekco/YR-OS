// Library Gamma 6 (Ares 0.8): [InfantryType] Doggie=, Tiberian Fiends:
// a fiend guarding on ore sits down facing south-east (Crawls=yes), one
// badly hurt (red health) gives up an attack and, guarding off ore, runs
// for ore within [General] TiberiumShortScan, and one always shoots back
// (Doggie_Retaliates, Doggie_Return_Fire). Before Gamma 6 the key means
// nothing. The hooks (InfantryClass::Update,
// TechnoClass::CanRetaliateToAttacker) are checked by the code review.

#include "w12n_common.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"

#include <cstdio>

using namespace W12n;

int main()
{
	World * const world = new World; // never freed, as the other tests on this world
	world->Reset();
	SessionClass::Instance.GameMode = 0;
	Unsorted::CurrentFrame = 0;

	HouseTypeClass * const country = new HouseTypeClass; // never deleted
	static HouseClass house;
	house.Type = country;
	house.ArrayIndex = 0;
	house.IsHumanPlayer = false;

	static SequenceStruct art;
	InfantryTypeClass * const fiendType = new InfantryTypeClass; // never deleted
	fiendType->Sequence = &art;
	fiendType->Strength = 100;
	fiendType->Doggie = true;
	fiendType->Crawls = true;
	fiendType->NotHuman = true;
	FakeInfantry * const fiend = new FakeInfantry; // never deleted
	fiend->Type = fiendType;
	fiend->Owner = &house;
	fiend->Health = 100;
	Place(*fiend, Centre(5, 5));
	fiend->CurrentMission = Mission::Guard;
	world->At(5, 5).Land = LandType::Tiberium;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Check("gamma5: not a fiend", !Library::Gamma6::Is_Doggie(fiend));
	CheckIs("gamma5: nothing done", Library::Gamma6::Doggie_Update(fiend), 0);
	Check("gamma5: retaliation as the mission says", !Library::Gamma6::Doggie_Retaliates(fiend, false));

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: a fiend", Library::Gamma6::Is_Doggie(fiend));
	Check("gamma6: easily aggravated", Library::Gamma6::Doggie_Retaliates(fiend, false)
		&& Library::Gamma6::Doggie_Return_Fire(fiend, false));
	CheckIs("gamma6: guarding on ore it sits down", Library::Gamma6::Doggie_Update(fiend), 3);
	DirStruct desired;
	Check("gamma6: Down asked, facing south-east", fiend->LastAnimPlayed == Sequence::Down && !fiend->LastAnimForced
		&& fiend->PrimaryFacing.GetDesired(&desired)->Raw == 0x6000);
	fiend->Crawling = true; // what Down does (the fake only records it)
	CheckIs("gamma6: once", Library::Gamma6::Doggie_Update(fiend), 0);
	fiend->Crawling = false;
	fiendType->Crawls = false;
	CheckIs("gamma6: Crawls=no: it stays up", Library::Gamma6::Doggie_Update(fiend), 0);
	fiendType->Crawls = true;

	Check("gamma6: not hurt", !Library::Gamma6::Doggie_Hurt(fiend));
	fiend->Health = 10;
	Check("gamma6: red health is badly hurt", Library::Gamma6::Doggie_Hurt(fiend));
	fiend->CurrentMission = Mission::Attack;
	fiend->Target = fiend;
	fiend->LastTargetSet = fiend;
	CheckIs("gamma6: badly hurt, the attack is given up", Library::Gamma6::Doggie_Update(fiend), 1);
	Check("gamma6: no target", fiend->LastTargetSet == nullptr);

	FakeInfantry * const man = new FakeInfantry; // never deleted
	InfantryTypeClass * const manType = new InfantryTypeClass; // never deleted
	manType->Strength = 100;
	man->Type = manType;
	man->Owner = &house;
	man->Health = 10;
	Check("gamma6: another soldier is no fiend", !Library::Gamma6::Is_Doggie(man) && !Library::Gamma6::Doggie_Hurt(man)
		&& !Library::Gamma6::Doggie_Retaliates(man, false));

	Library::Clear();
	Check("cleared: none", !Library::Gamma6::Is_Doggie(fiend));
	world->At(5, 5).Land = LandType::Clear;
	world->Reset();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
