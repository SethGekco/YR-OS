// Library Delta 6 (Phobos 0.5): delta6fall.cpp, FallingDownDamage=, run
// through ObjectClass::Update's landing as w14a_objectupdate_test runs it:
// gamemd's damage (the health) without Delta 6 and for a type left alone;
// a share of the type's Strength, of the current health (negative), a
// whole number of points; FallingDownDamage.Water= on a water cell (and
// FallingDownDamage there when not given); FallingDownDamage.AllowEMP=no
// under EMP; a survivor no longer a bomb.
#include "w12n_common.h"

#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

// A vehicle that lands this frame and takes the damage it is given.
struct Faller : FakeUnit
{
	int Damage = -1;
	WarheadTypeClass * Warhead = nullptr;
	bool Ignore = false;

	Layer InWhichLayer() const override { return Layer::Ground; }
	bool Mark(MarkType) override { return true; }
	int GetHeight() const override { return Location.Z; }
	void SetHeight(int height) override { Location.Z = height; }
	void UpdatePosition(int) override {}
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass *, bool ignoreDefenses,
		bool, HouseClass *) override
	{
		Damage = *damage;
		Warhead = warhead;
		Ignore = ignoreDefenses;
		Health -= *damage;
		if (Health <= 0) {
			Health = 0;
			IsAlive = false;
		}
		return DamageState::Unaffected;
	}
};

// Lands `type`'s faller with `health` on cell (5, 5); the damage taken.
int Land(TechnoTypeClass * type, int health, bool emp = false, Faller * out = nullptr)
{
	Faller f;
	f.Type = static_cast<UnitTypeClass *>(type);
	f.InLimbo = false;
	f.IsOnMap = false;
	f.IsAlive = true;
	f.IsFallingDown = true;
	f.IsABomb = true;
	f.HasParachute = false;
	f.Parachute = nullptr;
	f.FallRate = -3;
	f.CustomSound = -1;
	f.Health = health;
	f.EMPLockRemaining = emp ? 50u : 0u;
	f.Location = Centre(5, 5, 1);
	f.ObjectClass::Update();
	if (out != nullptr) {
		out->Damage = f.Damage;
		out->Health = f.Health;
		out->IsAlive = f.IsAlive;
		out->IsABomb = f.IsABomb;
		out->Warhead = f.Warhead;
		out->Ignore = f.Ignore;
	}
	return f.Damage;
}

void Read(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestFall()
{
	static WarheadTypeClass c4;
	world->Rules.C4Warhead = &c4;
	UnitTypeClass & plain = *new UnitTypeClass("D6FPLAIN"); // kept
	plain.Strength = 400;
	UnitTypeClass & tough = *new UnitTypeClass("D6FTOUGH"); // kept
	tough.Strength = 400;
	UnitTypeClass & points = *new UnitTypeClass("D6FPOINT"); // kept
	points.Strength = 400;
	UnitTypeClass & left = *new UnitTypeClass("D6FLEFT"); // kept
	left.Strength = 400;
	UnitTypeClass & swimmer = *new UnitTypeClass("D6FSWIM"); // kept
	swimmer.Strength = 400;
	UnitTypeClass & stunned = *new UnitTypeClass("D6FSTUN"); // kept
	stunned.Strength = 400;
	for (UnitTypeClass * type : {&plain, &tough, &points, &left, &swimmer, &stunned}) {
		type->AmbientSound = -1;
	}
	auto const types = {static_cast<TechnoTypeClass *>(&plain), static_cast<TechnoTypeClass *>(&tough),
		static_cast<TechnoTypeClass *>(&points), static_cast<TechnoTypeClass *>(&left),
		static_cast<TechnoTypeClass *>(&swimmer), static_cast<TechnoTypeClass *>(&stunned)};
	CCINIClass ini;
	ini.WriteString("D6FTOUGH", "FallingDownDamage", "25%");
	ini.WriteString("D6FPOINT", "FallingDownDamage", "30");
	ini.WriteString("D6FLEFT", "FallingDownDamage", "-50%");
	ini.WriteString("D6FSWIM", "FallingDownDamage", "0.5");
	ini.WriteString("D6FSWIM", "FallingDownDamage.Water", "0.1");
	ini.WriteString("D6FSTUN", "FallingDownDamage", "10");
	ini.WriteString("D6FSTUN", "FallingDownDamage.AllowEMP", "no");

	Read(Library::Id::Delta5, ini, types);
	Check("Delta5: the health", Land(&tough, 300) == 300);

	Read(Library::Id::Delta6, ini, types);
	Faller seen;
	Check("left alone: 1.0 of Strength, the warhead and defenses gamemd's",
		Land(&plain, 300, false, &seen) == 400 && seen.Warhead == &c4 && seen.Ignore && !seen.IsAlive);
	Check("25%: a quarter of Strength, survived and no longer a bomb",
		Land(&tough, 300, false, &seen) == 100 && seen.Health == 200 && seen.IsAlive && !seen.IsABomb);
	Check("30: thirty points", Land(&points, 300) == 30);
	Check("-50%: half of the health left", Land(&left, 300) == 150 && Land(&left, 81) == 40);
	Check("0.5 on land: half of Strength", Land(&swimmer, 300) == 200);
	Check("under EMP, allowed: its own", Land(&tough, 300, true) == 100);
	Check("under EMP, not allowed: the health", Land(&stunned, 300, true) == 300);
	Check("not under EMP: its own", Land(&stunned, 300) == 10);
	Check("killed: still a bomb", (Land(&plain, 300, false, &seen), seen.IsABomb && !seen.IsAlive));

	world->At(5, 5).Land = LandType::Water;
	Check("water: FallingDownDamage.Water", Land(&swimmer, 300) == 40);
	Check("water, not given: FallingDownDamage", Land(&tough, 300) == 100 && Land(&points, 300) == 30);
	world->At(5, 5).Land = LandType::Clear;

	// [CombatDamage]'s for the types left alone, and its AllowEMP.
	ini.WriteString("CombatDamage", "FallingDownDamage", "60");
	ini.WriteString("CombatDamage", "FallingDownDamage.AllowEMP", "no");
	Read(Library::Id::Delta6, ini, types);
	Check("[CombatDamage] 60: a type left alone", Land(&plain, 300) == 60);
	Check("[CombatDamage] AllowEMP=no: under EMP the health", Land(&plain, 300, true) == 300 && Land(&tough, 300, true) == 300);
	Check("... a type's own over it", Land(&tough, 300) == 100);

	Library::Clear();
	Check("not chosen: the health", Land(&tough, 300) == 300);
	world->Rules.C4Warhead = nullptr;
}

} // namespace

int main()
{
	static World w;
	world = &w;
	TestFall();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
