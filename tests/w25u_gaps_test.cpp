// The upper range's code between the functions (wave 25b): the empty
// stubs (runtime/upperstubs.h), the exit routines of function-local
// tables (empty: their element types have trivial destructors here), and
// the small members no caller reaches (TActionClass's text, TagClass,
// TriggerClass, TriggerTypeClass, TEventClass, TemporalClass,
// TaskForceClass, TeamClass, TechnoClass, UnitTypeClass, VoxelAnimClass,
// VoxelAnimTypeClass) and the two index comparators. The out-of-line
// copies of TActionClass::Execute's and TeamClass::Update's cases are
// pinned through those (w11x_execute_test, w12u_teamai_test). Expected
// values by hand from the disassembly.
// VERIFIES 0x6D2B50
// VERIFIES 0x6DA370
// VERIFIES 0x6F25D0
// VERIFIES 0x71AD30
// VERIFIES 0x75A410
// VERIFIES 0x75A420
// VERIFIES 0x7E0000
// VERIFIES 0x724F90
// VERIFIES 0x754900
// VERIFIES 0x6D8630
// VERIFIES 0x6DA350
// VERIFIES 0x6DC400
// VERIFIES 0x6DC410
// VERIFIES 0x6FF950
// VERIFIES 0x7393B0
// VERIFIES 0x762060
// VERIFIES 0x762AE0
// VERIFIES 0x6E21D0
// VERIFIES 0x6E3FB0
// VERIFIES 0x6E4010
// VERIFIES 0x6E5290
// VERIFIES 0x7266C0
// VERIFIES 0x7266E0
// VERIFIES 0x726700
// VERIFIES 0x726780
// VERIFIES 0x726920
// VERIFIES 0x7271D0
// VERIFIES 0x71FA40
// VERIFIES 0x71ACB0
// VERIFIES 0x71ADB0
// VERIFIES 0x6E8000
// VERIFIES 0x6E80F0
// VERIFIES 0x6E85B0
// VERIFIES 0x6EC130
// VERIFIES 0x6EC220
// VERIFIES 0x6F03F0
// VERIFIES 0x6EE100
// VERIFIES 0x6EF6D0
// VERIFIES 0x6EDE90
// VERIFIES 0x6EDEC0
// VERIFIES 0x6EDEF0
// VERIFIES 0x6F6F40
// VERIFIES 0x705D30
// VERIFIES 0x707750
// VERIFIES 0x709460
// VERIFIES 0x709800
// VERIFIES 0x7094E0
// VERIFIES 0x709500
// VERIFIES 0x70DD00
// VERIFIES 0x70DE20
// VERIFIES 0x70E260
// VERIFIES 0x70F740
// VERIFIES 0x70F890
// VERIFIES 0x70FE40
// VERIFIES 0x70FED0
// VERIFIES 0x710590
// VERIFIES 0x747600
// VERIFIES 0x749F00
// VERIFIES 0x74B620
// VERIFIES 0x725040
// VERIFIES 0x710860
// VERIFIES 0x6D6AF0
// VERIFIES 0x631FC0
// VERIFIES 0x631FE0
// VERIFIES 0x6D4E00
// VERIFIES 0x6D5F30
// VERIFIES 0x6D61C0
// VERIFIES 0x6D6220
// VERIFIES 0x6D6280
// VERIFIES 0x6D6370
// VERIFIES 0x6D6A90
// VERIFIES 0x6D9910
// VERIFIES 0x6D84D0
// VERIFIES 0x6D8AE0
// VERIFIES 0x71F5B0
// VERIFIES 0x7438B0
// VERIFIES 0x75CE80
// VERIFIES 0x71C8E0
// VERIFIES 0x746630
#include "w10a_world.h"

#include "facing/facingclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "audio/vocclass.h"
#include "game/globals.h"
#include "runtime/fpu.h"
#include "runtime/indexclass.h"
#include "runtime/pkey.h"
#include "runtime/structures.h"
#include "runtime/upperstubs.h"
#include "tactical/shadowcontrolclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "temporal/temporalclass.h"
#include "terrain/terrainclass.h"
#include "theme/themeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "ui/tooltipmanager.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <climits>
#include <cstring>
#include <new>
#include <type_traits>
#include <vector>

