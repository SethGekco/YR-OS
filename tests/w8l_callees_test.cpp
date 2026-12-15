// VERIFIES 0x4C91C0 (FacingClass default constructor),
// VERIFIES 0x4C9680 (FacingClass::SetROT),
// VERIFIES 0x46B640 (CDTimerClass::Start),
// VERIFIES 0x49FA00 (CounterClass::Increment),
// VERIFIES 0x4A1DB0 (CRCEngine::operator()(char const *)),
// VERIFIES 0x410BE0 (AbstractTypeClass::ComputeCRC),
// VERIFIES 0x410380 (AbstractClass::Internal_Load),
// VERIFIES 0x410320 (AbstractClass::Internal_Save),
// VERIFIES 0x544FF0 (Game::AlwaysFalse),
// VERIFIES 0x544E00 (IsometricTileTypeClass::GetVariant),
// VERIFIES 0x5471F0 (IsometricTileTypeClass::GetCellFlag4),
// VERIFIES 0x486FF0 (CellClass::CanBurrowHere),
// VERIFIES 0x4DA2A0 (FootClass::IsEntering),
// VERIFIES 0x4AA290 (DisplayClass::GetObjectAt),
// VERIFIES 0x425260 (AnimClass::PowerDown),
// VERIFIES 0x425270 (AnimClass::PowerUp),
// VERIFIES 0x4DA1D0 (FootClass::vt_entry_320),
// VERIFIES 0x51DAF0 (InfantryClass::StopMoving) and
// VERIFIES 0x51D6F0 (InfantryClass::PlayAnim).
// Expected values worked out by hand from the pseudocode and the
// disassembly. The two CRC checks compare against the same engine fed the
// bytes one call at a time (the engine itself is pinned elsewhere); the
// random start frame is pinned against a second generator with the same
// seed.
#include "fakes.h"
#include "w12a_typerules.h"

#include "abstracttype/abstracttypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "facing/facingclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ground/groundtype.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "team/teamclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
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

// A stream that records what it is asked and serves reads from a buffer.
class Tape : public IStream
{
public:
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * done) override
	{
		ReadSizes.push_back(count);
		if (static_cast<int>(ReadSizes.size()) == FailRead) {
			return static_cast<long>(static_cast<int>(0x80070005u));
		}
		for (unsigned long i = 0; i < count; ++i) {
			static_cast<unsigned char *>(buffer)[i] = Position < Data.size() ? Data[Position] : 0;
			++Position;
		}
		DoneGiven = done != nullptr;
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * done) override
	{
		WriteSizes.push_back(count);
		if (static_cast<int>(WriteSizes.size()) == FailWrite) {
			return static_cast<long>(static_cast<int>(0x80070070u));
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Data.insert(Data.end(), bytes, bytes + count);
		DoneGiven = done != nullptr;
		return 1; // S_FALSE is no failure
	}
	std::vector<unsigned char> Data;
	std::size_t Position = 0;
	std::vector<unsigned long> ReadSizes;
	std::vector<unsigned long> WriteSizes;
	int FailRead = 0;
	int FailWrite = 0;
	bool DoneGiven = false;
};

class Thing : public AbstractClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Tube; }
	int Size() const override { return SizeAnswer; }
	int SizeAnswer = 0x30;
};

unsigned Word(std::vector<unsigned char> const & bytes, std::size_t at)
{
	return static_cast<unsigned>(bytes[at]) | static_cast<unsigned>(bytes[at + 1]) << 8
		| static_cast<unsigned>(bytes[at + 2]) << 16 | static_cast<unsigned>(bytes[at + 3]) << 24;
}

