// VERIFIES 0x44D700
// VERIFIES 0x447F10
// VERIFIES 0x456E00
// VERIFIES 0x457020
// VERIFIES 0x456750
// VERIFIES 0x453840
// VERIFIES 0x447540
// VERIFIES 0x447210
// BuildingClass slots (wave 14b, lower range): the pips (174), the fire
// error (240), the flash (82), the radar (201), the range ring (76), the
// FLH (44) and the cursor's answers over a cell (28) and an object (29).
//
// Expected values by hand from the disassembly. Each body is called by its
// qualified name on a building whose other slots (occupants, power,
// turret, the angle to the target, the weapons, the sensors, the cursor
// questions, the light) are scripted. TechnoClass's bodies the building
// bodies call first (GetPipFillLevel, GetFireError, MouseOverCell,
// MouseOverObject, GetFLH, separately verified) are called again by their
// qualified names as twins: the test reads what they answer for its
// scene, then checks what the building makes of it. The range ring
// (Game::DrawRadialIndicator, converted) draws on a surface that records
// its ellipses. Action names (YRpp): None 0, Move 1, NoMove 2,
// Self_Deploy 4, Attack 5, Harvest 6, Select 7, ToggleSelect 8.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "color/colorstruct.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "platform/keyboard.h"
#include "platform/time.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "shell/radialindicator.h"
#include "tactical/tacticalclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * me = nullptr;    // index 0, the human player at this computer
HouseClass * enemy = nullptr; // index 1
HouseClass * houses[2] = {};

unsigned char const BuildingFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object);

// A stand-in palette pointer (never read).
char paletteBytes[16];
LightConvertClass * const Palette = reinterpret_cast<LightConvertClass *>(paletteBytes);

// A building whose other slots are scripted.
struct Site : FakeBuilding
{
	// The cursor's questions, as tests/w13a_mouseover_test.cpp scripts them.
	bool IsActive() const override { return Active; }
	bool IsControllable() const override { return Controllable; }
	bool IsUnitFactory() const override { return Factory; }
	bool IsArmed() const override { return Armed; }
	bool CanBeSelected() const override { return Selectable; }
	bool IsCloseEnough3D(CoordStruct const *, int) const override { return Close3D; }
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool alt) const override
	{
		return alt ? OccupiedAlt : Occupied;
	}
	int SelectWeapon(AbstractClass *) const override { return 0; }
	WeaponStruct * GetWeapon(int index) override { return index == 0 || index == 1 ? &Weapons[index] : nullptr; }
	// Slot 240 for the cursor code (BuildingClass's is tested by name).
	int GetFireError(AbstractClass *, int, bool) override { return FireError; }

	int GetOccupantCount() const override { return Occupants; }
	bool IsPowerOnline() const override { return Powered; }
	bool HasTurret() const override { return Turret; }
	DirStruct * FireAngleTo(DirStruct * buffer, AbstractClass * target) const override
	{
		LastAngleTarget = target;
		*buffer = Angle;
		return buffer;
	}
	bool IsSensorVisibleToPlayer() const override
	{
		++SensorsAsked;
		return Sensed;
	}
	int VisualCharacter(short, HouseClass *) const override { return Visual; }
	LightConvertClass * GetRemapColour() const override { return Palette; }
	int GetFlashingIntensity(int intensity) const override { return intensity + 7; }
	bool IsIronCurtained() const override { return Curtained; }

	bool Active = true;
	bool Controllable = true;
	bool Factory = false;
	bool Armed = true;
	bool Selectable = true;
	bool Close3D = false;
	int Occupied = 0;
	int OccupiedAlt = 0;
	int FireError = 0;
	WeaponStruct Weapons[2]{};
	int Occupants = 0;
	bool Powered = true;
	bool Turret = false;
	DirStruct Angle{0, 0};
	mutable AbstractClass * LastAngleTarget = nullptr;
	bool Sensed = false;
	mutable int SensorsAsked = 0;
	int Visual = 0;
	bool Curtained = false;
};

BuildingTypeClass * NewType()
{
	BuildingTypeClass * const type = new BuildingTypeClass; // never deleted
	type->LegalTarget = true;
	type->Selectable = true;
	type->Strength = 100;
	return type;
}

// A building of `owner` on cell (x, y).
Site * Structure(HouseClass * owner, int x, int y)
{
	Site * const building = new Site; // never deleted
	building->Type = NewType();
	building->Owner = owner;
	building->AbstractFlags = BuildingFlags;
	building->SameZone = true;
	Place(*building, Centre(x, y));
	return building;
}

WeaponTypeClass * Gun(bool ground)
{
	WeaponTypeClass * const weapon = new WeaponTypeClass; // never deleted
	weapon->Warhead = new WarheadTypeClass;
	weapon->Projectile = new BulletTypeClass;
	weapon->Projectile->AG = ground;
	weapon->Damage = 50;
	return weapon;
}

// The modifier keys: GameOptionsClass's pairs.
int const MoveKey = 0x10;
int const FireKey = 0x11;
int const SelectKey = 0x12;
int const MoveKey2 = 0x20;
short const Down = static_cast<short>(-0x8000);

void Keys(bool move, bool fire, bool select, bool move2 = false)
{
	Platform::Keyboard_AsyncStates[MoveKey] = move ? Down : 0;
	Platform::Keyboard_AsyncStates[FireKey] = fire ? Down : 0;
	Platform::Keyboard_AsyncStates[SelectKey] = select ? Down : 0;
	Platform::Keyboard_AsyncStates[MoveKey2] = move2 ? Down : 0;
}