using namespace W10a;

struct VoxelCacheStruct;

namespace {

void TestStubs()
{
	UpperStubs::Nothing();
	UpperStubs::Ignore1(5);
	UpperStubs::Ignore2(5, 6);
	int object = 0;
	Check("Self answers the object", UpperStubs::Self(&object) == &object);
	// The local tables' exit routines are lone `ret`s: their element types
	// are trivially destructible here.
	Check("the tables' elements: nothing to destroy", std::is_trivially_destructible<Point2D>::value
		&& std::is_trivially_destructible<ColorStruct>::value && std::is_trivially_destructible<CoordStruct>::value);
}

void TestActionText()
{
	TActionClass action(AbstractClass::NoInit{});
	action.SetText("  \t Hello there  \t ");
	Check("SetText: trimmed both ends", std::strcmp(action.Text, "Hello there") == 0);
	Check("GetText: the text", action.GetText() == action.Text);
	action.SetText("0123456789012345678901234567890123456789");
	Check("SetText: 31 characters at most", std::strlen(action.Text) == 31 && std::strncmp(action.Text, "0123456789", 10) == 0);
	action.SetText("   ");
	Check("SetText: blank text empties it", action.Text[0] == '\0' && action.GetText() == nullptr);
	action.SetText("x");
	action.SetText(nullptr);
	Check("SetText: null empties it", action.Text[0] == '\0');
	char high[] = {'\x80', 'a', ' ', '\0'};
	action.SetText(high);
	Check("SetText: bytes from 0x80 are kept", static_cast<unsigned char>(action.Text[0]) == 0x80 && action.Text[1] == 'a'
		&& action.Text[2] == '\0');
	CellStruct const cell{0, 0};
	Check("DoNothing: true", action.DoNothing(nullptr, nullptr, nullptr, cell));
	action.Value = 3;
	Check("AllToHunt: false without a trigger", !action.AllToHunt(nullptr, nullptr, nullptr, cell));
}

void TestTriggers()
{
	TagClass tag;
	Check("tag: not destroyed", !tag.IsDestroyed());
	tag.Destroyed = true;
	Check("tag: destroyed", tag.IsDestroyed());
	tag.Destroyed = false;

	TriggerClass trigger;
	trigger.OccuredEvents = 0;
	trigger.SetEventOccured(3);
	trigger.SetEventOccured(35); // modulo 32: bit 3 again
	trigger.SetEventOccured(0);
	Check("trigger: bits 0 and 3 set", trigger.OccuredEvents == 9 && trigger.HasEventOccured(3) && trigger.HasEventOccured(0)
		&& !trigger.HasEventOccured(1));
	trigger.ClearEventOccured(3);
	Check("trigger: bit 3 cleared", trigger.OccuredEvents == 1);
	HouseClass * const house = reinterpret_cast<HouseClass *>(0x1000);
	trigger.SetHouse(house);
	Check("trigger: house set", trigger.House == house);
	trigger.Destroyed = true;
	Check("trigger: destroyed", trigger.IsDestroyed());
	trigger.Destroyed = false;
	trigger.House = nullptr;

	Check("persistence names", std::strcmp(TriggerTypeClass::PersistenceName(0), "Volatile") == 0
		&& std::strcmp(TriggerTypeClass::PersistenceName(1), "Semi-persistant") == 0
		&& std::strcmp(TriggerTypeClass::PersistenceName(2), "Persistent") == 0);

	TEventClass event(AbstractClass::NoInit{});
	event.SetHouse(house);
	Check("event: house set", event.House == house);
	event.House = nullptr;
}

alignas(TemporalClass) unsigned char TemporalStorage[sizeof(TemporalClass)];

void TestTemporal()
{
	// In storage never released: the weapon joins no list.
	TemporalClass * const temporal = new (TemporalStorage) TemporalClass(AbstractClass::NoInit{});
	FakeUnit victim;
	victim.TemporalTargetingMe = temporal;
	victim.BeingWarpedOut = true;
	temporal->Target = &victim;
	temporal->ClearTarget();
	Check("ClearTarget: the target told and forgotten", victim.TemporalTargetingMe == nullptr && !victim.BeingWarpedOut
		&& temporal->Target == nullptr);
	temporal->ClearTarget(); // none: nothing happens

	temporal->Owner = nullptr;
	temporal->Target = &victim;
	temporal->NextTemporal = temporal;
	temporal->PrevTemporal = temporal;
	temporal->SourceSW = reinterpret_cast<SuperClass *>(0x10);
	temporal->unknown_pointer_38 = temporal;
	victim.TemporalTargetingMe = temporal;
	temporal->Reset();
	Check("Reset: the five words cleared, the target not told", temporal->Target == nullptr && temporal->NextTemporal == nullptr
		&& temporal->PrevTemporal == nullptr && temporal->SourceSW == nullptr && temporal->unknown_pointer_38 == nullptr
		&& victim.TemporalTargetingMe == temporal);
	victim.TemporalTargetingMe = nullptr;
}

void TestTaskForce()
{
	InfantryTypeClass * const infantry = new InfantryTypeClass;
	UnitTypeClass * const vehicle = new UnitTypeClass;
	TaskForceClass * const force = new TaskForceClass("W25UGTF");
	force->Group = 4;
	force->IsGlobal = 1;
	force->CountEntries = 2;
	force->Entries[0] = TaskForceEntryStruct{3, infantry};
	force->Entries[1] = TaskForceEntryStruct{1, infantry};
	Check("infantry only", force->IsInfantryOnly());
	force->Entries[1].Type = vehicle;
	Check("not infantry only with a vehicle", !force->IsInfantryOnly());

	int const forces = TaskForceClass::Array.Count;
	{
		TaskForceClass copy(*force);
		Check("copy: the fields and the entries in use", copy.Group == 4 && copy.IsGlobal == 1 && copy.CountEntries == 2
			&& copy.Entries[0].Amount == 3 && copy.Entries[0].Type == infantry && copy.Entries[1].Type == vehicle
			&& std::strcmp(copy.ID, "W25UGTF") == 0);
		Check("copy: joins no list", TaskForceClass::Array.Count == forces);
	}

	TaskForceClass other(AbstractClass::NoInit{});
	other.Group = 9;
	other.CountEntries = 1;
	other.IsGlobal = 0;
	other.Entries[0] = TaskForceEntryStruct{7, vehicle};
	{
		TaskForceClass const answer = (*force = other);
		Check("assignment: the task-force part copied", force->Group == 9 && force->CountEntries == 1 && force->IsGlobal == 0
			&& force->Entries[0].Amount == 7 && force->Entries[0].Type == vehicle);
		Check("assignment: the type part kept", std::strcmp(force->ID, "W25UGTF") == 0);
		Check("assignment: the answer a copy of the result", answer.Group == 9 && answer.CountEntries == 1
			&& std::strcmp(answer.ID, "W25UGTF") == 0);
	}
	Check("the copies left no list behind", TaskForceClass::Array.Count == forces);
	delete force;
}

void TestTeam()
{
	UnitTypeClass * const type = new UnitTypeClass;
	type->Ammo = 2;
	TeamClass team;
	FakeUnit a;
	FakeUnit b;
	a.Type = type;
	b.Type = type;
	a.Ammo = 1;
	b.Ammo = 2;
	team.FirstUnit = &a;
	a.NextTeamMember = &b;
	b.NextTeamMember = nullptr;
	Check("Contains: members", team.Contains(&a) && team.Contains(&b));
	FakeUnit c;
	Check("Contains: not another", !team.Contains(&c) && !team.Contains(nullptr));
	Check("no member out of ammo", !team.HasMemberOutOfAmmo());
	b.Ammo = 0;
	Check("a member out of ammo", team.HasMemberOutOfAmmo());
	type->Ammo = 0;
	Check("a type without ammunition does not count", !team.HasMemberOutOfAmmo());

	// A dead member is no straggler.
	a.IsAlive = false;
	Check("GatherStraggler: a dead member is not gathered", !team.GatherStraggler(&a));
	Check("GatherStraggler: no member", !team.GatherStraggler(nullptr));

	ScriptActionNode node;
	node.Action = 52;
	node.Argument = 3;
	team.StepCompleted = false;
	team.Step_TalkBubble(&node, false);
	Check("Step_TalkBubble: nothing after the first pass", !team.StepCompleted);
	team.SpawnCell = nullptr;
	team.Step_CenterCamera(&node, false);
	Check("Step_CenterCamera: no spawn cell, the step done", team.StepCompleted);

	// The media steps: the sound, the movie or the theme `argument` asked
	// for, then the step done. Without voices, a movie list or music
	// files here nothing plays.
	bool const voices = VocClass::VoicesEnabled;
	VocClass::VoicesEnabled = false;
	bool const scores = ThemeClass::ScoresPresent;
	ThemeClass::ScoresPresent = false;
	int const queued = ThemeClass::Instance.QueuedTheme;
	bool const tactical = Unsorted::TacticalActive;
	node.Argument = -1;
	team.StepCompleted = false;
	team.Step_PlaySound(&node, true);
	Check("Step_PlaySound: the step done", team.StepCompleted);
	team.StepCompleted = false;
	team.Step_PlayMovie(&node, true);
	Check("Step_PlayMovie: the step done, the view left as it was", team.StepCompleted
		&& Unsorted::TacticalActive == tactical);
	team.StepCompleted = false;
	node.Argument = 4;
	team.Step_PlayMusic(&node, true);
	Check("Step_PlayMusic: the step done, nothing queued without music files", team.StepCompleted
		&& ThemeClass::Instance.QueuedTheme == queued);
	VocClass::VoicesEnabled = voices;
	ThemeClass::ScoresPresent = scores;

	team.FirstUnit = nullptr;
	a.NextTeamMember = nullptr;
}

void TestTechno()
{
	UnitTypeClass * const type = new UnitTypeClass;
	FakeUnit unit;
	unit.Type = type;

	int const oldStep = RulesClass::Instance->LeptonsPerSightIncrease;
	RulesClass::Instance->LeptonsPerSightIncrease = 50;
	Check("height sight bonus: ten per step, toward zero", TechnoClass::GetHeightSightBonus(CoordStruct{0, 0, 260}) == 50
		&& TechnoClass::GetHeightSightBonus(CoordStruct{0, 0, -51}) == -10
		&& TechnoClass::GetHeightSightBonus(CoordStruct{0, 0, 49}) == 0);
	RulesClass::Instance->LeptonsPerSightIncrease = oldStep;

	// The clip line: the view's top + y + offset - 10, then 8 off for
	// the eighths 0 and 6 of the facing, 12 for the eighth 7.
	int const oldTop = TacticalClass::Instance->TacticalPos.Y;
	TacticalClass::Instance->TacticalPos.Y = 100;
	auto const clip = [&](unsigned short raw) {
		unit.PrimaryFacing.SetCurrent(DirStruct{raw, 0});
		unit.SetSinkClipLine(5, 20);
		return static_cast<int>(unit.SinkClipLine);
	};
	Check("sink clip line by facing", clip(0x4000) == 115 && clip(0x0000) == 107 && clip(0xC000) == 107
		&& clip(0xE000) == 103 && clip(0x1000) == 115 && clip(0xF000) == 107);
	TacticalClass::Instance->TacticalPos.Y = oldTop;

	unit.PlanningToken = nullptr;
	Check("no planning token: no nodes", !unit.HasPlanningNodes());

	Check("scan missions", TechnoClass::IsScanMission(Mission::Move) && !TechnoClass::IsScanMission(Mission::Guard)
		&& !TechnoClass::IsScanMission(Mission::Sticky) && !TechnoClass::IsScanMission(Mission::Capture));
	Check("scan missions (the other copy)", TechnoClass::IsScanMission2(Mission::Capture)
		&& !TechnoClass::IsScanMission2(Mission::Guard) && !TechnoClass::IsScanMission2(Mission::Sticky));
	unit.CurrentMission = Mission::Harvest;
	Check("scanning: harvest", unit.IsInScanningMission() && !unit.IsInPeacefulMission());
	unit.CurrentMission = Mission::Open;
	Check("peaceful: open", unit.IsInPeacefulMission() && !unit.IsInScanningMission());
	unit.CurrentMission = Mission::Attack;
	Check("attack: neither", !unit.IsInPeacefulMission() && !unit.IsInScanningMission());

	unit.CurrentTurretNumber = 2;
	unit.unknown_int_128 = 1;
	Check("turret number: changed once", unit.TurretNumberChanged() && !unit.TurretNumberChanged()
		&& unit.unknown_int_128 == 2);

	unit.GattlingValue = 10;
	unit.IncreaseGattlingValue(-3);
	Check("gattling value grows", unit.GattlingValue == 7);

	Check("no turret weapon type", !unit.HasTurretWeapon());

	int const oldFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 500;
	unit.StartTargetingTimer(30);
	Check("targeting timer started", unit.TargetingTimer.StartTime == 500 && unit.TargetingTimer.TimeLeft == 30);
	Unsorted::CurrentFrame = oldFrame;

	unit.Berzerk = true;
	unit.BerzerkDurationLeft = 0;
	unit.TechnoClass::GoBerzerk(40); // FootClass::GoBerzerk() hides it
	Check("berserk already: only the duration", unit.BerzerkDurationLeft == 40 && unit.Berzerk);

	TechnoClass * const drainer = reinterpret_cast<TechnoClass *>(0x2000);
	unit.SetDrainer(drainer);
	Check("drainer set", unit.DrainingMe == drainer);
	unit.DrainingMe = nullptr;

	type->Drainable = true;
	Check("drainable from the type", unit.IsDrainable());
	type->Drainable = false;
	Check("not drainable", !unit.IsDrainable());

	Check("no passengers: the largest range", unit.GetPassengersMinRange() == INT_MAX);
}

void TestTypes()
{
	static UnitTypeClass const type;
	Point2D result{0, 0};
	Point2D const source{12, -7};
	Check("CopyPoint: the source, the result answered", type.CopyPoint(&result, 99, source) == &result
		&& result.X == 12 && result.Y == -7);

	VoxelAnimClass::DeleteAll(); // empty: nothing to do
	Check("DeleteAll: Array empty", VoxelAnimClass::Array.Count == 0);

	int const count = VoxelAnimTypeClass::Array.Count;
	VoxelAnimTypeClass * const piece = new VoxelAnimTypeClass("W25UVOX");
	int const index = VoxelAnimTypeClass::Array.FindItemIndex(piece);
	Check("NameAt: the type's ID", index == count && std::strcmp(VoxelAnimTypeClass::NameAt(static_cast<unsigned>(index)), "W25UVOX") == 0);
	Check("NameAt: past the count, empty", VoxelAnimTypeClass::NameAt(static_cast<unsigned>(count + 2))[0] == '\0'
		&& VoxelAnimTypeClass::NameAt(0xFFFFFFFFu)[0] == '\0');
}

void TestCompare()
{
	ToolTipIndexClass::Node left{5, nullptr};
	ToolTipIndexClass::Node right{0x80000000u, nullptr};
	Check("tool tip compare: signed", ToolTipIndexClass::Compare(&left, &right) == 1
		&& ToolTipIndexClass::Compare(&right, &left) == -1 && ToolTipIndexClass::Compare(&left, &left) == 0);

	// The voxel caches' comparator: pinned through Sort_Table.
	IndexClass<VoxelCacheStruct *> index;
	int const ids[] = {9, INT_MIN, 2, INT_MAX, -1, 0, 2};
	for (int id : ids) {
		index.Add_Index(id, nullptr);
	}
	index.Sort_Table();
	int const sorted[] = {INT_MIN, -1, 0, 2, 2, 9, INT_MAX};
	bool ok = index.Count() == 7 && index.IsSorted;
	for (int i = 0; ok && i < 7; ++i) {
		ok = index.IndexTable[i].ID == sorted[i];
	}
	Check("voxel cache index: sorted by signed id", ok);
}

void TestKeyEncoders()
{
	PKey key;
	unsigned char const exponent[] = {2, 3, 1, 0, 1};
	unsigned char const modulus[] = {2, 5, 3, 0xB9, 0xC1, 0xAE, 0xBB};
	key.DecodeExponent(exponent);
	key.DecodeModulus(modulus);
	unsigned char out[0x120];
	std::memset(out, 0xEE, sizeof(out));
	Check("EncodeModulus: the DER INTEGER back", key.EncodeModulus(out) == 7 && std::memcmp(out, modulus, 7) == 0
		&& out[7] == 0xEE);
	std::memset(out, 0xEE, sizeof(out));
	Check("EncodeExponent: the DER INTEGER back", key.EncodeExponent(out) == 5 && std::memcmp(out, exponent, 5) == 0
		&& out[5] == 0xEE);
	Check("no buffer: 0", key.EncodeModulus(nullptr) == 0 && key.EncodeExponent(nullptr) == 0);
}

// A surface that records what is copied into it.
struct Recording : BSurface
{
	Recording() : BSurface(8, 8) {}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		++Copies;
		To = toRect;
		Source = source;
		From = fromRect;
		Flags[0] = unknown1;
		Flags[1] = unknown2;
		return true;
	}
	int Copies = 0;
	RectangleStruct const * To = nullptr;
	Surface * Source = nullptr;
	RectangleStruct const * From = nullptr;
	bool Flags[2] = {true, false};
};

