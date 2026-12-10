// BuildingClass's small slots and helpers that need no map (wave 27,
// batch b06). Expected values by hand from the disassembly:
// - 0x459EC0 (slot 11): `mov eax, 6`, Building.
// - 0x459ED0 (slot 36): the dword at Type (+0x520) +0x60, UIName.
// - 0x459EE0 (slot 34): Type (+0x520).
// - 0x459EF0 (slot 43): Location (+0x9C) less 0x80 in X and Y, Z as it
//   is, stored through the argument, which is answered.
// - 0x447AC0 (slot 18): Location plus (width << 7) - 0x80 in X and
//   (height << 7) - 0x80 in Y, the height asked with 0 (no bib; 0x45ECA0)
//   and the width of 0x45EC90 (the foundation tables 0x8192B8, 0x819310);
//   the argument answered.
// - 0x44F640 (slot 45): an ExitCoord (+0xEC8) that is not the three zero
//   words at 0x89C848 is added to Location; for (0, 0, 0) slot 18 is
//   asked with a local buffer and the three words its answer (EAX) points
//   at are copied out. The argument is answered either way.
// - 0x4500A0 (slot 41): slot 18 into a local, its answer read, plus
//   TargetCoordOffset (+0xEBC); the argument answered.
// - 0x449410 (slot 46): ObjectClass::GetYSort (0x5F6BD0, called directly:
//   the Y of slot 43's answer plus the X of a second answer) + 0x20 when
//   TurretAnimIsVoxel (+0x16C5) - 0x10 when Gate (+0x16B7).
// - 0x454250 (slot 128): IsReadyToCommence (+0x6DD) != 0.
// - 0x4581F0 (slot 258): Occupants.Count (+0x694).
// - 0x458DD0 (slot 256): CanBeOccupied (+0x157B) and CanOccupyFire
//   (+0x157C), then slot 258 answering more than 0 (signed, jle).
// - 0x458E00 (slot 257): height (no bib) and width; width < height
//   answers width / 2 (the width asked again), else height / 2 (asked
//   again), each rounded toward zero (cdq, sub, sar).
// - 0x4598A0: UnitAbsorb (+0x16AE) or InfantryAbsorb (+0x16AF).
// - 0x455DA0 (slot 161): Factory (+0xEB8) 0x28 (UnitType) or 0x10
//   (InfantryType), Cloning (+0x16AC) or UnitRepair (+0x16A9).
// - 0x457620 (slot 32): a jump into the type's 0x465D40 (UndeploysInto
//   and a 1x1 foundation).
// - 0x455D50 (slot 288): nothing while the mission (+0xAC) is 0x13
//   (Selling); slot 161 or ConstructionYard (+0x16B9) records the
//   destination with 0x70C610 (ArchiveTarget, +0x218); then
//   TechnoClass's 0x709A30 (a bare `ret 8`).
// - 0x4593A0: a linked object (+0x2E4) answering 1 (Unit) to slot 11:
//   its locomotor (+0x674) Power_On (ILocomotion +0x58), slot 18 of the
//   building, Force_Track (+0x70) with 0x47 and the answer's X - 0x80,
//   Y + 0x80, Z; the unit's slot 337 (+0x544) with 1.0; both +0x2E4
//   cleared (the unit's first); slot 157 (+0x274) with 3. A unit without
//   a locomotor raises E_POINTER (0x7DC720): only under Fixes.
// - 0x44EB60: nothing for a null factory; otherwise InLimbo (+0x81) is
//   set for the length of the call and put back. A factory object
//   (0x4CA160) whose type (slot 33) finds no factory (type slot 37 with
//   1, 0, 0 and the owner +0x21C) makes the owner abandon production
//   (0x4FAA10) of Type->Factory (+0xEB8), the index of the type (slot 33
//   again, slot 16), false, false.
// - 0x43C2A0: each of the eight DamageFireAnims (+0x5C8) not null is
//   told UnInit (slot 62, +0xF8) and cleared.
// - 0x43EE50: 0 unless slot 255 (+0x3FC) answers true and Anims[9]
//   (+0x580) is set; then the frame TurretAnimFrames[(((facing >> 10) +
//   1) >> 1) & 0x1F] (0x7F4890, read from the executable: 28 down to 0,
//   then 31, 30, 29), written to the picture's Animation.Value (+0xAC)
//   with Step (+0xC4) 0, and answered.
// - 0x451EA0: -2 (All) marks each of the 21 Anims (+0x55C) Invisible
//   (+0x19D); any other value marks that one.
// VERIFIES 0x459EC0
// VERIFIES 0x459ED0
// VERIFIES 0x459EE0
// VERIFIES 0x459EF0
// VERIFIES 0x447AC0
// VERIFIES 0x44F640
// VERIFIES 0x4500A0
// VERIFIES 0x449410
// VERIFIES 0x454250
// VERIFIES 0x4581F0
// VERIFIES 0x458DD0
// VERIFIES 0x458E00
// VERIFIES 0x4598A0
// VERIFIES 0x455DA0
// VERIFIES 0x457620
// VERIFIES 0x455D50
// VERIFIES 0x709A30
// VERIFIES 0x4593A0
// VERIFIES 0x44EB60
// VERIFIES 0x43C2A0
// VERIFIES 0x43EE50
// VERIFIES 0x451EA0
#include "fakes.h"
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "mission/missioncontrolclass.h"
#include "sidebar/sidebarclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