// Bare ground, every cell mapped, no fog, no keys; the player's house in
// control.
void Fresh()
{
	world->Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
			world->At(x, y).FoggedObjects = nullptr;
		}
	}
	ScenarioClass::Instance->SpecialFlags = 0;
	Keys(false, false, false);
	HouseClass::CurrentPlayer = me;
	me->IsHumanPlayer = true;
	me->IsInPlayerControl = false;
	me->Allies = 0;
	enemy->Allies = 0;
	Game::IsActive = false;
	Game::hWnd = nullptr;
}

void TestPipFill()
{
	Fresh();
	Site & building = *Structure(me, 5, 5);
	BuildingTypeClass & type = *building.Type;
	type.PipScale = 1; // ammo
	type.Ammo = 4;
	building.Ammo = 2;
	int const techno = building.TechnoClass::GetPipFillLevel();
	CheckIs("pips: another scale: TechnoClass's (2 of 4)", techno, 2);
	CheckIs("pips: another scale: as TechnoClass", building.BuildingClass::GetPipFillLevel(), techno);

	// Ore: TechnoClass would show the stored ore; the building shows none
	// unless it is a Weeder.
	type.PipScale = 2;
	type.Storage = 10;
	building.Tiberium.AddAmount(5.0f, 0);
	Check("pips: ore, TechnoClass shows some", building.TechnoClass::GetPipFillLevel() > 0);
	CheckIs("pips: ore, not a Weeder: none", building.BuildingClass::GetPipFillLevel(), 0);

	// A Weeder: the house's weed share (4 of WeedCapacity 10) of the pips
	// (min(WeedCapacity, 1 cell * 60 / 8 = 7) = 7): 2.8, truncated.
	type.Weeder = true;
	world->Rules.WeedCapacity = 10;
	me->OwnedWeed.AddAmount(4.0f, 0);
	CheckIs("pips: Weeder: 0.4 of 7 truncated", building.BuildingClass::GetPipFillLevel(), 2);
	me->OwnedWeed.AddAmount(6.0f, 0);
	CheckIs("pips: Weeder: full", building.BuildingClass::GetPipFillLevel(), 7);
	me->OwnedWeed.RemoveAmount(10.0f, 0);
	CheckIs("pips: Weeder: none held", building.BuildingClass::GetPipFillLevel(), 0);
	world->Rules.WeedCapacity = 0;
}

void TestFireError()
{
	Fresh();
	Site & building = *Structure(me, 5, 5);
	BuildingTypeClass & type = *building.Type;
	building.Weapons[0].WeaponType = Gun(true);
	CellClass * const target = &world->At(6, 5);
	building.CurrentMission = Mission::Guard;

	// A garrison building: only one that may fire and holds someone.
	type.CanBeOccupied = true;
	building.Occupants = 1;
	CheckIs("fire: a garrison that may not fire", building.BuildingClass::GetFireError(target, 0, false), 5);
	type.CanOccupyFire = true;
	building.Occupants = 0;
	CheckIs("fire: an empty garrison", building.BuildingClass::GetFireError(target, 0, false), 5);
	building.Occupants = 1;
	int const techno = building.TechnoClass::GetFireError(target, 0, false);
	CheckIs("fire: TechnoClass's answer here is OK", techno, 0);
	CheckIs("fire: a manned garrison fires", building.BuildingClass::GetFireError(target, 0, false), 0);
	type.CanBeOccupied = false;
	type.CanOccupyFire = false;
	building.Occupants = 0;

	Site & tower = *Structure(enemy, 9, 9);
	building.DrainingMe = &tower;
	CheckIs("fire: drained", building.BuildingClass::GetFireError(target, 0, false), 5);
	building.DrainingMe = nullptr;
	type.EMPulseCannon = true;
	CheckIs("fire: an EMPulseCannon", building.BuildingClass::GetFireError(target, 0, false), 6);
	type.EMPulseCannon = false;
	building.CurrentMission = Mission::Selling;
	CheckIs("fire: being sold", building.BuildingClass::GetFireError(target, 0, false), 5);
	building.CurrentMission = Mission::Construction;
	CheckIs("fire: being built", building.BuildingClass::GetFireError(target, 0, false), 5);
	building.CurrentMission = Mission::Guard;
	building.Powered = false;
	CheckIs("fire: no power", building.BuildingClass::GetFireError(target, 0, false), 6);
	building.Powered = true;
	building.DelayBeforeFiring = 4;
	CheckIs("fire: the delay before firing", building.BuildingClass::GetFireError(target, 0, false), 3);
	building.DelayBeforeFiring = 0;
	CheckIs("fire: TechnoClass's ILLEGAL for no target",
		building.BuildingClass::GetFireError(nullptr, 0, false), building.TechnoClass::GetFireError(nullptr, 0, false));
	CheckIs("fire: no turret: OK", building.BuildingClass::GetFireError(target, 0, false), 0);
	Check("fire: no turret, no angle asked", building.LastAngleTarget == nullptr);

	// A turret facing 0x4000 (PrimaryFacing at rest there).
	building.Turret = true;
	building.PrimaryFacing.SetCurrent(DirStruct{0x4000, 0});
	building.Angle = DirStruct{0x4800, 0};
	CheckIs("turret: 0x800 off: OK", building.BuildingClass::GetFireError(target, 0, false), 0);
	Check("turret: the angle to the target asked", building.LastAngleTarget == target);
	building.Angle = DirStruct{0x3800, 0};
	CheckIs("turret: 0x800 the other way: OK", building.BuildingClass::GetFireError(target, 0, false), 0);
	building.Angle = DirStruct{0x4801, 0};
	CheckIs("turret: 0x801 off: FACING", building.BuildingClass::GetFireError(target, 0, false), 2);
	building.Angle = DirStruct{0xC000, 0}; // half a turn: -0x8000 as a short
	CheckIs("turret: half a turn: FACING", building.BuildingClass::GetFireError(target, 0, false), 2);
	// LIBRARY Delta6 (Phobos 0.5's fix): an OmniFire= weapon need not wait
	// for the turret (gamemd: it does).
	building.Weapons[0].WeaponType->OmniFire = true;
	CheckIs("turret: OmniFire, half a turn: FACING (gamemd's)", building.BuildingClass::GetFireError(target, 0, false), 2);
	Library::Select(Library::Id::Delta6);
	CheckIs("turret, delta6: OmniFire, half a turn: OK", building.BuildingClass::GetFireError(target, 0, false), 0);
	building.Weapons[0].WeaponType->OmniFire = false;
	CheckIs("turret, delta6: not OmniFire: FACING", building.BuildingClass::GetFireError(target, 0, false), 2);
	Library::Clear();
	type.TurretAnimIsVoxel = true;
	building.Angle = DirStruct{0x4001, 0};
	CheckIs("voxel turret: one off: FACING", building.BuildingClass::GetFireError(target, 0, false), 2);
	building.Angle = DirStruct{0x4000, 0};
	CheckIs("voxel turret: on: OK", building.BuildingClass::GetFireError(target, 0, false), 0);
	type.TurretAnimIsVoxel = false;
	building.Angle = DirStruct{0x6000, 0};
	CheckIs("turret: TechnoClass's error first", building.BuildingClass::GetFireError(nullptr, 0, false), 5);
}