void TestTactical(World & w)
{
	TacticalClass & view = *TacticalClass::Instance;
	view.ScreenText[0] = 'A';
	view.ScreenText[1] = 'B';
	view.EndGameGraphicsFrame = 5;
	view.ClearScreenText();
	Check("ClearScreenText: emptied, the frame -1", view.ScreenText[0] == 0 && view.ScreenText[1] == 'B'
		&& view.EndGameGraphicsFrame == -1);

	Surface * const oldTemp = DSurface::Temp;
	Surface * const oldTiles = Game::TileSurface;
	Recording temp;
	BSurface tiles(8, 8);
	DSurface::Temp = &temp;
	Game::TileSurface = &tiles;
	view.CopyTilesToView();
	Check("CopyTilesToView: the view's rectangle from the tiles", temp.Copies == 1
		&& temp.To == &DSurface::ViewBounds && temp.From == &DSurface::ViewBounds && temp.Source == &tiles
		&& !temp.Flags[0] && temp.Flags[1]);
	DSurface::Temp = oldTemp;
	Game::TileSurface = oldTiles;

	int px = 0;
	int py = 0;
	// 3 and -5 leptons: (180 / 2) + (300 / 2), (90 / 2) + (-150 / 2).
	TacticalClass::ProjectLeptonsTo(3, -5, &px, &py);
	Check("ProjectLeptonsTo", px == 240 && py == -30);
	TacticalClass::ProjectLeptonsTo(-1, 1, &px, &py);
	Check("ProjectLeptonsTo: negative", px == -60 && py == 0);

	// 15 (x + 2 y) / 576 - 0x10000, 15 (2 y - x) / 576 + 0x10000.
	TacticalClass::UnprojectPixels(100, 50, &px, &py);
	Check("UnprojectPixels", px == 5 - 0x10000 && py == 0 + 0x10000);
	TacticalClass::UnprojectPixels(-1000, 100, &px, &py);
	Check("UnprojectPixels: toward zero", px == -20 - 0x10000 && py == 31 + 0x10000);
	TacticalClass::UnprojectScaled(3, 1, &px, &py);
	// 15 * (512 + 768) = 19200 / 576 = 33; 15 * (512 - 768) = -3840 / 576 = -6.
	Check("UnprojectScaled", px == 33 - 0x10000 && py == -6 + 0x10000);
	TacticalClass::UnprojectScaledFromOrigin(3, 1, &px, &py);
	Check("UnprojectScaledFromOrigin: from (-0x10000, 0x10000)", px == 33 && py == -6);
	TacticalClass::UnprojectScaledFromOrigin(-2, 4, &px, &py);
	// 15 * (2048 - 512) = 23040 / 576 = 40; 15 * (2048 + 512) = 38400 / 576 = 66.
	Check("UnprojectScaledFromOrigin: the origin kept", px == 40 && py == 66);

	// A flat cell of level 2: its floor height.
	CellClass & cell = w.At(3, 4);
	cell.Level = 2;
	cell.SlopeIndex = 0;
	Point2D const spot{3 * 256 + 100, 4 * 256 + 50};
	int const floor = cell.GetFloorHeight(spot);
	Check("GetFloorHeightAt: the cell's floor", floor != 0 && view.GetFloorHeightAt(&spot) == floor);
	cell.Level = 0;

	// No game window: DrawIn draws nothing (the call is all there is).
	RectangleStruct const area{0, 0, 100, 100};
	view.DrawFoggedObjectsIn(&area);

	// The clamp: ClampTacticalPos's answer when it moved the point, the
	// point when it did not or in Armageddon mode.
	Point2D const far{-100000, -100000};
	Point2D expect = far;
	bool const moved = view.ClampTacticalPos(&expect);
	Point2D out{1, 2};
	Check("ClampedTacticalPos: moved, the clamp's answer", moved && view.ClampedTacticalPos(&out, &far) == &out
		&& out.X == expect.X && out.Y == expect.Y);
	bool const oldArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = true;
	out = Point2D{1, 2};
	view.ClampedTacticalPos(&out, &far);
	Check("ClampedTacticalPos: Armageddon mode, the point", out.X == far.X && out.Y == far.Y);
	Unsorted::ArmageddonMode = oldArmageddon;
	Point2D const kept = expect;
	out = Point2D{1, 2};
	Point2D again = kept;
	bool const movedAgain = view.ClampTacticalPos(&again);
	view.ClampedTacticalPos(&out, &kept);
	Check("ClampedTacticalPos: a clamped point unmoved", !movedAgain && out.X == kept.X && out.Y == kept.Y);

	// The cells of ContainingMapCoords, the right and bottom edges out.
	RectangleStruct const oldCoords = view.ContainingMapCoords;
	view.ContainingMapCoords = RectangleStruct{10, -3, 4, 5};
	auto const in = [&](short x, short y) {
		CellStruct const c{x, y};
		return view.ContainsCell(&c);
	};
	Check("ContainsCell: the corners", in(10, -3) && in(13, 1));
	Check("ContainsCell: the right and bottom edges out", !in(14, 0) && !in(10, 2));
	Check("ContainsCell: before the corner out", !in(9, 0) && !in(11, -4));
	view.ContainingMapCoords = oldCoords;
}