std::vector<std::string> calls;

CoordStruct const Poison{-7777, -7777, -7777};

// A building whose coordinate slots, when scripted, answer a buffer of
// their own and poison the one they are given (the callers must read the
// answer), and whose other slots record what they are asked.
class Probe : public FakeBuilding
{
public:
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		if (!Scripted) {
			return BuildingClass::GetCoords(result);
		}
		++CoordsAsked;
		calls.push_back("coords");
		*result = Poison;
		Own = Answer;
		return &Own;
	}
	CoordStruct * GetRenderCoords(CoordStruct * result) const override
	{
		if (!Scripted) {
			return BuildingClass::GetRenderCoords(result);
		}
		++RenderAsked;
		*result = Poison;
		OwnRender = RenderAnswer;
		return &OwnRender;
	}
	bool HasTurret() const override
	{
		++TurretAsked;
		return Turret;
	}
	bool IsUnitFactory() const override
	{
		++FactoryAsked;
		return UnitFactory;
	}
	int GetOccupantCount() const override
	{
		++OccupantsAsked;
		return OccupantAnswer;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		calls.push_back("first link " + std::to_string(static_cast<int>(command)));
		LinkedAtSend = BunkerLinkedItem;
		return RadioCommand{};
	}
	bool Scripted = false;
	CoordStruct Answer{0, 0, 0};
	CoordStruct RenderAnswer{0, 0, 0};
	mutable CoordStruct Own{0, 0, 0};
	mutable CoordStruct OwnRender{0, 0, 0};
	mutable int CoordsAsked = 0;
	mutable int RenderAsked = 0;
	bool Turret = false;
	mutable int TurretAsked = 0;
	bool UnitFactory = false;
	mutable int FactoryAsked = 0;
	int OccupantAnswer = 0;
	mutable int OccupantsAsked = 0;
	TechnoClass * LinkedAtSend = reinterpret_cast<TechnoClass *>(1);
};

void Leave(Probe & building)
{
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
	for (AnimClass *& anim : building.DamageFireAnims) {
		anim = nullptr;
	}
	building.BunkerLinkedItem = nullptr;
	building.ArchiveTarget = nullptr;
	Retire(building);
}

