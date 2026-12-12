// FootClass's functions of wave 27, batch b13: the speed setter, the
// locomotor forwarders, the drop pod ride, the ore and dock searches, the
// paralysis check, the overpowerable neighbour and the mega mission (the
// attack-move) family. Expected values by hand from the disassembly; each
// case names what it reads. Every body is called by its qualified name on a
// foot whose slots record into one log, so the calls a body makes, their
// arguments and their order are seen.
// VERIFIES 0x4D3710
// VERIFIES 0x4D4FC0
// VERIFIES 0x4D55C0
// VERIFIES 0x4D55F0
// VERIFIES 0x4D9C10
// VERIFIES 0x4DB0A0
// VERIFIES 0x4DB8A0
// VERIFIES 0x4DC030
// VERIFIES 0x4DCFE0
// VERIFIES 0x4DE770
// VERIFIES 0x4DEE50
// VERIFIES 0x4DF1A0
// VERIFIES 0x4DF1C0
// VERIFIES 0x4DF1D0
// VERIFIES 0x4DF1E0
// VERIFIES 0x4DF1F0
// VERIFIES 0x4DF280
// VERIFIES 0x4DF310
// VERIFIES 0x4DF320
// VERIFIES 0x4DF4B0
#include "fakes.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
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

using Log = std::vector<std::string>;
Log events;

std::string Text(char const * format, long a = 0, long b = 0, long c = 0)
{
	char buffer[128];
	std::snprintf(buffer, sizeof buffer, format, a, b, c);
	return buffer;
}

// Names for the objects the log mentions.
std::string NameOf(void const * object);

// A foot whose slots record. GetCurrentMission (slot 97) answers the
// queued answers in turn, then Current.
class Foot : public FakeFoot
{
public:
	Mission GetCurrentMission() const override
	{
		events.push_back("mission?");
		if (Next < Answers.size()) {
			return Answers[Next++];
		}
		return Current;
	}
	void SetTarget(AbstractClass * target) override { events.push_back("target " + NameOf(target)); }
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		events.push_back("destination " + NameOf(destination) + (unknown ? " 1" : " 0"));
	}
	void QueueMission(Mission mission, bool start) override
	{
		events.push_back(Text("queue %ld %ld", static_cast<long>(mission), start ? 1 : 0));
	}
	void ClearMegaMissionData() override { events.push_back("clear mega"); }
	bool ContinueMegaMission() override
	{
		events.push_back("continue mega");
		return ContinueAnswer;
	}
	CellStruct * ScanForTiberium(CellStruct * result, int range, int unknown) const override
	{
		events.push_back(Text("scan %ld %ld", range, unknown));
		*result = Ore;
		return result;
	}
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		events.push_back("coords");
		*result = Coords;
		return result;
	}
	CellStruct * GetMapCoords(CellStruct * result) const override
	{
		events.push_back("map coords");
		*result = Here;
		return result;
	}
	BuildingClass * FindCloserDockBuilding(BuildingTypeClass * type, int unknown2, int unknown3,
		int * distance) const override
	{
		events.push_back(Text("closer dock %ld %ld %ld", unknown2, unknown3, *distance));
		DockTypeAsked = type;
		DistanceAsked = distance;
		return Dock;
	}

	Mission Current = Mission::None;
	std::vector<Mission> Answers;
	mutable std::size_t Next = 0;
	bool ContinueAnswer = true;
	CellStruct Ore{0, 0};
	CoordStruct Coords{0, 0, 0};
	CellStruct Here{0, 0};
	BuildingClass * Dock = nullptr;
	mutable BuildingTypeClass * DockTypeAsked = nullptr;
	mutable int * DistanceAsked = nullptr;
};

// An object answering chosen coordinates (slot 18).
class Spot : public FakeObject
{
public:
	explicit Spot(CoordStruct coords) : Coords(coords) {}
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		events.push_back("coords of " + NameOf(this));
		*result = Coords;
		return result;
	}
	CoordStruct Coords;
};