void TestKindCode()
{
	struct Row
	{
		int Kind;
		int Code;
	};
	// One kind of each of the twelve cases, and the ends.
	Row const rows[] = {{0, 0}, {-1, 0}, {62, 0}, {1, 0xD}, {59, 0xD}, {2, 0}, {12, 0xA}, {52, 0xA}, {27, 0x16},
		{37, 0x1D}, {19, 8}, {57, 8}, {20, 6}, {21, 5}, {54, 5}, {22, 7}, {23, 0xC}, {34, 9}, {60, 0x2B}, {61, 0x2B},
		{35, 0}, {48, 0}};
	bool ok = true;
	for (Row const & row : rows) {
		if (TEventClass::GetKindCode(row.Kind) != row.Code) {
			std::printf("  kind %d: %d\n", row.Kind, TEventClass::GetKindCode(row.Kind));
			ok = false;
		}
	}
	Check("GetKindCode", ok);
}

void TestLoadValue()
{
	static HouseTypeClass country;
	static HouseClass owner;
	owner.Type = &country;
	static TiberiumClass ore;
	ore.Value = 25;
	TiberiumClass * ores[1] = {&ore};
	LentArray<TiberiumClass *> lent(TiberiumClass::Array, ores, 1);
	FakeUnit unit;
	unit.Owner = &owner;
	unit.Tiberium.AddAmount(3.0f, 0);
	country.IncomeMult = 1.5f;
	// 75 * 1.5 = 112.5, chopped.
	Check("GetLoadValue: times the multiplier, chopped", unit.GetLoadValue() == 112);
	country.IncomeMult = 0.3f;
	// 75 * 0.300000011920929 = 22.50000089...
	Check("GetLoadValue: the float multiplier", unit.GetLoadValue() == 22);
	unit.Tiberium.RemoveAmount(100.0f, 0);
	Check("GetLoadValue: nothing held", unit.GetLoadValue() == 0);
	unit.Owner = nullptr;
}