void TestOneLiners()
{
	BuildingTypeClass type;
	WideChar const name[] = {'P', 'o', 0};
	type.UIName = name;
	Probe building;
	building.Type = &type;
	CheckIs("WhatAmI: 6", static_cast<int>(static_cast<AbstractClass &>(building).WhatAmI()), 6);
	CheckIs("WhatAmI qualified: 6", static_cast<int>(building.BuildingClass::WhatAmI()), 6);
	// (The fake's own slot 36 answers "Fake": the body by its name.)
	Check("GetUIName: the type's +0x60", building.BuildingClass::GetUIName() == name);
	Check("GetType: the type", building.BuildingClass::GetType() == &type
		&& static_cast<ObjectClass &>(building).GetType() == &type);

	building.Location = CoordStruct{1000, 2000, 30};
	CoordStruct render = Poison;
	Check("GetRenderCoords: the argument answered", building.BuildingClass::GetRenderCoords(&render) == &render);
	Check("GetRenderCoords: X and Y less 0x80", Same(render, 872, 1872, 30));
	building.Location = CoordStruct{-5, 64, -9};
	building.BuildingClass::GetRenderCoords(&render);
	Check("GetRenderCoords: negative", Same(render, -133, -64, -9));

	building.IsReadyToCommence = false;
	Check("ReadyToNextMission: false", !building.BuildingClass::ReadyToNextMission());
	building.IsReadyToCommence = true;
	Check("ReadyToNextMission: true", building.BuildingClass::ReadyToNextMission());

	building.Occupants.Count = 3;
	CheckIs("GetOccupantCount: Occupants.Count", building.BuildingClass::GetOccupantCount(), 3);
	building.Occupants.Count = 0;
	CheckIs("GetOccupantCount: 0", building.BuildingClass::GetOccupantCount(), 0);

	struct Absorb
	{
		bool Unit;
		bool Infantry;
		bool Expected;
	};
	for (Absorb const & row : {Absorb{false, false, false}, Absorb{true, false, true}, Absorb{false, true, true},
			 Absorb{true, true, true}}) {
		type.UnitAbsorb = row.Unit;
		type.InfantryAbsorb = row.Infantry;
		Check("IsAbsorbAllowed", building.IsAbsorbAllowed() == row.Expected);
	}
	type.UnitAbsorb = type.InfantryAbsorb = false;

	struct Factory
	{
		AbstractType Kind;
		bool Cloning;
		bool Repair;
		bool Expected;
	};
	Factory const factories[] = {
		{AbstractType::UnitType, false, false, true},
		{AbstractType::InfantryType, false, false, true},
		{AbstractType::AircraftType, false, false, false},
		{AbstractType::BuildingType, false, false, false},
		{AbstractType::Unit, false, false, false},
		{AbstractType::Infantry, false, false, false},
		{AbstractType::None, false, false, false},
		{AbstractType::None, true, false, true},
		{AbstractType::None, false, true, true},
		{AbstractType::AircraftType, true, true, true},
	};
	for (Factory const & row : factories) {
		type.Factory = row.Kind;
		type.Cloning = row.Cloning;
		type.UnitRepair = row.Repair;
		char what[96];
		std::snprintf(what, sizeof what, "IsUnitFactory: kind %d cloning %d repair %d", static_cast<int>(row.Kind),
			row.Cloning, row.Repair);
		Check(what, building.BuildingClass::IsUnitFactory() == row.Expected);
	}
	type.Factory = AbstractType::None;
	type.Cloning = type.UnitRepair = false;

	// IsStrange: UndeploysInto (never read here) and a 1x1 foundation.
	UnitTypeClass * const into = reinterpret_cast<UnitTypeClass *>(&building);
	struct Strange
	{
		UnitTypeClass * Into;
		Foundation Shape;
		bool Expected;
	};
	for (Strange const & row : {Strange{into, Foundation::_1x1, true}, Strange{into, Foundation::_2x1, false},
			 Strange{into, Foundation::_1x2, false}, Strange{into, Foundation::_2x2, false},
			 Strange{nullptr, Foundation::_1x1, false}}) {
		type.UndeploysInto = row.Into;
		type.Shape = row.Shape;
		Check("IsStrange", building.BuildingClass::IsStrange() == row.Expected);
	}
	type.UndeploysInto = nullptr;
	type.Shape = Foundation::_1x1;
	Leave(building);
}