// A locomotor whose slots record.
class Loco : public FakeLocomotion
{
public:
	explicit Loco(char const * name) : Name(name) {}
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override { events.push_back(Text("move to %ld %ld %ld", to.X, to.Y, to.Z)); }
	bool OPENYR_SYSTEM_CALL Is_Moving() override
	{
		events.push_back("is moving");
		return Moving;
	}
	void OPENYR_SYSTEM_CALL Stop_Moving() override { events.push_back("stop moving"); }
	int OPENYR_SYSTEM_CALL Can_Enter_Cell(CellStruct cell) override
	{
		events.push_back(Text("can enter %ld %ld", cell.X, cell.Y));
		return EnterAnswer;
	}
	int OPENYR_SYSTEM_CALL Z_Gradient() override
	{
		events.push_back("z gradient");
		return Gradient;
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override
	{
		events.push_back(Name + " addref");
		return static_cast<unsigned long>(++References);
	}
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		events.push_back(Name + " release");
		return static_cast<unsigned long>(--References);
	}
	int OPENYR_SYSTEM_CALL Link_To_Object(void * object) override
	{
		events.push_back(Name + " linked to " + NameOf(object));
		return 0;
	}
	std::string Name;
	bool Moving = false;
	int EnterAnswer = 0;
	int Gradient = 0;
	int References = 0;
};

// The drop pod stand-in: a locomotor that answers IPiggyback.
class Pod : public Loco, public IPiggyback
{
public:
	Pod() : Loco("pod") {}
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		if (Platform_SameId(interfaceId, LocomotionClass::IID_IPiggyback)) {
			events.push_back("pod asked for IPiggyback");
			*out = static_cast<IPiggyback *>(this);
			AddRef();
			return 0;
		}
		return LocomotionClass::QueryInterface(interfaceId, out);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return Loco::AddRef(); }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return Loco::Release(); }
	long OPENYR_SYSTEM_CALL Begin_Piggyback(ILocomotion * pointer) override
	{
		events.push_back("piggyback on " + NameOf(pointer));
		return 0;
	}
	long OPENYR_SYSTEM_CALL End_Piggyback(ILocomotion **) override { return 0; }
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override { return false; }
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID *) override { return 0; }
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override { return false; }
};

Foot * TheFoot = nullptr;
Spot * Near = nullptr;
Spot * Far = nullptr;
Loco * Old = nullptr;
Pod * ThePod = nullptr;

std::string NameOf(void const * object)
{
	if (object == nullptr) {
		return "null";
	}
	if (object == TheFoot || object == static_cast<AbstractClass const *>(TheFoot)) {
		return "foot";
	}
	if (object == Near) {
		return "near";
	}
	if (object == Far) {
		return "far";
	}
	if (object == Old || object == static_cast<LocomotionClass const *>(Old) || object == static_cast<ILocomotion const *>(Old)) {
		return "old";
	}
	if (object == static_cast<LocomotionClass const *>(ThePod) || object == static_cast<ILocomotion const *>(ThePod)) {
		return "pod";
	}
	if (object == &MapClass::InvalidCell) {
		return Text("cell %ld %ld", MapClass::InvalidCell.MapCoords.X, MapClass::InvalidCell.MapCoords.Y);
	}
	CellClass const * const cell = static_cast<CellClass const *>(object);
	return Text("map cell %ld %ld", cell->MapCoords.X, cell->MapCoords.Y);
}

bool Same(Log const & expected)
{
	bool const ok = events == expected;
	if (!ok) {
		std::printf("  log:");
		for (std::string const & line : events) {
			std::printf(" [%s]", line.c_str());
		}
		std::printf("\n");
	}
	events.clear();
	return ok;
}

// The map: every cell null (GetCellAt then answers MapClass::InvalidCell
// with the asked coordinates), a few real ones put in.
std::vector<CellClass *> Cells(0x40000, nullptr);

void UseMap()
{
	MapClass::Instance.Cells.Items = Cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
}

void DropMap()
{
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
}

