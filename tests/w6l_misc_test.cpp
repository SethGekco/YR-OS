// VERIFIES 0x69E500 (SHPStruct::~SHPStruct), VERIFIES 0x4664C0
// (BulletClass::Construct), VERIFIES 0x41EAF0 (AITriggerTypeClass::
// EnemyHouseOwns), VERIFIES 0x41EE90 (OwnerHouseOwns) and VERIFIES 0x41F2E0
// (LoadFromINIList) and VERIFIES 0x41DA20 (AirstrikeClass::ResetTarget),
// VERIFIES 0x46C820 (BulletTypeClass::PointerExpired), VERIFIES 0x46C4F0
// (BulletTypeClass::vt_entry_6C) and VERIFIES 0x46C880 (CreateObject).
// Expected states worked out by hand from the pseudocode and, for the
// three bullet type slots, the disassembly.
#include "fakes.h"

#include "airstrike/airstrikeclass.h"
#include "game/globals.h"

#include "aitrigger/aitriggertypeclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class Bullet : public FakeBullet
{
public:
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

SHPReference * Reference(char const * name)
{
	SHPReference * const reference = new SHPReference{};
	reference->Type = -1;
	reference->Filename = static_cast<char *>(std::malloc(std::strlen(name) + 1));
	std::strcpy(reference->Filename, name);
	return reference;
}

void Set_Count(CounterClass & counter, int index, int count)
{
	counter.GetItemCount(index);
	counter.Items[index] = count;
}

AITriggerTypeClass * Find(char const * id)
{
	for (int i = 0; i < AITriggerTypeClass::Array.Count; ++i) {
		if (std::strcmp(AITriggerTypeClass::Array.Items[i]->ID, id) == 0) {
			return AITriggerTypeClass::Array.Items[i];
		}
	}
	return nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	// SHPStruct::~SHPStruct: a plain shape does nothing; a reference (Type
	// -1) frees its loaded shape and its name and leaves the list.
	{
		SHPStruct * const plain = new SHPStruct{0, 30, 40, 1};
		SHPReference::First = nullptr;
		delete plain;
		Check("shape: a plain one leaves the list alone", SHPReference::First == nullptr);

		SHPReference * const a = Reference("a.shp");
		SHPReference * const b = Reference("b.shp");
		SHPReference * const c = Reference("c.shp");
		// The list, newest first: a, b, c.
		SHPReference::First = a;
		a->Next = b;
		b->Prev = a;
		b->Next = c;
		c->Prev = b;
		b->Data = new SHPStruct{0, 1, 1, 1};
		b->Loaded = true;

		delete b;
		Check("shape: the middle one is unlinked", SHPReference::First == a && a->Next == c && c->Prev == a);
		// Not loaded: Data is not looked at.
		SHPStruct stray{0, 2, 2, 2};
		a->Data = &stray;
		delete a;
		Check("shape: the head hands the list to the next", SHPReference::First == c && c->Prev == nullptr);
		std::free(c->Filename);
		c->Filename = nullptr;  // no name: nothing to free
		delete c;
		Check("shape: the last one empties the list", SHPReference::First == nullptr);
	}

	// BulletClass::Construct
	{
		HouseClass house;
		house.ColorSchemeIndex = 7;
		FakeTechno shooter;
		shooter.Owner = &house;
		FakeObject target;
		WarheadTypeClass * const warhead = reinterpret_cast<WarheadTypeClass *>(0x1000);

		BulletTypeClass type;
		type.AnimRate = 3;
		Bullet bullet;
		bullet.AnimFrame = 9;
		bullet.NextAnim = reinterpret_cast<AnimClass *>(0x2000);
		bullet.SpawnNextAnim = true;
		bullet.Construct(&type, &target, &shooter, 120, warhead, 55, true);
		Check("bullet: what it was given", bullet.Type == &type && bullet.Target == &target && bullet.Owner == &shooter
			&& bullet.Health == 120 && bullet.WH == warhead && bullet.Speed == 55 && bullet.Bright);
		Check("bullet: the animation starts over at the type's rate", bullet.AnimFrame == 0 && bullet.AnimRateCounter == 3);
		Check("bullet: no firer's palette, no color", bullet.InheritedColor == -1);
		Check("bullet: the rest", bullet.DamageMultiplier == 0x100 && bullet.NextAnim == nullptr && !bullet.SpawnNextAnim);

		type.FirersPalette = true;
		bullet.Construct(&type, nullptr, &shooter, 1, nullptr, 0, false);
		Check("bullet: the firer's color scheme", bullet.InheritedColor == 7 && bullet.Target == nullptr && !bullet.Bright);
		bullet.Construct(&type, nullptr, nullptr, 1, nullptr, 0, false);
		Check("bullet: nobody fired it", bullet.InheritedColor == -1 && bullet.Owner == nullptr);
	}

	// EnemyHouseOwns / OwnerHouseOwns
	{
		HouseClass owner;
		HouseClass enemy;
		BuildingTypeClass buildingType;
		buildingType.ArrayIndex = 3;
		UnitTypeClass unitType;
		unitType.ArrayIndex = 3;
		InfantryTypeClass infantryType;
		infantryType.ArrayIndex = 3;
		AircraftTypeClass aircraftType;
		aircraftType.ArrayIndex = 3;
		Set_Count(owner.ActiveBuildingTypes, 3, 10);
		Set_Count(owner.ActiveUnitTypes, 3, 11);
		Set_Count(owner.ActiveInfantryTypes, 3, 12);
		Set_Count(owner.ActiveAircraftTypes, 3, 13);
		Set_Count(enemy.ActiveBuildingTypes, 3, 20);
		Set_Count(enemy.ActiveUnitTypes, 3, 21);
		Set_Count(enemy.ActiveInfantryTypes, 3, 22);
		Set_Count(enemy.ActiveAircraftTypes, 3, 23);

		AITriggerTypeClass trigger;
		trigger.Conditions[1] = 2;  // ==
		trigger.ConditionObject = &buildingType;
		trigger.Conditions[0] = 20;
		Check("owns: the enemy's buildings", trigger.EnemyHouseOwns(&owner, &enemy) && !trigger.OwnerHouseOwns(&owner, &enemy));
		trigger.Conditions[0] = 10;
		Check("owns: the owner's buildings", !trigger.EnemyHouseOwns(&owner, &enemy) && trigger.OwnerHouseOwns(&owner, &enemy));
		trigger.ConditionObject = &unitType;
		trigger.Conditions[0] = 21;
		Check("owns: the enemy's vehicles", trigger.EnemyHouseOwns(&owner, &enemy));
		trigger.Conditions[0] = 11;
		Check("owns: the owner's vehicles", trigger.OwnerHouseOwns(&owner, &enemy));
		trigger.ConditionObject = &infantryType;
		trigger.Conditions[0] = 22;
		Check("owns: the enemy's infantry", trigger.EnemyHouseOwns(&owner, &enemy));
		trigger.Conditions[0] = 12;
		Check("owns: the owner's infantry", trigger.OwnerHouseOwns(&owner, &enemy));
		trigger.ConditionObject = &aircraftType;
		trigger.Conditions[0] = 23;
		Check("owns: the enemy's aircraft", trigger.EnemyHouseOwns(&owner, &enemy));
		trigger.Conditions[0] = 13;
		Check("owns: the owner's aircraft", trigger.OwnerHouseOwns(&owner, &enemy));

		Check("owns: no house, no", !trigger.EnemyHouseOwns(&owner, nullptr) && !trigger.OwnerHouseOwns(nullptr, &enemy));
		Check("owns: the other house may be missing", trigger.EnemyHouseOwns(nullptr, &enemy) == false
			&& trigger.OwnerHouseOwns(&owner, nullptr));

		// The six operators against the owner's 13 aircraft.
		struct Row { int op; bool below; bool same; bool above; };
		// below: operand 14 (count < operand), same: 13, above: 12.
		Row const rows[] = {
			{0, true, false, false},
			{1, true, true, false},
			{2, false, true, false},
			{3, false, true, true},
			{4, false, false, true},
			{5, true, false, true},
			{6, false, false, false},
			{-1, false, false, false},
		};
		bool operators = true;
		for (Row const & row : rows) {
			trigger.Conditions[1] = row.op;
			trigger.Conditions[0] = 14;
			operators = operators && trigger.OwnerHouseOwns(&owner, &enemy) == row.below;
			trigger.Conditions[0] = 13;
			operators = operators && trigger.OwnerHouseOwns(&owner, &enemy) == row.same;
			trigger.Conditions[0] = 12;
			operators = operators && trigger.OwnerHouseOwns(&owner, &enemy) == row.above;
		}
		Check("owns: the six operators, and none past them", operators);

		// No object: a count of 0.
		trigger.ConditionObject = nullptr;
		trigger.Conditions[1] = 2;
		trigger.Conditions[0] = 0;
		Check("owns: nothing to count is 0", trigger.EnemyHouseOwns(&owner, &enemy) && trigger.OwnerHouseOwns(&owner, &enemy));
	}

	// LoadFromINIList
	{
		INIClass global;
		global.WriteString("AITriggerTypes", "T1", "first");
		global.WriteString("AITriggerTypes", "T2", "second");
		global.WriteString("T1", "Name", "The first");
		AITriggerTypeClass::LoadFromINIList(&global, 1);
		AITriggerTypeClass * const first = Find("T1");
		AITriggerTypeClass * const second = Find("T2");
		Check("list: both made", AITriggerTypeClass::Array.Count == 2 && first != nullptr && second != nullptr);
		Check("list: global and enabled", first != nullptr && second != nullptr && first->IsGlobal == 1 && first->IsEnabled
			&& second->IsGlobal == 1 && second->IsEnabled);
		// Slot 25 is AITriggerTypeClass::LoadFromINI since wave 12t: the
		// line's first field is the name; the line ends there, so the
		// read stops (false) with only the name taken.
		Check("list: each loaded itself", first != nullptr && std::strcmp(first->Name, "first") == 0
			&& second != nullptr && std::strcmp(second->Name, "second") == 0);

		INIClass local;
		local.WriteString("AITriggerTypes", "t1", "again");  // found whatever the case
		local.WriteString("AITriggerTypes", "<none>", "x");
		local.WriteString("AITriggerTypes", "NONE", "x");
		local.WriteString("AITriggerTypes", "T3", "third");
		local.WriteString("AITriggerTypes", "T4", "fourth");
		local.WriteString("AITriggerTypesEnable", "T1", "no");
		local.WriteString("AITriggerTypesEnable", "t3", "yes");
		local.WriteString("AITriggerTypesEnable", "T9", "yes");  // names nothing
		SessionClass::Instance.GameMode = 0;
		AITriggerTypeClass::LoadFromINIList(&local, 0);
		AITriggerTypeClass * const third = Find("T3");
		AITriggerTypeClass * const fourth = Find("T4");
		Check("list: two more, none for <none> and none", AITriggerTypeClass::Array.Count == 4 && third != nullptr && fourth != nullptr);
		Check("list: the one listed again turned local", first != nullptr && first->IsGlobal == 0 && second != nullptr && second->IsGlobal == 1);
		Check("list: a campaign obeys the enable list", first != nullptr && !first->IsEnabled && third != nullptr && third->IsEnabled);
		Check("list: a local trigger not listed stays off", fourth != nullptr && !fourth->IsEnabled && fourth->IsGlobal == 0);

		SessionClass::Instance.GameMode = 3;
		AITriggerTypeClass::LoadFromINIList(&local, 0);
		Check("list: outside a campaign every listed one goes on", first != nullptr && first->IsEnabled && third != nullptr && third->IsEnabled
			&& fourth != nullptr && !fourth->IsEnabled && AITriggerTypeClass::Array.Count == 4);
		SessionClass::Instance.GameMode = 0;
	}

	// AirstrikeClass::ResetTarget
	{
		InfantryTypeClass callerType;
		FakeTechno caller(AbstractType::Infantry);
		caller.TypePtr = &callerType;
		AirstrikeClass strike(&caller);
		AirstrikeClass rival(&caller);

		FakeFoot a(AbstractType::Aircraft);
		FakeFoot b(AbstractType::Aircraft);
		FakeFoot c(AbstractType::Aircraft);
		a.NextTeamMember = &b;
		b.NextTeamMember = &c;
		a.Ammo = b.Ammo = c.Ammo = 2;
		strike.FirstObject = &a;
		strike.EliteAirstrikeTeamTypeIndex = 2;

		FakeBuilding old;
		FakeBuilding fresh;
		old.Airstrike = &rival;  // somebody else's marker goes too
		old.AirstrikeTimer.TimeLeft = 50;
		fresh.AirstrikeTintStage = 9;
		strike.Target = &old;
		Unsorted::CurrentFrame = 700;

		strike.ResetTarget(&fresh);
		Check("aim: the old building loses the marker and its timer", old.Airstrike == nullptr && old.AirstrikeTimer.TimeLeft == 0
			&& old.AirstrikeTimer.StartTime == 700 && old.Marks == 1 && old.LastMark == MarkType::Change);
		Check("aim: the new building is marked for 100000 frames", fresh.Airstrike == &strike && fresh.AirstrikeTimer.TimeLeft == 100000
			&& fresh.AirstrikeTimer.StartTime == 700 && fresh.AirstrikeTintStage == 0 && fresh.Marks == 1
			&& fresh.LastMark == MarkType::Change);
		Check("aim: the target", strike.Target == &fresh);
		Check("aim: the first two aircraft attack it", a.TargetsSet == 1 && a.LastTargetSet == &fresh
			&& a.QueuedMission == Mission::Attack && b.TargetsSet == 1 && b.QueuedMission == Mission::Attack);
		Check("aim: the third is past the count", c.TargetsSet == 0 && c.QueuedMission == Mission::None);
		Check("aim: the flag", strike.unknown_bool_3D);

		// A unit target: no marker; a count past the list's end; the empty
		// aircraft are passed over.
		FakeTechno tank(AbstractType::Unit);
		strike.EliteAirstrikeTeamTypeIndex = 9;
		strike.unknown_bool_3D = false;
		a.Ammo = b.Ammo = c.Ammo = 0;
		strike.ResetTarget(&tank);
		Check("aim: the building left behind is cleared", fresh.Airstrike == nullptr && fresh.Marks == 2);
		Check("aim: a unit gets no marker", tank.Airstrike == nullptr && tank.Marks == 0 && strike.Target == &tank);
		Check("aim: empty aircraft are not sent", a.TargetsSet == 1 && c.TargetsSet == 0 && !strike.unknown_bool_3D);

		// No target at all.
		a.Ammo = b.Ammo = c.Ammo = 1;
		strike.ResetTarget(nullptr);
		Check("aim: at nothing", strike.Target == nullptr && a.TargetsSet == 2 && a.LastTargetSet == nullptr
			&& c.TargetsSet == 1 && strike.unknown_bool_3D);

		// Unequal ammunition: the flight is called off (ClearTarget, which
		// needs the game active) and the new target is not taken.
		Game::IsActive = true;
		strike.Target = &tank;
		c.Ammo = 3;
		strike.ResetTarget(&fresh);
		Check("aim: an uneven flight retreats", strike.Target == nullptr && a.QueuedMission == Mission::Retreat
			&& c.QueuedMission == Mission::Retreat && fresh.Airstrike == nullptr && fresh.Marks == 2
			&& !strike.unknown_bool_3D);
		Game::IsActive = false;

		// No flight: only the target and the markers change.
		strike.FirstObject = nullptr;
		strike.ResetTarget(&fresh);
		Check("aim: no flight", strike.Target == &fresh && fresh.Airstrike == &strike && !strike.unknown_bool_3D);
		strike.Target = nullptr;
		fresh.Airstrike = nullptr;
		Unsorted::CurrentFrame = 0;
	}

	// BulletTypeClass slots 10, 27 and 35
	{
		BulletTypeClass type;
		AnimTypeClass trail;
		AnimTypeClass other;
		type.Trailer = &trail;
		type.PointerExpired(&other, true);
		Check("bullet type: another type going away is nothing to it", type.Trailer == &trail);
		type.PointerExpired(&trail, false);
		Check("bullet type: its trailer going away is forgotten", type.Trailer == nullptr);
		type.PointerExpired(nullptr, true);
		Check("bullet type: nothing to forget", type.Trailer == nullptr);

		// No cells: every position asks InvalidCell, a flat cell two
		// levels up here, 2 * 104 = 208 leptons.
		int const savedHeight = Unsorted::LevelHeight;
		Unsorted::LevelHeight = 104;
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		MapClass::InvalidCell.Level = 2;
		MapClass::InvalidCell.SlopeIndex = 0;
		ObjectTypeClass const & slots = type;
		CoordStruct source{300, 700, 500};
		CoordStruct dest{1, 2, 3};
		Check("bullet type: the answer is the destination", slots.vt_entry_6C(&dest, &source) == &dest);
		Check("bullet type: above the floor is left alone", dest.X == 300 && dest.Y == 700 && dest.Z == 500);
		source.Z = 209;
		slots.vt_entry_6C(&dest, &source);
		Check("bullet type: one above the floor is above", dest.Z == 209);
		source.Z = 208;
		slots.vt_entry_6C(&dest, &source);
		Check("bullet type: on the floor is lifted one lepton", dest.X == 300 && dest.Y == 700 && dest.Z == 209);
		source.Z = -50;
		slots.vt_entry_6C(&dest, &source);
		Check("bullet type: below the floor too", dest.Z == 209 && source.Z == -50);
		MapClass::InvalidCell.Level = 0;
		Unsorted::LevelHeight = savedHeight;

		HouseClass house;
		ObjectTypeClass & maker = type;
		Check("bullet type: makes no object", maker.CreateObject(&house) == nullptr && maker.CreateObject(nullptr) == nullptr);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