void TestFoundationCoords()
{
	BuildingTypeClass type;
	type.Bib = true; // never counted: the height is asked with 0
	Probe building;
	building.Type = &type;
	building.Location = CoordStruct{1000, 2000, 30};
	struct Row
	{
		Foundation Shape;
		int X;
		int Y;
	};
	// X: width * 128 - 128; Y: height * 128 - 128 (the tables' entries).
	for (Row const & row : {Row{Foundation::_1x1, 1000, 2000}, Row{Foundation::_3x2, 1256, 2128},
			 Row{Foundation::_2x6, 1128, 2640}, Row{Foundation::_6x4, 1640, 2384}, Row{Foundation::_5x3, 1512, 2256}}) {
		type.Shape = row.Shape;
		CoordStruct coords = Poison;
		Check("GetCoords: the argument answered", building.BuildingClass::GetCoords(&coords) == &coords);
		char what[64];
		std::snprintf(what, sizeof what, "GetCoords: foundation %d", static_cast<int>(row.Shape));
		Check(what, Same(coords, row.X, row.Y, 30));
	}
	building.Location = CoordStruct{-300, -40, -2};
	type.Shape = Foundation::_2x2;
	CoordStruct coords;
	building.BuildingClass::GetCoords(&coords);
	Check("GetCoords: negative location", Same(coords, -172, 88, -2));

	// GetOccupyRangeBonus: the smaller of width and height, halved.
	struct Bonus
	{
		Foundation Shape;
		int Expected;
	};
	for (Bonus const & row : {Bonus{Foundation::_1x1, 0}, Bonus{Foundation::_2x6, 1}, Bonus{Foundation::_6x4, 2},
			 Bonus{Foundation::_4x4, 2}, Bonus{Foundation::_5x3, 1}, Bonus{Foundation::_3x5, 1}, Bonus{Foundation::_1x5, 0},
			 Bonus{Foundation::_4x2, 1}}) {
		type.Shape = row.Shape;
		char what[64];
		std::snprintf(what, sizeof what, "GetOccupyRangeBonus: foundation %d", static_cast<int>(row.Shape));
		CheckIs(what, building.BuildingClass::GetOccupyRangeBonus(), row.Expected);
	}
	Leave(building);
}

void TestAnsweredCoords()
{
	BuildingTypeClass type;
	type.Shape = Foundation::_3x3;
	Probe building;
	building.Type = &type;
	building.Location = CoordStruct{1000, 2000, 30};
	building.Scripted = true;
	building.Answer = CoordStruct{5000, 6000, 70};

	// GetExitCoords: an exit is added to Location; slot 18 is not asked.
	type.ExitCoord = CoordStruct{10, -20, 30};
	CoordStruct exit = Poison;
	Check("GetExitCoords: the argument answered", building.BuildingClass::GetExitCoords(&exit, 9) == &exit);
	Check("GetExitCoords: Location plus ExitCoord", Same(exit, 1010, 1980, 60) && building.CoordsAsked == 0);
	type.ExitCoord = CoordStruct{0, 0, 5};
	building.BuildingClass::GetExitCoords(&exit, 0);
	Check("GetExitCoords: Z alone is an exit", Same(exit, 1000, 2000, 35) && building.CoordsAsked == 0);
	type.ExitCoord = CoordStruct{0, 7, 0};
	building.BuildingClass::GetExitCoords(&exit, 0);
	Check("GetExitCoords: Y alone is an exit", Same(exit, 1000, 2007, 30) && building.CoordsAsked == 0);
	// No exit: slot 18's answer copied out.
	type.ExitCoord = CoordStruct{0, 0, 0};
	exit = CoordStruct{1, 2, 3};
	CoordStruct * const answered = building.BuildingClass::GetExitCoords(&exit, 0);
	Check("GetExitCoords, no exit: the argument answered", answered == &exit);
	Check("GetExitCoords, no exit: slot 18's answer", Same(exit, 5000, 6000, 70) && building.CoordsAsked == 1);

	// GetTargetCoords: slot 18's answer plus the offset.
	type.TargetCoordOffset = CoordStruct{-3, 40, 500};
	CoordStruct target = Poison;
	building.CoordsAsked = 0;
	Check("GetTargetCoords: the argument answered", building.BuildingClass::GetTargetCoords(&target) == &target);
	Check("GetTargetCoords: answer plus offset", Same(target, 4997, 6040, 570) && building.CoordsAsked == 1);

	// GetYSort: Y plus X of slot 43's answers, + 0x20 voxel turret,
	// - 0x10 gate.
	building.RenderAnswer = CoordStruct{300, 500, 9};
	struct Sort
	{
		bool Voxel;
		bool Gate;
		int Expected;
	};
	for (Sort const & row : {Sort{false, false, 800}, Sort{true, false, 832}, Sort{false, true, 784},
			 Sort{true, true, 816}}) {
		type.TurretAnimIsVoxel = row.Voxel;
		type.Gate = row.Gate;
		building.RenderAsked = 0;
		CheckIs("GetYSort", building.BuildingClass::GetYSort(), row.Expected);
		CheckIs("GetYSort: slot 43 asked twice", building.RenderAsked, 2);
	}
	type.TurretAnimIsVoxel = type.Gate = false;
	Leave(building);
}