// 0x4D3710: fld [arg]; fcomp 1.0 (0x7E1718); C0 clear (not below, ordered)
// stores 1.0 (0x3FF00000:0). Else fcomp 0.0 (0x7E2800); C0 or C3 (below,
// equal or unordered) stores +0.0 (0:0). Else the argument's two dwords.
void TestSpeed()
{
	Foot foot;
	struct Case
	{
		double In;
		double Out;
	};
	double const nan = std::numeric_limits<double>::quiet_NaN();
	double const inf = std::numeric_limits<double>::infinity();
	double const tiny = std::numeric_limits<double>::denorm_min();
	Case const cases[] = {
		{2.0, 1.0},
		{1.0, 1.0},           // not below 1.0
		{inf, 1.0},
		{0.75, 0.75},
		{tiny, tiny},         // above zero
		{0.0, 0.0},
		{-0.0, 0.0},          // equal to zero: +0.0 stored, not the argument
		{-1.0, 0.0},
		{-inf, 0.0},
		{nan, 0.0},           // unordered: both compares set C0 and C3
	};
	for (Case const & each : cases) {
		foot.SpeedPercentage = 0.5;
		foot.FootClass::SetSpeedPercentage(each.In);
		Check("speed: the stored value", foot.SpeedPercentage == each.Out && !std::signbit(foot.SpeedPercentage));
	}
	foot.FootClass::SetSpeedPercentage(1.0 - 1e-12);
	Check("speed: just below 1 kept", foot.SpeedPercentage == 1.0 - 1e-12);
}

// The locomotor forwarders (the holder at +0x674).
void TestLocomotor()
{
	Foot foot;
	TheFoot = &foot;
	Loco loco("loco");
	events.clear();

	// 0x4DB0A0: no locomotor 2; else slot 15 (+0x3C) answered.
	Check("z gradient: none, 2", foot.FootClass::GetZGradient() == 2 && Same({}));
	foot.Locomotor = &loco;
	loco.Gradient = -7;
	Check("z gradient: the locomotor's", foot.FootClass::GetZGradient() == -7 && Same({"z gradient"}));

	// 0x4D9C10: 0 without a locomotor or without the last argument (the
	// cell is not read); else slot 7 (+0x1C) with the destination's
	// MapCoords (+0x24), its answer as it is.
	CellClass cell;
	cell.MapCoords = CellStruct{12, -3};
	CellClass other;
	other.MapCoords = CellStruct{1, 1};
	loco.EnterAnswer = 5;
	Check("occupied: no alt, 0, the cell not read",
		foot.FootClass::IsCellOccupied(nullptr, FacingType::East, 3, nullptr, false) == 0 && Same({}));
	Check("occupied: the locomotor's answer for the destination",
		foot.FootClass::IsCellOccupied(&cell, FacingType::South, 1, &other, true) == 5 && Same({"can enter 12 -3"}));
	foot.Locomotor = nullptr;
	Check("occupied: no locomotor, 0", foot.FootClass::IsCellOccupied(nullptr, FacingType::North, 0, nullptr, true) == 0
		&& Same({}));
	foot.Locomotor = &loco;

	// 0x4D55F0: the coordinates copied, slot 17 (+0x44) with them, then
	// slot 4 (+0x10); its byte as a bool (neg al; sbb; neg).
	CoordStruct const to{100, -200, 300};
	loco.Moving = false;
	Check("move to: not moving", !foot.FootClass::MoveTo(&to) && Same({"move to 100 -200 300", "is moving"}));
	loco.Moving = true;
	Check("move to: moving", foot.FootClass::MoveTo(&to) && Same({"move to 100 -200 300", "is moving"}));

	// 0x4D55C0: slot 18 (+0x48), once.
	foot.FootClass::StopMoving();
	Check("stop moving: the locomotor told", Same({"stop moving"}));

	if constexpr (Fixes::Enabled) {
		// FIX FootMoveNoLocomotor, FootStopNoLocomotor: the executable
		// raises E_POINTER for a foot without a locomotor.
		foot.Locomotor = nullptr;
		Check("fix: move to without a locomotor", !foot.FootClass::MoveTo(&to) && Same({}));
		foot.FootClass::StopMoving();
		Check("fix: stop without a locomotor", Same({}));
	}
	foot.Locomotor = nullptr;
	TheFoot = nullptr;
}