void TestSmall()
{
	int const savedFrame = Unsorted::CurrentFrame;

	// FacingClass(): everything zero but the timer's stamp.
	Unsorted::CurrentFrame = 321;
	FacingClass facing;
	Check("FacingClass(): zero facings and rate", facing.DesiredFacing.Raw == 0 && facing.StartFacing.Raw == 0 && facing.ROT.Raw == 0);
	Check("FacingClass(): the timer is stamped", facing.RotationTimer.StartTime == 321 && facing.RotationTimer.TimeLeft == 0);
	facing.SetROT(5);
	Check("SetROT", facing.ROT.Raw == 0x0500);
	facing.SetROT(0x7E);
	Check("SetROT: below the cap", facing.ROT.Raw == 0x7E00);
	facing.SetROT(200);
	Check("SetROT: capped at 127", facing.ROT.Raw == 0x7F00);
	facing.SetROT(-1);
	Check("SetROT: a negative rate keeps its low byte", facing.ROT.Raw == 0xFF00);
	facing.SetROT(-256);
	Check("SetROT: only the low byte", facing.ROT.Raw == 0);

	// CDTimerClass::Start.
	Unsorted::CurrentFrame = 77;
	CDTimerClass timer;
	timer.Start(30);
	Check("Start", timer.StartTime == 77 && timer.TimeLeft == 30);
	Unsorted::CurrentFrame = 80;
	Check("Start: counts down from now", timer.GetTimeLeft() == 27);
	Unsorted::CurrentFrame = savedFrame;

	// CounterClass::Increment grows to index + 10.
	CounterClass counter;
	Check("Increment: first", counter.Increment(3) == 1 && counter.Capacity == 13 && counter.Total == 1);
	Check("Increment: again", counter.Increment(3) == 2 && counter.Total == 2 && counter.Capacity == 13);
	Check("Increment: another index", counter.Increment(0) == 1 && counter.Total == 3);
	bool zero = true;
	for (int i = 0; i < counter.Capacity; ++i) {
		if (i != 0 && i != 3 && counter.Items[i] != 0) {
			zero = false;
		}
	}
	Check("Increment: the new counts start at zero", zero);
	Check("Increment: past the end", counter.Increment(13) == 1 && counter.Capacity == 23 && counter.Total == 4);

	// The string operator feeds the characters without the terminator.
	CRCEngine byString;
	byString("Hello, world");
	CRCEngine byBytes;
	byBytes("Hello, world", 12);
	Check("crc of a string", byString() == byBytes());
	CRCEngine empty;
	empty(static_cast<char const *>(nullptr));
	empty("");
	CRCEngine untouched;
	Check("crc of null and of the empty string", empty() == untouched());

	// AbstractTypeClass: the base's part, then ID, Name, UINameLabel.
	// (The base is abstract here: a kind is all the subclass adds.)
	class PlainType : public AbstractTypeClass
	{
	public:
		AbstractType WhatAmI() const override { return AbstractType::Side; }
	};
	static PlainType type;
	type.UniqueID = 0x1234;
	type.Dirty = true;
	std::strcpy(type.ID, "E1");
	std::strcpy(type.Name, "GI");
	std::strcpy(type.UINameLabel, "Name:E1");
	CRCEngine typeCrc;
	type.ComputeCRC(typeCrc);
	CRCEngine expected;
	expected(0x1234);
	expected(true);
	expected("E1", 2);
	expected("GI", 2);
	expected("Name:E1", 7);
	Check("AbstractTypeClass::ComputeCRC", typeCrc() == expected());
	CRCEngine wrongOrder;
	wrongOrder(0x1234);
	wrongOrder(true);
	wrongOrder("E1", 2);
	wrongOrder("Name:E1", 7);
	wrongOrder("GI", 2);
	Check("AbstractTypeClass::ComputeCRC: the name comes before the label", typeCrc() != wrongOrder());

	Check("Game::AlwaysFalse", !Game::AlwaysFalse());
}

void TestPersistence()
{
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance;
	int const announced = swizzle.Swizzles_New.Count;

	Thing thing;
	Check("Internal_Save: no stream", static_cast<int>(thing.Internal_Save(nullptr, 1)) == static_cast<int>(0x80004003u));
	Check("Internal_Load: no stream", static_cast<int>(thing.Internal_Load(nullptr)) == static_cast<int>(0x80004003u));

	thing.UniqueID = 0x01020304;
	thing.AbstractFlags = 6;
	thing.Unknown18 = reinterpret_cast<void *>(std::uintptr_t{0x55});
	thing.RefCount = 9;
	thing.Dirty = true;
	Tape out;
	Check("Internal_Save: the stream's answer", thing.Internal_Save(&out, 0) == 1);
	Check("Internal_Save: four bytes, then Size() bytes", out.WriteSizes.size() == 2 && out.WriteSizes[0] == 4
		&& out.WriteSizes[1] == 0x30 && out.Data.size() == 0x34 && !out.DoneGiven);
	Check("Internal_Save: the address", Word(out.Data, 0) == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(&thing)));
	Check("Internal_Save: the fields at their offsets", Word(out.Data, 4 + 0x10) == 0x01020304 && out.Data[4 + 0x14] == 6
		&& Word(out.Data, 4 + 0x18) == 0x55 && Word(out.Data, 4 + 0x1C) == 9 && out.Data[4 + 0x20] == 1);
	Check("Internal_Save: Dirty kept without clearDirty", thing.Dirty);
	Tape again;
	thing.Internal_Save(&again, 1);
	Check("Internal_Save: clearDirty", !thing.Dirty && again.Data[4 + 0x20] == 1);
	thing.Dirty = true;
	Tape failing;
	failing.FailWrite = 1;
	Check("Internal_Save: a failed first write", static_cast<int>(thing.Internal_Save(&failing, 1)) == static_cast<int>(0x80070070u)
		&& failing.WriteSizes.size() == 1 && thing.Dirty);
	Tape failingImage;
	failingImage.FailWrite = 2;
	Check("Internal_Save: a failed second write", static_cast<int>(thing.Internal_Save(&failingImage, 1)) == static_cast<int>(0x80070070u)
		&& failingImage.WriteSizes.size() == 2 && thing.Dirty);

	// Load: the saved address is announced, the fields come from the
	// image, the reference count is kept.
	Thing loaded;
	loaded.RefCount = 3;
	Tape in;
	in.Data = out.Data;
	in.Data[0] = 0x78;
	in.Data[1] = 0x56;
	in.Data[2] = 0x34;
	in.Data[3] = 0x12;
	Check("Internal_Load", loaded.Internal_Load(&in) == 0);
	Check("Internal_Load: four bytes, then Size() bytes", in.ReadSizes.size() == 2 && in.ReadSizes[0] == 4 && in.ReadSizes[1] == 0x30
		&& !in.DoneGiven);
	Check("Internal_Load: announced", swizzle.Swizzles_New.Count == announced + 1
		&& swizzle.Swizzles_New.Items[announced].ID == 0x12345678
		&& swizzle.Swizzles_New.Items[announced].Pointer == static_cast<void *>(&loaded));
	Check("Internal_Load: fields from the image", loaded.UniqueID == 0x01020304 && loaded.AbstractFlags == 6
		&& loaded.Unknown18 == reinterpret_cast<void *>(std::uintptr_t{0x55}) && loaded.Dirty);
	Check("Internal_Load: the reference count is kept", loaded.RefCount == 3);

	Thing refused;
	refused.UniqueID = 7;
	Tape broken;
	broken.Data = out.Data;
	broken.FailRead = 1;
	Check("Internal_Load: a failed first read", static_cast<int>(refused.Internal_Load(&broken)) == static_cast<int>(0x80070005u)
		&& broken.ReadSizes.size() == 1 && swizzle.Swizzles_New.Count == announced + 1 && refused.UniqueID == 7);
	Tape brokenImage;
	brokenImage.Data = out.Data;
	brokenImage.FailRead = 2;
	Check("Internal_Load: a failed second read keeps the fields",
		static_cast<int>(refused.Internal_Load(&brokenImage)) == static_cast<int>(0x80070005u)
		&& swizzle.Swizzles_New.Count == announced + 2 && refused.UniqueID == 7);

	// A class that answers no size: the id and an empty image.
	Thing small;
	small.SizeAnswer = 0;
	small.UniqueID = 5;
	Tape tiny;
	small.Internal_Save(&tiny, 0);
	Check("Internal_Save: size 0", tiny.WriteSizes.size() == 2 && tiny.WriteSizes[1] == 0 && tiny.Data.size() == 4);
	Tape tinyIn;
	tinyIn.Data = tiny.Data;
	small.Internal_Load(&tinyIn);
	Check("Internal_Load: size 0", tinyIn.ReadSizes.size() == 2 && tinyIn.ReadSizes[1] == 0 && small.UniqueID == 5);

	swizzle.Swizzles_New.Count = announced;
}