void TestOccupyFire()
{
	BuildingTypeClass type;
	Probe building;
	building.Type = &type;
	struct Row
	{
		bool Occupied;
		bool Fire;
		int Count;
		bool Expected;
		int Asked;
	};
	Row const rows[] = {
		{false, true, 3, false, 0},
		{true, false, 3, false, 0},
		{true, true, 0, false, 1},
		{true, true, -1, false, 1},
		{true, true, 1, true, 1},
		{true, true, 6, true, 1},
	};
	for (Row const & row : rows) {
		type.CanBeOccupied = row.Occupied;
		type.CanOccupyFire = row.Fire;
		building.OccupantAnswer = row.Count;
		building.OccupantsAsked = 0;
		char what[96];
		std::snprintf(what, sizeof what, "CanOccupyFire: occupied %d fire %d count %d", row.Occupied, row.Fire, row.Count);
		Check(what, building.BuildingClass::CanOccupyFire() == row.Expected && building.OccupantsAsked == row.Asked);
	}
	Leave(building);
}

void TestSetDestination()
{
	BuildingTypeClass type;
	Probe building;
	building.Type = &type;
	AbstractClass * const destination = reinterpret_cast<AbstractClass *>(&type); // only stored
	AbstractClass * const before = reinterpret_cast<AbstractClass *>(&building);

	building.CurrentMission = Mission::Selling;
	building.UnitFactory = true;
	type.ConstructionYard = true;
	building.ArchiveTarget = before;
	building.BuildingClass::SetDestination(destination, true);
	Check("SetDestination, selling: nothing asked, nothing kept", building.FactoryAsked == 0
		&& building.ArchiveTarget == before);

	struct Row
	{
		bool Factory;
		bool Yard;
		bool Kept;
	};
	for (Row const & row : {Row{true, false, true}, Row{false, true, true}, Row{true, true, true}, Row{false, false, false}}) {
		building.CurrentMission = Mission::Guard;
		building.UnitFactory = row.Factory;
		type.ConstructionYard = row.Yard;
		building.ArchiveTarget = before;
		building.FactoryAsked = 0;
		building.BuildingClass::SetDestination(destination, false);
		char what[96];
		std::snprintf(what, sizeof what, "SetDestination: factory %d yard %d", row.Factory, row.Yard);
		Check(what, building.ArchiveTarget == (row.Kept ? destination : before) && building.FactoryAsked == 1);
	}

	// 0x709A30, TechnoClass's own slot-288 body (the one 0x455D50 ends
	// in): a bare `ret 8`, nothing read or written.
	std::vector<unsigned char> object(sizeof building);
	std::vector<unsigned char> kind(sizeof type);
	std::memcpy(object.data(), static_cast<void const *>(&building), sizeof building);
	std::memcpy(kind.data(), static_cast<void const *>(&type), sizeof type);
	building.TechnoClass::SetDestination(destination, true);
	building.TechnoClass::SetDestination(nullptr, false);
	Check("TechnoClass::SetDestination: nothing changed",
		std::memcmp(object.data(), static_cast<void const *>(&building), sizeof building) == 0
		&& std::memcmp(kind.data(), static_cast<void const *>(&type), sizeof type) == 0);
	Leave(building);
}

