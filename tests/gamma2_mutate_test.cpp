// Library Gamma 2 (Ares 0.2): Type=GeneticConverter (Mutate.Explosion=,
// .IgnoreCyborg=, .IgnoreNotHuman=, .KillNatural=, SW.Damage=,
// SW.Warhead=, SW.Range=, SW.AffectsHouse=, SW.AffectsTarget=).

#include "w12n_common.h"
#include "fakes.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

struct Hit
{
	ObjectClass const * Who;
	int Damage;
	WarheadTypeClass const * Warhead;
	bool Ignored;
};
std::vector<Hit> hits;

struct Victim : FakeTechno
{
	Victim() : FakeTechno(AbstractType::Infantry) {}
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass *, bool ignoreDefenses, bool,
		HouseClass *) override
	{
		hits.push_back(Hit{this, *damage, warhead, ignoreDefenses});
		return DamageState::Unchanged;
	}
};

Hit const * Hit_On(ObjectClass const * who)
{
	for (Hit const & hit : hits) {
		if (hit.Who == who) {
			return &hit;
		}
	}
	return nullptr;
}

void TestMutate(World & world)
{
	RulesClass & rules = *RulesClass::Instance;
	WarheadTypeClass * const savedMutate = rules.MutateWarhead;
	WarheadTypeClass * const savedC4 = rules.C4Warhead;
	bool const savedExplosion = rules.MutateExplosion;
	WarheadTypeClass * const mutate = WarheadTypeClass::FindOrAllocate("G2MUTATEWH");
	WarheadTypeClass * const c4 = WarheadTypeClass::FindOrAllocate("G2C4WH");
	rules.MutateWarhead = mutate;
	rules.C4Warhead = c4;
	rules.MutateExplosion = false;
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("G2MUTATOR"); // kept, as the other tests' types
	SuperWeaponTypeClass & picky = *new SuperWeaponTypeClass("G2PICKYMUTATOR");
	SuperWeaponTypeClass & blast = *new SuperWeaponTypeClass("G2BLASTMUTATOR");
	for (SuperWeaponTypeClass * type : {&plain, &picky, &blast}) {
		type->Type = 9;
	}
	CCINIClass ini;
	ini.WriteString("G2PICKYMUTATOR", "SW.Range", "2");
	ini.WriteString("G2PICKYMUTATOR", "SW.AffectsHouse", "enemies");
	ini.WriteString("G2PICKYMUTATOR", "SW.AffectsTarget", "land,infantry");
	ini.WriteString("G2PICKYMUTATOR", "SW.Warhead", "G2OWNWH");
	ini.WriteString("G2PICKYMUTATOR", "Mutate.IgnoreCyborg", "yes");
	ini.WriteString("G2PICKYMUTATOR", "Mutate.KillNatural", "no");
	ini.WriteString("G2BLASTMUTATOR", "Mutate.Explosion", "yes");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&plain, &picky, &blast}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	InfantryTypeClass & human = *new InfantryTypeClass("G2HUMAN"); // kept
	InfantryTypeClass & cyborg = *new InfantryTypeClass("G2CYBORG");
	InfantryTypeClass & natural = *new InfantryTypeClass("G2NATURAL");
	human.Strength = 125;
	cyborg.Strength = 200;
	cyborg.Cyborg = true;
	natural.Strength = 90;
	natural.Natural = true;
	HouseClass & firer = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;
	firer.ArrayIndex = 12;
	foe.ArrayIndex = 13;
	Victim own;     // (5, 5), human
	Victim borg;    // (6, 5), cyborg, an enemy
	Victim beast;   // (4, 5), natural, an enemy
	Victim far;     // (7, 5), human, an enemy
	Victim wet;     // (5, 7), human, an enemy, on water
	own.TypePtr = &human;
	borg.TypePtr = &cyborg;
	beast.TypePtr = &natural;
	far.TypePtr = &human;
	wet.TypePtr = &human;
	own.Owner = &firer;
	for (Victim * victim : {&borg, &beast, &far, &wet}) {
		victim->Owner = &foe;
	}
	Place(own, Centre(5, 5));
	Place(borg, Centre(6, 5));
	Place(beast, Centre(4, 5));
	Place(far, Centre(7, 5));
	Place(wet, Centre(5, 7));
	world.At(5, 5).FirstObject = &own;
	world.At(6, 5).FirstObject = &borg;
	world.At(4, 5).FirstObject = &beast;
	world.At(7, 5).FirstObject = &far;
	world.At(5, 7).FirstObject = &wet;
	world.At(5, 7).Land = LandType::Water;
	SuperClass super{};
	super.Owner = &firer;
	CellStruct const cell{5, 5};
	CoordStruct const centre = Centre(5, 5);

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	super.Type = &plain;
	Check("gamma1: gamemd's mutator", !Library::Gamma2::Mutate(&super, cell, centre) && hits.empty());

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	Check("the mutator: answered", Library::Gamma2::Mutate(&super, cell, centre));
	Hit const * const ownHit = Hit_On(&own);
	Hit const * const borgHit = Hit_On(&borg);
	Hit const * const beastHit = Hit_On(&beast);
	Check("no keys: the nine cells, full strength, MutateWarhead, defences ignored", ownHit != nullptr
		&& ownHit->Damage == 125 && ownHit->Warhead == mutate && ownHit->Ignored && borgHit != nullptr
		&& borgHit->Damage == 200 && Hit_On(&far) == nullptr && Hit_On(&wet) == nullptr);
	Check("Mutate.KillNatural= yes: killed by C4Warhead", beastHit != nullptr && beastHit->Warhead == c4
		&& beastHit->Damage == 90);

	hits.clear();
	super.Type = &picky;
	Library::Gamma2::Mutate(&super, cell, centre);
	Hit const * const farHit = Hit_On(&far);
	Hit const * const beastHit2 = Hit_On(&beast);
	Check("SW.Range=2, enemies, land: the far one, not the own, not the wet", farHit != nullptr
		&& farHit->Warhead == WarheadTypeClass::FindOrAllocate("G2OWNWH") && Hit_On(&own) == nullptr
		&& Hit_On(&wet) == nullptr);
	Check("Mutate.IgnoreCyborg=yes, .KillNatural=no", Hit_On(&borg) == nullptr && beastHit2 != nullptr
		&& beastHit2->Warhead == WarheadTypeClass::FindOrAllocate("G2OWNWH"));

	hits.clear();
	super.Type = &blast;
	bool const answered = Library::Gamma2::Mutate(&super, cell, centre);
	bool mutated = false;
	for (Hit const & hit : hits) {
		mutated = mutated || hit.Warhead == mutate;
	}
	Check("Mutate.Explosion=yes: answered, no mutation", answered && !mutated);

	Library::Clear();
	hits.clear();
	for (int x : {4, 5, 6, 7}) {
		world.At(x, 5).FirstObject = nullptr;
	}
	world.At(5, 7).FirstObject = nullptr;
	world.At(5, 7).Land = LandType::Clear;
	rules.MutateWarhead = savedMutate;
	rules.C4Warhead = savedC4;
	rules.MutateExplosion = savedExplosion;
}

} // namespace

int main()
{
	static World world;
	TestMutate(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