void TestFlash()
{
	Fresh();
	Site & building = *Structure(me, 5, 5);
	world->At(5, 5).Intensity_Normal = 600;
	AnimTypeClass lit;
	lit.ShouldUseCellDrawer = true;
	AnimTypeClass plain;
	AnimClass first;
	first.Type = &lit;
	AnimClass second;
	second.Type = &plain;
	building.Anims[0] = &first;
	building.Anims[3] = &second;
	building.Translucency = 15;
	building.Visual = 5;
	building.NeedsRedraw = false;

	building.BuildingClass::Flash(9);
	Check("flash: redrawn", building.NeedsRedraw);
	CheckIs("flash: TechnoClass's flash started", building.Flashing.DurationRemaining, 9);
	CheckIs("flash: the light of the cell, flashing (slot 281)", building.LightDrawn, 607);
	Check("flash: a cell-drawn animation takes the palette and light", first.LightConvert == Palette
		&& first.TintColor == 607);
	Check("flash: another keeps its own", second.LightConvert == nullptr && second.TintColor != 607);
	Check("flash: translucency 15 of a hidden building is 16", first.TranslucencyLevel == 16
		&& second.TranslucencyLevel == 16);

	// 0: no redraw flag; the iron curtain tints.
	building.NeedsRedraw = false;
	building.Curtained = true;
	building.Translucency = 2;
	building.BuildingClass::Flash(0);
	Check("flash 0: not redrawn", !building.NeedsRedraw);
	CheckIs("flash 0: TechnoClass's flash", building.Flashing.DurationRemaining, 0);
	int const tinted = building.GetEffectTintIntensity(607);
	CheckIs("flash: iron curtain: the effect tint", building.LightDrawn, static_cast<short>(tinted));
	Check("flash: iron curtain: the animations too", first.TintColor == (tinted & 0xFFFF)
		&& first.TranslucencyLevel == 2);
	building.Curtained = false;

	// An airstrike on this building tints too; one on another does not.
	AirstrikeClass strike;
	building.Airstrike = &strike;
	strike.Target = &building;
	building.BuildingClass::Flash(0);
	CheckIs("flash: an airstrike on it", building.LightDrawn, static_cast<short>(tinted));
	Site & other = *Structure(me, 8, 8);
	strike.Target = &other;
	building.BuildingClass::Flash(0);
	CheckIs("flash: an airstrike on another", building.LightDrawn, 607);
	strike.Target = nullptr;
	building.Airstrike = nullptr;
	building.Anims[0] = nullptr;
	building.Anims[3] = nullptr;
}