// 0x4DB8A0: the old locomotor held (AddRef), the drop pod made
// (0x41C250, context 7), linked to the foot (slot 3), asked for
// IPiggyback (0x45AF20), told to ride on the old one (slot 3 of
// IPiggyback), put in the holder (AddRef the new, Release the old), then
// the three local holders let go in the order piggyback, pod, old.
void TestDropPod()
{
	// The id the executable passes: the 16 bytes at 0x7E9A70 (read out of
	// the executable: 4527584a3998d111b70900a024ddafd1).
	ClassID const podId{0x4A582745u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	Platform_ClearComClasses();
	Platform_RegisterComClass(podId, [](ClassID const & interfaceId, void ** out) -> long {
		events.push_back("pod made");
		return ThePod->QueryInterface(interfaceId, out);
	});

	Foot foot;
	TheFoot = &foot;
	Loco old("old");
	Old = &old;
	old.References = 1; // the foot's
	Pod pod;
	ThePod = &pod;
	foot.Locomotor = &old;
	events.clear();
	foot.FootClass::RideDropPod();
	Check("drop pod: the steps", Same({
		"old addref",            // the local holder of the old locomotor
		"pod made",              // 0x41C250: CoCreateInstance for IUnknown (QueryInterface's AddRef)
		"pod addref",
		"pod addref",            // QueryInterface for ILocomotion into the holder
		"pod release",           // the IUnknown reference dropped
		"pod linked to foot",    // ILocomotion slot 3
		"pod asked for IPiggyback", // 0x45AF20
		"pod addref",
		"piggyback on old",      // IPiggyback slot 3 with the old locomotor
		"pod addref",            // the foot's holder takes the pod
		"old release",           // and lets the old one go
		"pod release",           // the piggyback holder
		"pod release",           // the pod holder
		"old release",           // the old locomotor's holder
	}));
	Check("drop pod: the foot rides the pod", foot.Locomotor == &pod);
	Check("drop pod: the pod held once, the foot's old reference dropped", pod.References == 1 && old.References == 0);

	// No locomotor before: nothing held, the pod rides on null, nothing
	// released but the pod's local holders.
	Pod second;
	ThePod = &second;
	foot.Locomotor = nullptr;
	events.clear();
	foot.FootClass::RideDropPod();
	Check("drop pod from none: the steps", Same({
		"pod made",
		"pod addref",
		"pod addref",
		"pod release",
		"pod linked to foot",
		"pod asked for IPiggyback",
		"pod addref",
		"piggyback on null",
		"pod addref",
		"pod release",
		"pod release",
	}));
	Check("drop pod from none: the pod held once", foot.Locomotor == &second && second.References == 1);
	foot.Locomotor = nullptr;
	Platform_ClearComClasses();
	ThePod = nullptr;
	Old = nullptr;
	TheFoot = nullptr;
}

// 0x4DC030: slot 97 (+0x184) asked once; Hunt (15) drops the target
// (slot 242, +0x3C8, with 0) then the destination (slot 288, +0x480, with
// 0 and 1).
void TestHuntEnd()
{
	Foot foot;
	TheFoot = &foot;
	foot.Current = Mission::Hunt;
	events.clear();
	foot.FootClass::vt_entry_4F4();
	Check("hunt ends: target, then destination", Same({"mission?", "target null", "destination null 1"}));
	for (Mission const other : {Mission::Guard, Mission::Attack, Mission::None, Mission::Area_Guard}) {
		foot.Current = other;
		foot.FootClass::vt_entry_4F4();
		Check("hunt ends: other missions untouched", Same({"mission?"}));
	}
	TheFoot = nullptr;
}

// 0x4DCFE0: a destination (+0x5A4) answers 0 with nothing asked. Else
// slot 206 (+0x338) with the result buffer, the range and the flag; the
// cell equal to 0x8B3D88's word pair answers 0; the foot's coordinates
// (slot 18) divided by 256 toward zero (cdq; and edx, 0xFF; add; sar 8),
// compared as words: the same cell answers 1; else slot 288 with the
// map's cell (0x5657A0) and 1, answer 0.
void TestTiberium()
{
	UseMap();
	CellClass ore;
	ore.MapCoords = CellStruct{40, 41};
	Cells[41 * 0x200 + 40] = &ore;
	Foot foot;
	TheFoot = &foot;
	Spot somewhere(CoordStruct{0, 0, 0});
	Near = &somewhere;
	events.clear();

	foot.Destination = &somewhere;
	Check("ore: a destination answers false", !foot.FootClass::MoveToTiberium(5, true) && Same({}));
	foot.Destination = nullptr;

	foot.Ore = Jumpjet_NoCell;
	Check("ore: none found", !foot.FootClass::MoveToTiberium(5, true) && Same({"scan 5 1"}));
	CellStruct const saved = Jumpjet_NoCell;
	// Only both words equal mean none: X alone equal goes on.
	foot.Ore = CellStruct{saved.X, static_cast<short>(saved.Y + 1)};
	foot.Coords = CoordStruct{saved.X * 256, (saved.Y + 1) * 256 + 255, 0};
	Check("ore: X alone equal is a cell", foot.FootClass::MoveToTiberium(2, false) && Same({"scan 2 0", "coords"}));

	foot.Ore = CellStruct{40, 41};
	foot.Coords = CoordStruct{40 * 256 + 255, 41 * 256, 99};
	Check("ore: already there", foot.FootClass::MoveToTiberium(7, false) && Same({"scan 7 0", "coords"}));
	foot.Coords = CoordStruct{40 * 256 - 1, 41 * 256, 0};
	Check("ore: elsewhere, the cell is the destination", !foot.FootClass::MoveToTiberium(7, false)
		&& Same({"scan 7 0", "coords", "destination map cell 40 41 1"}));

	// Toward zero: -255 leptons is cell 0 (a floor would give -1).
	foot.Ore = CellStruct{0, 3};
	foot.Coords = CoordStruct{-255, 3 * 256, 0};
	Check("ore: negative leptons round toward zero", foot.FootClass::MoveToTiberium(1, false)
		&& Same({"scan 1 0", "coords"}));
	foot.Ore = CellStruct{-1, 3};
	Check("ore: so -1 is elsewhere", !foot.FootClass::MoveToTiberium(1, false)
		&& Same({"scan 1 0", "coords", "destination cell -1 3 1"}));
	// Words: cell 0x10005 compares as 5.
	foot.Ore = CellStruct{5, 6};
	foot.Coords = CoordStruct{0x10005 * 256, 6 * 256, 0};
	Check("ore: the cell compared as words", foot.FootClass::MoveToTiberium(1, false) && Same({"scan 1 0", "coords"}));

	Cells[41 * 0x200 + 40] = nullptr;
	DropMap();
	Near = nullptr;
	TheFoot = nullptr;
}

// 0x4DE770: StartTime (+0x6A0) -1: TimeLeft (+0x6A8) != 0. Else
// elapsed = frame (0xA8ED84) - StartTime; elapsed < TimeLeft (signed)
// answers TimeLeft - elapsed != 0 (true), else false.
void TestParalysis()
{
	Foot foot;
	int const savedFrame = Unsorted::CurrentFrame;
	struct Case
	{
		int Start;
		int Left;
		int Frame;
		bool Paralyzed;
	};
	Case const cases[] = {
		{-1, 0, 500, false},
		{-1, 30, 500, true},
		{-1, -4, 500, true},        // never started: any value but 0
		{100, 30, 129, true},       // one frame left
		{100, 30, 130, false},      // run out exactly
		{100, 30, 200, false},
		{100, 30, 90, true},        // the frame before the start: elapsed -10 < 30
		{100, -5, 100, false},      // elapsed 0 not below -5
		{100, -5, 90, true},        // elapsed -10 below -5: -5 - -10 = 5
		{100, 0, 100, false},
	};
	for (Case const & each : cases) {
		foot.ParalysisTimer.StartTime = each.Start;
		foot.ParalysisTimer.TimeLeft = each.Left;
		Unsorted::CurrentFrame = each.Frame;
		Check("paralyzed: the timer's frames left", foot.FootClass::IsParalyzed() == each.Paralyzed);
	}
	Unsorted::CurrentFrame = savedFrame;
}

// 0x4DEE50: slot 331 (+0x52C) with the three arguments and a local
// distance of -1; its answer.
void TestDock()
{
	Foot foot;
	BuildingTypeClass type;
	FakeBuilding dock;
	foot.Dock = &dock;
	events.clear();
	Check("dock: the closer search's answer", foot.FootClass::FindNearestDockBuilding(&type, 3, -9) == &dock
		&& Same({"closer dock 3 -9 -1"}) && foot.DockTypeAsked == &type);
	foot.Dock = nullptr;
	Check("dock: none", foot.FootClass::FindNearestDockBuilding(nullptr, 0, 0) == nullptr && Same({"closer dock 0 0 -1"}));
}

// 0x4D4FC0: for each of the eight directions in turn: the foot's cell
// (slot 110, +0x1B8, asked anew each round) plus 0x89F688[direction] as
// words; the cell's building (0x47C520); one whose type is Overpowerable
// (+0x520, +0x1575) and whose owner (slot 15) is the foot's owner (slot
// 15) is the answer; none, null.
void TestOverpowerable()
{
	UseMap();
	bool const savedActive = Game::IsActive;
	Game::IsActive = true; // the cell's building is looked for only then
	HouseClass * const mine = reinterpret_cast<HouseClass *>(&Cells[1]);
	HouseClass * const theirs = reinterpret_cast<HouseClass *>(&Cells[2]);
	Foot foot;
	foot.Owner = mine;
	foot.Here = CellStruct{50, 60};

	BuildingTypeClass plain;
	BuildingTypeClass weak;
	weak.Overpowerable = true;
	CellClass cells[8];
	FakeBuilding buildings[8];
	// Direction 1 (north-east): plain and mine; 2 (east): weak and theirs;
	// 5 (south-west): weak and mine; 7 (north-west): weak and mine too.
	struct Placed
	{
		int Direction;
		BuildingTypeClass * Type;
		HouseClass * Owner;
	};
	Placed const placed[] = {{1, &plain, mine}, {2, &weak, theirs}, {5, &weak, mine}, {7, &weak, mine}};
	CellStruct const offsets[8] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};
	for (Placed const & each : placed) {
		CellStruct const at{static_cast<short>(50 + offsets[each.Direction].X),
			static_cast<short>(60 + offsets[each.Direction].Y)};
		CellClass & cell = cells[each.Direction];
		cell.MapCoords = at;
		FakeBuilding & building = buildings[each.Direction];
		building.Type = each.Type;
		building.Owner = each.Owner;
		cell.FirstObject = &building;
		Cells[at.Y * 0x200 + at.X] = &cell;
	}
	events.clear();
	Check("overpowerable: the first weak one of the owner", foot.FootClass::Adjacent_Overpowerable_Building() == &buildings[5]);
	Check("overpowerable: the cell asked once per direction tried",
		Same(Log(6, "map coords")));

	// Another owner: nothing; all eight directions asked.
	foot.Owner = reinterpret_cast<HouseClass *>(&Cells[3]);
	Check("overpowerable: none of the owner", foot.FootClass::Adjacent_Overpowerable_Building() == nullptr
		&& Same(Log(8, "map coords")));
	// The owner of the plain one only: still none.
	buildings[5].Owner = theirs;
	buildings[7].Owner = theirs;
	foot.Owner = mine;
	Check("overpowerable: a plain building is not", foot.FootClass::Adjacent_Overpowerable_Building() == nullptr);
	buildings[7].Owner = mine;
	Check("overpowerable: the last direction", foot.FootClass::Adjacent_Overpowerable_Building() == &buildings[7]);
	events.clear();

	// The game not active: GetBuilding finds nothing.
	Game::IsActive = false;
	Check("overpowerable: no building while inactive", foot.FootClass::Adjacent_Overpowerable_Building() == nullptr);
	Game::IsActive = true;
	events.clear();

	// The words wrap: from X 0x7FFF, east is X -0x8000, so the cell
	// (-0x8000, 70) is looked up: index 70 * 0x200 - 0x8000 = 0xC00, the
	// array's cell (0, 6). (Added as ints, X 0x8000 would be index 0x10C00.)
	CellClass wrapped;
	wrapped.MapCoords = CellStruct{0, 6};
	FakeBuilding beyond;
	beyond.Type = &weak;
	beyond.Owner = mine;
	wrapped.FirstObject = &beyond;
	Cells[0xC00] = &wrapped;
	foot.Here = CellStruct{0x7FFF, 70};
	Check("overpowerable: the words wrap", foot.FootClass::Adjacent_Overpowerable_Building() == &beyond
		&& Same(Log(3, "map coords")));
	Cells[0xC00] = nullptr;
	wrapped.FirstObject = nullptr;

	for (Placed const & each : placed) {
		Cells[cells[each.Direction].MapCoords.Y * 0x200 + cells[each.Direction].MapCoords.X] = nullptr;
		cells[each.Direction].FirstObject = nullptr;
	}
	Game::IsActive = savedActive;
	DropMap();
}

