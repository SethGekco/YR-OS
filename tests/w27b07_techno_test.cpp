// TechnoClass members and RadioClass's destructor of wave 27, batch b07.
// Expected values by hand from the disassembly:
// - 0x459E10, 0x459E20, 0x459E30 (slots 209 to 211): `xor al, al; ret`.
// - 0x65AEB0 (RadioClass slot 8): RadioLinks (+0xE4 Items, +0xED
//   IsAllocated) freed (0x7C8B3D) only when it has items and allocated
//   them; IsAllocated and Capacity cleared; ObjectClass's destructor
//   (0x5F3B80); the object freed with flag 1.
// - 0x6F3820 (slot 186): -1 for a null target or one without the Techno
//   flag (+0x14 bit 0); the target's type (slot 33, asked four times)
//   gives Underwater (+0xD69), Organic (+0xD97), SpeedType == 3 (+0x67C)
//   and Unnatural (+0x694); then this type's NavalTargeting (+0x600)
//   through the table at 0x6F3924 (read from the executable: cases 0 to
//   7, above 7 unsigned to 0): 0 Underwater ? (target CloakState +0x220
//   ? -1 : 0) : 0; 1 Underwater ? 1 : 0; 2 Underwater ? 0 : -1; 3
//   Organic or Unnatural ? 1 : 0; 4 not Amphibious and not Organic ? 1 :
//   0; 5 and 7 0; 6 -1.
// - 0x701140 (slot 37): false unless slot 11 answers 6 (Building); then
//   slot 33's type Repairable (+0xCCC) and Health (+0x6C) not slot 34's
//   type Strength (+0xA0).
// - 0x7011A0: 0 in the air (slot 21) or with ElevationIncrement (+0x1838)
//   0; else the cell of slot 18's coordinates (each / 256 toward zero,
//   0x5657A0), levels = (Level (+0x11B, signed) - 0x588990) / increment
//   (idiv), bonus = levels * ElevationIncrementBonus (+0x1840), replaced
//   by ElevationBonusCap (+0x1848) unless below it (fcompp; C0 also set
//   when unordered, so a NaN bonus is kept), then
//   ftol(Math::sqrt((ftol(bonus) << 8)^2 + (Level * [0xB0EB34])^2)), the
//   sum a 32-bit integer.
// - 0x70E140 (slot 254): null for -1; an elite (0x750010 on +0x150) asks
//   slot 33's type for its elite weapon (0x7177E0) and answers it when
//   its WeaponType (+0x00) is set; else slot 33's type's weapon
//   (0x7177C0).
// - 0x70E280 (slot 283): a non-null target sets Disguised (+0x1D8) and
//   DisguiseCreationFrame (+0x1DC, 0xA8ED84); slot 295 either way.
// - 0x70EE30 (slot 272): with DisguiseBlinkTimer (+0x1EC, +0x1F4) not run
//   out and an owner (+0x21C) that is not the player's (0x50B6F0): true.
//   An owner that is the player's and slot 49 true: the place (frame -
//   DisguiseCreationFrame + 0x40) % 256 (signed) below 0x48 or above 0x77.
//   Else slot 111, slot 49 again: disguised on a cell, the cell's
//   0x4870F0 for the house's ArrayIndex (+0x30); else true.
// - 0x70F850 (slot 244): slot 288 (null, true), slot 242 (null),
//   ArchiveTarget (+0x218) cleared, slot 124 (5, Guard).
// - 0x7104A0: a non-null passenger's InOpenToppedTransport (+0x82)
//   cleared.
// VERIFIES 0x459E10
// VERIFIES 0x459E20
// VERIFIES 0x459E30
// VERIFIES 0x65AEB0
// VERIFIES 0x6F3820
// VERIFIES 0x701140
// VERIFIES 0x7011A0
// VERIFIES 0x70E140
// VERIFIES 0x70E280
// VERIFIES 0x70EE30
// VERIFIES 0x70F850
// VERIFIES 0x7104A0
#include "w10a_world.h"

#include "game/initialvalues.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "terraintype/terraintypeclass.h"
#include "runtime/math.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "techno/radioclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include <string>
#include <vector>

using namespace W10a;

namespace {

// What operator delete is handed while `recording` (a fixed array: the
// recorder must not allocate).
bool recording = false;
void * freed[16];
int freedCount = 0;

void NoteFree(void * p)
{
	if (recording && p != nullptr && freedCount < 16) {
		freed[freedCount++] = p;
	}
}

} // namespace