void TestRadar()
{
	Fresh();
	Site & building = *Structure(enemy, 5, 5);
	int detection = 0;

	// Shows outright: on the map, uncloaked, not fogged or shrouded.
	Check("radar: shows", building.BuildingClass::IsRadarVisible(&detection) && building.SensorsAsked == 0
		&& detection == 0);
	building.Type->Invisible = true;
	Check("radar: Invisible", !building.BuildingClass::IsRadarVisible(&detection));
	building.Type->Invisible = false;
	building.InLimbo = true;
	Check("radar: in limbo", !building.BuildingClass::IsRadarVisible(&detection));
	building.InLimbo = false;

	// The player's own: once discovered.
	Site & mine = *Structure(me, 6, 6);
	mine.CloakState = 2;
	mine.DiscoveredByCurrentPlayer = false;
	Check("radar: the player's, not discovered", !mine.BuildingClass::IsRadarVisible(&detection));
	mine.DiscoveredByCurrentPlayer = true;
	Check("radar: the player's, discovered", mine.BuildingClass::IsRadarVisible(&detection) && mine.SensorsAsked == 0);

	// Outside the usable area.
	Site & far = *Structure(enemy, 0, 0);
	Check("radar: outside the usable area", !far.BuildingClass::IsRadarVisible(&detection));

	// Hidden: cloaked, translucency 15 or fogged: the sensors decide; the
	// player not being allied notes detection 1 unless fogged.
	for (int hidden = 0; hidden < 3; ++hidden) {
		building.CloakState = hidden == 0 ? 2 : 0;
		building.Translucency = hidden == 1 ? 15 : 0;
		building.IsFogged = hidden == 2;
		building.Sensed = false;
		detection = 0;
		Check("radar: hidden, not sensed", !building.BuildingClass::IsRadarVisible(&detection) && detection == 0);
		building.Sensed = true;
		bool const shows = building.BuildingClass::IsRadarVisible(&detection);
		Check("radar: hidden, sensed", shows);
		CheckIs("radar: hidden, sensed: the detection", detection, hidden == 2 ? 0 : 1);
	}
	building.CloakState = 2;
	building.Translucency = 0;
	building.IsFogged = false;
	me->Allies = 1 << 1;
	detection = 0;
	Check("radar: an ally's, sensed", building.BuildingClass::IsRadarVisible(&detection) && detection == 0);
	me->Allies = 0;
	building.CloakState = 0;

	// Shrouded at both corners of a 2 x 2 foundation, with a game window.
	int window = 0;
	building.Type->Shape = Foundation::_2x2;
	for (int y = 5; y <= 6; ++y) {
		for (int x = 5; x <= 6; ++x) {
			world->At(x, y).AltFlags = 0;
		}
	}
	building.Location = CoordStruct{5 * 256, 5 * 256, 0};
	building.Sensed = false;
	Check("radar: shrouded, no game window: shows", building.BuildingClass::IsRadarVisible(&detection));
	Game::hWnd = &window;
	Check("radar: shrouded: the sensors decide", !building.BuildingClass::IsRadarVisible(&detection));
	building.Sensed = true;
	detection = 0;
	Check("radar: shrouded, sensed: no detection", building.BuildingClass::IsRadarVisible(&detection) && detection == 0);
	world->At(6, 6).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	building.Sensed = false;
	Check("radar: the far corner mapped: shows", building.BuildingClass::IsRadarVisible(&detection));
	Game::hWnd = nullptr;
}

struct EllipseCall
{
	int X;
	int Y;
	int RadiusX;
	int RadiusY;
	unsigned Color;
};

// A surface that records the ring's ellipses and lines.
struct Recorder : Surface
{
	Recorder() : Surface(640, 480) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return false; }
	bool DrawEllipse(int x, int y, int radiusX, int radiusY, RectangleStruct, unsigned color) override
	{
		Ellipses.push_back(EllipseCall{x, y, radiusX, radiusY, color});
		return true;
	}
	bool DrawSubtractiveLine_AZ(RectangleStruct const *, Point2D const *, Point2D const *, ColorStruct const *,
		unsigned, unsigned, bool, bool, bool, bool, float) override
	{
		++Lines;
		return true;
	}
	void Clear()
	{
		Ellipses.clear();
		Lines = 0;
	}
	std::vector<EllipseCall> Ellipses;
	int Lines = 0;
};

bool SameEllipses(std::vector<EllipseCall> const & a, std::vector<EllipseCall> const & b)
{
	if (a.size() != b.size()) {
		return false;
	}
	for (std::size_t i = 0; i < a.size(); ++i) {
		if (a[i].X != b[i].X || a[i].Y != b[i].Y || a[i].RadiusX != b[i].RadiusX || a[i].RadiusY != b[i].RadiusY
			|| a[i].Color != b[i].Color) {
			return false;
		}
	}
	return true;
}

void TestRadialIndicator()
{
	Fresh();
	Recorder temp;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &temp;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 2000, 2000};
	TacticalClass::view_bound = RectangleStruct{0, 0, 2000, 2000};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	Site & building = *Structure(me, 5, 5);
	BuildingTypeClass & type = *building.Type;
	type.PsychicDetectionRadius = 3; // GetRadialIndicatorRange: 3 cells
	building.HasPower = true;
	me->Color = ColorStruct{200, 100, 50};
	CoordStruct centre;
	building.GetCoords(&centre);

	// The plain ring: as the ring drawn by hand with the building's centre,
	// darkened, the lines from the argument's low byte.
	building.BuildingClass::DrawRadialIndicator(0x100);
	std::vector<EllipseCall> const drawn = temp.Ellipses;
	int const lines = temp.Lines;
	temp.Clear();
	Game::DrawRadialIndicator(false, true, centre, me->Color, 3.0f, false, true);
	Check("ring: as drawn by hand", drawn.size() == 2 && SameEllipses(drawn, temp.Ellipses));
	CheckIs("ring: (3 + 0.5) / sqrt(2) * 60 = 148", drawn.empty() ? 0 : drawn[0].RadiusX, 148);
	CheckIs("ring: no lines for 0x100", lines, 0);
	temp.Clear();
	building.BuildingClass::DrawRadialIndicator(1);
	CheckIs("ring: the lines for 1", temp.Lines, 4);
	temp.Clear();

	building.HasPower = false;
	building.BuildingClass::DrawRadialIndicator(1);
	Check("ring: no power, none", temp.Ellipses.empty());
	building.HasPower = true;
	me->IsHumanPlayer = false;
	building.BuildingClass::DrawRadialIndicator(1);
	Check("ring: not the player's, none", temp.Ellipses.empty());
	me->IsHumanPlayer = true;
	type.PsychicDetectionRadius = 0;
	building.BuildingClass::DrawRadialIndicator(1);
	Check("ring: no range, none", temp.Ellipses.empty());
	type.PsychicDetectionRadius = 3;

	// The pulse: the clock read before and after must fall in the same
	// step (else the test asks again).
	type.ConcentricRadialIndicator = true;
	std::vector<EllipseCall> pulse;
	unsigned phase = 0;
	for (int tries = 0; tries < 100; ++tries) {
		unsigned const before = (Platform_TimeGetTime() >> 1) & 0x3FF;
		temp.Clear();
		building.BuildingClass::DrawRadialIndicator(1);
		unsigned const after = (Platform_TimeGetTime() >> 1) & 0x3FF;
		if (before == after) {
			pulse = temp.Ellipses;
			phase = before;
			break;
		}
	}
	// What the pulse draws at that step, by hand.
	temp.Clear();
	if ((phase & 0x200) == 0) {
		ColorStruct color = me->Color;
		if ((phase & 0x100) == 0) {
			AdjustColor(color, static_cast<int>(~phase & 0xFF), ColorStruct{255, 255, 255});
		}
		Game::DrawRadialIndicator(false, false, centre, color, 3.0f, false, true);
	}
	unsigned const inner = (148u * phase) >> 10;
	if (inner > 32) {
		Game::DrawRadialIndicator(false, false, centre, me->Color, static_cast<float>(inner), true, true);
	}
	Check("pulse: as by hand at the clock's step", SameEllipses(pulse, temp.Ellipses));
	CheckIs("pulse: no lines", temp.Lines, 0);
	type.ConcentricRadialIndicator = false;

	DSurface::Temp = savedTemp;
	DSurface::ViewBounds = savedView;
	TacticalClass::view_bound = RectangleStruct{0, 0, 640, 400};
	Drawing::RedShiftLeft = Drawing::RedShiftRight = 0;
	Drawing::GreenShiftLeft = Drawing::GreenShiftRight = 0;
	Drawing::BlueShiftLeft = Drawing::BlueShiftRight = 0;
}