struct HandFile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[2];
};

void TestTilesAndCells()
{
	// Variants: a chain of three.
	static IsometricTileTypeClass a, b, c;
	a.NextVariant = &b;
	b.NextVariant = &c;
	a.VariantCount = 3;
	Check("GetVariant: 0 is the tile itself", a.GetVariant(0) == &a);
	Check("GetVariant: along the chain", a.GetVariant(1) == &b && a.GetVariant(2) == &c);
	Check("GetVariant: modulo the count", a.GetVariant(3) == &a && a.GetVariant(4) == &b && a.GetVariant(8) == &c);
	if constexpr (Fixes::Enabled) {
		// The executable divides by the count of 0 (a fault); FIX
		// IsoTileVariantNoCount uses the step count as it is.
		a.VariantCount = 0;
		Check("GetVariant: no count, no modulo (fix)", a.GetVariant(2) == &c);
	}
	b.VariantCount = 1;
	Check("GetVariant: a count of one", b.GetVariant(5) == &b);
	// The variants are statics: cut the links, or a's destructor (real
	// since wave 20a) deletes them at exit.
	a.NextVariant = nullptr;
	b.NextVariant = nullptr;

	// Bit 2 of a cell's flags.
	static IsoTileCellImage set{};
	static IsoTileCellImage clear{};
	static HandFile file{};
	file.Header.CellsAcross = 2;
	file.Header.CellsDown = 1;
	set.Flags = 0x4;
	clear.Flags = 0xFFFFFFFB;
	file.Cells[0] = &set;
	file.Cells[1] = &clear;
	Check("GetCellFlag4: no file", !a.GetCellFlag4(0));
	a.Image = reinterpret_cast<SHPStruct *>(&file);
	Check("GetCellFlag4", a.GetCellFlag4(0) && !a.GetCellFlag4(1));
	Check("GetCellFlag4: the index wraps", a.GetCellFlag4(2) && !a.GetCellFlag4(3));
	file.Cells[0] = nullptr;
	Check("GetCellFlag4: no such cell", !a.GetCellFlag4(0));
	a.Image = nullptr;

	// CanBurrowHere on a 50-wide map whose usable area is 56 < x + y <=
	// 178, x - y < 34, y - x < 46.
	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const oldCells = MapClass::Instance.Cells.Items;
	int const oldCapacity = MapClass::Instance.Cells.Capacity;
	RectangleStruct const savedMapRect = MapClass::Instance.MapRect;
	RectangleStruct const savedVisible = MapClass::Instance.VisibleRect;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	MapClass::Instance.MapRect.Width = 50;
	MapClass::Instance.VisibleRect = RectangleStruct{2, 3, 40, 60};
	bool const savedActive = Game::IsActive;
	int const savedTiles = IsometricTileTypeClass::Array.Count;

	static IsometricTileTypeClass soft, hard;
	soft.AllowBurrowing = true;
	hard.AllowBurrowing = false;
	IsometricTileTypeClass::Array.AddItem(&soft);
	IsometricTileTypeClass::Array.AddItem(&hard);
	int const softIndex = savedTiles;
	int const hardIndex = savedTiles + 1;

	static CellClass inside;
	inside.MapCoords = CellStruct{30, 40};
	cells[40 * 0x200 + 30] = &inside;
	inside.IsoTileTypeIndex = softIndex;
	Game::IsActive = true;
	Check("CanBurrowHere: soft ground", inside.CanBurrowHere());
	inside.IsoTileTypeIndex = hardIndex;
	Check("CanBurrowHere: a tile that forbids it", !inside.CanBurrowHere());
	inside.IsoTileTypeIndex = -1;
	Check("CanBurrowHere: no tile is not asked", inside.CanBurrowHere());
	inside.IsoTileTypeIndex = IsometricTileTypeClass::Array.Count;
	Check("CanBurrowHere: a tile past the array is not asked", inside.CanBurrowHere());
	inside.IsoTileTypeIndex = softIndex;
	inside.SlopeIndex = 2;
	Check("CanBurrowHere: a ramp", !inside.CanBurrowHere());
	inside.SlopeIndex = 0;
	inside.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("CanBurrowHere: a bridge head", !inside.CanBurrowHere());
	inside.Flags = static_cast<unsigned>(CellFlag::BridgeBody);
	Check("CanBurrowHere: a bridge body", !inside.CanBurrowHere());
	inside.Flags = static_cast<unsigned>(CellFlag::Explored);
	Check("CanBurrowHere: other flags do not matter", inside.CanBurrowHere());
	inside.Flags = 0;
	{
		FakeObject crate(AbstractType::Overlay);
		FakeObject house(AbstractType::Building);
		FakeObject tree(AbstractType::Terrain);
		inside.FirstObject = &crate;
		Check("CanBurrowHere: something else on the cell", inside.CanBurrowHere());
		crate.NextObject = &house;
		Check("CanBurrowHere: a building", !inside.CanBurrowHere());
		crate.NextObject = &tree;
		Check("CanBurrowHere: a terrain object", !inside.CanBurrowHere());
		Game::IsActive = false;
		Check("CanBurrowHere: objects only count during a game", inside.CanBurrowHere());
		Game::IsActive = true;
		inside.FirstObject = nullptr;
	}
	// Outside the usable area everything goes.
	static CellClass outside;
	outside.MapCoords = CellStruct{3, 7};
	outside.IsoTileTypeIndex = hardIndex;
	outside.SlopeIndex = 2;
	Check("CanBurrowHere: off the usable map", outside.CanBurrowHere());

	// DisplayClass::GetObjectAt: the cell's answer for the ground.
	{
		FakeObject tree(AbstractType::Terrain);
		inside.FirstObject = &tree;
		CoordStruct const at{30 * 256 + 128, 40 * 256 + 128, 0};
		Check("GetObjectAt", DisplayClass::Instance.GetObjectAt(CellStruct{30, 40}, at) == &tree);
		Game::IsActive = false;
		Check("GetObjectAt: terrain only during a game", DisplayClass::Instance.GetObjectAt(CellStruct{30, 40}, at) == nullptr);
		Game::IsActive = true;
		Check("GetObjectAt: an empty cell", DisplayClass::Instance.GetObjectAt(CellStruct{31, 40}, at) == nullptr);
		inside.FirstObject = nullptr;
	}

	IsometricTileTypeClass::Array.Count = savedTiles;
	Game::IsActive = savedActive;
	MapClass::Instance.MapRect = savedMapRect;
	MapClass::Instance.VisibleRect = savedVisible;
	MapClass::Instance.Cells.Items = oldCells;
	MapClass::Instance.Cells.Capacity = oldCapacity;
}