void operator delete(void * p) noexcept
{
	NoteFree(p);
	std::free(p);
}

void operator delete(void * p, std::size_t) noexcept
{
	NoteFree(p);
	std::free(p);
}

namespace {

std::vector<std::string> calls;

class Probe : public FakeTechno
{
public:
	using FakeTechno::FakeTechno;
	TechnoTypeClass * GetTechnoType() const override
	{
		++TechnoTypeAsked;
		return TechnoTypePtr;
	}
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Coords;
		return result;
	}
	bool IsInAir() const override { return InAir; }
	bool IsDisguised() const override
	{
		++DisguisedAsked;
		calls.push_back("disguised");
		return DisguisedAnswer;
	}
	CellClass * GetCell() const override
	{
		calls.push_back("cell");
		return CellAnswer;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		calls.push_back(std::string("destination ") + (destination == nullptr ? "null" : "set") + (unknown ? " 1" : " 0")
			+ (ArchiveTarget == nullptr ? " archive null" : " archive set"));
	}
	void SetTarget(AbstractClass * target) override
	{
		calls.push_back(std::string("target ") + (target == nullptr ? "null" : "set")
			+ (ArchiveTarget == nullptr ? " archive null" : " archive set"));
	}
	void ForceMission(Mission mission) override
	{
		calls.push_back("mission " + std::to_string(static_cast<int>(mission))
			+ (ArchiveTarget == nullptr ? " archive null" : " archive set"));
	}
	void RadarTrackingFlash() override { calls.push_back("flash"); }

	TechnoTypeClass * TechnoTypePtr = nullptr;
	mutable int TechnoTypeAsked = 0;
	CoordStruct Coords{0, 0, 0};
	bool InAir = false;
	bool DisguisedAnswer = false;
	mutable int DisguisedAsked = 0;
	CellClass * CellAnswer = nullptr;
};

void TestBunkerSlots()
{
	FakeTechno techno;
	Check("EnterTankBunker: false", !techno.TechnoClass::EnterTankBunker());
	Check("EnterBattleBunker: false", !techno.TechnoClass::EnterBattleBunker());
	Check("GarrisonStructure: false", !techno.TechnoClass::GarrisonStructure());
}

void TestRadioDestructor()
{
	// Allocated links: the links' storage, then the object.
	FakeRadio * const radio = new FakeRadio(AbstractType::Unit);
	radio->RadioLinks.SetCapacity(3, nullptr);
	void * const links = radio->RadioLinks.Items;
	Check("radio: the links allocated", links != nullptr && radio->RadioLinks.IsAllocated);
	freedCount = 0;
	recording = true;
	delete radio;
	recording = false;
	Check("~RadioClass: the links' storage freed, then the object", freedCount == 2 && freed[0] == links
		&& freed[1] == static_cast<void *>(radio));

	// Links on storage not its own: only the object.
	static TechnoClass * block[2] = {nullptr, nullptr};
	FakeRadio * const other = new FakeRadio(AbstractType::Unit);
	::operator delete(other->RadioLinks.Items);
	other->RadioLinks.Items = block;
	other->RadioLinks.Capacity = 2;
	other->RadioLinks.IsAllocated = false;
	freedCount = 0;
	recording = true;
	delete other;
	recording = false;
	Check("~RadioClass: borrowed links are not freed", freedCount == 1 && freed[0] == static_cast<void *>(other));

	// As made (the constructor allocates one link): that storage, then the
	// object.
	FakeRadio * const bare = new FakeRadio(AbstractType::Unit);
	void * const one = bare->RadioLinks.Items;
	freedCount = 0;
	recording = true;
	delete bare;
	recording = false;
	Check("~RadioClass: the constructor's link", one != nullptr && freedCount == 2 && freed[0] == one
		&& freed[1] == static_cast<void *>(bare));
	// No storage at all: only the object.
	FakeRadio * const none = new FakeRadio(AbstractType::Unit);
	::operator delete(none->RadioLinks.Items);
	none->RadioLinks.Items = nullptr;
	none->RadioLinks.Capacity = 0;
	none->RadioLinks.IsAllocated = true;
	freedCount = 0;
	recording = true;
	delete none;
	recording = false;
	Check("~RadioClass: no storage", freedCount == 1 && freed[0] == static_cast<void *>(none));

	// On the stack (flag 0): the links' storage only.
	freedCount = 0;
	void * stackLinks = nullptr;
	{
		FakeRadio local(AbstractType::Unit);
		local.RadioLinks.SetCapacity(2, nullptr);
		stackLinks = local.RadioLinks.Items;
		recording = true;
	}
	recording = false;
	Check("~RadioClass: not deleting, only the links", freedCount == 1 && freed[0] == stackLinks);
}

