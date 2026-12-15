// VERIFIES 0x728A00
// VERIFIES 0x72A210
// VERIFIES 0x72A110
// VERIFIES 0x72A150
// VERIFIES 0x72A200
// VERIFIES 0x728A50
// VERIFIES 0x728A60
// VERIFIES 0x728A90
// VERIFIES 0x728AF0
// VERIFIES 0x728C00
// VERIFIES 0x728E30
// VERIFIES 0x7291D0
// VERIFIES 0x7291F0
// VERIFIES 0x729370
// VERIFIES 0x729480
// VERIFIES 0x7294E0
// VERIFIES 0x729580
// VERIFIES 0x7298F0
// VERIFIES 0x729AA0
// VERIFIES 0x729B40
// VERIFIES 0x729E50
// VERIFIES 0x72A020
// VERIFIES 0x72A060
// VERIFIES 0x72A090
// VERIFIES 0x72A0E0
// VERIFIES 0x72A1A0
// VERIFIES 0x72A1C0
// VERIFIES 0x72A1E0
// VERIFIES 0x4B4D70
// The tunnel locomotor on the wave 10a ground (16 x 16 flat clear cells,
// level 0). Expected values by hand from the pseudocode and the
// disassembly. The few trigonometric steps use the cardinal directions,
// whose values come out of the game's tables exactly (east: atan2 0, the
// direction 0x3FFF, sin 0 and cos 1.0; north: the float half pi, the
// direction 0, sin 1.0 and cos the table's tiny sin(pi) residue): worked out
// with a Python model of the tables (src/runtime/math.cpp's generation).
// The screen offset Z_Adjust starts from is asked of TacticalClass (a
// converted function not under test) and checked to be below the ground.
#include "w12n_common.h"

#include "cell/cellclass.h"
#include "graphics/matrix3dmath.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "locomotion/teleportlocomotionclass.h"
#include "locomotion/tunnellocomotionclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

using namespace W12n;

namespace {

World * world = nullptr;

using Dig = TunnelLocomotionClass::DigState;

// A vehicle on flat ground at level 0: its height is its Z. The speed is
// the test's; the speed setting, position update, sight and deselection
// are recorded.
struct Digger : Vehicle
{
	int GetHeight() const override { return Location.Z; }
	int GetCurrentSpeed() const override { return Speed; }
	void SetSpeedPercentage(double percentage) override
	{
		++SpeedSets;
		LastSpeed = percentage;
	}
	void UpdatePosition(int how) override
	{
		++Updates;
		LastUpdate = how;
	}
	void See(unsigned, unsigned) override { ++Sees; }
	void Deselect() override { ++Deselects; }

	int Speed = 12;
	int SpeedSets = 0;
	double LastSpeed = -1.0;
	int Updates = 0;
	int LastUpdate = -1;
	int Sees = 0;
	int Deselects = 0;
};

struct Things
{
	HouseClass House;
	UnitTypeClass Type;
	AnimTypeClass DigAnim;
	Digger Unit;
	TunnelLocomotionClass Loco;
};

constexpr int Frame = 100;

void Ready(Things & t)
{
	world->Reset();
	Unsorted::CurrentFrame = Frame;
	Unsorted::ArmageddonMode = false;
	world->Rules.Dig = &t.DigAnim;
	t.DigAnim.Start = 0;
	t.DigAnim.End = 4;
	t.DigAnim.Rate = 1;
	t.Type.ROT = 7;
	t.Type.Strength = 100;
	t.House.IsHumanPlayer = false;
	t.House.IsInPlayerControl = false;
	t.Unit.Type = &t.Type;
	t.Unit.Owner = &t.House;
	t.Unit.Locomotor = nullptr;
	t.Unit.Destination = nullptr;
	t.Unit.IsSelected = false;
	t.Unit.IsFallingDown = false;
	t.Unit.BeingWarpedOut = false;
	t.Unit.PrimaryFacing = FacingClass(4);
	t.Unit.PrimaryFacing.SetCurrent(Dir(0));
	t.Unit.Speed = 12;
	t.Unit.SpeedSets = 0;
	t.Unit.LastSpeed = -1.0;
	t.Unit.Updates = 0;
	t.Unit.LastUpdate = -1;
	t.Unit.Sees = 0;
	t.Unit.Deselects = 0;
	t.Unit.Marks = 0;
	t.Unit.Disappears = 0;
	t.Unit.DamagesReceived = 0;
	t.Unit.OccupiedScripted = true;
	t.Unit.Occupied = 0;
	t.Unit.OccupiedAsked = 0;
	t.Unit.LastOccupiedCell = nullptr;
	Place(t.Unit, Centre(5, 5));
	t.Loco.~TunnelLocomotionClass();
	new (&t.Loco) TunnelLocomotionClass();
	t.Loco.Link_To_Object(&t.Unit);
}

bool At(ObjectClass const & object, int x, int y, int z)
{
	return object.Location.X == x && object.Location.Y == y && object.Location.Z == z;
}

bool Is(CoordStruct const & coord, int x, int y, int z)
{
	return coord.X == x && coord.Y == y && coord.Z == z;
}

// The dig timer as if started `ago` frames back for `rate` frames.
void Timer(TunnelLocomotionClass & loco, int rate, int ago)
{
	loco.DigTimer.StartTime = Unsorted::CurrentFrame - ago;
	loco.DigTimer.TimeLeft = rate;
	loco.DigRate = rate;
}

void TestBasics(Things & t)
{
	Ready(t);
	TunnelLocomotionClass & loco = t.Loco;
	Check("ctor: idle", loco.State == Dig::Idle);
	Check("ctor: no destination", Is(loco.Coords, 0, 0, 0));
	CheckIs("ctor: timer stamped", loco.DigTimer.StartTime, Frame);
	CheckIs("ctor: no time", loco.DigTimer.TimeLeft, 0);
	CheckIs("ctor: no rate", loco.DigRate, 0);
	Check("ctor: flag clear", !loco.bool38);
	CheckIs("size", loco.Size(), 0x3C);

	ClassID id{};
	CheckIs("class id: no buffer", loco.GetClassID(nullptr), static_cast<long>(0x80004003u));
	CheckIs("class id: ok", loco.GetClassID(&id), 0);
	Check("class id: {4A582743-9839-11D1-B709-00A024DDAFD1}",
		SameId(id, 0x4A582743u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}));