// UnloadBunker.
class Loco : public FakeLocomotion
{
public:
	bool OPENYR_SYSTEM_CALL Power_On() override
	{
		calls.push_back("power on");
		return true;
	}
	void OPENYR_SYSTEM_CALL Force_Track(int track, CoordStruct coord) override
	{
		calls.push_back("track " + std::to_string(track));
		Track = coord;
	}
	CoordStruct Track{0, 0, 0};
};

class Vehicle : public FakeUnit
{
public:
	void SetSpeedPercentage(double percentage) override
	{
		calls.push_back("speed");
		Speed = percentage;
	}
	double Speed = 0.0;
};

void TestUnloadBunker()
{
	BuildingTypeClass type;
	Probe building;
	building.Type = &type;
	building.Scripted = true;
	building.Answer = CoordStruct{1000, 2000, 50};

	calls.clear();
	building.BuildingClass::UnloadBunker();
	Check("UnloadBunker: nothing linked, nothing done", calls.empty() && building.CoordsAsked == 0);

	Probe other; // slot 11 answers 6, not 1
	other.Type = &type;
	building.BunkerLinkedItem = &other;
	building.BuildingClass::UnloadBunker();
	Check("UnloadBunker: a building linked, nothing done", calls.empty() && building.BunkerLinkedItem == &other);
	building.BunkerLinkedItem = nullptr;
	Leave(other);

	Vehicle unit;
	Loco loco;
	unit.Locomotor = &loco;
	unit.BunkerLinkedItem = &building;
	building.BunkerLinkedItem = &unit;
	building.BuildingClass::UnloadBunker();
	std::vector<std::string> const expected = {"power on", "coords", "track 71", "speed", "first link 3"};
	Check("UnloadBunker: power, coordinates, track, speed, unlink", calls == expected);
	Check("UnloadBunker: the track from slot 18's answer, a cell south-west", Same(loco.Track, 872, 2128, 50));
	Check("UnloadBunker: full speed", unit.Speed == 1.0);
	Check("UnloadBunker: both links cleared before the radio", building.LinkedAtSend == nullptr
		&& unit.BunkerLinkedItem == nullptr && building.BunkerLinkedItem == nullptr);

	if constexpr (Fixes::Enabled) {
		// FIX UnloadBunkerNoLocomotor: unlinked without moving.
		calls.clear();
		unit.Locomotor = nullptr;
		unit.BunkerLinkedItem = &building;
		building.BunkerLinkedItem = &unit;
		building.BuildingClass::UnloadBunker();
		std::vector<std::string> const unlinked = {"speed", "first link 3"};
		Check("UnloadBunker, no locomotor (fixes): unlinked only", calls == unlinked
			&& unit.BunkerLinkedItem == nullptr && building.BunkerLinkedItem == nullptr);
	}
	unit.Locomotor = nullptr;
	RetireVehicle(unit);
	Leave(building);
}

// AbandonFactoryProduction.
Probe * abandoning = nullptr;

struct FindRecord
{
	int Asked = 0;
	bool Occupied = false;
	bool Power = true;
	bool CanBuild = true;
	HouseClass const * House = nullptr;
	bool LimboDuring = false;
};

class ProductType : public UnitTypeClass
{
public:
	BuildingClass * FindFactory(bool allowOccupied, bool requirePower, bool requireCanBuild,
		HouseClass const * house) const override
	{
		++Find.Asked;
		Find.Occupied = allowOccupied;
		Find.Power = requirePower;
		Find.CanBuild = requireCanBuild;
		Find.House = house;
		Find.LimboDuring = abandoning->InLimbo;
		return Found;
	}
	int GetArrayIndex() const override
	{
		++IndexAsked;
		return 2;
	}
	BuildingClass * Found = nullptr;
	mutable FindRecord Find;
	mutable int IndexAsked = 0;
};

class Product : public FakeUnit
{
public:
	TechnoTypeClass * GetTechnoType() const override
	{
		++TypeAsked;
		return Kind;
	}
	TechnoTypeClass * Kind = nullptr;
	mutable int TypeAsked = 0;
};