void TestNavalTargeting()
{
	UnitTypeClass & mine = *new UnitTypeClass();
	UnitTypeClass & theirs = *new UnitTypeClass();
	Probe self(AbstractType::Unit);
	self.TechnoTypePtr = &mine;
	Probe target(AbstractType::Unit);
	target.TechnoTypePtr = &theirs;

	CheckIs("SelectNavalTargeting: null", self.TechnoClass::SelectNavalTargeting(nullptr), -1);
	FakeObject plain(AbstractType::Terrain);
	CheckIs("SelectNavalTargeting: no techno", self.TechnoClass::SelectNavalTargeting(&plain), -1);
	CheckIs("SelectNavalTargeting: no type asked for those", target.TechnoTypeAsked + self.TechnoTypeAsked, 0);

	struct Case
	{
		int Naval;
		bool Underwater;
		bool Organic;
		int Speed;
		bool Unnatural;
		int Cloak;
		int Expected;
	};
	Case const cases[] = {
		{0, false, false, 0, false, 0, 0},
		{0, false, true, 3, true, 2, 0},
		{0, true, false, 0, false, 0, 0},
		{0, true, false, 0, false, 2, -1},
		{0, true, false, 0, false, 1, -1},
		{1, true, false, 0, false, 0, 1},
		{1, false, true, 0, true, 0, 0},
		{2, true, false, 0, false, 0, 0},
		{2, false, false, 0, false, 0, -1},
		{3, false, true, 0, false, 0, 1},
		{3, false, false, 0, true, 0, 1},
		{3, true, false, 3, false, 0, 0},
		{4, false, false, 0, false, 0, 1},
		{4, true, false, 6, true, 0, 1},
		{4, false, false, 3, false, 0, 0},
		{4, false, true, 0, false, 0, 0},
		{5, true, true, 0, true, 0, 0},
		{6, false, false, 0, false, 0, -1},
		{6, true, true, 3, true, 2, -1},
		{7, true, true, 0, true, 2, 0},
		{8, true, false, 0, false, 2, 0},
		{-1, false, false, 0, false, 0, 0},
	};
	for (Case const & c : cases) {
		mine.NavalTargeting = c.Naval;
		theirs.Underwater = c.Underwater;
		theirs.Organic = c.Organic;
		theirs.SpeedType = c.Speed;
		theirs.Unnatural = c.Unnatural;
		target.CloakState = c.Cloak;
		target.TechnoTypeAsked = 0;
		self.TechnoTypeAsked = 0;
		std::string const what = "SelectNavalTargeting: naval " + std::to_string(c.Naval) + " underwater "
			+ std::to_string(c.Underwater) + " organic " + std::to_string(c.Organic) + " speed "
			+ std::to_string(c.Speed) + " unnatural " + std::to_string(c.Unnatural) + " cloak "
			+ std::to_string(c.Cloak);
		CheckIs(what.c_str(), self.TechnoClass::SelectNavalTargeting(&target), c.Expected);
		Check("SelectNavalTargeting: the target's type four times, this one's once", target.TechnoTypeAsked == 4
			&& self.TechnoTypeAsked == 1);
	}
	target.CloakState = 0;
}

void TestCanBeRepaired()
{
	// Slot 33's type gives Repairable, slot 34's the strength.
	UnitTypeClass & repairType = *new UnitTypeClass();
	UnitTypeClass & strengthType = *new UnitTypeClass();
	Probe building(AbstractType::Building);
	building.TechnoTypePtr = &repairType;
	building.TypePtr = &strengthType;
	repairType.Repairable = true;
	repairType.Strength = 500;
	strengthType.Strength = 300;
	strengthType.Repairable = false;
	building.Health = 500;
	Check("CanBeRepaired: health below slot 34's strength", building.TechnoClass::CanBeRepaired());
	building.Health = 300;
	Check("CanBeRepaired: at slot 34's strength", !building.TechnoClass::CanBeRepaired());
	building.Health = 400;
	Check("CanBeRepaired: above counts too (not equal)", building.TechnoClass::CanBeRepaired());
	repairType.Repairable = false;
	strengthType.Repairable = true;
	Check("CanBeRepaired: slot 33's type not Repairable", !building.TechnoClass::CanBeRepaired());
	repairType.Repairable = true;
	Probe unit(AbstractType::Unit);
	unit.TechnoTypePtr = &repairType;
	unit.TypePtr = &strengthType;
	unit.Health = 1;
	Check("CanBeRepaired: not a building", !unit.TechnoClass::CanBeRepaired() && unit.TechnoTypeAsked == 0);
}