	// Moving, moving now, destination.
	loco.Coords = CoordStruct{1, 2, 3};
	Check("idle: not moving", !loco.Is_Moving() && !loco.Is_Moving_Now());
	Check("idle: destination is where it is", Is(loco.Destination(), 1408, 1408, 0));
	loco.State = Dig::PreDigIn;
	Check("turning to dig: moving but not now", loco.Is_Moving() && !loco.Is_Moving_Now());
	Check("moving: destination is Coords", Is(loco.Destination(), 1, 2, 3));
	loco.State = Dig::Digging;
	Check("digging: moving now", loco.Is_Moving() && loco.Is_Moving_Now());

	// The per-state answers, states 0 to 7.
	int const gradients[8] = {2, 2, 2, 2, 2, 2, 2, 2};
	bool const shadows[8] = {true, true, true, false, false, false, true, true};
	bool const surfacing[8] = {false, false, false, false, false, true, true, false};
	for (int s = 0; s < 8; ++s) {
		loco.State = static_cast<Dig>(s);
		CheckIs("Z gradient (2, and the base's 2)", loco.Z_Gradient(), gradients[s]);
		Check("shadow", loco.Is_To_Have_Shadow() == shadows[s]);
		Check("surfacing", loco.Is_Surfacing() == surfacing[s]);
		CheckIs("layer", static_cast<int>(loco.In_Which_Layer()),
			static_cast<int>(s == 4 ? Layer::Underground : Layer::Ground));
		CheckIs("visual: plain", loco.Visual_Character(false), s == 4 ? 4 : 0);
		CheckIs("visual: raw", loco.Visual_Character(true), s == 4 ? 5 : 0);
		CheckIs("can fire: only idle", loco.Can_Fire(), s == 0 ? 0 : 7);
	}

	// Do_Turn turns the body (the desired facing).
	loco.Do_Turn(Dir(0x2000));
	CheckIs("turn: body's desired facing", Desired(t.Unit.PrimaryFacing), 0x2000);

	// Can_Enter_Cell: a cell that cannot be burrowed answers 7, except in
	// Armageddon mode.
	CheckIs("enter: clear ground", loco.Can_Enter_Cell(CellStruct{5, 5}), 0);
	world->At(6, 5).SlopeIndex = 1;
	CheckIs("enter: a slope cannot be burrowed", loco.Can_Enter_Cell(CellStruct{6, 5}), 7);
	Unsorted::ArmageddonMode = true;
	CheckIs("enter: Armageddon", loco.Can_Enter_Cell(CellStruct{6, 5}), 0);
	Unsorted::ArmageddonMode = false;
	world->At(6, 5).SlopeIndex = 0;