void TestAbandonFactoryProduction()
{
	BuildingTypeClass type;
	type.Factory = AbstractType::UnitType;
	HouseClass & house = *new HouseClass; // never deleted, as the game's houses
	Probe building;
	building.Type = &type;
	building.Owner = &house;
	abandoning = &building;
	ProductType kind;

	// The unit types by index; the house's vehicle line holds index 2's
	// type twice.
	UnitTypeClass zero;
	UnitTypeClass one;
	UnitTypeClass two;
	UnitTypeClass * types[3] = {&zero, &one, &two};
	W10a::LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, types, 3);
	FactoryClass line;
	line.QueuedObjects.AddItem(&two);
	line.QueuedObjects.AddItem(&two);
	house.Primary_ForVehicles = &line;
	int const savedTab = TabClass::Instance.ActiveTabIndex;
	TabClass::Instance.ActiveTabIndex = 0; // not the vehicles' tab (3): no redraw

	Product object;
	object.Kind = &kind;
	FactoryClass factory;

	for (bool const limbo : {false, true}) {
		building.InLimbo = limbo;
		object.TypeAsked = 0;
		kind.Find = FindRecord{};
		building.BuildingClass::AbandonFactoryProduction(nullptr);
		Check("abandon, no factory: nothing", building.InLimbo == limbo && object.TypeAsked == 0);

		factory.Object = nullptr;
		building.BuildingClass::AbandonFactoryProduction(&factory);
		Check("abandon, nothing made: limbo put back", building.InLimbo == limbo && kind.Find.Asked == 0);

		// A factory found: the house is not asked.
		factory.Object = &object;
		kind.Find = FindRecord{};
		kind.Found = &building;
		object.TypeAsked = 0;
		building.BuildingClass::AbandonFactoryProduction(&factory);
		Check("abandon, a factory found: asked 1, 0, 0 and the owner, in limbo", kind.Find.Asked == 1
			&& kind.Find.Occupied && !kind.Find.Power && !kind.Find.CanBuild && kind.Find.House == &house
			&& kind.Find.LimboDuring);
		Check("abandon, a factory found: limbo put back, the line untouched", building.InLimbo == limbo
			&& line.QueuedObjects.Count == 2 && object.TypeAsked == 1 && kind.IndexAsked == 0);

		// None found: the owner abandons one of type index 2 on the
		// vehicle line (not naval, not all).
		kind.Found = nullptr;
		kind.Find = FindRecord{};
		object.TypeAsked = 0;
		building.BuildingClass::AbandonFactoryProduction(&factory);
		Check("abandon, none found: one of index 2 taken off the vehicle line", line.QueuedObjects.Count == 1
			&& line.QueuedObjects.Items[0] == &two);
		Check("abandon, none found: the type asked twice, its index once", object.TypeAsked == 2 && kind.IndexAsked == 1);
		Check("abandon, none found: limbo put back", building.InLimbo == limbo && kind.Find.LimboDuring);
		kind.IndexAsked = 0;
		line.QueuedObjects.AddItem(&two);
	}

	factory.Object = nullptr;
	line.QueuedObjects.Clear();
	house.Primary_ForVehicles = nullptr;
	TabClass::Instance.ActiveTabIndex = savedTab;
	object.InLimbo = true;
	RetireVehicle(object);
	abandoning = nullptr;
	building.Owner = nullptr;
	Leave(building);
}

// The animations.
class Fire : public FakeAnim
{
public:
	void UnInit() override { ++UnInits; }
	int UnInits = 0;
};