bool SameCoord(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void TestFLH()
{
	Fresh();
	Site & building = *Structure(me, 5, 5);
	BuildingTypeClass & type = *building.Type;
	building.Location.Z = 40;
	CoordStruct corner;
	building.GetRenderCoords(&corner);
	CoordStruct turret;
	building.TechnoClass::GetFLH(&turret, 0, CoordStruct{0, 0, 0});
	CoordStruct result;
	CoordStruct const base{1, 2, 3};

	// Nothing special: TechnoClass's FLH over no offset (base not read).
	building.BuildingClass::GetFLH(&result, 0, base);
	Check("flh: TechnoClass's over no offset", SameCoord(result, turret));

	// A garrison: the occupant's muzzle flash (pixels through the view's
	// matrix) over the corner.
	type.CanBeOccupied = true;
	building.Occupants = 2;
	building.FiringOccupantIndex = 1;
	type.MuzzleFlash[1] = Point2D{30, -12};
	Point2D pixel;
	TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &type.MuzzleFlash[1]);
	Check("flh: the matrix moves the pixels", pixel.X != 0 || pixel.Y != 0);
	building.BuildingClass::GetFLH(&result, 0, base);
	Check("flh: a garrison's muzzle over the corner",
		SameCoord(result, CoordStruct{corner.X + pixel.X, corner.Y + pixel.Y, corner.Z}));
	building.Occupants = 0;
	building.BuildingClass::GetFLH(&result, 0, base);
	Check("flh: an empty garrison: TechnoClass's", SameCoord(result, turret));
	type.CanBeOccupied = false;

	// PrimaryFirePixelOffset over the corner, or over the turret's FLH.
	type.PrimaryFirePixelOffset = Point2D{8, 20};
	TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &type.PrimaryFirePixelOffset);
	building.BuildingClass::GetFLH(&result, 0, base);
	Check("flh: the pixel offset over the corner",
		SameCoord(result, CoordStruct{corner.X + pixel.X, corner.Y + pixel.Y, corner.Z}));
	type.PrimaryFireDualOffset = true;
	building.BuildingClass::GetFLH(&result, 0, base);
	Check("flh: dual: over TechnoClass's FLH",
		SameCoord(result, CoordStruct{turret.X + pixel.X, turret.Y + pixel.Y, turret.Z}));
	type.PrimaryFireDualOffset = false;
	type.PrimaryFirePixelOffset = Point2D{8, 0xFFFF};
	TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &type.PrimaryFirePixelOffset);
	building.BuildingClass::GetFLH(&result, 0, base);
	Check("flh: one coordinate set is enough",
		SameCoord(result, CoordStruct{corner.X + pixel.X, corner.Y + pixel.Y, corner.Z}));
	type.PrimaryFirePixelOffset = Point2D{0xFFFF, 0xFFFF};

	// A voxel turret: the turret animation's position in pixels.
	type.TurretAnimIsVoxel = true;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position = Point2D{-16, 6};
	TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position);
	building.BuildingClass::GetFLH(&result, 0, base);
	Check("flh: a voxel turret: moved by its animation's position",
		SameCoord(result, CoordStruct{turret.X + pixel.X, turret.Y + pixel.Y, turret.Z}));
	type.TurretAnimIsVoxel = false;

	// A voxel barrel: its end for the previous shot (the weapon's burst
	// read).
	building.Weapons[0].WeaponType = Gun(true);
	building.Weapons[0].WeaponType->Burst = 2;
	type.BarrelAnimIsVoxel = true;
	type.VoxelBarrelOffsetToBarrelEnd = CoordStruct{100, 40, 30};
	type.VoxelBarrelScale = 1.0;
	CoordStruct end;
	building.GetBarrelEndCoords(&end, 0, true);
	CoordStruct current;
	building.GetBarrelEndCoords(&current, 0, false);
	building.BuildingClass::GetFLH(&result, 0, base);
	Check("flh: a voxel barrel's end for the previous shot", SameCoord(result, end) && !SameCoord(end, current));
	type.BarrelAnimIsVoxel = false;
}