	// The timer's time left (0x4B4D70).
	CDTimerClass timer;
	timer.StartTime = -1;
	timer.TimeLeft = 30;
	CheckIs("timer: stopped keeps its time", LocomotionClass::Timer_Left(timer), 30);
	timer.StartTime = Frame - 10;
	CheckIs("timer: running", LocomotionClass::Timer_Left(timer), 20);
	timer.StartTime = Frame - 30;
	CheckIs("timer: just run out", LocomotionClass::Timer_Left(timer), 0);
	timer.StartTime = Frame - 40;
	CheckIs("timer: long run out", LocomotionClass::Timer_Left(timer), 0);
}

void TestMoveAndStop(Things & t)
{
	Ready(t);
	TunnelLocomotionClass & loco = t.Loco;
	// Move_To from idle: the destination raised to the ground (the unit
	// type's slot 27), then the turn to dig in.
	loco.Move_To(CoordStruct{2176, 1408, -300});
	Check("move: destination on the ground", Is(loco.Coords, 2176, 1408, 0));
	Check("move: turning to dig", loco.State == Dig::PreDigIn);
	CheckIs("move: nothing marked", t.Unit.Marks, 0);
	// A second order while turning: the new destination, same state.
	loco.Move_To(CoordStruct{640, 1408, 0});
	Check("move again: new destination", Is(loco.Coords, 640, 1408, 0) && loco.State == Dig::PreDigIn);

	// Under ground already: straight to digging (marked up first).
	Ready(t);
	t.Unit.Location.Z = -256;
	loco.Move_To(CoordStruct{2176, 1408, 0});
	Check("move below: digging", loco.State == Dig::Digging);
	Check("move below: marked up", t.Unit.Marks == 1 && t.Unit.LastMark == MarkType::Up);
	// But not while going down or coming up.
	Dig const keep[5] = {Dig::DugIn, Dig::PreDigOut, Dig::PreDigIn, Dig::DiggingOut, Dig::DiggingIn};
	for (Dig const s : keep) {
		loco.State = s;
		loco.Move_To(CoordStruct{1920, 1408, 0});
		Check("move below: state kept", loco.State == s && Is(loco.Coords, 1920, 1408, 0));
	}
	CheckIs("move below: no more marks", t.Unit.Marks, 1);

	// Nothing for an object being warped out.
	Ready(t);
	t.Unit.BeingWarpedOut = true;
	loco.Move_To(CoordStruct{2176, 1408, 0});
	Check("move: warped out: nothing", loco.State == Dig::Idle && Is(loco.Coords, 0, 0, 0));
	t.Unit.BeingWarpedOut = false;

	// Stop_Moving.
	Ready(t);
	loco.Coords = CoordStruct{9, 9, 9};
	loco.State = Dig::DiggingIn;
	loco.Stop_Moving();
	Check("stop going down: comes out", loco.State == Dig::DugOut && Is(loco.Coords, 0, 0, 0));
	loco.Coords = CoordStruct{9, 9, 9};
	loco.State = Dig::DugIn;
	loco.Stop_Moving();
	Check("stop dug in: up again", loco.State == Dig::PreDigOut && Is(loco.Coords, 0, 0, 0));
	Dig const forget[4] = {Dig::PreDigIn, Dig::PreDigOut, Dig::DiggingOut, Dig::DugOut};
	for (Dig const s : forget) {
		loco.Coords = CoordStruct{9, 9, 9};
		loco.State = s;
		loco.Stop_Moving();
		Check("stop: destination dropped, state kept", loco.State == s && Is(loco.Coords, 0, 0, 0));
	}
	loco.Coords = CoordStruct{9, 9, 9};
	loco.State = Dig::Idle;
	loco.Stop_Moving();
	Check("stop idle: nothing", loco.State == Dig::Idle && Is(loco.Coords, 9, 9, 9));
	// Digging within 362 leptons (sqrt 131072) of the destination: kept.
	t.Unit.Location = Centre(5, 5, -256);
	loco.State = Dig::Digging;
	loco.Coords = Centre(6, 5);
	loco.Stop_Moving();
	Check("stop digging near: kept", loco.State == Dig::Digging && Is(loco.Coords, 1664, 1408, 0));
	// Farther: up at the nearest burrowable cell, its own here.
	loco.Coords = Centre(8, 5);
	loco.Stop_Moving();
	Check("stop digging far: up here", loco.State == Dig::Digging && Is(loco.Coords, 1408, 1408, 0));
	CheckIs("stop digging far: not crushed", t.Unit.DamagesReceived, 0);
}