// The mega mission: MegaMission +0x5C4, MegaDestination +0x5C8,
// MegaTarget +0x5CC, the held-target byte +0x5D1.
void TestMegaFields()
{
	Foot foot;
	Spot cell(CoordStruct{0, 0, 0});
	// 0x4DF1A0: -1, 0, 0 and the byte 0; nothing else.
	foot.MegaMission = Mission::AttackMove;
	foot.MegaDestination = &cell;
	foot.MegaTarget = &cell;
	foot.AttackMoveTargetHeld = true;
	foot.unknown_5D0 = 0x5A;
	foot.Destination = &cell;
	events.clear();
	foot.FootClass::ClearMegaMissionData();
	Check("clear: the four fields", foot.MegaMission == Mission::None && foot.MegaDestination == nullptr
		&& foot.MegaTarget == nullptr && !foot.AttackMoveTargetHeld);
	Check("clear: nothing else", foot.unknown_5D0 == 0x5A && foot.Destination == &cell && Same({}));
	foot.Destination = nullptr;

	// 0x4DF1C0: MegaMission != -1. 0x4DF1E0: MegaMission. 0x4DF310:
	// MegaMission == 0x1D. 0x4DF1D0: the byte.
	struct Case
	{
		Mission Value;
		bool Have;
		bool AttackMove;
	};
	Case const cases[] = {
		{Mission::None, false, false},
		{Mission::Sleep, true, false},     // 0 is a mission
		{Mission::Attack, true, false},
		{Mission::AttackMove, true, true},
		{static_cast<Mission>(30), true, false},
		{static_cast<Mission>(-2), true, false},
	};
	for (Case const & each : cases) {
		foot.MegaMission = each.Value;
		Check("have mega", foot.FootClass::HaveMegaMission() == each.Have);
		Check("get mega", foot.FootClass::GetMegaMission() == each.Value);
		Check("mega is attack-move", foot.FootClass::MegaMissionIsAttackMove() == each.AttackMove);
	}
	foot.AttackMoveTargetHeld = true;
	Check("held target", foot.FootClass::HaveAttackMoveTarget());
	foot.AttackMoveTargetHeld = false;
	Check("no held target", !foot.FootClass::HaveAttackMoveTarget());
}