void TestElevation(World & world)
{
	world.Reset();
	RulesClass & rules = *RulesClass::Instance;
	int const savedIncrement = rules.ElevationIncrement;
	double const savedBonus = rules.ElevationIncrementBonus;
	double const savedCap = rules.ElevationBonusCap;
	int const savedLowest = MapClass::Instance.LowestLevel;
	MapClass::Instance.LowestLevel = 1; // below 13: answered as it is (0x588990)
	int const height = InitialValues::g_b0eb34;

	Probe techno(AbstractType::Unit);
	techno.Coords = CoordStruct{5 * 256 + 17, 6 * 256 + 255, 0};
	CellClass & cell = world.At(5, 6);
	cell.Level = 7;
	rules.ElevationIncrement = 2;
	rules.ElevationIncrementBonus = 0.5;
	rules.ElevationBonusCap = 10.0;
	// The expected root through Math::sqrt (0x4CAC40, separately verified).
	auto expected = [](int range, int rise) {
		int const sum = static_cast<int>(static_cast<unsigned>(range) * static_cast<unsigned>(range)
			+ static_cast<unsigned>(rise) * static_cast<unsigned>(rise));
		return FPU::Ftol(Math::sqrt(static_cast<double>(sum)));
	};
	// (7 - 1) / 2 = 3 levels, 1.5, chopped 1: 256 across, 7 levels up.
	CheckIs("GetElevationBonusDistance: three levels", techno.TechnoClass::GetElevationBonusDistance(),
		expected(256, 7 * height));
	// Capped: 3 * 4.0 = 12 over 2.5: 2 (chopped).
	rules.ElevationIncrementBonus = 4.0;
	rules.ElevationBonusCap = 2.5;
	CheckIs("GetElevationBonusDistance: capped", techno.TechnoClass::GetElevationBonusDistance(),
		expected(512, 7 * height));
	// Equal to the cap: the cap (the same value).
	rules.ElevationBonusCap = 12.0;
	CheckIs("GetElevationBonusDistance: at the cap", techno.TechnoClass::GetElevationBonusDistance(),
		expected(12 << 8, 7 * height));
	// The division toward zero: (7 - 1) / 4 = 1; a negative increment
	// gives -1 levels, a negative bonus below the cap.
	rules.ElevationIncrement = 4;
	rules.ElevationIncrementBonus = 3.0;
	CheckIs("GetElevationBonusDistance: one level", techno.TechnoClass::GetElevationBonusDistance(),
		expected(3 << 8, 7 * height));
	rules.ElevationIncrement = -4;
	CheckIs("GetElevationBonusDistance: a negative increment", techno.TechnoClass::GetElevationBonusDistance(),
		expected(-3 * 256, 7 * height));
	rules.ElevationIncrement = 2;
	// The cell's own level for the rise, even below the lowest.
	cell.Level = -2;
	CheckIs("GetElevationBonusDistance: a negative level", techno.TechnoClass::GetElevationBonusDistance(),
		expected(-1 * 256 * 3, -2 * height));
	cell.Level = 7;
	// An unordered bonus (an increment bonus that overflowed to infinity,
	// times zero levels) is kept: ftol of NaN is 0x80000000, and << 8
	// leaves 0 across.
	cell.Level = 1;
	rules.ElevationIncrementBonus = std::numeric_limits<double>::infinity();
	rules.ElevationBonusCap = 2.5;
	CheckIs("GetElevationBonusDistance: a NaN bonus is kept", techno.TechnoClass::GetElevationBonusDistance(),
		expected(0, height));
	// Infinity itself (one level) is above the cap.
	cell.Level = 3;
	CheckIs("GetElevationBonusDistance: infinity is capped", techno.TechnoClass::GetElevationBonusDistance(),
		expected(512, 3 * height));
	cell.Level = 7;
	rules.ElevationIncrementBonus = 0.5;
	rules.ElevationBonusCap = 10.0;

	techno.InAir = true;
	CheckIs("GetElevationBonusDistance: in the air", techno.TechnoClass::GetElevationBonusDistance(), 0);
	techno.InAir = false;
	rules.ElevationIncrement = 0;
	CheckIs("GetElevationBonusDistance: no increment", techno.TechnoClass::GetElevationBonusDistance(), 0);

	cell.Level = 0;
	rules.ElevationIncrement = savedIncrement;
	rules.ElevationIncrementBonus = savedBonus;
	rules.ElevationBonusCap = savedCap;
	MapClass::Instance.LowestLevel = savedLowest;
}