void TestProcess(Things & t)
{
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Ready(t);
	TunnelLocomotionClass & loco = t.Loco;
	Check("process idle: false", !loco.Process());

	// Turning to dig: the body is turned toward the destination first
	// (east is 0x3FFF in the game's arithmetic).
	loco.Coords = Centre(8, 5);
	loco.State = Dig::PreDigIn;
	Check("process: true", loco.Process());
	CheckIs("pre dig in: turned east", Desired(t.Unit.PrimaryFacing), 0x3FFF);
	Check("pre dig in: still turning", loco.State == Dig::PreDigIn);
	CheckIs("pre dig in: no dirt yet", AnimClass::Array.Count, anims);
	// Facing it: down it goes, 64 / ROT 7 / TunnelSpeed 1.0 = 9 frames.
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x3FFF));
	loco.bool38 = true;
	loco.Process();
	Check("pre dig in: digging in", loco.State == Dig::DiggingIn);
	Check("pre dig in: timer 9", loco.DigTimer.StartTime == Frame && loco.DigTimer.TimeLeft == 9 && loco.DigRate == 9);
	CheckIs("pre dig in: the dirt", AnimClass::Array.Count, anims + 1);
	Check("pre dig in: the dirt is the Dig animation", AnimClass::Array.Items[anims]->Type == &t.DigAnim);
	Check("pre dig in: flag cleared", !loco.bool38);

	// Going down: nothing until the timer runs out.
	Unsorted::CurrentFrame = Frame + 8;
	loco.Process();
	Check("digging in: waits", loco.State == Dig::DiggingIn && t.Unit.Disappears == 0);
	Unsorted::CurrentFrame = Frame + 9;
	loco.Process();
	Check("digging in: dug in", loco.State == Dig::DugIn);
	Check("digging in: full speed", t.Unit.SpeedSets == 1 && t.Unit.LastSpeed == 1.0);
	Check("digging in: gone from view", t.Unit.Disappears == 1 && !t.Unit.LastDisappearPermanent);
	CheckIs("digging in: more dirt", AnimClass::Array.Count, anims + 2);
	Unsorted::CurrentFrame = Frame;

	// Dug in: down by the speed (at least 5 leptons a frame) to -256.
	loco.Process();
	Check("dug in: down 12", At(t.Unit, 1408, 1408, -12));
	t.Unit.Speed = 3;
	loco.Process();
	Check("dug in: down at least 5", At(t.Unit, 1408, 1408, -17));
	t.Unit.Speed = 12;
	t.Unit.Location.Z = -250;
	loco.Process();
	Check("dug in: not below -256", At(t.Unit, 1408, 1408, -256) && loco.State == Dig::DugIn);
	loco.Process();
	Check("dug in at depth: digging", loco.State == Dig::Digging);
	Check("dug in at depth: marked up", t.Unit.Marks == 1 && t.Unit.LastMark == MarkType::Up);
	// The worker's own test of the depth (Process tests it first).
	loco.State = Dig::DugIn;
	loco.ProcessDugIn();
	Check("dug in worker at depth: digging", loco.State == Dig::Digging && t.Unit.Marks == 2);

	// Digging: 19 leptons a frame toward the destination; east...
	loco.Process();
	Check("digging: 19 east", At(t.Unit, 1427, 1408, -256));
	// ... north (the game's cos of its quarter turn is a tiny residue).
	t.Unit.Location = Centre(5, 5, -256);
	loco.Coords = Centre(5, 2);
	loco.Process();
	Check("digging: 19 north", At(t.Unit, 1408, 1389, -256));
	// A crate's speed: gamemd 19 still; Library Delta 4 (Phobos 0.4) takes
	// the speed multipliers underground, and SubterraneanSpeed= and
	// SubterraneanHeight=, general and the type's own.
	t.Unit.SpeedMultiplier = 2.0;
	t.Unit.Location = Centre(5, 5, -256);
	loco.Coords = Centre(8, 5);
	loco.Process();
	Check("digging with a doubled speed: gamemd 19 east", At(t.Unit, 1427, 1408, -256));
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	t.Unit.Location = Centre(5, 5, -256);
	loco.Process();
	Check("delta4 digging with a doubled speed: 38 east", At(t.Unit, 1446, 1408, -256) && loco.State == Dig::Digging);
	CCINIClass ini;
	ini.WriteString("General", "SubterraneanSpeed", "10");
	ini.WriteString("General", "SubterraneanHeight", "-300");
	Library::Delta4::Read_Tunnel_Rules(&ini);
	t.Unit.Location = Centre(5, 5, -256);
	loco.Process();
	Check("delta4 SubterraneanSpeed=10 doubled: 20 east", At(t.Unit, 1428, 1408, -256));
	ini.WriteString(t.Type.ID, "SubterraneanSpeed", "15");
	Library::Delta4::Read_Tunnel_Keys(&t.Type, &ini);
	t.Unit.Location = Centre(5, 5, -256);
	loco.Process();
	Check("delta4 the type's SubterraneanSpeed=15 doubled: 30 east", At(t.Unit, 1438, 1408, -256));
	// Within one step of 30 (less than 31) it arrives, at the general depth.
	t.Unit.Location = CoordStruct{2176 - 30, 1408, -256};
	loco.Process();
	Check("delta4 within a step: arrived at SubterraneanHeight=-300", At(t.Unit, 2176, 1408, -300)
		&& loco.State == Dig::PreDigOut);
	// Dug in at -256: on down to -300 before it travels.
	loco.State = Dig::DugIn;
	t.Unit.Location = Centre(5, 5, -256);
	loco.Process();
	Check("delta4 dug in at -256: on down by 12", At(t.Unit, 1408, 1408, -268) && loco.State == Dig::DugIn);
	t.Unit.Location.Z = -295;
	loco.Process();
	Check("delta4 dug in: not below -300", At(t.Unit, 1408, 1408, -300) && loco.State == Dig::DugIn);
	loco.Process();
	Check("delta4 dug in at -300: digging", loco.State == Dig::Digging);
	ini.WriteString(t.Type.ID, "SubterraneanHeight", "-200");
	ini.WriteString(t.Type.ID, "SubterraneanSpeed", "-1");
	Library::Delta4::Read_Tunnel_Keys(&t.Type, &ini);
	CheckIs("delta4 the type's SubterraneanHeight=-200", Library::Delta4::Tunnel_Depth(&t.Unit), -200);
	Check("delta4 the type's SubterraneanSpeed=-1: the general 10 doubled", Library::Delta4::Tunnel_Speed(&t.Unit) == 20.0);
	Library::Clear();
	CheckIs("no library: depth -256", Library::Delta4::Tunnel_Depth(&t.Unit), -256);
	CheckIs("no library: arrival 20", Library::Delta4::Tunnel_Arrival(&t.Unit), 20);
	Library::Delta4::Reset();
	t.Unit.SpeedMultiplier = 1.0;
	t.Unit.Marks = 2;
	t.Unit.OccupiedAsked = 0;
	t.Unit.LastOccupiedCell = nullptr;
	loco.State = Dig::Digging;
	t.Unit.Location = Centre(5, 5, -256);
	loco.Coords = Centre(5, 2);
	loco.Process();
	Check("digging again: 19 north", At(t.Unit, 1408, 1389, -256));
	// Within 20 of it: under it at depth, and up when the cell is free.
	t.Unit.Location = CoordStruct{2170, 1408, -256};
	loco.Coords = Centre(8, 5);
	loco.bool38 = true;
	loco.Process();
	Check("digging arrived: under the destination", At(t.Unit, 2176, 1408, -256));
	Check("digging arrived: coming up", loco.State == Dig::PreDigOut && !loco.bool38);
	Check("digging arrived: marked down", t.Unit.Marks == 3 && t.Unit.LastMark == MarkType::Down);
	Check("digging arrived: asked about the cell it is in", t.Unit.OccupiedAsked == 1
		&& t.Unit.LastOccupiedCell == &world->At(8, 5) && t.Unit.LastOccupiedFacing == -1
		&& t.Unit.LastOccupiedSource == nullptr && t.Unit.LastOccupiedAlt);
	// Blocked: on to the nearest burrowable cell (its own here), still digging.
	loco.State = Dig::Digging;
	t.Unit.Location = CoordStruct{2170, 1408, -256};
	t.Unit.Occupied = 1;
	loco.Process();
	Check("digging blocked: still digging, marked up", loco.State == Dig::Digging && t.Unit.Marks == 4
		&& t.Unit.LastMark == MarkType::Up);
	Check("digging blocked: new destination", Is(loco.Coords, 2176, 1408, 0));
	Check("digging blocked: under the old one", At(t.Unit, 2176, 1408, -256));
	CheckIs("digging blocked: not crushed", t.Unit.DamagesReceived, 0);
	t.Unit.Occupied = 0;

	// Coming up: by the speed to the ground; breaking the surface makes dirt.
	int const before = AnimClass::Array.Count;
	loco.State = Dig::PreDigOut;
	t.Unit.Location.Z = -60;
	loco.Process();
	Check("pre dig out: up 12", t.Unit.Location.Z == -48 && loco.State == Dig::PreDigOut);
	CheckIs("pre dig out: breaking the surface", AnimClass::Array.Count, before + 1);
	t.Unit.Location.Z = -10;
	loco.Process();
	Check("pre dig out: not above the ground", t.Unit.Location.Z == 0);
	CheckIs("pre dig out: no more dirt", AnimClass::Array.Count, before + 1);
	loco.Process();
	Check("pre dig out: digging out", loco.State == Dig::DiggingOut);
	Check("pre dig out: looks around", t.Unit.Sees == 1);
	Check("pre dig out: stopped", t.Unit.SpeedSets == 2 && t.Unit.LastSpeed == 0.0);
	Check("pre dig out: timer 64 / 7 = 9", loco.DigTimer.StartTime == Frame && loco.DigTimer.TimeLeft == 9
		&& loco.DigRate == 9);

	// Digging out: when the timer runs out, the position is updated and,
	// alive and on the map, it is idle with no motion.
	AbstractClass * const somewhere = &world->At(3, 3);
	t.Unit.Destination = somewhere;
	Unsorted::CurrentFrame = Frame + 8;
	loco.Process();
	Check("digging out: waits", loco.State == Dig::DiggingOut && t.Unit.Updates == 0);
	Unsorted::CurrentFrame = Frame + 9;
	t.Unit.InLimbo = true;
	loco.Process();
	Check("digging out in limbo: updated only", t.Unit.Updates == 1 && t.Unit.LastUpdate == 2
		&& loco.State == Dig::DiggingOut && t.Unit.Destination == somewhere);
	t.Unit.InLimbo = false;
	loco.Process();
	Check("digging out: idle", loco.State == Dig::Idle && Is(loco.Coords, 0, 0, 0));
	Check("digging out: motion aborted", t.Unit.Updates == 2 && t.Unit.Destination == nullptr);

	// Dug out (a dig in that was stopped): idle when the timer runs out.
	loco.State = Dig::DugOut;
	Timer(loco, 5, 4);
	t.Unit.Destination = somewhere;
	loco.Process();
	Check("dug out: waits", loco.State == Dig::DugOut && t.Unit.Destination == somewhere);
	Timer(loco, 5, 5);
	loco.Process();
	Check("dug out: idle", loco.State == Dig::Idle && t.Unit.Destination == nullptr);

	// Already below ground when going in: dug in at once.
	loco.State = Dig::PreDigIn;
	t.Unit.Location.Z = -5;
	loco.Process();
	Check("pre dig in below: dug in", loco.State == Dig::DugIn);
	loco.State = Dig::DiggingIn;
	loco.Process();
	Check("digging in below: dug in", loco.State == Dig::DugIn);

	// A selected unit of a player other than the current one under the
	// shroud is deselected.
	t.Unit.Location = Centre(5, 5);
	loco.State = Dig::DugOut;
	Timer(loco, 5, 0);
	t.Unit.IsSelected = true;
	loco.Process();
	CheckIs("shrouded: deselected", t.Unit.Deselects, 1);
	world->At(5, 5).AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	loco.Process();
	CheckIs("mapped: kept", t.Unit.Deselects, 1);
	world->At(5, 5).AltFlags = 0;
	t.House.IsInPlayerControl = true;
	loco.Process();
	CheckIs("the player's own: kept", t.Unit.Deselects, 1);
	t.House.IsInPlayerControl = false;
	t.Unit.IsSelected = false;

	DropAnims(anims, destroyed);
	Unsorted::CurrentFrame = Frame;
}

