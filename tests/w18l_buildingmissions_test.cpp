// BuildingClass missions (wave 18, lower range): guarding (slot 135) and
// unloading (slot 143).
//
// Expected values by hand from the disassembly, on the wave 10a world. The
// building's other slots (the mission queue, the radio answers, being
// armed, the occupants, the gap, going idle) are scripted and record their
// calls; the door is the converted TransitionTimer (UnloadTimer), set by
// hand. The delay a mission answers is the mission control's Rate (AARate
// for an armed guard) in frames plus 0 to 2 from the scenario's random
// numbers: a copy of the scenario's Randomizer gives the expected draw.
// The passenger an absorber lets out is an infantry whose cell answers,
// Unlimbo and orders are scripted; where it is put down within its cell is
// asked of MapClass::PickInfantrySublocation (converted and separately
// verified). The vehicles leaving a weapons factory carry scripted
// locomotors; a Drive locomotor made for a tunneling one comes from the
// platform's class registry (a recording Drive locomotor). Not exercised:
// an absorber's vehicle passenger (NearByLocation), a weapons factory bib
// with something on it (ClearFactoryBib's own test covers the scatter),
// the production animation (no animation types here) and the sounds.
// VERIFIES 0x4496B0
// VERIFIES 0x44D880
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "locomotion/drivelocomotionclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>
#include <set>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

unsigned char const BuildingFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object);

struct Site : FakeBuilding
{
	void QueueMission(Mission mission, bool start) override
	{
		Queued.push_back(mission);
		LastQueuedStart = start;
	}
	bool NextMission() override
	{
		++Nexts;
		return true;
	}
	bool IsArmed() const override { return Armed; }
	int GetOccupantCount() const override { return Occupants; }
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Sent.push_back(command);
		LastSentTo = target;
		return command == RadioCommand::QueryMoving ? MovingAnswer : RadioCommand::AnswerNegative;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		ToFirst.push_back(command);
		if (command == RadioCommand::QueryReadiness) {
			return ReadyAnswer;
		}
		return command == RadioCommand::QueryMoving ? MovingAnswer : RadioCommand::AnswerNegative;
	}
	void CreateGap() override { Gaps.push_back('+'); }
	void DestroyGap() override { Gaps.push_back('-'); }
	bool IsPowerOnline() const override { return Powered; }
	void Forget()
	{
		Queued.clear();
		Nexts = 0;
		Sent.clear();
		ToFirst.clear();
		EnterIdles = 0;
		Gaps.clear();
	}
	std::vector<Mission> Queued;
	bool LastQueuedStart = true;
	int Nexts = 0;
	bool Armed = false;
	int Occupants = 0;
	RadioCommand MovingAnswer = RadioCommand::AnswerNegative;
	RadioCommand ReadyAnswer = RadioCommand::AnswerNegative;
	std::vector<RadioCommand> Sent;
	TechnoClass * LastSentTo = nullptr;
	std::vector<RadioCommand> ToFirst;
	std::vector<char> Gaps;
	bool Powered = false;
};

// A vehicle whose orders and damage are recorded.
struct Car : Vehicle
{
	void QueueMission(Mission mission, bool start) override
	{
		Queued.push_back(mission);
		(void)start;
	}
	bool NextMission() override
	{
		++Nexts;
		return true;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		++Destinations;
		LastDestination = destination;
		(void)unknown;
	}
	std::vector<Mission> Queued;
	int Nexts = 0;
	int Destinations = 0;
	AbstractClass * LastDestination = nullptr;
};

// A locomotor of a given class id that records the tracks forced on it.
struct Track : Motor
{
	void OPENYR_SYSTEM_CALL Force_Track(int track, CoordStruct coord) override
	{
		++Forced;
		LastTrack = track;
		LastCoord = coord;
	}
	int Forced = 0;
	int LastTrack = 0;
	CoordStruct LastCoord{};
};

// The Drive locomotor the registry makes: fakes.h's, which records the
// tracks forced on it.
using Drive = FakeDrive;

Drive * lastDrive = nullptr;
int drivesMade = 0;

long MakeDrive(ClassID const & interfaceId, void ** out)
{
	Drive * const drive = new Drive;
	++drivesMade;
	lastDrive = drive;
	long const result = drive->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete drive;
	}
	return result;
}

// A Drive id answered by a locomotor without IPiggyback.
struct Plain : FakeLocomotion
{
	~Plain() override { ++plainsGone; }
	static inline int plainsGone = 0;
};

