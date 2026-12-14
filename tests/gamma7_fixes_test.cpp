// Library Gamma 7 (Ares 0.9, 0.A): occupants train only when Trainable=;
// a hijacker comes out of a destroyed vehicle with up to half its health
// and its rank. The hooks (TechnoClass's kill score for an occupant,
// Gamma2::Hijacked, UnitClass::ReceiveDamage's survivor) are checked by
// the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "infantrytype/infantrytypeclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	InfantryTypeClass & gi = *new InfantryTypeClass("G7FXGI");       // kept
	InfantryTypeClass & thief = *new InfantryTypeClass("G7FXTHIEF"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("G7FXTANK");           // kept
	gi.Trainable = false;
	thief.Strength = 100;
	FakeInfantry occupant;
	occupant.Type = &gi;
	FakeInfantry boris;
	boris.Type = &thief;
	boris.Health = 80;
	boris.Veterancy.SetElite(true);
	FakeUnit car;
	car.Type = &tank;
	car.UniqueID = 4242;
	car.HijackerInfantryType = thief.GetArrayIndex();

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: any occupant trains", Library::Gamma7::Occupant_Trains(&occupant));
	Library::Gamma7::Note_Hijacker(&boris, &car);
	FakeInfantry out;
	out.Type = &thief;
	out.Health = 33;
	Library::Gamma7::Hijacker_Returns(&car, &out);
	CheckIs("gamma6: gamemd's health", out.Health, 33);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: Trainable=no: none", !Library::Gamma7::Occupant_Trains(&occupant));
	gi.Trainable = true;
	Check("gamma7: Trainable=yes", Library::Gamma7::Occupant_Trains(&occupant));
	Library::Gamma7::Note_Hijacker(&boris, &car);
	FakeInfantry back;
	back.Type = &thief;
	back.Health = 33;
	Library::Gamma7::Hijacker_Returns(&car, &back);
	Check("gamma7: up to half its health", back.Health >= 1 && back.Health <= 40);
	Check("gamma7: its rank", back.Veterancy.IsElite());
	FakeInfantry again;
	again.Type = &thief;
	again.Health = 33;
	Library::Gamma7::Hijacker_Returns(&car, &again);
	CheckIs("gamma7: once", again.Health, 33);
	Library::Gamma7::Note_Hijacker(&boris, &car);
	FakeInfantry crew;
	crew.Type = &gi;
	crew.Health = 20;
	Library::Gamma7::Hijacker_Returns(&car, &crew);
	CheckIs("gamma7: not for the crew", crew.Health, 20);

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