// The cursor's answers. TechnoClass's (converted, called by the building
// first) answers nothing but None for a building the player does not
// control, and BuildingClass's last rule makes any answer for a unit
// factory of the player's Move: the factory's rally-point rules show in
// the zone question they ask (slot 179, recorded by the fake) and in the
// answers of a building that is no unit factory.
void TestMouseOverCell()
{
	Fresh();
	Site & building = *Structure(me, 5, 5);
	BuildingTypeClass & type = *building.Type;
	CellStruct const cell{7, 7};
	CellClass & target = world->At(7, 7);

	// TechnoClass's Move and NoMove as they are.
	CheckIs("cell: TechnoClass's Move", building.TechnoClass::MouseOverCell(&cell, false, false), 1);
	CheckIs("cell: Move", building.BuildingClass::MouseOverCell(&cell, false, false), 1);
	building.OccupiedAlt = 2;
	CheckIs("cell: TechnoClass's NoMove", building.TechnoClass::MouseOverCell(&cell, false, false), 2);
	CheckIs("cell: NoMove", building.BuildingClass::MouseOverCell(&cell, false, false), 2);
	building.OccupiedAlt = 0;
	type.InvisibleInGame = true;
	CheckIs("cell: InvisibleInGame", building.BuildingClass::MouseOverCell(&cell, false, false), 0);
	type.InvisibleInGame = false;
	me->IsHumanPlayer = false;
	CheckIs("cell: not the player's: TechnoClass's None", building.TechnoClass::MouseOverCell(&cell, false, false), 0);
	CheckIs("cell: not the player's: None", building.BuildingClass::MouseOverCell(&cell, false, false), 0);
	me->IsHumanPlayer = true;

	// A unit factory of the player's: Move whatever the rules say.
	building.Factory = true;
	type.Factory = AbstractType::UnitType;
	int asked = building.SameZoneAsked;
	CheckIs("factory, no force move: TechnoClass's Move", building.TechnoClass::MouseOverCell(&cell, false, false), 1);
	CheckIs("factory, no force move: Move (the last rule)", building.BuildingClass::MouseOverCell(&cell, false, false),
		1);
	Check("factory, no force move: no zone asked", building.SameZoneAsked == asked);
	Keys(true, false, false);
	building.SameZone = false;
	CheckIs("factory, force move, out of the zone: Move (the last rule)",
		building.BuildingClass::MouseOverCell(&cell, false, false), 1);
	Check("factory, force move: the zone of the cell's middle asked (Z 0)", building.SameZoneAsked == asked + 1
		&& SameCoord(building.LastSameZoneCoords, CoordStruct{7 * 256 + 128, 7 * 256 + 128, 0}));
	building.SameZone = true;
	Keys(false, false, false, true);
	building.BuildingClass::MouseOverCell(&cell, false, false);
	Check("factory, the second force-move key: the zone asked", building.SameZoneAsked == asked + 2);
	type.Factory = AbstractType::AircraftType;
	building.BuildingClass::MouseOverCell(&cell, false, false);
	Check("an aircraft factory: no zone asked", building.SameZoneAsked == asked + 2);
	type.Factory = AbstractType::UnitType;
	// Not controllable: TechnoClass's Move (a unit factory with force
	// move) is None at once, the zone not asked.
	Keys(true, false, false);
	building.Controllable = false;
	CheckIs("factory, not controllable: TechnoClass's Move", building.TechnoClass::MouseOverCell(&cell, false, false),
		1);
	building.BuildingClass::MouseOverCell(&cell, false, false);
	Check("factory, not controllable: no zone asked", building.SameZoneAsked == asked + 2);
	building.Controllable = true;
	Keys(false, false, false);

	// Attack: TechnoClass's on the ground with force fire.
	building.Factory = false;
	type.Factory = AbstractType::None;
	WeaponTypeClass * const gun = Gun(true);
	building.Weapons[0].WeaponType = gun;
	Keys(false, true, false);
	CheckIs("attack: TechnoClass's Attack", building.TechnoClass::MouseOverCell(&cell, false, false), 5);
	CheckIs("attack: Attack", building.BuildingClass::MouseOverCell(&cell, false, false), 5);
	gun->Projectile->AG = false;
	CheckIs("attack: not at the ground: None", building.BuildingClass::MouseOverCell(&cell, false, false), 0);
	gun->Projectile->AG = true;
	type.EMPulseCannon = true;
	CheckIs("attack: an EMPulseCannon: None", building.BuildingClass::MouseOverCell(&cell, false, false), 0);
	type.EMPulseCannon = false;
	building.CurrentMission = Mission::Selling;
	CheckIs("attack: selling: None", building.BuildingClass::MouseOverCell(&cell, false, false), 0);
	// A unit factory: Attack stays; being sold, the last rule's Move.
	building.Factory = true;
	CheckIs("attack, selling, a unit factory: Move", building.BuildingClass::MouseOverCell(&cell, false, false), 1);
	building.CurrentMission = Mission::Guard;
	CheckIs("attack, a unit factory: Attack", building.BuildingClass::MouseOverCell(&cell, false, false), 5);
	building.Factory = false;
	Keys(false, false, false);

	// A building that unpacks: TechnoClass asked without the fog; a Move
	// onto visible ore for a gatherer that is its own destination is
	// Harvest.
	UnitTypeClass * const truck = new UnitTypeClass; // never deleted
	type.UndeploysInto = truck;
	target.Land = LandType::Tiberium;
	CheckIs("unpack: TechnoClass's Move without the fog", building.TechnoClass::MouseOverCell(&cell, false, false), 1);
	CheckIs("unpack: ore, not a gatherer: Move", building.BuildingClass::MouseOverCell(&cell, true, false), 1);
	type.ResourceGatherer = true;
	type.ResourceDestination = true;
	CheckIs("unpack: ore, a gatherer: Harvest", building.BuildingClass::MouseOverCell(&cell, true, false), 6);
	CheckIs("unpack: without checkFog: TechnoClass's way", building.BuildingClass::MouseOverCell(&cell, false, false), 1);
	type.ResourceDestination = false;
	CheckIs("unpack: ore, not its own destination", building.BuildingClass::MouseOverCell(&cell, true, false), 1);
	type.ResourceDestination = true;
	target.AltFlags = 0; // shrouded
	CheckIs("unpack: shrouded ore: Move", building.BuildingClass::MouseOverCell(&cell, true, false), 1);
	target.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	target.Land = LandType::Clear;
	CheckIs("unpack: clear ground: Move", building.BuildingClass::MouseOverCell(&cell, true, false), 1);
	type.UndeploysInto = nullptr;
	type.ResourceGatherer = false;
	type.ResourceDestination = false;
}