void TestReadVerse()
{
	Check("ReadVerse: a percent", WarheadTypeClass::ReadVerse("50%") == FPU::Chop_Multiply(50.0, 0.01));
	Check("ReadVerse: a percent read by atoi", WarheadTypeClass::ReadVerse("12.9%") == FPU::Chop_Multiply(12.0, 0.01));
	Check("ReadVerse: a fraction", WarheadTypeClass::ReadVerse("0.75") == 0.75);
	Check("ReadVerse: neither", WarheadTypeClass::ReadVerse("x") == 0.0);
}

// A vehicle that counts its radar refreshes (slot 295).
struct Flashing : FakeUnit
{
	void RadarTrackingFlash() override { ++Flashes; }
	int Flashes = 0;
};

void TestDisguiseAndCrumble()
{
	int const oldFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 77;
	Flashing unit;
	HouseClass * const house = reinterpret_cast<HouseClass *>(0x3000);
	unit.DisguisedAsHouse = house;
	unit.DisguiseAsType(nullptr);
	Check("DisguiseAsType: no type, nothing", !unit.Disguised && unit.DisguisedAsHouse == house && unit.Flashes == 0);
	ObjectTypeClass * const tree = reinterpret_cast<ObjectTypeClass *>(0x4000);
	unit.DisguiseAsType(tree);
	Check("DisguiseAsType: the type, no house, now, the radar told", unit.Disguise == tree
		&& unit.DisguisedAsHouse == nullptr && unit.Disguised && unit.DisguiseCreationFrame == 77 && unit.Flashes == 1);
	unit.Disguise = nullptr;
	unit.Disguised = false;

	// The terrain object stays out of every list (the default constructor).
	alignas(TerrainClass) static unsigned char raw[sizeof(TerrainClass)];
	TerrainClass * const terrain = new (raw) TerrainClass;
	terrain->Animation.Value = 5;
	terrain->Animation.Rate = 9;
	terrain->Animation.Timer.Clock = 123;
	terrain->StartCrumbling();
	Check("StartCrumbling: from 0, every 2 frames, now", terrain->IsCrumbling && terrain->Animation.Value == 0
		&& terrain->Animation.Rate == 2 && terrain->Animation.Timer.StartTime == 77
		&& terrain->Animation.Timer.TimeLeft == 2 && terrain->Animation.Timer.Clock == 123);
	terrain->Animation.Value = 4;
	Unsorted::CurrentFrame = 90;
	terrain->StartCrumbling();
	Check("StartCrumbling: once only", terrain->Animation.Value == 4 && terrain->Animation.Timer.StartTime == 77);
	Unsorted::CurrentFrame = oldFrame;
}