void TestAnims()
{
	BuildingTypeClass type;
	Probe building;
	building.Type = &type;

	// RemoveDamageFireAnims.
	Fire fires[3];
	building.DamageFireAnims[0] = &fires[0];
	building.DamageFireAnims[4] = &fires[1];
	building.DamageFireAnims[7] = &fires[2];
	building.BuildingClass::RemoveDamageFireAnims();
	bool cleared = true;
	for (AnimClass * fire : building.DamageFireAnims) {
		cleared = cleared && fire == nullptr;
	}
	Check("RemoveDamageFireAnims: all eight cleared", cleared);
	Check("RemoveDamageFireAnims: each fire told UnInit once", fires[0].UnInits == 1 && fires[1].UnInits == 1
		&& fires[2].UnInits == 1);
	building.BuildingClass::RemoveDamageFireAnims();
	Check("RemoveDamageFireAnims: nothing more", fires[0].UnInits == 1 && fires[2].UnInits == 1);

	// UpdateTurretAnimFrame.
	FakeAnim turret;
	turret.Animation.Value = 99;
	turret.Animation.Step = 5;
	building.Turret = false;
	building.Anims[static_cast<int>(BuildingAnimSlot::Turret)] = &turret;
	CheckIs("turret frame: no turret", building.BuildingClass::UpdateTurretAnimFrame(), 0);
	Check("turret frame: no turret, picture untouched", turret.Animation.Value == 99 && turret.Animation.Step == 5
		&& building.TurretAsked == 1);
	building.Turret = true;
	building.Anims[static_cast<int>(BuildingAnimSlot::Turret)] = nullptr;
	CheckIs("turret frame: no picture", building.BuildingClass::UpdateTurretAnimFrame(), 0);
	building.Anims[static_cast<int>(BuildingAnimSlot::Turret)] = &turret;
	struct Row
	{
		unsigned short Raw;
		int Frame;
	};
	// index = (((raw >> 10) + 1) >> 1) & 31 into 28, 27, ..., 0, 31, 30, 29.
	Row const rows[] = {
		{0x0000, 28}, {0x03FF, 28}, {0x0400, 27}, {0x0800, 27}, {0x0C00, 26},
		{0x4000, 20}, {0x8000, 12}, {0xC000, 4}, {0xE000, 0}, {0xE800, 31},
		{0xF000, 30}, {0xF400, 29}, {0xF800, 29}, {0xFC00, 28}, {0xFFFF, 28},
		{0x7C00, 12},
	};
	for (Row const & row : rows) {
		building.PrimaryFacing.SetCurrent(DirStruct{row.Raw, 0});
		turret.Animation.Value = 99;
		turret.Animation.Step = 5;
		char what[64];
		std::snprintf(what, sizeof what, "turret frame for 0x%04X", row.Raw);
		CheckIs(what, building.BuildingClass::UpdateTurretAnimFrame(), row.Frame);
		CheckIs(what, turret.Animation.Value, row.Frame);
		CheckIs("turret frame: step 0", turret.Animation.Step, 0);
	}

	// HideNthAnim.
	FakeAnim anims[21];
	for (int i = 0; i < 21; ++i) {
		building.Anims[i] = i % 3 == 1 ? nullptr : &anims[i];
		anims[i].Invisible = false;
	}
	building.BuildingClass::HideNthAnim(BuildingAnimSlot::Upgrade3);
	bool one = anims[2].Invisible;
	for (int i = 0; i < 21; ++i) {
		one = one && (i == 2 || !anims[i].Invisible);
	}
	Check("HideNthAnim: that one only", one);
	building.BuildingClass::HideNthAnim(BuildingAnimSlot::SuperLowPower);
	Check("HideNthAnim: the last slot", anims[20].Invisible);
	building.BuildingClass::HideNthAnim(BuildingAnimSlot::Upgrade2); // null: nothing
	Check("HideNthAnim: an empty slot", !anims[1].Invisible);
	for (FakeAnim & anim : anims) {
		anim.Invisible = false;
	}
	building.BuildingClass::HideNthAnim(BuildingAnimSlot::All);
	bool all = true;
	for (int i = 0; i < 21; ++i) {
		all = all && anims[i].Invisible == (i % 3 != 1);
	}
	Check("HideNthAnim(All): every one there", all);
	Leave(building);
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestOneLiners();
	TestFoundationCoords();
	TestAnsweredCoords();
	TestOccupyFire();
	TestSetDestination();
	TestUnloadBunker();
	TestAbandonFactoryProduction();
	TestAnims();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