void TestMouseOverObject()
{
	Fresh();
	Site & building = *Structure(me, 5, 5);
	BuildingTypeClass & type = *building.Type;
	Site & other = *Structure(enemy, 7, 7);

	// InvisibleInGame: this one or the one under the cursor.
	type.InvisibleInGame = true;
	CheckIs("object: InvisibleInGame", building.BuildingClass::MouseOverObject(&other, false), 0);
	type.InvisibleInGame = false;
	other.Type->InvisibleInGame = true;
	CheckIs("object: over an InvisibleInGame building", building.BuildingClass::MouseOverObject(&other, false), 0);
	other.Type->InvisibleInGame = false;

	// Attack: TechnoClass's on the enemy building.
	WeaponTypeClass * const gun = Gun(true);
	building.Weapons[0].WeaponType = gun;
	CheckIs("attack: TechnoClass's Attack", building.TechnoClass::MouseOverObject(&other, false), 5);
	CheckIs("attack: Attack", building.BuildingClass::MouseOverObject(&other, false), 5);
	gun->Projectile->AG = false;
	CheckIs("attack: not at the ground: TechnoClass's", building.TechnoClass::MouseOverObject(&other, false), 5);
	CheckIs("attack: not at the ground: None", building.BuildingClass::MouseOverObject(&other, false), 0);
	gun->Projectile->AG = true;
	type.EMPulseCannon = true;
	CheckIs("attack: an EMPulseCannon: None", building.BuildingClass::MouseOverObject(&other, false), 0);
	type.EMPulseCannon = false;
	building.CurrentMission = Mission::Selling;
	CheckIs("attack: selling: None", building.BuildingClass::MouseOverObject(&other, false), 0);
	building.CurrentMission = Mission::Guard;
	other.Type->Immune = true;
	int const immune = building.TechnoClass::MouseOverObject(&other, false);
	if (immune == 5) {
		CheckIs("attack: an Immune target: NoMove", building.BuildingClass::MouseOverObject(&other, false), 2);
	}
	other.Type->Immune = false;

	// ToggleSelect as it is: force select over the player's own building.
	Site & mine = *Structure(me, 8, 6);
	Keys(false, false, true);
	CheckIs("toggle: TechnoClass's", building.TechnoClass::MouseOverObject(&mine, false), 8);
	CheckIs("toggle: as it is", building.BuildingClass::MouseOverObject(&mine, false), 8);
	Keys(false, false, false);

	// Move onto an object with force move: a factory's rally point.
	Keys(true, false, false);
	building.Weapons[0].WeaponType = nullptr;
	CheckIs("move: TechnoClass's Move with force move", building.TechnoClass::MouseOverObject(&mine, false), 1);
	CheckIs("move: not a factory: Move", building.BuildingClass::MouseOverObject(&mine, false), 1);
	building.Controllable = false;
	int const uncontrolled = building.TechnoClass::MouseOverObject(&mine, false);
	if (uncontrolled == 1 || uncontrolled == 2) {
		CheckIs("move: not controllable: Select", building.BuildingClass::MouseOverObject(&mine, false), 7);
	}
	building.Controllable = true;
	type.Factory = AbstractType::UnitType;
	int asked = building.SameZoneAsked;
	CheckIs("move: a vehicle factory with force move: Move", building.BuildingClass::MouseOverObject(&mine, false), 1);
	Check("move: the zone of the object's cell's middle (Z 0)", building.SameZoneAsked == asked + 1
		&& SameCoord(building.LastSameZoneCoords, CoordStruct{8 * 256 + 128, 6 * 256 + 128, 0}));
	building.SameZone = false;
	CheckIs("move: out of the zone: NoMove", building.BuildingClass::MouseOverObject(&mine, false), 2);
	building.SameZone = true;
	world->At(8, 6).Passability = 6;
	CheckIs("move: an impassable cell: NoMove", building.BuildingClass::MouseOverObject(&mine, false), 2);
	world->At(8, 6).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	CheckIs("move: an impassable bridge head: Move", building.BuildingClass::MouseOverObject(&mine, false), 1);
	world->At(8, 6).Flags = 0;
	world->At(8, 6).Passability = 0;
	type.Factory = AbstractType::InfantryType;
	CheckIs("move: a barracks: Move", building.BuildingClass::MouseOverObject(&mine, false), 1);
	type.Factory = AbstractType::AircraftType;
	building.SameZone = false;
	asked = building.SameZoneAsked;
	CheckIs("move: an aircraft factory: Move", building.BuildingClass::MouseOverObject(&mine, false), 1);
	Check("move: an aircraft factory: no zone asked", building.SameZoneAsked == asked);
	building.SameZone = true;
	type.Factory = AbstractType::BuildingType;
	world->At(8, 6).Passability = 6;
	CheckIs("move: a building factory: no rally point", building.BuildingClass::MouseOverObject(&mine, false), 1);
	world->At(8, 6).Passability = 0;
	Keys(false, false, false);
	type.Factory = AbstractType::UnitType;
	int const unforced = building.TechnoClass::MouseOverObject(&mine, false);
	if (unforced == 1 || unforced == 2) {
		CheckIs("move: a factory without force move: Select", building.BuildingClass::MouseOverObject(&mine, false), 7);
	}
	type.Factory = AbstractType::None;
}