void TestGetWeapon()
{
	UnitTypeClass & type = *new UnitTypeClass();
	Probe techno(AbstractType::Unit);
	techno.TechnoTypePtr = &type;
	static WeaponTypeClass * const marker = reinterpret_cast<WeaponTypeClass *>(0x1234);
	Check("GetWeapon: -1 is null", techno.TechnoClass::GetWeapon(-1) == nullptr && techno.TechnoTypeAsked == 0);
	techno.Veterancy.Veterancy = 1.0f;
	Check("GetWeapon: a veteran, the plain weapon", techno.TechnoClass::GetWeapon(1) == &type.Weapon[1]
		&& techno.TechnoTypeAsked == 1);
	techno.Veterancy.Veterancy = 2.0f;
	techno.TechnoTypeAsked = 0;
	type.EliteWeapon[1].WeaponType = nullptr;
	Check("GetWeapon: elite without an elite weapon, the plain one, the type asked twice",
		techno.TechnoClass::GetWeapon(1) == &type.Weapon[1] && techno.TechnoTypeAsked == 2);
	type.EliteWeapon[1].WeaponType = marker;
	techno.TechnoTypeAsked = 0;
	Check("GetWeapon: elite with one, the elite weapon", techno.TechnoClass::GetWeapon(1) == &type.EliteWeapon[1]
		&& techno.TechnoTypeAsked == 1);
	Check("GetWeapon: elite, index 0", techno.TechnoClass::GetWeapon(0) == &type.Weapon[0]);
	type.EliteWeapon[1].WeaponType = nullptr;
}

void TestDisguiseAs()
{
	Probe techno(AbstractType::Infantry);
	FakeObject target(AbstractType::Unit);
	Unsorted::CurrentFrame = 345;
	calls.clear();
	techno.TechnoClass::DisguiseAs(&target);
	Check("DisguiseAs: disguised at this frame, then slot 295", techno.Disguised && techno.DisguiseCreationFrame == 345
		&& calls == std::vector<std::string>{"flash"});
	techno.Disguised = false;
	techno.DisguiseCreationFrame = 7;
	calls.clear();
	techno.TechnoClass::DisguiseAs(nullptr);
	Check("DisguiseAs: null, only slot 295", !techno.Disguised && techno.DisguiseCreationFrame == 7
		&& calls == std::vector<std::string>{"flash"});
}