// 0x4DF1F0: the destination's coordinates (slot 18), else the target's,
// else -1, -1, -1; the result pointer answered.
// 0x4DF280: a target: its coordinates to a cell (toward zero), the map's
// cell (0x5657A0) as the destination, the target cleared; no target: both
// cleared.
void TestMegaPlaces()
{
	UseMap();
	Foot foot;
	Spot near(CoordStruct{11, -12, 13});
	Spot far(CoordStruct{-21, 22, -23});
	Near = &near;
	Far = &far;
	events.clear();

	CoordStruct where{5, 5, 5};
	foot.MegaDestination = &near;
	foot.MegaTarget = &far;
	Check("attack-move coords: the destination's", foot.FootClass::GetAttackMoveCoords(&where) == &where
		&& where == CoordStruct{11, -12, 13} && Same({"coords of near"}));
	foot.MegaDestination = nullptr;
	Check("attack-move coords: the target's", foot.FootClass::GetAttackMoveCoords(&where) == &where
		&& where == CoordStruct{-21, 22, -23} && Same({"coords of far"}));
	foot.MegaTarget = nullptr;
	Check("attack-move coords: none", foot.FootClass::GetAttackMoveCoords(&where) == &where
		&& where == CoordStruct{-1, -1, -1} && Same({}));

	CellClass cell;
	cell.MapCoords = CellStruct{3, 4};
	Cells[4 * 0x200 + 3] = &cell;
	far.Coords = CoordStruct{3 * 256 + 255, 4 * 256, 77};
	foot.MegaTarget = &far;
	foot.MegaDestination = &near;
	foot.FootClass::Mega_Target_To_Cell();
	Check("target to cell: the target's cell", foot.MegaDestination == &cell && foot.MegaTarget == nullptr
		&& Same({"coords of far"}));
	// Toward zero: X -255 is column 0, Y -257 row -1 (off the map: the
	// invalid cell with those coordinates).
	far.Coords = CoordStruct{-255, -257, 0};
	foot.MegaTarget = &far;
	foot.FootClass::Mega_Target_To_Cell();
	Check("target to cell: toward zero", foot.MegaDestination == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords == CellStruct{0, -1} && foot.MegaTarget == nullptr);
	events.clear();
	foot.MegaDestination = &near;
	foot.FootClass::Mega_Target_To_Cell();
	Check("target to cell: no target, both cleared", foot.MegaDestination == nullptr && foot.MegaTarget == nullptr
		&& Same({}));
	Cells[4 * 0x200 + 3] = nullptr;
	Near = nullptr;
	Far = nullptr;
	DropMap();
}