long MakePlain(ClassID const & interfaceId, void ** out)
{
	Plain * const plain = new Plain;
	++drivesMade;
	long const result = plain->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete plain;
	}
	return result;
}

ClassID const DriveID{0x4A582741u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const TunnelID{0x4A582743u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const TeleportID{0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const HoverID{0x4A582742u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

// An infantry passenger: its cell answers (occupied cells listed), its
// Unlimbo and its orders are scripted or recorded.
struct Rider : FakeInfantry
{
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		Asked.push_back(destination);
		LastLevel = level;
		LastSource = source;
		LastAlt = alt;
		(void)facing;
		return Occupied.count(destination) != 0 ? 1 : 0;
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		InitDuring = Unsorted::ScenarioInit;
		return FakeInfantry::Unlimbo(coords, facing); // recorded; answers UnlimboResult
	}
	void QueueMission(Mission mission, bool start) override
	{
		Queued.push_back(mission);
		(void)start;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		LastDestination = destination;
		(void)unknown;
	}
	void Undiscover() override { ++Undiscovers; }
	void Forget()
	{
		Asked.clear();
		Unlimbos = 0;
		Queued.clear();
		LastDestination = nullptr;
		Undiscovers = 0;
	}
	std::set<CellClass *> Occupied;
	mutable std::vector<CellClass *> Asked;
	mutable int LastLevel = -1;
	mutable CellClass * LastSource = nullptr;
	mutable bool LastAlt = false;
	int InitDuring = -1;
	std::vector<Mission> Queued;
	AbstractClass * LastDestination = nullptr;
	int Undiscovers = 0;
};

struct Things
{
	HouseClass House;
	BuildingTypeClass Type;
	UnitTypeClass CarType;
	InfantryTypeClass RiderType;
	WarheadTypeClass C4;
	Site * Building = nullptr;
};

Things * things = nullptr;

// The building of the test at cell (5, 5), guarding, status 0, unarmed.
Site & Fresh()
{
	world->Reset();
	Things & t = *things;
	t.Type.Strength = 100;
	Site & b = *t.Building;
	b.Forget();
	b.Type = &t.Type;
	b.Owner = &t.House;
	b.AbstractFlags = BuildingFlags;
	Place(b, Centre(5, 5));
	b.CurrentMission = Mission::Guard;
	b.MissionStatus = 0;
	b.Armed = false;
	b.Occupants = 0;
	b.Target = nullptr;
	b.IsReadyToCommence = false;
	b.MovingAnswer = RadioCommand::AnswerNegative;
	b.ReadyAnswer = RadioCommand::AnswerNegative;
	b.RadioLinks.Items[0] = nullptr;
	b.MissionAccumulateTime = 0;
	b.Passengers.NumPassengers = 0;
	b.Passengers.FirstPassenger = nullptr;
	b.UnloadTimer = TransitionTimer{};
	b.IsTether = false;
	b.NeedsRedraw = false;
	b.BState = 0;
	b.QueueBState = -1;
	t.House.RecheckPower = false;
	return b;
}

// The delay: `frames` plus the scenario's next draw of 0 to 2.
int Delay(int frames)
{
	Randomizer twin = ScenarioClass::Instance->Random;
	return frames + twin.RandomRanged(0, 2);
}

void TestGuardArmed()
{
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	control.Rate = 0.5;   // 450 frames
	control.AARate = 0.2; // 180 frames
	Site & b = Fresh();
	b.Armed = true;

	// No target: ready, waiting AARate.
	int expected = Delay(180);
	CheckIs("armed: no target, AARate", b.BuildingClass::Mission_Guard(), expected);
	Check("armed: ready to commence", b.IsReadyToCommence && b.Queued.empty());

	// A target: Attack at once.
	static Car target;
	b.Target = &target;
	CheckIs("armed: a target, 1", b.BuildingClass::Mission_Guard(), 1);
	Check("armed: Attack queued, not started, then next", b.Queued.size() == 1 && b.Queued[0] == Mission::Attack
		&& !b.LastQueuedStart && b.Nexts == 1);

	// An EMPulseCannon waits for orders.
	b.Forget();
	b.Type->EMPulseCannon = true;
	expected = Delay(180);
	CheckIs("armed: EMPulseCannon waits", b.BuildingClass::Mission_Guard(), expected);
	Check("armed: EMPulseCannon, nothing queued", b.Queued.empty());
	b.Type->EMPulseCannon = false;

	// An empty garrison waits; an occupied one attacks.
	b.Type->CanBeOccupied = true;
	expected = Delay(180);
	CheckIs("armed: empty garrison waits", b.BuildingClass::Mission_Guard(), expected);
	b.Occupants = 2;
	CheckIs("armed: garrisoned attacks", b.BuildingClass::Mission_Guard(), 1);
	b.Occupants = 0;
	b.Type->CanBeOccupied = false;

	// A superweapon building waits, unless the weapon's auxiliary
	// building is missing.
	b.Forget();
	SuperWeaponTypeClass * const weaponType = new SuperWeaponTypeClass; // never deleted
	static BuildingTypeClass aux;
	aux.ArrayIndex = 7;
	static SuperClass super;
	super.Type = weaponType;
	SuperClass * supers[1] = {&super};
	{
		LentArray<SuperClass *> lent(SuperClass::Array, supers, 1);
		b.Type->SuperWeapon = 0;
		weaponType->AuxBuilding = nullptr;
		expected = Delay(180);
		CheckIs("armed: superweapon without aux, waits", b.BuildingClass::Mission_Guard(), expected);
		weaponType->AuxBuilding = &aux;
		things->House.ActiveBuildingTypes.Increment(7);
		expected = Delay(180);
		CheckIs("armed: superweapon with its aux active, waits", b.BuildingClass::Mission_Guard(), expected);
		things->House.ActiveBuildingTypes.Clear();
		CheckIs("armed: superweapon missing its aux, attacks", b.BuildingClass::Mission_Guard(), 1);
		b.Type->SuperWeapon = -1;
		weaponType->AuxBuilding = nullptr;
	}
	b.Target = nullptr;

	// Library Delta 6 (Phobos 0.5) [General] BuildingGuardRetryDelay=,
	// [BuildingType] GuardRetryDelay= (a range: a draw in it).
	char saved[sizeof b.Type->ID];
	std::memcpy(saved, b.Type->ID, sizeof saved);
	std::strcpy(b.Type->ID, "W18LGUARD");
	CCINIClass ini;
	ini.WriteString("General", "BuildingGuardRetryDelay", "40");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Techno_Type(b.Type, &ini);
	};
	read(Library::Id::Delta5);
	expected = Delay(180);
	CheckIs("delta5 BuildingGuardRetryDelay=40: AARate's", b.BuildingClass::Mission_Guard(), expected);
	read(Library::Id::Delta6);
	CheckIs("delta6 BuildingGuardRetryDelay=40: 40", b.BuildingClass::Mission_Guard(), 40);
	ini.WriteString("W18LGUARD", "GuardRetryDelay", "10,12");
	read(Library::Id::Delta6);
	Randomizer twin = ScenarioClass::Instance->Random;
	expected = twin.RandomRanged(10, 12);
	CheckIs("delta6 GuardRetryDelay=10,12: the type's, a draw in it", b.BuildingClass::Mission_Guard(), expected);
	Library::Clear();
	std::memcpy(b.Type->ID, saved, sizeof saved);
}

void TestGuardUnarmed()
{
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	control.Rate = 0.5;
	Site & b = Fresh();

	// A gattling slows by the accumulated time.
	b.Type->IsGattling = true;
	b.Type->RateDown = 2;
	b.GattlingValue = 10;
	b.CurrentGattlingStage = 0;
	b.MissionAccumulateTime = 3;
	b.Type->HasStupidGuardMode = true;
	CheckIs("stupid guard: 100", b.BuildingClass::Mission_Guard(), 100);
	Check("gattling: slowed by 2 x 3, the time cleared", b.GattlingValue == 4 && b.MissionAccumulateTime == 0);
	b.Type->IsGattling = false;
	Check("stupid guard: nothing more", b.MissionStatus == 0 && b.Queued.empty());
	b.Type->HasStupidGuardMode = false;

	// Status 0: idle state, status 1, three times Rate.
	int expected = Delay(3 * 450);
	CheckIs("status 0: three times Rate", b.BuildingClass::Mission_Guard(), expected);
	Check("status 0: idle state queued, status 1", b.MissionStatus == 1 && b.BState == 0 && b.QueueBState == 1);

	// Status 1, a repair bay: an entering vehicle close by and moving is
	// repaired.
	b.Type->UnitRepair = true;
	static Car visitor;
	visitor.Type = &things->CarType;
	visitor.Owner = &things->House;
	CoordStruct centre;
	b.GetCoords(&centre);
	Place(visitor, CoordStruct{centre.X + 63, centre.Y, centre.Z});
	visitor.CurrentMission = Mission::Enter;
	b.RadioLinks.Items[0] = &visitor;
	b.MovingAnswer = RadioCommand::AnswerPositive;
	CheckIs("repair: 1", b.BuildingClass::Mission_Guard(), 1);
	Check("repair: asked whether it moves, Repair queued", b.Sent.size() == 1 && b.Sent[0] == RadioCommand::QueryMoving
		&& b.LastSentTo == &visitor && b.Queued.size() == 1 && b.Queued[0] == Mission::Repair);

	// 64 leptons away: too far; Rate once for a repair bay.
	b.Forget();
	visitor.Location.X = centre.X + 64;
	expected = Delay(450);
	CheckIs("repair: 64 away, Rate", b.BuildingClass::Mission_Guard(), expected);
	Check("repair: 64 away, not asked", b.Sent.empty() && b.Queued.empty());
	// Close by but not moving.
	visitor.Location.X = centre.X - 20;
	visitor.Location.Y = centre.Y + 20;
	b.MovingAnswer = RadioCommand::AnswerNegative;
	expected = Delay(450);
	CheckIs("repair: not moving, Rate", b.BuildingClass::Mission_Guard(), expected);
	Check("repair: not moving, asked, nothing queued", b.Sent.size() == 1 && b.Queued.empty());
	// Not entering.
	b.Forget();
	b.MovingAnswer = RadioCommand::AnswerPositive;
	visitor.CurrentMission = Mission::Guard;
	expected = Delay(450);
	CheckIs("repair: not entering, Rate", b.BuildingClass::Mission_Guard(), expected);
	Check("repair: not entering, not asked", b.Sent.empty() && b.Queued.empty());
	b.Type->UnitRepair = false;

	// A reloading pad: a link not ready but moving gets Repair queued.
	b.Forget();
	b.Type->UnitReload = true;
	b.ReadyAnswer = RadioCommand::AnswerNegative;
	expected = Delay(3 * 450);
	CheckIs("reload: three times Rate", b.BuildingClass::Mission_Guard(), expected);
	Check("reload: readiness, then moving asked of the first link", b.ToFirst.size() == 2
		&& b.ToFirst[0] == RadioCommand::QueryReadiness && b.ToFirst[1] == RadioCommand::QueryMoving);
	Check("reload: Repair queued", b.Queued.size() == 1 && b.Queued[0] == Mission::Repair);
	// Ready: not asked further.
	b.Forget();
	b.ReadyAnswer = RadioCommand::AnswerPositive;
	b.BuildingClass::Mission_Guard();
	Check("reload: ready, nothing queued", b.ToFirst.size() == 1 && b.Queued.empty());
	// Ready but damaged, sitting still: gamemd leaves it; Library Delta 4
	// (Phobos 0.4) repairs it.
	{
		int const savedStrength = things->CarType.Strength;
		int const savedHealth = visitor.Health;
		things->CarType.Strength = 100;
		visitor.Health = 60;
		b.Forget();
		b.MovingAnswer = RadioCommand::AnswerPositive;
		b.BuildingClass::Mission_Guard();
		Check("reload: ready and damaged, nothing queued", b.Queued.empty());
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		b.Forget();
		b.BuildingClass::Mission_Guard();
		Check("delta4 reload: ready and damaged, sitting still: Repair queued", b.Queued.size() == 1
			&& b.Queued[0] == Mission::Repair && b.LastSentTo == &visitor);
		b.Forget();
		b.MovingAnswer = RadioCommand::AnswerNegative;
		b.BuildingClass::Mission_Guard();
		Check("delta4 reload: damaged but moving, nothing queued", b.Queued.empty());
		b.Forget();
		b.MovingAnswer = RadioCommand::AnswerPositive;
		visitor.Health = 100;
		b.BuildingClass::Mission_Guard();
		Check("delta4 reload: ready and healthy, nothing queued", b.Queued.empty());
		Library::Clear();
		things->CarType.Strength = savedStrength;
		visitor.Health = savedHealth;
	}
	// No link: nothing asked.
	b.Forget();
	b.RadioLinks.Items[0] = nullptr;
	b.BuildingClass::Mission_Guard();
	Check("reload: no link, nothing asked", b.ToFirst.empty() && b.Queued.empty());
	b.Type->UnitReload = false;

	// A weapons factory clears its (empty) bib and waits.
	static CellStruct outside[12] = {};
	b.Type->FoundationOutside = outside;
	b.Type->WeaponsFactory = true;
	expected = Delay(3 * 450);
	CheckIs("weapons factory: bib cleared, three times Rate", b.BuildingClass::Mission_Guard(), expected);
	b.Type->WeaponsFactory = false;
	b.Type->FoundationOutside = nullptr;
}

void TestUnloadGap()
{
	Site & b = Fresh();
	CheckIs("plain: 1", b.BuildingClass::Mission_Unload(), 1);
	Check("plain: Guard queued", b.Queued.size() == 1 && b.Queued[0] == Mission::Guard && b.Gaps.empty());

	b.Forget();
	b.Type->GapGenerator = true;
	b.Type->GapRadiusInCells = 3;
	b.Type->SuperGapRadiusInCells = 5;
	b.GapSuperCharged = false;
	b.Powered = true;
	CheckIs("gap: 1", b.BuildingClass::Mission_Unload(), 1);
	Check("gap: powered, the super radius", b.GapRadius == 5 && b.GapSuperCharged && b.HasExtraPowerDrain
		&& b.Owner->RecheckPower && b.Gaps == std::vector<char>{'-', '+'});
	b.Forget();
	b.Owner->RecheckPower = false;
	b.BuildingClass::Mission_Unload();
	Check("gap: back to the plain radius", b.GapRadius == 3 && !b.GapSuperCharged && !b.HasExtraPowerDrain
		&& b.Owner->RecheckPower && b.Gaps == std::vector<char>{'-', '+'});
	b.Forget();
	b.Owner->RecheckPower = false;
	b.Powered = false;
	b.BuildingClass::Mission_Unload();
	Check("gap: unpowered, the plain radius, power not rechecked", b.GapRadius == 3 && !b.GapSuperCharged
		&& !b.Owner->RecheckPower && b.Gaps == std::vector<char>{'-', '+'} && b.Queued.size() == 1);
	// No super radius: only Guard.
	b.Forget();
	b.Type->SuperGapRadiusInCells = 0;
	b.BuildingClass::Mission_Unload();
	Check("gap: no super radius, Guard only", b.Gaps.empty() && b.Queued.size() == 1);
	b.Type->GapGenerator = false;
}

CellClass * Cell(CellStruct const & cell)
{
	return MapClass::Instance.GetCellAt(cell);
}

CellStruct Step(CellStruct const & cell, int direction)
{
	CellStruct const offset = Unsorted::AdjacentCell[direction & 7];
	return CellStruct{static_cast<short>(cell.X + offset.X), static_cast<short>(cell.Y + offset.Y)};
}

void TestUnloadAbsorber()
{
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Unload)];
	control.Rate = 0.5;
	static Rider rider;
	rider.Type = &things->RiderType;
	rider.Owner = &things->House;
	auto board = [&](Site & b) {
		rider.Forget();
		rider.Occupied.clear();
		rider.UnlimboResult = true;
		rider.InLimbo = true;
		rider.NextObject = nullptr;
		rider.CountedAsOwnedSpecial = false;
		rider.Absorbed = true;
		rider.ShouldEnterAbsorber = true;
		b.Passengers.FirstPassenger = &rider;
		b.Passengers.NumPassengers = 1;
	};

	// Facing north (0): the opposite direction is 4 (south): both cells
	// that way free.
	Site & b = Fresh();
	b.CurrentMission = Mission::Unload;
	b.Type->InfantryAbsorb = true;
	b.Type->ExtraPowerBonus = 50;
	things->House.IsHumanPlayer = true;
	things->House.OwnedInfantry = 4;
	b.PrimaryFacing.SetCurrent(Dir(0));
	board(b);
	CellStruct const home{5, 5};
	CellStruct const near = Step(home, 4);
	CellStruct const far = Step(near, 4);
	// The spot within the cell is drawn from the scenario's random numbers
	// (the centre asks for a random order), then the delay's 0 to 2: both
	// worked out ahead on the same numbers, which are then wound back.
	Randomizer const before = ScenarioClass::Instance->Random;
	CoordStruct spot;
	CoordStruct const expectedAt = *MapClass::PickInfantrySublocation(&spot, Centre(near.X, near.Y), false);
	int expected = Delay(450);
	ScenarioClass::Instance->Random = before;
	CheckIs("absorber: Rate", b.BuildingClass::Mission_Unload(), expected);
	Check("absorber: the far cell, then the near one asked", rider.Asked.size() == 2 && rider.Asked[0] == Cell(far)
		&& rider.Asked[1] == Cell(near) && rider.LastAlt && rider.LastSource == nullptr && rider.LastLevel == 0);
	Check("absorber: out at its spot in the near cell, facing south", rider.Unlimbos == 1
		&& rider.LastUnlimboCoords.X == expectedAt.X && rider.LastUnlimboCoords.Y == expectedAt.Y && rider.LastUnlimboCoords.Z == expectedAt.Z
		&& rider.LastUnlimboFacing == static_cast<DirType>(0x80));
	Check("absorber: put down with ScenarioInit raised", rider.InitDuring == 1 && Unsorted::ScenarioInit == 0);
	Check("absorber: moving to the far cell", rider.Queued.size() == 1 && rider.Queued[0] == Mission::Move
		&& rider.LastDestination == Cell(far));
	Check("absorber: out of the passengers", b.Passengers.NumPassengers == 0 && b.Passengers.FirstPassenger == nullptr);
	Check("absorber: counted again, no longer absorbed, nor sent back", rider.CountedAsOwnedSpecial
		&& things->House.OwnedInfantry == 5 && !rider.Absorbed && !rider.ShouldEnterAbsorber);
	Check("absorber: the power rechecked", things->House.RecheckPower);

	// Every far cell taken: the second pass, from the second direction (5),
	// to the near cell.
	b.Forget();
	things->House.RecheckPower = false;
	board(b);
	for (int d = 0; d < 8; ++d) {
		rider.Occupied.insert(Cell(Step(Step(home, d), d)));
	}
	CellStruct const second = Step(home, 5);
	b.BuildingClass::Mission_Unload();
	CheckIs("second pass: 8 pairs asked, then one more pair", static_cast<long long>(rider.Asked.size()), 18);
	Check("second pass: out toward 5, to the near cell", rider.Unlimbos == 1
		&& rider.LastUnlimboFacing == static_cast<DirType>(0xA0) && rider.LastDestination == Cell(second));

	// Every near cell taken: put back.
	b.Forget();
	board(b);
	for (int d = 0; d < 8; ++d) {
		rider.Occupied.insert(Cell(Step(home, d)));
	}
	expected = Delay(450);
	CheckIs("blocked: Rate", b.BuildingClass::Mission_Unload(), expected);
	CheckIs("blocked: eight, then seven directions asked", static_cast<long long>(rider.Asked.size()), 30);
	Check("blocked: back inside, undiscovered", rider.Unlimbos == 0 && b.Passengers.NumPassengers == 1
		&& b.Passengers.FirstPassenger == &rider && rider.Undiscovers == 1);

	// The put-down fails: back inside at once.
	b.Forget();
	board(b);
	rider.UnlimboResult = false;
	b.BuildingClass::Mission_Unload();
	Check("refused: one try, back inside", rider.Unlimbos == 1 && rider.Asked.size() == 2
		&& b.Passengers.NumPassengers == 1 && rider.Undiscovers == 1 && rider.Queued.empty());
	Check("refused: ScenarioInit back", Unsorted::ScenarioInit == 0);

	// A flagged cell (0x100) is passed over: the next direction (5).
	b.Forget();
	board(b);
	Cell(near)->Flags |= 0x100;
	b.BuildingClass::Mission_Unload();
	Check("flagged: passed over, out toward 5", rider.Unlimbos == 1 && rider.LastUnlimboFacing == static_cast<DirType>(0xA0)
		&& rider.LastDestination == Cell(Step(second, 5)));
	Cell(near)->Flags &= ~0x100u;

	// A unit absorber does not count infantry; facing east (0x4000): the
	// opposite is west (6).
	b.Forget();
	board(b);
	b.Type->InfantryAbsorb = false;
	b.Type->UnitAbsorb = true;
	b.Type->ExtraPowerBonus = 0;
	things->House.RecheckPower = false;
	things->House.OwnedInfantry = 4;
	b.PrimaryFacing.SetCurrent(Dir(0x4000));
	b.BuildingClass::Mission_Unload();
	Check("unit absorber: out toward 6, not counted", rider.Unlimbos == 1
		&& rider.LastUnlimboFacing == static_cast<DirType>(0xC0) && things->House.OwnedInfantry == 4
		&& !rider.CountedAsOwnedSpecial && rider.Absorbed && !things->House.RecheckPower);
	b.Type->UnitAbsorb = false;
	b.Passengers.FirstPassenger = nullptr;
	b.Passengers.NumPassengers = 0;
	rider.InLimbo = true;
}