void TestClearlyVisible()
{
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	SessionClass::Instance.GameMode = 1; // the player's house is CurrentPlayer
	static HouseClass me;
	static HouseClass them;
	me.ArrayIndex = 2;
	them.ArrayIndex = 3;
	HouseClass::CurrentPlayer = &me;
	CellClass cell;
	Probe techno(AbstractType::Infantry);
	techno.CellAnswer = &cell;
	Unsorted::CurrentFrame = 1000;

	// Theirs, the blink timer running: true without asking anything.
	techno.Owner = &them;
	techno.DisguiseBlinkTimer.StartTime = 995;
	techno.DisguiseBlinkTimer.TimeLeft = 10;
	techno.DisguisedAnswer = true;
	calls.clear();
	Check("IsClearlyVisibleTo: blinking, not the player's", techno.TechnoClass::IsClearlyVisibleTo(&me) && calls.empty());
	// The timer stopped (start -1) with time left counts too.
	techno.DisguiseBlinkTimer.StartTime = -1;
	techno.DisguiseBlinkTimer.TimeLeft = 1;
	Check("IsClearlyVisibleTo: a stopped timer with time left", techno.TechnoClass::IsClearlyVisibleTo(&me));
	// Run out: the cell's disguise sensors for the house asked.
	techno.DisguiseBlinkTimer.StartTime = 990;
	techno.DisguiseBlinkTimer.TimeLeft = 10;
	cell.DisguiseSensorsOfHouses[2] = 0;
	cell.DisguiseSensorsOfHouses[3] = 1;
	calls.clear();
	Check("IsClearlyVisibleTo: run out, disguised, not sensed by me", !techno.TechnoClass::IsClearlyVisibleTo(&me));
	Check("IsClearlyVisibleTo: slot 111 before slot 49", calls == std::vector<std::string>{"cell", "disguised"});
	Check("IsClearlyVisibleTo: sensed by them", techno.TechnoClass::IsClearlyVisibleTo(&them));
	cell.DisguiseSensorsOfHouses[2] = 0x8000; // negative as a short
	Check("IsClearlyVisibleTo: a negative count is no sensor", !techno.TechnoClass::IsClearlyVisibleTo(&me));
	cell.DisguiseSensorsOfHouses[2] = 0;
	techno.DisguiseBlinkTimer.TimeLeft = 0;
	techno.DisguiseBlinkTimer.StartTime = -1;
	Check("IsClearlyVisibleTo: no time left at all", !techno.TechnoClass::IsClearlyVisibleTo(&me));
	techno.DisguisedAnswer = false;
	calls.clear();
	Check("IsClearlyVisibleTo: not disguised", techno.TechnoClass::IsClearlyVisibleTo(&me)
		&& calls == std::vector<std::string>{"cell", "disguised"});
	techno.DisguisedAnswer = true;
	techno.CellAnswer = nullptr;
	Check("IsClearlyVisibleTo: no cell", techno.TechnoClass::IsClearlyVisibleTo(&me));
	techno.CellAnswer = &cell;

	// Mine and disguised: the blink phase, the timer even running.
	techno.Owner = &me;
	techno.DisguiseBlinkTimer.StartTime = -1;
	techno.DisguiseBlinkTimer.TimeLeft = 50;
	struct Phase
	{
		int Since;
		bool Expected;
	};
	Phase const phases[] = {
		{0, true}, {7, true}, {8, false}, {30, false}, {55, false}, {56, true}, {191, true}, {192, true},
		{199, true}, {256 + 8, false}, {256 + 7, true}, {-100, true}, {-248, true}, {-56, true}, {-65, true},
	};
	for (Phase const & p : phases) {
		techno.DisguiseCreationFrame = 1000 - p.Since;
		calls.clear();
		std::string const what = "IsClearlyVisibleTo: mine, " + std::to_string(p.Since) + " frames since";
		Check(what.c_str(), techno.TechnoClass::IsClearlyVisibleTo(&them) == p.Expected
			&& calls == std::vector<std::string>{"disguised"});
	}
	// Mine, not disguised: slot 111, slot 49 again, true.
	techno.DisguisedAnswer = false;
	calls.clear();
	Check("IsClearlyVisibleTo: mine, not disguised", techno.TechnoClass::IsClearlyVisibleTo(&them)
		&& calls == std::vector<std::string>{"disguised", "cell", "disguised"});

	techno.Owner = nullptr;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
}