void TestDrawing(Things & t)
{
	Ready(t);
	TunnelLocomotionClass & loco = t.Loco;
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x3FFF)); // the base's 32-step facing 8
	Matrix3D const base = loco.LocomotionClass::Draw_Matrix(nullptr);

	// Idle on flat ground: the key gets the slope (0) and the base its
	// facing; the base's matrix.
	VoxelIndexKey key{3};
	Check("idle flat: base matrix", SameMatrix(loco.Draw_Matrix(&key), base));
	CheckIs("idle flat: key (3 * 64 + 0) << 5 | 8", key.Value, 6152);
	key.Value = -1;
	Check("idle: no key", SameMatrix(loco.Draw_Matrix(&key), base) && key.Value == -1);
	Check("idle: null key", SameMatrix(loco.Draw_Matrix(nullptr), base));
	// On a slope: the ramp's matrix times the base's.
	world->At(5, 5).SlopeIndex = 2;
	key.Value = 1;
	Matrix3D ramp;
	CopyVoxelRampMatrix(&ramp, 2);
	Matrix3D sloped;
	Matrix3D_MatrixMultiply(&sloped, &ramp, &base);
	Check("idle slope: ramp times base", SameMatrix(loco.Draw_Matrix(&key), sloped));
	CheckIs("idle slope: key (1 * 64 + 2) << 5 | 8", key.Value, 2120);

	// LIBRARY Delta4 (Phobos 0.4): a drill vehicle turned over is tilted
	// (gamemd: on its slope only), upright the same; a teleporting one
	// tips onto its slope (gamemd: flat). (This world's ramp matrices are
	// unfilled: the turning over is seen on flat ground.)
	world->At(5, 5).SlopeIndex = 0;
	t.Unit.AngleRotatedSideways = 0.5f;
	key.Value = 1;
	Check("turned over: flat as upright", SameMatrix(loco.Draw_Matrix(&key), base) && key.Value == 2056);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Matrix3D level;
	Matrix3D_MakeIdentity(&level);
	VoxelIndexKey tiltedKey{1};
	Matrix3D const tilted = loco.Tilted_Draw_Matrix(&tiltedKey, &level);
	key.Value = 1;
	Check("delta4: turned over, tilted", SameMatrix(loco.Draw_Matrix(&key), tilted) && key.Value == -1
		&& !SameMatrix(tilted, base));
	t.Unit.AngleRotatedSideways = 0.0f;
	world->At(5, 5).SlopeIndex = 2;
	key.Value = 1;
	Check("delta4: upright, as gamemd's", SameMatrix(loco.Draw_Matrix(&key), sloped) && key.Value == 2120);
	{
		TeleportLocomotionClass teleport;
		teleport.Link_To_Object(&t.Unit);
		key.Value = 1;
		Check("delta4: teleporting, on its slope", SameMatrix(teleport.Draw_Matrix(&key), sloped) && key.Value == 2120);
		t.Unit.Location.Z = 40;
		key.Value = 1;
		Check("delta4: teleporting off the ground, flat", SameMatrix(teleport.Draw_Matrix(&key), base) && key.Value == 2056);
		t.Unit.Location.Z = 0;
		Library::Clear();
		key.Value = 1;
		Check("teleporting: flat", SameMatrix(teleport.Draw_Matrix(&key), base) && key.Value == 40);
	}
	world->At(5, 5).SlopeIndex = 0;

	// Dug in: pitched a quarter turn; the key takes the pitch (50 = pi/2 *
	// 32 truncated) below the base's key shifted up a byte.
	loco.State = Dig::DugIn;
	key.Value = 1;
	Matrix3D pitched = base;
	Matrix3D_RotateY(&pitched, FPU::Chop_To_Float(0x1.921fb54442d18p+0));
	Check("dug in: pitched", SameMatrix(loco.Draw_Matrix(&key), pitched));
	CheckIs("dug in: key 50 | (1 << 5 | 8) << 8", key.Value, 10290);
	// Coming up: the other way; -50 & 63 = 14.
	loco.State = Dig::PreDigOut;
	key.Value = 0;
	Matrix3D down = base;
	Matrix3D_RotateY(&down, FPU::Chop_To_Float(-0x1.921fb54442d18p+0));
	Check("pre dig out: pitched back", SameMatrix(loco.Draw_Matrix(&key), down));
	CheckIs("pre dig out: key 14 | 8 << 8", key.Value, 2062);
	// Digging: no pitch, the key shifted with 0 below.
	loco.State = Dig::Digging;
	key.Value = 2;
	Matrix3D flat = base;
	Matrix3D_RotateY(&flat, 0.0f);
	Check("digging: level", SameMatrix(loco.Draw_Matrix(&key), flat));
	CheckIs("digging: key (2 << 5 | 8) << 8", key.Value, 18432);
	// Going down half way: pitched pi/4 and not cached.
	loco.State = Dig::DiggingIn;
	Timer(loco, 10, 5);
	key.Value = 5;
	Matrix3D half = base;
	Matrix3D_RotateY(&half, FPU::Chop_To_Float(FPU::Chop_Multiply(0.5, 0x1.921fb54442d18p+0)));
	Check("digging in: half pitched", SameMatrix(loco.Draw_Matrix(&key), half));
	CheckIs("digging in: not cached", key.Value, -1);
	loco.State = Dig::DiggingOut;
	key.Value = 5;
	Matrix3D outHalf = base;
	Matrix3D_RotateY(&outHalf, FPU::Chop_To_Float(FPU::Chop_Multiply(0.5, -0x1.921fb54442d18p+0)));
	Check("digging out: half pitched back", SameMatrix(loco.Draw_Matrix(&key), outHalf) && key.Value == -1);
	loco.State = Dig::DugOut;
	key.Value = 5;
	Check("dug out: half pitched", SameMatrix(loco.Draw_Matrix(&key), half) && key.Value == -1);

	// Z_Adjust: the screen offset below the ground plus the tunnel's 45.
	t.Unit.Location = Centre(5, 5, -256);
	CoordStruct where = t.Unit.Location;
	Point2D object;
	TacticalClass::Instance->CoordsToClient(&where, &object);
	where.Z = 0;
	Point2D ground;
	TacticalClass::Instance->CoordsToClient(&where, &ground);
	int const below = object.Y - ground.Y;
	Check("z adjust: drawn below the ground", below > 0);
	t.Unit.PrimaryFacing.SetCurrent(Dir(0));
	loco.State = Dig::Idle;
	CheckIs("z adjust idle: the base's 0", loco.Z_Adjust(), 0);
	loco.State = Dig::DugIn;
	CheckIs("z adjust dug in", loco.Z_Adjust(), below + 45);
	loco.State = Dig::Digging;
	CheckIs("z adjust digging", loco.Z_Adjust(), below + 45);
	loco.State = Dig::PreDigOut;
	CheckIs("z adjust coming up", loco.Z_Adjust(), below + 45);
	// Under way down: 45 times the fraction done, plus below, truncated;
	// the flag set past 0.4. Every step chops (fpu.h): 4 / 10 is the double
	// just under 0.4, which is not past 0.4, and 45 times it is just under
	// 18 (a Python model with exact rationals).
	loco.State = Dig::DiggingIn;
	loco.bool38 = false;
	Timer(loco, 10, 4);
	CheckIs("z adjust 0.4 down: 17", loco.Z_Adjust(), below + 17);
	Check("z adjust 0.4: flag not yet", !loco.bool38);
	Timer(loco, 10, 5);
	CheckIs("z adjust half down", loco.Z_Adjust(), below + 22);
	Check("z adjust past 0.4: flag", loco.bool38);
	// Facing across the screen (direction 80 of 256): the whole 45 at once.
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x5000));
	CheckIs("z adjust side on", loco.Z_Adjust(), below + 45);
	t.Unit.PrimaryFacing.SetCurrent(Dir(0x4000)); // direction 64: not side on
	CheckIs("z adjust direction 64", loco.Z_Adjust(), below + 22);
	// Half way out: (1 - 0.5) * 45.
	loco.State = Dig::DiggingOut;
	CheckIs("z adjust half out", loco.Z_Adjust(), below + 22);
	// 2 / 10 chops to just under 0.2, 1 less that to just under 0.8, and
	// 45 times that to just under 36 (the same model).
	Timer(loco, 10, 2);
	CheckIs("z adjust 0.2 out: 35", loco.Z_Adjust(), below + 35);
}