// 0x4DF320: the held byte cleared first; a destination: slot 122
// (+0x1E8) with Move (2) and 1, slot 288 with the destination and 1,
// answer 1; a target: slot 122 with Attack (1) and 1, slot 242 with it,
// answer 1; neither: slot 298 (+0x4A8), answer 0.
// 0x4DF4B0: not AttackMove (0x1D): 0, nothing asked. Held: the byte
// cleared, slot 306 (+0x4C8) answered. Else slot 97 asked; Guard (5)
// continues; else asked again; Guard continues; else slot 298, answer 0.
void TestMegaRun()
{
	Foot foot;
	TheFoot = &foot;
	Spot near(CoordStruct{0, 0, 0});
	Spot far(CoordStruct{0, 0, 0});
	Near = &near;
	Far = &far;
	events.clear();

	foot.MegaDestination = &near;
	foot.MegaTarget = &far;
	foot.AttackMoveTargetHeld = true;
	Check("continue: move to the destination", foot.FootClass::ContinueMegaMission()
		&& Same({"queue 2 1", "destination near 1"}) && !foot.AttackMoveTargetHeld);
	foot.MegaDestination = nullptr;
	foot.AttackMoveTargetHeld = true;
	Check("continue: attack the target", foot.FootClass::ContinueMegaMission()
		&& Same({"queue 1 1", "target far"}) && !foot.AttackMoveTargetHeld);
	foot.MegaTarget = nullptr;
	foot.AttackMoveTargetHeld = true;
	Check("continue: nothing left, cleared", !foot.FootClass::ContinueMegaMission() && Same({"clear mega"})
		&& !foot.AttackMoveTargetHeld);

	// Refresh.
	foot.MegaMission = Mission::Move;
	foot.AttackMoveTargetHeld = true;
	Check("refresh: not an attack-move", !foot.FootClass::RefreshMegaMission() && Same({}) && foot.AttackMoveTargetHeld);
	foot.MegaMission = Mission::AttackMove;
	for (bool const answer : {true, false}) {
		foot.ContinueAnswer = answer;
		foot.AttackMoveTargetHeld = true;
		Check("refresh: held, continues with its answer", foot.FootClass::RefreshMegaMission() == answer
			&& Same({"continue mega"}) && !foot.AttackMoveTargetHeld);
	}
	foot.ContinueAnswer = true;
	foot.Answers = {Mission::Guard};
	foot.Next = 0;
	Check("refresh: guarding, continues", foot.FootClass::RefreshMegaMission() && Same({"mission?", "continue mega"}));
	foot.Answers = {Mission::Hunt, Mission::Guard};
	foot.Next = 0;
	Check("refresh: asked twice, the second says guard", foot.FootClass::RefreshMegaMission()
		&& Same({"mission?", "mission?", "continue mega"}));
	foot.Answers = {Mission::Area_Guard, Mission::Attack};
	foot.Next = 0;
	foot.ContinueAnswer = true;
	Check("refresh: not guarding, cleared", !foot.FootClass::RefreshMegaMission()
		&& Same({"mission?", "mission?", "clear mega"}));
	foot.ContinueAnswer = false;
	foot.Answers = {Mission::Guard};
	foot.Next = 0;
	Check("refresh: guarding, the continue's false passed on", !foot.FootClass::RefreshMegaMission()
		&& Same({"mission?", "continue mega"}));
	Near = nullptr;
	Far = nullptr;
	TheFoot = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	TestSpeed();
	TestLocomotor();
	TestDropPod();
	TestHuntEnd();
	TestTiberium();
	TestParalysis();
	TestDock();
	TestOverpowerable();
	TestMegaFields();
	TestMegaPlaces();
	TestMegaRun();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