// Library Delta 4 (Phobos 0.4): DisguiseBlinkingVisibility= (who sees a
// disguise blink) and UseDisguiseMovementSpeed= (the disguise's Speed=).
void TestDelta4Disguise()
{
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	SessionClass::Instance.GameMode = 1;
	static HouseClass me;
	static HouseClass them;
	me.ArrayIndex = 2;
	them.ArrayIndex = 3;
	HouseClass::CurrentPlayer = &me;
	CellClass cell;
	Probe techno(AbstractType::Infantry);
	techno.CellAnswer = &cell;
	techno.DisguisedAnswer = true;
	Unsorted::CurrentFrame = 1000;
	techno.DisguiseBlinkTimer.StartTime = -1;
	techno.DisguiseBlinkTimer.TimeLeft = 0;
	techno.DisguiseCreationFrame = 1000 - 30; // a hidden phase
	int const shownSince = 1000 - 100;      // a shown phase
	CCINIClass ini;
	auto read = [&](char const * value) {
		ini.WriteString("General", "DisguiseBlinkingVisibility", value);
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Read_General(&ini);
	};
	auto visible = [&](HouseClass & owner, int since) {
		techno.Owner = &owner;
		techno.DisguiseCreationFrame = since;
		return techno.TechnoClass::IsClearlyVisibleTo(&me);
	};
	read("owner");
	Check("delta4 owner: mine blinks (hidden phase)", !visible(me, 970) && visible(me, shownSince));
	Check("delta4 owner: theirs never shown", !visible(them, 970) && !visible(them, shownSince));
	read("enemies");
	Check("delta4 enemies: theirs blinks", !visible(them, 970) && visible(them, shownSince));
	Check("delta4 enemies: mine does not blink (unsensed: the disguise)", !visible(me, shownSince));
	read("none");
	Check("delta4 none: mine does not blink", !visible(me, shownSince));
	read("all");
	Check("delta4 all: both", visible(me, shownSince) && visible(them, shownSince));
	read("team");
	Check("delta4 team: mine, not theirs", visible(me, shownSince) && !visible(them, shownSince));
	read("nonsense");
	Check("delta4 an unknown word: the default (owner)", visible(me, shownSince) && !visible(them, shownSince));
	// A campaign: a house the player controls is the player's own.
	SessionClass::Instance.GameMode = 0;
	them.IsInPlayerControl = true;
	read("owner");
	Check("delta4 campaign: a player-controlled house's blinks", visible(them, shownSince));
	them.IsInPlayerControl = false;
	SessionClass::Instance.GameMode = 1;

	// UseDisguiseMovementSpeed=.
	static InfantryTypeClass * const spy = new InfantryTypeClass("D4DSPY");
	static InfantryTypeClass * const guise = new InfantryTypeClass("D4DGUISE");
	spy->Speed = 4;
	guise->Speed = 9;
	techno.TechnoTypePtr = spy;
	techno.Disguise = guise;
	techno.Disguised = true;
	Check("delta4 no key: its own speed", techno.TechnoClass::GetDefaultSpeed() == 4);
	ini.WriteString("D4DSPY", "UseDisguiseMovementSpeed", "yes");
	read("owner");
	Library::Read_Techno_Type(spy, &ini);
	Check("UseDisguiseMovementSpeed: the disguise's", techno.TechnoClass::GetDefaultSpeed() == 9);
	techno.DisguisedAnswer = false; // the probe's IsDisguised
	Check("UseDisguiseMovementSpeed: undisguised, its own", techno.TechnoClass::GetDefaultSpeed() == 4);
	techno.DisguisedAnswer = true;
	static TerrainTypeClass * const tree = new TerrainTypeClass("D4DTREE");
	techno.Disguise = tree;
	Check("UseDisguiseMovementSpeed: a tree, its own", techno.TechnoClass::GetDefaultSpeed() == 4);
	techno.Disguise = guise;
	Library::Clear();
	Check("out of the series: its own", techno.TechnoClass::GetDefaultSpeed() == 4);
	techno.Disguise = nullptr;
	techno.Disguised = false;
	techno.TechnoTypePtr = nullptr;

	techno.Owner = nullptr;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
}

void TestGuard()
{
	Probe techno(AbstractType::Unit);
	FakeObject someone(AbstractType::Unit);
	techno.ArchiveTarget = &someone;
	calls.clear();
	techno.TechnoClass::Guard();
	Check("Guard: destination (null, true), target null, archive cleared, mission 5",
		calls == std::vector<std::string>{"destination null 1 archive set", "target null archive set",
			"mission 5 archive null"});
	Check("Guard: the archive cleared", techno.ArchiveTarget == nullptr);
}

void TestExitedOpenTopped()
{
	FakeTechno transport;
	FakeTechno passenger;
	passenger.InOpenToppedTransport = true;
	transport.InOpenToppedTransport = true;
	transport.TechnoClass::ExitedOpenTopped(&passenger);
	Check("ExitedOpenTopped: the passenger's flag cleared", !passenger.InOpenToppedTransport);
	Check("ExitedOpenTopped: not the transport's", transport.InOpenToppedTransport);
	transport.TechnoClass::ExitedOpenTopped(nullptr);
	Check("ExitedOpenTopped: null", transport.InOpenToppedTransport);
}

} // namespace

int main()
{
	static World world;
	TestBunkerSlots();
	TestRadioDestructor();
	TestNavalTargeting();
	TestCanBeRepaired();
	TestElevation(world);
	TestGetWeapon();
	TestDisguiseAs();
	TestClearlyVisible();
	TestDelta4Disguise();
	TestGuard();
	TestExitedOpenTopped();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