void TestStream(Things & t)
{
	Ready(t);
	TunnelLocomotionClass & loco = t.Loco;
	loco.LinkedTo = nullptr;
	loco.Owner = nullptr;
	loco.State = Dig::DugIn;
	loco.Coords = CoordStruct{11, 22, -33};
	loco.DigTimer.StartTime = 50;
	loco.DigTimer.TimeLeft = 7;
	loco.DigRate = 7;
	loco.bool38 = true;
	ByteStream out;
	CheckIs("save: ok", loco.LocomotionClass::Save(&out, 1), 0);
	CheckIs("save: id and 0x3C bytes", static_cast<long long>(out.Bytes.size()), 4 + 0x3C);
	Check("save: vtables", out.Word(4) == 0x7F5AF0u && out.Word(8) == 0x7F5A24u);
	CheckIs("save: state", out.Word(4 + 0x18), 3);
	Check("save: coords", out.Word(4 + 0x1C) == 11 && out.Word(4 + 0x20) == 22
		&& out.Word(4 + 0x24) == static_cast<unsigned>(-33));
	Check("save: timer", out.Word(4 + 0x28) == 50 && out.Word(4 + 0x30) == 7 && out.Word(4 + 0x34) == 7);
	CheckIs("save: flag", out.Bytes[4 + 0x38], 1);

	ClearSwizzles();
	Unsorted::CurrentFrame = 300;
	TunnelLocomotionClass * const in = new TunnelLocomotionClass();
	in->DigRate = 99;
	out.Position = 0;
	CheckIs("load: ok", in->Load(&out), 0);
	Check("load: state, coords, flag", in->State == Dig::DugIn && Is(in->Coords, 11, 22, -33) && in->bool38);
	Check("load: timer made anew", in->DigTimer.StartTime == 300 && in->DigTimer.TimeLeft == 0 && in->DigRate == 0);
	CheckIs("load: no stream", in->Load(nullptr), static_cast<long>(0x80004003u));
	ClearSwizzles();
	// The deleting destructor (slot 8).
	delete in;
	Unsorted::CurrentFrame = Frame;
}

} // namespace

int main()
{
	world = new World;
	// The tunnel looks for a way up as a tracked unit (speed type 1).
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	Things * const things = new Things;
	TestBasics(*things);
	TestMoveAndStop(*things);
	TestProcess(*things);
	TestDrawing(*things);
	TestStream(*things);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