// Self_Deploy: TechnoClass answers it over the only selected object,
// itself; the building's rules then decide.
void TestSelfDeploy()
{
	Fresh();
	Site & building = *Structure(me, 5, 5);
	BuildingTypeClass & type = *building.Type;
	int const savedCount = ObjectClass::CurrentObjects.Count;
	ObjectClass::CurrentObjects.Count = 0;
	ObjectClass::CurrentObjects.AddItem(&building);
	CheckIs("deploy: TechnoClass's Self_Deploy", building.TechnoClass::MouseOverObject(&building, false), 4);

	CheckIs("deploy: nothing to deploy: None", building.BuildingClass::MouseOverObject(&building, false), 0);
	building.Occupants = 1;
	CheckIs("deploy: a garrison with someone: Self_Deploy", building.BuildingClass::MouseOverObject(&building, false),
		4);
	building.Occupants = 0;
	type.UnitAbsorb = true;
	CheckIs("deploy: a bio reactor, empty: None", building.BuildingClass::MouseOverObject(&building, false), 0);
	building.Passengers.NumPassengers = 1;
	CheckIs("deploy: a bio reactor, full: Self_Deploy", building.BuildingClass::MouseOverObject(&building, false), 4);
	type.UnitAbsorb = false;
	type.InfantryAbsorb = true;
	CheckIs("deploy: an infantry absorber, full: Self_Deploy",
		building.BuildingClass::MouseOverObject(&building, false), 4);
	type.InfantryAbsorb = false;
	CheckIs("deploy: passengers alone: None", building.BuildingClass::MouseOverObject(&building, false), 0);
	building.Passengers.NumPassengers = 0;

	// A factory: unless it is the primary one.
	type.Factory = AbstractType::UnitType;
	building.IsPrimaryFactory = false;
	CheckIs("deploy: a factory: Self_Deploy", building.BuildingClass::MouseOverObject(&building, false), 4);
	building.IsPrimaryFactory = true;
	CheckIs("deploy: the primary factory: None", building.BuildingClass::MouseOverObject(&building, false), 0);
	type.Factory = AbstractType::None;
	building.IsPrimaryFactory = false;

	// A gap generator of the player's: more spare power than its
	// ExtraPowerDrain, unless supercharged.
	type.GapGenerator = true;
	type.ExtraPowerDrain = 50;
	me->PowerOutput = 200;
	me->PowerDrain = 150;
	CheckIs("gap: 50 spare of 50: None", building.BuildingClass::MouseOverObject(&building, false), 0);
	me->PowerDrain = 149;
	CheckIs("gap: 51 spare: Self_Deploy", building.BuildingClass::MouseOverObject(&building, false), 4);
	me->PowerDrain = 300;
	building.GapSuperCharged = true;
	CheckIs("gap: supercharged: Self_Deploy", building.BuildingClass::MouseOverObject(&building, false), 4);
	building.GapSuperCharged = false;
	type.Factory = AbstractType::UnitType;
	me->PowerDrain = 0;
	building.IsPrimaryFactory = true;
	CheckIs("gap: also the primary factory: None", building.BuildingClass::MouseOverObject(&building, false), 0);
	building.IsPrimaryFactory = false;
	type.Factory = AbstractType::None;
	// Not the player's house (CurrentPlayer another, in control all the
	// same): the other rules.
	HouseClass::CurrentPlayer = enemy;
	me->PowerDrain = 300;
	int const theirs = building.TechnoClass::MouseOverObject(&building, false);
	CheckIs("gap, the house in control not the current player: TechnoClass's Self_Deploy", theirs, 4);
	CheckIs("gap, not the current player's: nothing to deploy: None",
		building.BuildingClass::MouseOverObject(&building, false), 0);
	building.Occupants = 1;
	CheckIs("gap, not the current player's: someone inside: Self_Deploy",
		building.BuildingClass::MouseOverObject(&building, false), 4);
	building.Occupants = 0;
	HouseClass::CurrentPlayer = me;
	me->PowerOutput = 0;
	me->PowerDrain = 0;
	type.GapGenerator = false;
	type.ExtraPowerDrain = 0;

	ObjectClass::CurrentObjects.Count = savedCount;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	me = new HouseClass;    // never deleted
	enemy = new HouseClass; // never deleted
	me->ArrayIndex = 0;
	enemy->ArrayIndex = 1;
	houses[0] = me;
	houses[1] = enemy;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	GameOptionsClass::Instance.KeyForceMove1 = MoveKey;
	GameOptionsClass::Instance.KeyForceFire1 = FireKey;
	GameOptionsClass::Instance.KeyForceSelect1 = SelectKey;
	GameOptionsClass::Instance.KeyForceMove2 = MoveKey2;
	GameOptionsClass::Instance.KeyForceFire2 = 0x21;
	GameOptionsClass::Instance.KeyForceSelect2 = 0x22;

	TestPipFill();
	TestFireError();
	TestFlash();
	TestRadar();
	TestRadialIndicator();
	TestFLH();
	TestMouseOverCell();
	TestMouseOverObject();
	TestSelfDeploy();

	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