void TestShadowRecords()
{
	int const before = ShadowControlClass::Array.Count;
	ShadowControlClass::Add(1, 2, 3, 4, 5, RectangleStruct{6, 7, 8, 9}, 10);
	bool ok = ShadowControlClass::Array.Count == before + 1;
	ShadowControlClass * const record = ok ? ShadowControlClass::Array.Items[before] : nullptr;
	Check("Add: a record appended", ok && record != nullptr);
	if (record != nullptr) {
		Check("Add: the ten words", record->Word00 == 1 && record->Word04 == 2 && record->Word08 == 3
			&& record->Word0C == 4 && record->Word10 == 5 && record->Rect14.X == 6 && record->Rect14.Y == 7
			&& record->Rect14.Width == 8 && record->Rect14.Height == 9 && record->Word24 == 10);
		::operator delete(record);
		ShadowControlClass::Array.Count = before;
	}
}

} // namespace

int main()
{
	static World world;
	TestTactical(world);
	TestStubs();
	TestActionText();
	TestTriggers();
	TestTemporal();
	TestTaskForce();
	TestTeam();
	TestTechno();
	TestTypes();
	TestCompare();
	TestShadowRecords();
	TestKeyEncoders();
	TestDisguiseAndCrumble();
	TestKindCode();
	TestLoadValue();
	TestReadVerse();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_gaps_test: all passed\n");
	return 0;
}