void TestUnloadFactory()
{
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Unload)];
	control.Rate = 0.5;
	Site & b = Fresh();
	b.CurrentMission = Mission::Unload;
	b.Type->WeaponsFactory = true;
	b.Type->DeployTime = 0.1; // 90 frames
	static CellStruct outside[12] = {};
	outside[10] = CellStruct{2, 1};
	b.Type->FoundationOutside = outside;
	// The exit: cell (5 + 2 - 1, 5 + 1) = (6, 6), its centre.
	CoordStruct const exit = Centre(6, 6);

	static Car vehicle;
	vehicle.Type = &things->CarType;
	vehicle.Owner = &things->House;
	vehicle.Health = 77;
	b.RadioLinks.Items[0] = &vehicle;

	// Status 0: the vehicle guards, the door opens, status 1.
	int expected = Delay(450);
	CheckIs("factory 0: Rate", b.BuildingClass::Mission_Unload(), expected);
	Check("factory 0: the vehicle guards", vehicle.Queued.size() == 1 && vehicle.Queued[0] == Mission::Guard
		&& vehicle.Nexts == 1);
	Check("factory 0: the door opening over 90 frames, redrawn, status 1", b.UnloadTimer.AreStates11()
		&& b.UnloadTimer.Rate2 == 90 && b.NeedsRedraw && b.MissionStatus == 1);
	// A naval yard skips to 4.
	b.MissionStatus = 0;
	b.Type->Naval = true;
	b.BuildingClass::Mission_Unload();
	CheckIs("naval 0: status 4", b.MissionStatus, 4);
	b.Type->Naval = false;

	// Status 1: an empty bib: status 2.
	b.MissionStatus = 1;
	b.BuildingClass::Mission_Unload();
	CheckIs("factory 1: empty bib, status 2", b.MissionStatus, 2);

	// Status 2: the door not open yet: nothing.
	vehicle.Queued.clear();
	b.UnloadTimer.State1 = true;
	b.UnloadTimer.State2 = true; // opening
	b.BuildingClass::Mission_Unload();
	Check("factory 2: still opening, nothing", b.MissionStatus == 2 && vehicle.Queued.empty());
	b.UnloadTimer.State1 = false; // open (01)

	// A Drive vehicle drives out on track 0x42 to the exit, at half speed.
	static Track driving;
	driving.Id = DriveID;
	driving.RefCount = 1;
	driving.Forced = 0;
	vehicle.Locomotor = &driving;
	vehicle.SpeedPercentage = 1.0;
	b.BuildingClass::Mission_Unload();
	Check("drive: moving, on track 0x42 to the exit", vehicle.Queued.size() == 1 && vehicle.Queued[0] == Mission::Move
		&& driving.Forced == 1 && driving.LastTrack == 0x42 && driving.LastCoord.X == exit.X
		&& driving.LastCoord.Y == exit.Y && driving.LastCoord.Z == 0);
	Check("drive: half speed, status 3, references back", vehicle.SpeedPercentage == 0.5 && b.MissionStatus == 3
		&& driving.RefCount == 1);

	// A hover vehicle heads for the cell (9, 6).
	b.MissionStatus = 2;
	static Track hovering;
	hovering.Id = HoverID;
	hovering.RefCount = 1;
	vehicle.Locomotor = &hovering;
	vehicle.Destinations = 0;
	b.BuildingClass::Mission_Unload();
	Check("hover: to (9, 6), status 3", vehicle.Destinations == 1 && vehicle.LastDestination == Cell(CellStruct{9, 6})
		&& hovering.Forced == 0 && b.MissionStatus == 3 && hovering.RefCount == 1);

	// A tunneling vehicle: carried out by a new Drive locomotor.
	Platform_ClearComClasses();
	Platform_RegisterComClass(DriveID, MakeDrive);
	b.MissionStatus = 2;
	static Track digging;
	digging.Id = TunnelID;
	digging.RefCount = 1;
	vehicle.Locomotor = &digging;
	drivesMade = 0;
	b.BuildingClass::Mission_Unload();
	Check("tunnel: a Drive made, carrying the tunnel locomotor", drivesMade == 1 && lastDrive != nullptr
		&& vehicle.Locomotor == lastDrive && lastDrive->Piggybackee == &digging && digging.Forced == 0);
	Check("tunnel: the Drive on track 0x42 to the exit", lastDrive != nullptr && lastDrive->TracksForced == 1
		&& lastDrive->LastForcedTrack == 0x42 && lastDrive->LastForcedCoord.X == exit.X && lastDrive->LastForcedCoord.Y == exit.Y);
	Check("tunnel: references: the vehicle's Drive one, the tunnel one held by it", lastDrive != nullptr
		&& lastDrive->RefCount == 1 && digging.RefCount == 1 && b.MissionStatus == 3 && vehicle.DamagesReceived == 0);
	// Teleporting: the same.
	b.MissionStatus = 2;
	static Track jumping;
	jumping.Id = TeleportID;
	jumping.RefCount = 1;
	vehicle.Locomotor = &jumping;
	b.BuildingClass::Mission_Unload();
	Check("teleport: carried by a new Drive", drivesMade == 2 && vehicle.Locomotor == lastDrive
		&& lastDrive->Piggybackee == &jumping && b.MissionStatus == 3);
	// A Drive that cannot carry: the vehicle is destroyed by C4.
	Platform_ClearComClasses();
	Platform_RegisterComClass(DriveID, MakePlain);
	RulesClass::Instance->C4Warhead = &things->C4;
	b.MissionStatus = 2;
	digging.RefCount = 1;
	vehicle.Locomotor = &digging;
	Plain::plainsGone = 0;
	b.BuildingClass::Mission_Unload();
	Check("no carrier: destroyed by C4, all its health, defenses ignored", vehicle.DamagesReceived == 1
		&& vehicle.LastDamage == 77 && vehicle.LastDamageWarhead == &things->C4 && vehicle.LastDamageIgnoredDefenses
		&& vehicle.LastDamageDistance == 0 && vehicle.LastDamageAttacker == nullptr && !vehicle.LastDamagePreventedEscape);
	Check("no carrier: the made one gone, the tunnel one kept", Plain::plainsGone == 1 && vehicle.Locomotor == &digging
		&& digging.RefCount == 1 && b.MissionStatus == 3);
	// Nothing registered, or no locomotor: the executable raises a COM
	// error (the game ends); the vehicle waits only under FIX
	// UnloadDriveNotMade and UnloadVehicleNoPersist.
	Platform_ClearComClasses();
	b.MissionStatus = 2;
	vehicle.DamagesReceived = 0;
	if constexpr (Fixes::Enabled) {
		b.BuildingClass::Mission_Unload();
		Check("no Drive at all: waits, references back", b.MissionStatus == 2 && vehicle.Locomotor == &digging
			&& digging.RefCount == 1 && vehicle.DamagesReceived == 0);
		vehicle.Locomotor = nullptr;
		b.BuildingClass::Mission_Unload();
		CheckIs("no locomotor: waits", b.MissionStatus, 2);
	}
	vehicle.Locomotor = nullptr;

	// No vehicle: the door closes, status 4.
	b.RadioLinks.Items[0] = nullptr;
	b.BuildingClass::Mission_Unload();
	Check("factory 2: no vehicle, closing, status 4", b.MissionStatus == 4 && b.UnloadTimer.AreStates10());

	// Status 3: waits while tethered.
	b.MissionStatus = 3;
	b.UnloadTimer = TransitionTimer{};
	b.UnloadTimer.State2 = true; // open
	b.IsTether = true;
	b.BuildingClass::Mission_Unload();
	CheckIs("factory 3: tethered, waits", b.MissionStatus, 3);
	b.IsTether = false;
	b.BuildingClass::Mission_Unload();
	Check("factory 3: untethered, closing, status 4", b.MissionStatus == 4 && b.UnloadTimer.AreStates10());

	// Status 4: idle once shut (or a naval yard at once).
	b.NeedsRedraw = false;
	b.BuildingClass::Mission_Unload();
	Check("factory 4: closing, nothing", b.EnterIdles == 0 && !b.NeedsRedraw);
	b.UnloadTimer = TransitionTimer{};
	b.BuildingClass::Mission_Unload();
	Check("factory 4: shut, idle", b.EnterIdles == 1 && !b.LastEnterIdleInitial && b.LastEnterIdleUnused && b.NeedsRedraw);
	b.UnloadTimer.State1 = true;
	b.Type->Naval = true;
	b.BuildingClass::Mission_Unload();
	CheckIs("factory 4: naval, idle at once", b.EnterIdles, 2);
	b.Type->Naval = false;

	// Occupants are thrown out first (none here: not asked further).
	b.Type->FoundationOutside = nullptr;
	b.Type->WeaponsFactory = false;
	b.RadioLinks.Items[0] = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // building, unit and infantry types die announcing themselves to the rules
	world = new World;
	things = new Things; // never deleted
	things->House.ArrayIndex = 0;
	things->CarType.Strength = 100;
	things->RiderType.Strength = 100;
	things->Building = new Site; // never deleted
	if (things->Building->RadioLinks.Capacity < 1) {
		std::printf("FAIL the building has no link slot\n");
		return 1;
	}
	TestGuardArmed();
	TestGuardUnarmed();
	TestUnloadGap();
	TestUnloadAbsorber();
	TestUnloadFactory();
	Retire(*things->Building);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_buildingmissions: all passed\n");
	return 0;
}