void TestFoot()
{
	{
		FakeFoot foot;
		foot.CurrentMission = Mission::Enter;
		Check("IsEntering", foot.IsEntering());
		foot.CurrentMission = Mission::Move;
		Check("IsEntering: another mission", !foot.IsEntering());
		foot.CurrentMission = Mission::None;
		foot.QueuedMission = Mission::Enter;
		Check("IsEntering: the queued mission counts when none is current", foot.IsEntering());
	}
	{
		static FakeAnim anim;
		Check("an animation starts powered", !anim.PowerOff);
		anim.PowerDown();
		Check("PowerDown", anim.PowerOff);
		anim.PowerUp();
		Check("PowerUp", !anim.PowerOff);
	}
	{
		// Slot 200: may the object leave the map.
		static InfantryTypeClass type;
		FakeFoot foot;
		foot.TypePtr = &type;
		foot.CurrentMission = Mission::Guard;
		foot.IsInPlayfield = false;
		type.IsTrain = true;
		foot.Spawned = true;
		Check("slot 200: not on the playfield", !foot.FootClass::vt_entry_320());
		foot.IsInPlayfield = true;
		Check("slot 200: a train", foot.FootClass::vt_entry_320());
		type.IsTrain = false;
		Check("slot 200: spawned", foot.FootClass::vt_entry_320());
		foot.Spawned = false;
		Check("slot 200: nothing special", !foot.FootClass::vt_entry_320());
		foot.CurrentMission = Mission::Retreat;
		Check("slot 200: retreating", foot.FootClass::vt_entry_320());
		foot.CurrentMission = Mission::Guard;
		TeamClass * const team = new TeamClass(); // never destroyed
		team->IsMoving = false;
		foot.Team = team;
		Check("slot 200: a team that is not moving", !foot.FootClass::vt_entry_320());
		foot.Team = nullptr;
	}
}

// An infantry that counts the calls of slot 320.
class Soldier : public FakeInfantry
{
public:
	void StopMoving() override { ++Stops; }
	int Stops = 0;
};

void TestInfantry()
{
	int const savedFrame = Unsorted::CurrentFrame;
	int const savedLevelHeight = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 104;
	Unsorted::CurrentFrame = 500;
	int const savedSpeed = GameOptionsClass::Instance.GameSpeed;
	GameOptionsClass::Instance.GameSpeed = 0;

	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const oldCells = MapClass::Instance.Cells.Items;
	int const oldCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	static CellClass ground;
	ground.MapCoords = CellStruct{20, 30};
	ground.Level = 2;
	cells[30 * 0x200 + 20] = &ground;

	static ScenarioClass scenario;
	ScenarioClass * const oldScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;

	// On the heap: the type's destructor frees its Sequence (0x524D70).
	SequenceStruct & art = *new SequenceStruct;
	for (SubSequenceStruct & sequence : art.Sequences) {
		sequence.CountFrames = 6;
	}
	art.Sequences[static_cast<int>(Sequence::Guard)].CountFrames = 0;
	art.Sequences[static_cast<int>(Sequence::Hover)].StartFrame = 0;
	static InfantryTypeClass type;
	type.Sequence = &art;
	type.Crawls = false;
	type.DeploySound = -1;
	type.UndeploySound = -1;
	type.EnterWaterSound = -1;
	type.LeaveWaterSound = -1;

	{
		Soldier soldier;
		soldier.Type = &type;
		soldier.Health = 100;
		soldier.Location = CoordStruct{20 * 256 + 128, 30 * 256 + 128, 0};
		soldier.SequenceAnim = Sequence::Ready;

		Check("PlayAnim: no sequence", !soldier.InfantryClass::PlayAnim(Sequence::Nothing, true, false));
		Check("PlayAnim: a sequence without frames", !soldier.InfantryClass::PlayAnim(Sequence::Guard, true, false)
			&& soldier.SequenceAnim == Sequence::Ready);
		Check("PlayAnim: Down for a type that does not crawl", !soldier.InfantryClass::PlayAnim(Sequence::Down, true, false));
		Check("PlayAnim: the sequence already playing", !soldier.InfantryClass::PlayAnim(Sequence::Ready, true, false));

		soldier.Animation.Value = 4;
		soldier.Animation.Timer.Clock = 0x1234;
		Check("PlayAnim: Walk", soldier.InfantryClass::PlayAnim(Sequence::Walk, false, false));
		Check("PlayAnim: the sequence is set", soldier.SequenceAnim == Sequence::Walk);
		Check("PlayAnim: the animation restarts at the rate", soldier.Animation.Value == 0 && soldier.Animation.Rate == 3
			&& soldier.Animation.Timer.StartTime == 500 && soldier.Animation.Timer.TimeLeft == 3);
		Check("PlayAnim: alive, the locomotor is left alone", soldier.Stops == 0);

		// Idle1's rate 3 at game speed 0 is 5 (the anim speed table).
		Check("PlayAnim: an idle sequence scales its rate", soldier.InfantryClass::PlayAnim(Sequence::Idle1, false, false)
			&& soldier.Animation.Rate == 5 && soldier.Animation.Timer.TimeLeft == 5);
		GameOptionsClass::Instance.GameSpeed = 7;
		Check("PlayAnim: Cheer at the fastest speed", soldier.InfantryClass::PlayAnim(Sequence::Cheer, false, false)
			&& soldier.Animation.Rate == 1); // rate 3 at speed 7 in the table
		GameOptionsClass::Instance.GameSpeed = 0;

		// Cheer may not be interrupted without force.
		Check("PlayAnim: not interrupted", !soldier.InfantryClass::PlayAnim(Sequence::Walk, false, false)
			&& soldier.SequenceAnim == Sequence::Cheer);
		Check("PlayAnim: forced", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false) && soldier.SequenceAnim == Sequence::Walk);
		soldier.SequenceAnim = Sequence::Nothing;
		Check("PlayAnim: nothing playing can always be replaced", soldier.InfantryClass::PlayAnim(Sequence::Die1, false, false));
		Check("PlayAnim: a death is not interrupted", !soldier.InfantryClass::PlayAnim(Sequence::Ready, false, false));

		// Paradrop while still falling: nothing.
		soldier.SequenceAnim = Sequence::Paradrop;
		soldier.IsFallingDown = true;
		Check("PlayAnim: falling under a parachute", !soldier.InfantryClass::PlayAnim(Sequence::Ready, true, false));
		soldier.IsFallingDown = false;
		Check("PlayAnim: landed", soldier.InfantryClass::PlayAnim(Sequence::Ready, true, false));

		// Crawling follows Down, Up and Deploy.
		type.Crawls = true;
		Check("PlayAnim: Down", soldier.InfantryClass::PlayAnim(Sequence::Down, true, false) && soldier.Crawling);
		Check("PlayAnim: Crawl keeps it", soldier.InfantryClass::PlayAnim(Sequence::Crawl, true, false) && soldier.Crawling);
		Check("PlayAnim: Up", soldier.InfantryClass::PlayAnim(Sequence::Up, true, false) && !soldier.Crawling);
		soldier.Crawling = true;
		Check("PlayAnim: Deploy", soldier.InfantryClass::PlayAnim(Sequence::Deploy, true, false) && !soldier.Crawling);
		type.Crawls = false;

		// Panic.
		soldier.SequenceAnim = Sequence::Ready;
		soldier.PanicDurationLeft = 199;
		Check("PlayAnim: not panicked enough", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false)
			&& soldier.SequenceAnim == Sequence::Walk);
		soldier.SequenceAnim = Sequence::Ready;
		soldier.PanicDurationLeft = 200;
		Check("PlayAnim: Walk in a panic", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false)
			&& soldier.SequenceAnim == Sequence::Panic && soldier.Animation.Rate == 4);
		soldier.PanicDurationLeft = 0;

		// In the air (two levels up, on the map, a type with Hover frames):
		// Ready becomes Hover.
		soldier.SequenceAnim = Sequence::Walk;
		soldier.IsOnMap = true;
		soldier.Height = 208;
		Check("PlayAnim: no Hover frames", soldier.InfantryClass::PlayAnim(Sequence::Ready, true, false)
			&& soldier.SequenceAnim == Sequence::Ready);
		art.Sequences[static_cast<int>(Sequence::Hover)].StartFrame = 90;
		soldier.SequenceAnim = Sequence::Walk;
		Check("PlayAnim: Ready in the air is Hover", soldier.InfantryClass::PlayAnim(Sequence::Ready, true, false)
			&& soldier.SequenceAnim == Sequence::Hover && soldier.Animation.Rate == 3);
		soldier.SequenceAnim = Sequence::Walk;
		soldier.OnBridge = true;
		Check("PlayAnim: not on a bridge", soldier.InfantryClass::PlayAnim(Sequence::Ready, true, false)
			&& soldier.SequenceAnim == Sequence::Ready);
		soldier.OnBridge = false;
		soldier.Height = 0;
		art.Sequences[static_cast<int>(Sequence::Hover)].StartFrame = 0;

		// A random start frame: the scenario's generator, 0 .. frames - 1.
		scenario.Random = Randomizer(4242u);
		Randomizer twin(4242u);
		soldier.SequenceAnim = Sequence::Ready;
		Check("PlayAnim: a random start frame", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, true)
			&& soldier.Animation.Value == twin.RandomRanged(0, 5));
		art.Sequences[static_cast<int>(Sequence::Crawl)].CountFrames = 1;
		Check("PlayAnim: one frame to choose from", soldier.InfantryClass::PlayAnim(Sequence::Crawl, true, true)
			&& soldier.Animation.Value == twin.RandomRanged(0, 0));
		art.Sequences[static_cast<int>(Sequence::Crawl)].CountFrames = 6;

		// A dead infantry stops its locomotor (slot 320).
		soldier.Health = 0;
		soldier.SequenceAnim = Sequence::Ready;
		Check("PlayAnim: no health left stops the locomotor", soldier.InfantryClass::PlayAnim(Sequence::Die2, true, false)
			&& soldier.Stops == 1);
		soldier.Health = 100;

		// A slave with a full load carries; a part load walks.
		static TechnoClass * const master = reinterpret_cast<TechnoClass *>(&type); // only compared with null
		soldier.SlaveOwner = master;
		type.Storage = 4;
		soldier.SequenceAnim = Sequence::Ready;
		Check("PlayAnim: an empty slave walks", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false)
			&& soldier.SequenceAnim == Sequence::Walk);
		soldier.Tiberium.AddAmount(4.0f, 0);
		soldier.SequenceAnim = Sequence::Ready;
		Check("PlayAnim: a full slave carries", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false)
			&& soldier.SequenceAnim == Sequence::Carry && soldier.Animation.Rate == 3);
		Check("PlayAnim: a full slave still may not go Down", !soldier.InfantryClass::PlayAnim(Sequence::Down, true, false));
		soldier.SlaveOwner = nullptr;
		soldier.Tiberium.RemoveAmount(4.0f, 0);
		type.Storage = 0;

		// An amphibious type on water swims.
		type.MovementZone = 3;
		ground.Land = LandType::Water;
		soldier.unknown_int_6E8 = 0;
		soldier.SequenceAnim = Sequence::Guard;
		Check("PlayAnim: Walk on water is Swim", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false)
			&& soldier.SequenceAnim == Sequence::Swim && soldier.unknown_int_6E8 == 0);
		struct { Sequence Asked; Sequence Played; } const wet[] = {
			{Sequence::Crawl, Sequence::Swim}, {Sequence::Prone, Sequence::Tread}, {Sequence::Ready, Sequence::Tread},
			{Sequence::Idle1, Sequence::WetIdle1}, {Sequence::Idle2, Sequence::WetIdle2}, {Sequence::Die1, Sequence::WetDie1},
			{Sequence::Die2, Sequence::WetDie2}, {Sequence::FireUp, Sequence::WetAttack}, {Sequence::FireProne, Sequence::WetAttack},
			{Sequence::Die3, Sequence::Die3}, {Sequence::Cheer, Sequence::Cheer},
		};
		bool allWet = true;
		for (auto const & row : wet) {
			soldier.SequenceAnim = Sequence::Guard;
			if (!soldier.InfantryClass::PlayAnim(row.Asked, true, false) || soldier.SequenceAnim != row.Played) {
				allWet = false;
			}
		}
		Check("PlayAnim: the swimming sequences", allWet);
		// Library Delta 4: art OnlyUseLandSequences=yes plays the land
		// sequences in water (the water state still kept).
		std::strcpy(type.ImageFile, "W8LDRYSOLDIER");
		CCINIClass::INI_Art.WriteString("W8LDRYSOLDIER", "OnlyUseLandSequences", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Delta4::Read_Looks_Keys(&type, &CCINIClass::INI_Art);
		bool allDry = true;
		for (auto const & row : wet) {
			soldier.SequenceAnim = Sequence::Guard;
			if (!soldier.InfantryClass::PlayAnim(row.Asked, true, false) || soldier.SequenceAnim != row.Asked) {
				allDry = false;
			}
		}
		Check("delta4 OnlyUseLandSequences=yes: the land sequences in water", allDry && soldier.unknown_int_6E8 == 0);
		soldier.SequenceAnim = Sequence::Guard;
		Check("delta4: SecondaryFire stays too", soldier.InfantryClass::PlayAnim(Sequence::SecondaryFire, true, false)
			&& soldier.SequenceAnim == Sequence::SecondaryFire);
		Library::Clear();
		soldier.SequenceAnim = Sequence::Guard;
		Check("out of the series: Swim again", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false)
			&& soldier.SequenceAnim == Sequence::Swim);
		CCINIClass::INI_Art.WriteString("W8LDRYSOLDIER", "OnlyUseLandSequences", "no");
		type.ImageFile[0] = 0;
		ground.Land = LandType::Beach;
		soldier.SequenceAnim = Sequence::Guard;
		Check("PlayAnim: beach counts as water", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false)
			&& soldier.SequenceAnim == Sequence::Swim);
		soldier.OnBridge = true;
		soldier.SequenceAnim = Sequence::Guard;
		Check("PlayAnim: on a bridge it walks", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false)
			&& soldier.SequenceAnim == Sequence::Walk && soldier.unknown_int_6E8 == 1);
		soldier.OnBridge = false;
		ground.Land = LandType::Clear;
		soldier.SequenceAnim = Sequence::Guard;
		Check("PlayAnim: on land it walks", soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false)
			&& soldier.SequenceAnim == Sequence::Walk && soldier.unknown_int_6E8 == 1);
		// The state is noted even when nothing ends up playing.
		ground.Land = LandType::Water;
		soldier.SequenceAnim = Sequence::Swim;
		Check("PlayAnim: the water state is kept even when nothing plays", !soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false)
			&& soldier.unknown_int_6E8 == 0);
		ground.Land = LandType::Clear;
		type.MovementZone = 0;
	}

	// The sounds: with the sound system up, each plays through
	// VocClass::PlayAt (a Global sound is heard anywhere).
	{
		AudioController::SystemStarted = 1;
		AudioEventTag::Enabled = 1;
		AudioEventTag::Ready = 1;
		AudioEventTag::List.InitHead();
		AudioEventClassTag::List.InitHead();
		AudioEventTag::Pool = AudioPoolTag::Create(8, sizeof(AudioEventTag));
		AudioEventTag::Count = 0;
		static TacticalClass tactical;
		TacticalClass * const oldTactical = TacticalClass::Instance;
		TacticalClass::Instance = &tactical;
		int const first = VocClass::Array.Count;
		static VocClass deploy("Deploy"), undeploy("Undeploy"), splash("Splash"), ashore("Ashore");
		for (VocClass * voc : {&deploy, &undeploy, &splash, &ashore}) {
			voc->EventClass->Type = AudioEventClassTag::TypeGlobal;
			voc->EventClass->MinVolume = 1.0f;
		}
		auto lastType = []() {
			AudioListNode * const last = AudioEventTag::List.GetLast();
			return last != nullptr ? static_cast<AudioEventTag *>(last)->Type : nullptr;
		};

		Soldier soldier;
		soldier.Type = &type;
		soldier.Health = 100;
		soldier.Location = CoordStruct{20 * 256 + 128, 30 * 256 + 128, 0};
		type.DeploySound = first;
		type.UndeploySound = first + 1;
		type.EnterWaterSound = first + 2;
		type.LeaveWaterSound = first + 3;

		soldier.SequenceAnim = Sequence::Ready;
		soldier.InfantryClass::PlayAnim(Sequence::Deploy, true, false);
		Check("PlayAnim: the deploy sound", AudioEventTag::Count == 1 && lastType() == deploy.EventClass);
		soldier.InfantryClass::PlayAnim(Sequence::Undeploy, true, false);
		Check("PlayAnim: the undeploy sound", AudioEventTag::Count == 2 && lastType() == undeploy.EventClass);
		soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false);
		Check("PlayAnim: no sound for other sequences", AudioEventTag::Count == 2);
		soldier.SequenceAnim = Sequence::Deploy;
		soldier.InfantryClass::PlayAnim(Sequence::Deploy, true, false);
		Check("PlayAnim: no sound when nothing starts", AudioEventTag::Count == 2);

		type.MovementZone = 3;
		soldier.unknown_int_6E8 = 1;
		ground.Land = LandType::Water;
		soldier.SequenceAnim = Sequence::Ready;
		soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false);
		Check("PlayAnim: entering the water", AudioEventTag::Count == 3 && lastType() == splash.EventClass
			&& soldier.unknown_int_6E8 == 0);
		soldier.InfantryClass::PlayAnim(Sequence::Crawl, true, false);
		Check("PlayAnim: still in the water, no sound", AudioEventTag::Count == 3);
		ground.Land = LandType::Clear;
		soldier.InfantryClass::PlayAnim(Sequence::Walk, true, false);
		Check("PlayAnim: leaving the water", AudioEventTag::Count == 4 && lastType() == ashore.EventClass
			&& soldier.unknown_int_6E8 == 1);
		type.MovementZone = 0;
		type.DeploySound = -1;
		type.UndeploySound = -1;

		TacticalClass::Instance = oldTactical;
		AudioPoolTag::Destroy(AudioEventTag::Pool);
		AudioEventTag::Pool = nullptr;
		AudioEventTag::List.InitHead();
		AudioEventTag::Count = 0;
		AudioEventTag::Ready = 0;
		AudioController::SystemStarted = 0;
	}

	// StopMoving: the rest sequence through slot 342 (the fake records
	// it), then the cell test and the locomotor.
	{
		// The cell test is InfantryClass's own (0x51BF90, wave 20b): it
		// reads the ground's cost for the soldier's speed type, set
		// walkable here so that the clear cell is free.
		float & clearCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[type.SpeedType];
		float const savedCost = clearCost;
		clearCost = 1.0f;
		FakeInfantry soldier;
		soldier.Type = &type;
		soldier.Location = CoordStruct{20 * 256 + 128, 30 * 256 + 128, 0};
		FakeLocomotion walker;
		soldier.Locomotor = &walker;
		soldier.unknown_bool_6DC = true;
		soldier.SequenceAnim = Sequence::Walk;
		soldier.InfantryClass::StopMoving();
		Check("StopMoving: Ready", soldier.AnimsPlayed == 1 && soldier.LastAnimPlayed == Sequence::Ready
			&& !soldier.LastAnimForced && !soldier.LastAnimRandomStart);
		Check("StopMoving: the cell is free", !soldier.unknown_bool_6DC);
		soldier.Crawling = true;
		soldier.InfantryClass::StopMoving();
		Check("StopMoving: Prone when crawling", soldier.AnimsPlayed == 2 && soldier.LastAnimPlayed == Sequence::Prone);
		for (Sequence deployed : {Sequence::Deploy, Sequence::Deployed, Sequence::DeployedFire, Sequence::DeployedIdle}) {
			soldier.SequenceAnim = deployed;
			soldier.InfantryClass::StopMoving();
			Check("StopMoving: Deployed while deployed", soldier.LastAnimPlayed == Sequence::Deployed);
		}
		soldier.SequenceAnim = Sequence::Undeploy;
		soldier.InfantryClass::StopMoving();
		Check("StopMoving: Undeploy is not a deployed sequence", soldier.LastAnimPlayed == Sequence::Prone);
		soldier.Locomotor = nullptr;
		clearCost = savedCost;
	}

	ScenarioClass::Instance = oldScenario;
	MapClass::Instance.Cells.Items = oldCells;
	MapClass::Instance.Cells.Capacity = oldCapacity;
	GameOptionsClass::Instance.GameSpeed = savedSpeed;
	Unsorted::CurrentFrame = savedFrame;
	Unsorted::LevelHeight = savedLevelHeight;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TestSmall();
	TestPersistence();
	TestTilesAndCells();
	TestFoot();
	TestInfantry();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
