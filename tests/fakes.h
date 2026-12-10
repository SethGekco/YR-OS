#pragma once

// Ready-made concrete doubles for the game-object hierarchy, for tests that
// need an instance of a class the conversion leaves abstract. Every slot the
// hierarchy declares pure because its body is not converted yet (see
// docs/PLAN.md, wave 4a) is answered here with the simplest observable
// value, and what the test may want to see is recorded in a field.
//
// Concrete<Base> works for every class of the chain: its overrides are
// written as plain virtuals (no `override`), so for a base that lacks a
// slot they are new virtuals nothing calls. Slots the base converts (the
// mission slots, SetDestination, RemoveGunner, GetWeapon, Mark, Crash,
// IronCurtain, ReceiveCommand) are forwarded to the nearest converted body
// rather than hidden, and what they were told is recorded.

#include "abstract/abstractclass.h"
#include "aircraft/aircraftclass.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "locomotion/drivelocomotionclass.h"
#include "locomotion/hoverlocomotionclass.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "locomotion/locomotionclass.h"
#include "locomotion/mechlocomotionclass.h"
#include "locomotion/shiplocomotionclass.h"
#include "mission/missionclass.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "techno/radioclass.h"
#include "techno/technoclass.h"
#include "terrain/terrainclass.h"
#include "unit/unitclass.h"

#include <type_traits>

template<class Base>
class Concrete : public Base
{
public:
	using Base::Base;

	// ObjectClass
	virtual bool Limbo()
	{
		++Limbos;
		return false;
	}
	// Slot 54: counts and remembers what was asked. For a techno a
	// recorder that answers UnlimboResult (the converted bodies, TechnoClass
	// 0x6F6CA0, FootClass 0x4D7170, InfantryClass 0x51DFF0, UnitClass
	// 0x737BA0, AircraftClass 0x414310 and BuildingClass 0x440580, are
	// tested by their qualified names); elsewhere the
	// class's converted body (ObjectClass's, or the override of
	// BuildingLightClass, OverlayClass or TerrainClass).
	virtual bool Unlimbo(CoordStruct const & coords, DirType facing)
	{
		++Unlimbos;
		LastUnlimboCoords = coords;
		LastUnlimboFacing = facing;
		if constexpr (std::is_base_of_v<TechnoClass, Base>) {
			return UnlimboResult;
		} else {
			return this->Base::Unlimbo(coords, facing);
		}
	}
	// Slots 55 and 62: ObjectClass's converted bodies, except for a foot
	// (FootClass's, 0x4D9720 and 0x4DE5D0, reach the team and the radio;
	// tested by their qualified names) and BuildingClass's Disappear
	// (0x44EBF0, it asks a pending HouseClass seam); tests call those by
	// their qualified names.
	virtual void Disappear(bool permanently)
	{
		++Disappears;
		LastDisappearPermanent = permanently;
		if constexpr (!std::is_base_of_v<FootClass, Base> && !std::is_base_of_v<BuildingClass, Base>) {
			this->ObjectClass::Disappear(permanently);
		}
	}
	virtual void UnInit()
	{
		++UnInits;
		if constexpr (!std::is_base_of_v<FootClass, Base> && !std::is_base_of_v<AnimClass, Base>) {
			this->ObjectClass::UnInit();
		}
	}
	virtual void UnmarkAllOccupationBits(CoordStruct const & coords)
	{
		++Unmarks;
		LastUnmarked = coords;
	}
	// Slot 109: ObjectClass's body for every object, as before wave 13b:
	// FootClass's (0x4DB810) marks a placed foot up and down around the
	// move and moves an OpenTopped type's passengers; it is tested by its
	// qualified name.
	virtual void SetLocation(CoordStruct const & coords)
	{
		this->ObjectClass::SetLocation(coords);
	}
	virtual int GetHeight() const { return Height; }

	// TechnoClass
	virtual CoordStruct * GetFLH(CoordStruct * result, int, CoordStruct) const
	{
		*result = this->Location;
		return result;
	}
	virtual bool vt_entry_2B0() const { return false; }
	// Slot 187: BuildingClass's converted body; ZAdjustment elsewhere.
	virtual int GetZAdjustment() const
	{
		if constexpr (std::is_base_of_v<BuildingClass, Base>) {
			return this->BuildingClass::GetZAdjustment();
		} else {
			return ZAdjustment;
		}
	}
	// Slot 234: records what was asked and answers CloseEnough.
	virtual bool IsCloseEnough(AbstractClass * target, int weaponIndex) const
	{
		++CloseEnoughAsked;
		LastCloseEnoughTarget = target;
		LastCloseEnoughWeapon = weaponIndex;
		return CloseEnough;
	}
	virtual int SelectWeapon(AbstractClass *) const { return 0; }
	virtual CellStruct * ScanForTiberium(CellStruct * result, int, int) const
	{
		*result = CellStruct{0, 0};
		return result;
	}
	virtual void SetTarget(AbstractClass * target)
	{
		++TargetsSet;
		LastTargetSet = target;
	}
	virtual void Uncloak(bool) { ++Uncloaks; }
	// TechnoClass slot 260: counts. (The converted bodies, BuildingClass's
	// 0x454DB0 and TechnoClass's 0x6FB740, are tested by their qualified
	// names.)
	virtual void UpdateCloak(bool) { ++CloakUpdates; }
	// Slot 280: a recorder like Uncloak. (The converted bodies, 0x703770
	// and 0x7036C0, are tested by their qualified names.)
	virtual void Cloak(bool silent)
	{
		++Cloaks;
		LastCloakSilent = silent;
	}
	// Slot 168: a building answers ReadyToCloak (its converted body,
	// 0x457770, scans the map around it and is tested by its qualified
	// name); other technos TechnoClass's converted body.
	virtual bool IsReadyToCloak() const
	{
		if constexpr (std::is_base_of_v<BuildingClass, Base>) {
			return ReadyToCloak;
		} else if constexpr (std::is_base_of_v<TechnoClass, Base>) {
			return this->TechnoClass::IsReadyToCloak();
		} else {
			return ReadyToCloak;
		}
	}
	// Slot 245: records what was asked and answers SetOwningHouseResult;
	// the owner is left alone. (The converted bodies, TechnoClass's
	// 0x7014A0, BuildingClass's 0x448260, FootClass's 0x4DBED0 and
	// UnitClass's 0x7463A0, are tested by their qualified names.)
	virtual bool SetOwningHouse(HouseClass * house, bool announce)
	{
		++OwningHousesSet;
		LastOwningHouseSet = house;
		LastOwningHouseAnnounce = announce;
		return SetOwningHouseResult;
	}
	// TechnoClass slot 246 (0x70B280, not converted): records what the
	// blast was.
	virtual void vt_entry_3D8(CoordStruct const * from, float force, bool unknown)
	{
		++Rocks;
		LastRockFrom = *from;
		LastRockForce = force;
		LastRockUnknown = unknown;
	}
	// AbstractClass slot 9: counts. (The converted bodies, TechnoClass
	// 0x6F3F40, AircraftClass's, InfantryClass 0x517CC0, UnitClass 0x746810
	// and BuildingClass 0x442C40, are tested by their qualified names.)
	virtual void Init() { ++Inits; }
	// ObjectClass slot 91: records what was asked and answers
	// DamageResult; nothing is damaged. (ObjectClass's converted body,
	// 0x5F5390, VeinholeMonsterClass's 0x74D5D0, TechnoClass's 0x701900,
	// FootClass's 0x4D7330, BuildingClass's 0x442230, AircraftClass's
	// 0x4165C0 and UnitClass's 0x737C90, are tested by their qualified
	// names, as is InfantryClass's 0x517FA0 since wave 20b; TerrainClass's
	// 0x71B920 is not converted.)
	virtual DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
	{
		++DamagesReceived;
		LastDamage = damage != nullptr ? *damage : 0;
		LastDamageDistance = distance;
		LastDamageWarhead = warhead;
		LastDamageAttacker = attacker;
		LastDamageIgnoredDefenses = ignoreDefenses;
		LastDamagePreventedEscape = preventPassengerEscape;
		LastDamageHouse = attackingHouse;
		return DamageResult;
	}
	// ObjectClass slot 65: a building, a terrain object and a unit record
	// the call and answer DrawIfVisibleResult (recorders; the converted
	// bodies, BuildingClass 0x43CEA0, TerrainClass 0x71CC50 and UnitClass
	// 0x73B0B0, are tested by their qualified names); everything else
	// runs the nearest converted body (ObjectClass's, AnimClass's).
	virtual bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown)
	{
		if constexpr (std::is_base_of_v<BuildingClass, Base> || std::is_base_of_v<TerrainClass, Base>
			|| std::is_base_of_v<UnitClass, Base>) {
			++DrawsIfVisible;
			LastDrawForced = force;
			(void)bounds;
			(void)unknown;
			return DrawIfVisibleResult;
		} else {
			return this->Base::DrawIfVisible(bounds, force, unknown);
		}
	}
	// BuildingClass slot 313: records what it was asked to draw (a
	// recorder; the converted body, 0x43DA80, is tested by its qualified
	// name).
	virtual void Draw(Point2D const & point, RectangleStruct const & rect)
	{
		++BuildingDraws;
		LastBuildingDrawPoint = point;
		LastBuildingDrawRect = rect;
	}
	// ObjectClass slot 75: a building and a terrain object answer
	// RenderDimensions (the converted bodies of BuildingClass, 0x455C20, and
	// TerrainClass, 0x71D160, are tested by their qualified names);
	// everything else ObjectClass's converted body.
	virtual RectangleStruct * GetRenderDimensions(RectangleStruct * result)
	{
		if constexpr (std::is_base_of_v<BuildingClass, Base> || std::is_base_of_v<TerrainClass, Base>) {
			*result = RenderDimensions;
			return result;
		} else {
			return this->ObjectClass::GetRenderDimensions(result);
		}
	}
	// Slot 289: records what was asked and answers EnterIdleResult.
	virtual bool EnterIdleMode(bool initial, bool unused)
	{
		++EnterIdles;
		LastEnterIdleInitial = initial;
		LastEnterIdleUnused = unused;
		return EnterIdleResult;
	}
	// Slot 200: answers MayLeave. (FootClass's converted body, 0x4DA1D0,
	// is tested by its qualified name.)
	virtual bool vt_entry_320() const { return MayLeave; }
	// Slot 179 (FootClass's body is converted; call it by its qualified
	// name): records the position asked about and answers SameZone.
	virtual bool IsInSameZoneAsCoords(CoordStruct const & coords)
	{
		++SameZoneAsked;
		LastSameZoneCoords = coords;
		return SameZone;
	}
	// FootClass slots 314 and 315: record the cell asked about. (The
	// converted bodies, 0x4DE7B0 and 0x4DE940, are tested by their
	// qualified names.)
	virtual void AddSensorsAt(CellStruct cell)
	{
		++SensorsAdded;
		LastSensorsCell = cell;
	}
	virtual void RemoveSensorsAt(CellStruct cell)
	{
		++SensorsRemoved;
		LastSensorsCell = cell;
	}
	virtual void RadarTrackingFlash() { ++RadarFlashes; }
	virtual BuildingClass * FindCloserDockBuilding(BuildingTypeClass *, int, int, int *) const { return nullptr; }
	// FootClass slot 335 (the converted bodies, FootClass's 0x4D5690,
	// UnitClass's 0x7414E0 and InfantryClass's 0x522340, are tested by
	// their qualified names): counts and remembers what it was told;
	// nothing moves.
	virtual AbstractClass * ApproachTarget(bool unknown)
	{
		++Approaches;
		LastApproachUnknown = unknown;
		return nullptr;
	}
	// Slot 286: counts; then TechnoClass's body (0x41C040, false) for a
	// unit or an aircraft, false for infantry (InfantryClass's body,
	// 0x51CDB0, draws from the scenario's generator and scatters; its own
	// test calls it directly).
	virtual bool UpdateIdleAction()
	{
		++IdleActionUpdates;
		if constexpr (std::is_base_of_v<FootClass, Base> && !std::is_base_of_v<InfantryClass, Base>) {
			return this->FootClass::UpdateIdleAction();
		} else {
			return false;
		}
	}

	// Slots converted on a base and left pure on a derived class: forwarded
	// to the converted body so a test of that body still reaches it.
	virtual WeaponStruct * GetWeapon(int index)
	{
		if constexpr (std::is_base_of_v<TechnoClass, Base>) {
			return this->TechnoClass::GetWeapon(index);
		} else {
			return nullptr;
		}
	}
	virtual void SetDestination(AbstractClass * destination, bool unknown)
	{
		++DestinationsSet;
		LastDestinationSet = destination;
		if constexpr (std::is_base_of_v<TechnoClass, Base>) {
			this->TechnoClass::SetDestination(destination, unknown);
		}
	}
	virtual void Stun() { ++Stuns; }
	virtual bool Crash(ObjectClass * killer)
	{
		++Crashes;
		LastCrashKiller = killer;
		// TechnoClass's own answer (false) is the converted body.
		if constexpr (std::is_base_of_v<TechnoClass, Base>) {
			return this->TechnoClass::Crash(killer);
		} else {
			return false;
		}
	}
	// TechnoClass slot 238 (pure: TechnoClass's entry is the stub
	// 0x4C9150): records who destroyed the object. (FootClass's and
	// BuildingClass's converted bodies, 0x4D98C0 and 0x44D760, are tested
	// by their qualified names.)
	virtual void Destroyed(ObjectClass * killer)
	{
		++DestroyedCalls;
		LastDestroyedBy = killer;
	}
	// Slot 292: records what was asked and answers ForceCreateResult.
	// (BuildingClass's converted body, 0x458A80, is tested by its
	// qualified name.)
	virtual bool ForceCreate(CoordStruct & coord, unsigned)
	{
		++ForceCreates;
		LastForceCreate = coord;
		return ForceCreateResult;
	}
	// BuildingClass slot 311: records what it was told. (The converted
	// body, 0x445F80, is tested by its qualified name.)
	virtual void Place(bool captured)
	{
		++Places;
		LastPlaceCaptured = captured;
	}
	// InfantryClass slot 342: records the sequence asked for; the
	// sequence playing is left alone. (The converted body, 0x51D6F0, is
	// tested by its qualified name.)
	virtual bool PlayAnim(Sequence index, bool force, bool randomStartFrame)
	{
		++AnimsPlayed;
		LastAnimPlayed = index;
		LastAnimForced = force;
		LastAnimRandomStart = randomStartFrame;
		return true;
	}
	virtual void RemoveGunner(FootClass * gunner)
	{
		++GunnersRemoved;
		LastGunnerRemoved = gunner;
	}
	virtual bool Mark(MarkType mark)
	{
		++Marks;
		LastMark = mark;
		if constexpr (std::is_base_of_v<TechnoClass, Base>) {
			return this->TechnoClass::Mark(mark);
		} else {
			return this->ObjectClass::Mark(mark);
		}
	}
	virtual void IronCurtain(int duration, HouseClass * source, bool forceShield)
	{
		++IronCurtains;
		if constexpr (std::is_base_of_v<BuildingClass, Base>) {
			this->BuildingClass::IronCurtain(duration, source, forceShield);
		} else if constexpr (std::is_base_of_v<InfantryClass, Base>) {
			this->InfantryClass::IronCurtain(duration, source, forceShield);
		} else if constexpr (std::is_base_of_v<FootClass, Base>) {
			this->FootClass::IronCurtain(duration, source, forceShield); // 0x4DEAE0
		} else if constexpr (std::is_base_of_v<TechnoClass, Base>) {
			this->TechnoClass::IronCurtain(duration, source, forceShield);
		}
	}
	// Slot 101: RadioClass's body for every techno. BuildingClass's own
	// (0x43C2D0) and TechnoClass's (0x6F4AB0) are converted and tested by
	// their qualified names.
	virtual RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data)
	{
		++RadioCommandsReceived;
		LastRadioCommandReceived = command;
		if constexpr (std::is_base_of_v<RadioClass, Base>) {
			return this->RadioClass::ReceiveCommand(from, command, data);
		} else {
			return this->ObjectClass::ReceiveCommand(from, command, data);
		}
	}
	virtual void QueueMission(Mission mission, bool start)
	{
		if constexpr (std::is_base_of_v<MissionClass, Base>) {
			this->MissionClass::QueueMission(mission, start);
		}
	}
	virtual bool NextMission()
	{
		if constexpr (std::is_base_of_v<MissionClass, Base>) {
			return this->MissionClass::NextMission();
		} else {
			return false;
		}
	}
	virtual void ForceMission(Mission mission)
	{
		if constexpr (std::is_base_of_v<MissionClass, Base>) {
			this->MissionClass::ForceMission(mission);
		}
	}
	virtual bool ReadyToNextMission() const { return Ready; }
	virtual WideChar const * GetUIName() const
	{
		static WideChar const Name[] = u"Fake";
		return Name;
	}

	int Height = 0;
	int ZAdjustment = 0;
	bool EnterIdleResult = false;
	int EnterIdles = 0;
	bool LastEnterIdleInitial = false;
	bool LastEnterIdleUnused = false;
	bool MayLeave = false;
	bool SameZone = false;
	int SameZoneAsked = 0;
	CoordStruct LastSameZoneCoords{};
	bool CloseEnough = false;
	mutable int CloseEnoughAsked = 0;
	mutable AbstractClass * LastCloseEnoughTarget = nullptr;
	mutable int LastCloseEnoughWeapon = 0;
	bool Ready = true;
	int Approaches = 0;
	bool LastApproachUnknown = false;
	int IdleActionUpdates = 0;
	int Limbos = 0;
	int Unlimbos = 0;
	CoordStruct LastUnlimboCoords{};
	DirType LastUnlimboFacing = DirType::North;
	bool UnlimboResult = true;
	int Disappears = 0;
	bool LastDisappearPermanent = false;
	int UnInits = 0;
	int Unmarks = 0;
	CoordStruct LastUnmarked{};
	int TargetsSet = 0;
	AbstractClass * LastTargetSet = nullptr;  // what SetTarget was told (TechnoClass::LastTarget is the game's field)
	int Uncloaks = 0;
	int Cloaks = 0;
	bool LastCloakSilent = false;
	bool ReadyToCloak = false;
	int OwningHousesSet = 0;
	HouseClass * LastOwningHouseSet = nullptr;
	bool LastOwningHouseAnnounce = false;
	bool SetOwningHouseResult = true;
	int Rocks = 0;
	CoordStruct LastRockFrom{};
	float LastRockForce = 0.0f;
	bool LastRockUnknown = false;
	int Inits = 0;
	int DamagesReceived = 0;
	int LastDamage = 0;
	int LastDamageDistance = 0;
	WarheadTypeClass * LastDamageWarhead = nullptr;
	ObjectClass * LastDamageAttacker = nullptr;
	bool LastDamageIgnoredDefenses = false;
	bool LastDamagePreventedEscape = false;
	HouseClass * LastDamageHouse = nullptr;
	DamageState DamageResult = DamageState::Unaffected;
	RectangleStruct RenderDimensions{0, 0, 0, 0};
	int DrawsIfVisible = 0;
	int BuildingDraws = 0;
	Point2D LastBuildingDrawPoint{0, 0};
	RectangleStruct LastBuildingDrawRect{0, 0, 0, 0};
	bool LastDrawForced = false;
	bool DrawIfVisibleResult = false;
	int RadarFlashes = 0;
	int SensorsAdded = 0;
	int SensorsRemoved = 0;
	CellStruct LastSensorsCell{};
	int DestinationsSet = 0;
	AbstractClass * LastDestinationSet = nullptr;
	int AnimsPlayed = 0;
	Sequence LastAnimPlayed = Sequence::Nothing;
	bool LastAnimForced = false;
	bool LastAnimRandomStart = false;
	int Places = 0;
	bool LastPlaceCaptured = false;
	int GunnersRemoved = 0;
	FootClass * LastGunnerRemoved = nullptr;
	int Stuns = 0;
	int Crashes = 0;
	ObjectClass * LastCrashKiller = nullptr;
	int DestroyedCalls = 0;
	ObjectClass * LastDestroyedBy = nullptr;
	int ForceCreates = 0;
	CoordStruct LastForceCreate{};
	bool ForceCreateResult = false;
	int Marks = 0;
	int CloakUpdates = 0;
	MarkType LastMark = MarkType::Up;
	int IronCurtains = 0;
	int RadioCommandsReceived = 0;
	RadioCommand LastRadioCommandReceived = RadioCommand::AnswerInvalid;
};

// Lends a manager's node vector (SlaveNodes, SpawnedNodes) to a test that
// points it at an array of its own: declared after the manager, it empties
// the vector again before the manager's destructor, which frees the nodes
// of the vector, runs.
template<class T>
struct LentNodes
{
	explicit LentNodes(DynamicVectorClass<T> & vector) : Vector(vector) {}
	~LentNodes()
	{
		Vector.Items = nullptr;
		Vector.Capacity = 0;
		Vector.Count = 0;
	}
	DynamicVectorClass<T> & Vector;
};

// The abstract bases need a kind, a type and an owner from the test.
template<class Base>
class FakeAbstract : public Concrete<Base>
{
public:
	explicit FakeAbstract(AbstractType kind = AbstractType::Unit) : Kind(kind) {}
	AbstractType WhatAmI() const override { return Kind; }
	ObjectTypeClass * GetType() const override { return TypePtr; }

	AbstractType Kind;
	ObjectTypeClass * TypePtr = nullptr;
};

class FakeObject : public FakeAbstract<ObjectClass>
{
public:
	explicit FakeObject(AbstractType kind = AbstractType::Unit, HouseClass * owner = nullptr)
		: FakeAbstract<ObjectClass>(kind), Owner(owner) {}
	HouseClass * GetOwningHouse() const override { return Owner; }
	HouseClass * Owner;
};

using FakeMission = FakeAbstract<MissionClass>;
using FakeRadio = FakeAbstract<RadioClass>;
using FakeTechno = FakeAbstract<TechnoClass>;  // Owner is the real field
using FakeFoot = FakeAbstract<FootClass>;

// The concrete classes keep their own kind and type slot.
using FakeUnit = Concrete<UnitClass>;
using FakeInfantry = Concrete<InfantryClass>;
using FakeAircraft = Concrete<AircraftClass>;
// A building: Concrete<BuildingClass> with recorders for BuildingClass's own
// converted slots, which reach unconverted code (the drawing and radar
// seams): slot 69 records what it was asked to draw (the converted body,
// 0x43D290, is tested by its qualified name), slots 293 and 294 count the
// calls (0x456580 and 0x4565E0 likewise); slot 315 (Destory, 0x4415F0,
// tested by its qualified name) records its arguments.
class FakeBuilding : public Concrete<BuildingClass>
{
public:
	using Concrete<BuildingClass>::Concrete;
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		++BuildingDrawIts;
		LastBuildingDrawItPoint = *location;
		LastBuildingDrawItRect = *bounds;
	}
	void RadarTrackingStart() override { ++BuildingRadarStarts; }
	void RadarTrackingStop() override { ++BuildingRadarStops; }
	// Slot 315: the converted body (0x4415F0) is called by its qualified
	// name; the callers' tests read the arguments.
	void Destory(unsigned unused, TechnoClass * killer, bool noSurvivor, CellStruct const & cell) override
	{
		++Destories;
		LastDestoryUnused = unused;
		LastDestoryKiller = killer;
		LastDestoryNoSurvivor = noSurvivor;
		LastDestoryCell = cell;
	}
	int Destories = 0;
	unsigned LastDestoryUnused = 0;
	TechnoClass * LastDestoryKiller = nullptr;
	bool LastDestoryNoSurvivor = false;
	CellStruct LastDestoryCell{0, 0};
	mutable int BuildingDrawIts = 0;
	mutable Point2D LastBuildingDrawItPoint{0, 0};
	mutable RectangleStruct LastBuildingDrawItRect{0, 0, 0, 0};
	int BuildingRadarStarts = 0;
	int BuildingRadarStops = 0;
	// An untyped test building leaves through Retire (below): the
	// destructor reads the type unchecked, as the executable does.
	~FakeBuilding() override;
	// Slot 10 (below): an untyped test building hears announcements with
	// the retired type in place in the default build.
	void PointerExpired(AbstractClass * object, bool removed) override;
};
// The BuildingClass destructor (0x43BCF0) is real: it puts the building into
// limbo (all of BuildingClass::Limbo, which reaches the rules, the map and the
// owner), rechecks the owner's power, superweapons and tracking in a running
// game, and gives back what its type built. As in the executable it reads
// the type unchecked (ClearBuildUp, the superweapon test) and, in a running
// game, writes RecheckPower through the owner unchecked when the health
// differs from unknown_544 (FIX BuildingDestructorNoType and
// BuildingDestructorNoOwner guard both). A test building that stood without
// a world or a real owner leaves through Retire first: back in limbo, without
// an owner, its type the retired one (no build-up to free, no superweapon, no
// cloak) and unknown_544 its health, so the destructor has nothing of theirs
// to undo. (Its animations, light source and factory are still deleted: a
// test that put stack objects there takes them back itself.)
inline BuildingTypeClass * RetiredBuildingType()
{
	static BuildingTypeClass * const type = new BuildingTypeClass; // never deleted
	return type;
}
inline void Retire(BuildingClass & building)
{
	building.InLimbo = true; // +0x81
	building.Type = RetiredBuildingType(); // +0x520
	building.Owner = nullptr; // +0x21C
	building.unknown_544 = static_cast<unsigned>(building.Health); // +0x544, +0x6C
}
// A FakeBuilding that never got a type is retired as it dies in the
// default build (the destructor would read the missing type), and one with
// a type but no house has its power marker settled (in a game the
// destructor writes RecheckPower through the owner when the health moved);
// under Fixes the destructor's guards take it as it is.
inline FakeBuilding::~FakeBuilding()
{
	if constexpr (!Fixes::Enabled) {
		if (Type == nullptr) {
			Retire(*this);
		} else if (Owner == nullptr) {
			unknown_544 = static_cast<unsigned>(Health); // +0x544, +0x6C
		}
	}
}
// BuildingClass::PointerExpired (0x44E8F0) is real: as in the executable it
// reads the type's Grinding flag of every pointer announced to it, unchecked
// (FIX PointerExpiredNoType guards it). Every object hears the announcements
// of the objects and types that go, so in the default build a FakeBuilding
// without a type hears them with the retired one in place (no names, no
// Grinding: nothing played), taken away again after; under Fixes the guard
// takes it as it is.
inline void FakeBuilding::PointerExpired(AbstractClass * object, bool removed)
{
	if constexpr (!Fixes::Enabled) {
		if (Type == nullptr) {
			Type = RetiredBuildingType();
			BuildingClass::PointerExpired(object, removed);
			if (Type == RetiredBuildingType()) {
				Type = nullptr;
			}
			return;
		}
	}
	BuildingClass::PointerExpired(object, removed);
}
// The UnitClass destructor (0x735780) is real too: in a running game
// (Game::IsActive) a vehicle with a type asks its owner (CanBuild, which
// reads the owner's country, and RemoveTracking, which counts the type's
// index down), leaves its team and the map and deletes its passengers. A
// test vehicle that stood with a made-up owner or an unlisted type leaves
// through RetireVehicle first (named apart from the tests' own Retire helpers).
inline void RetireVehicle(UnitClass & unit)
{
	unit.InLimbo = true; // +0x81
	unit.Type = nullptr; // +0x6C4
	unit.Owner = nullptr; // +0x21C
}
// The CellClass constructor (0x47BBF0) is real: a cell starts with the
// executable's values, shrouded and fogged (pictures -2), one shroud count,
// no tile (0xFFFF), last seen at frame -1 and in full light (0x10000 and
// 1000). A test worked out on the zeros the header gave cells before wave
// 12a starts its cells with this; the destructor (0x487E80) is real too, so
// a cell's fogged-objects list is the cell's to delete.
inline void ZeroCellStart(CellClass & cell)
{
	cell.IsoTileTypeIndex = 0;   // +0x38
	cell.VisibleFrame = 0;       // +0x5C
	cell.Intensity = 0;          // +0x104
	cell.Intensity_Normal = 0;   // +0x10A
	cell.Intensity_Terrain = 0;  // +0x10C
	cell.Color1_Blue = 0;        // +0x10E
	cell.Color2_Red = 0;         // +0x110
	cell.Color2_Green = 0;       // +0x112
	cell.Color2_Blue = 0;        // +0x114
	cell.Visibility = 0;         // +0x120
	cell.Foggedness = 0;         // +0x121
	cell.ShroudCounter = 0;      // +0x130
}
// A RulesClass installed as RulesClass::Instance for the length of a scope
// (the previous one back at its end). The type destructors that announce
// the type (AbstractClass::AnnounceExpiredPointer: BulletTypeClass's, wave
// 14b, among them) tell the rules; a test declares this before the types
// it outlives.
struct LentRules
{
	LentRules() : Saved(RulesClass::Instance) { RulesClass::Instance = &Rules; }
	~LentRules() { RulesClass::Instance = Saved; }
	LentRules(LentRules const &) = delete;
	LentRules & operator=(LentRules const &) = delete;
	RulesClass Rules;
	RulesClass * Saved;
};
using FakeBullet = Concrete<BulletClass>;
// A projectile type for test bullets that have none when they go: the
// BulletClass destructor (0x466560) announces the bullet, and every
// bullet listening reads the dying one's Type (Scalable, unchecked).
// Never freed.
inline BulletTypeClass * FakeBulletType()
{
	static BulletTypeClass * const type = new BulletTypeClass;
	return type;
}
// A FakeBullet that takes FakeBulletType when it goes without a type.
struct TypedFakeBullet : FakeBullet
{
	~TypedFakeBullet() override
	{
		if (Type == nullptr) {
			Type = FakeBulletType();
		}
	}
};
using FakeAnim = Concrete<AnimClass>;
using FakeBuildingLight = Concrete<BuildingLightClass>;

using FakeTerrain = Concrete<TerrainClass>;

// Locomotors. Save is a recorder for every locomotor (LocomotionClass's
// converted body, 0x55AA60, and the derived ones are tested by their
// qualified names), and so are Hover's and Mech's Load; the derived
// locomotors also have pure slots, the ones whose bodies are not converted.
// The fakes answer each with the simplest value (the base's entry where
// there is one) and record what a test may want to see.
template<class Base>
class ConcreteLocomotion : public Base
{
public:
	using Base::Base;
	long OPENYR_SYSTEM_CALL Save(IStream *, int) override
	{
		++Saves;
		return 0;
	}
	int Saves = 0;
};

using FakeLocomotion = ConcreteLocomotion<LocomotionClass>;

class FakeHover : public ConcreteLocomotion<HoverLocomotionClass>
{
public:
	long OPENYR_SYSTEM_CALL Load(IStream *) override { return 0; }
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override { return LocomotionClass::Draw_Matrix(key); }
	bool OPENYR_SYSTEM_CALL Process() override
	{
		++Processes;
		return true;
	}
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override
	{
		++Moves;
		MovedTo = to;
	}
	int Processes = 0;
	int Moves = 0;
	CoordStruct MovedTo{0, 0, 0};
};

class FakeMech : public ConcreteLocomotion<MechLocomotionClass>
{
public:
	long OPENYR_SYSTEM_CALL Load(IStream *) override { return 0; }
	bool OPENYR_SYSTEM_CALL Process() override
	{
		++Processes;
		return true;
	}
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override
	{
		++Moves;
		MovedTo = to;
	}
	int Processes = 0;
	int Moves = 0;
	CoordStruct MovedTo{0, 0, 0};
};

// Jumpjet: Process and Move_To are not converted. Stop_Moving (converted)
// stays a recorder here, as do Save (above) and Piggyback_CLSID; the
// converted bodies (0x54B7E0, 0x54DB50, Stop_Moving) are tested by their
// qualified names.
class FakeJumpjet : public ConcreteLocomotion<JumpjetLocomotionClass>
{
public:
	bool OPENYR_SYSTEM_CALL Process() override
	{
		++Processes;
		return true;
	}
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override
	{
		++Moves;
		MovedTo = to;
	}
	void OPENYR_SYSTEM_CALL Stop_Moving() override { ++Stops; }
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID *) override
	{
		++ClsidAsked;
		return 0;
	}
	int Processes = 0;
	int Moves = 0;
	CoordStruct MovedTo{0, 0, 0};
	int Stops = 0;
	int ClsidAsked = 0;
};

// Drive and Ship (the same slots in both): Draw_Matrix (the base's
// entry), Process, Stop_Moving, Force_Track, Mark_All_Occupation_Bits,
// Is_Moving_Here and Will_Jump_Tracks are not converted. Save (above) and
// Piggyback_CLSID stay recorders; the converted bodies are tested by their
// qualified names.
template<class Base>
class FakeTracked : public ConcreteLocomotion<Base>
{
public:
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override { return LocomotionClass::Draw_Matrix(key); }
	bool OPENYR_SYSTEM_CALL Process() override
	{
		++Processes;
		return true;
	}
	void OPENYR_SYSTEM_CALL Stop_Moving() override { ++Stops; }
	void OPENYR_SYSTEM_CALL Force_Track(int track, CoordStruct coord) override
	{
		++TracksForced;
		LastForcedTrack = track;
		LastForcedCoord = coord;
	}
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override
	{
		++OccupationMarks;
		LastOccupationMark = mark;
	}
	bool OPENYR_SYSTEM_CALL Is_Moving_Here(CoordStruct to) override
	{
		LastMovingHereAsked = to;
		return MovingHere;
	}
	bool OPENYR_SYSTEM_CALL Will_Jump_Tracks() override { return JumpsTracks; }
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID *) override
	{
		++ClsidAsked;
		return 0;
	}
	int Processes = 0;
	int Stops = 0;
	int TracksForced = 0;
	int LastForcedTrack = 0;
	CoordStruct LastForcedCoord{0, 0, 0};
	int OccupationMarks = 0;
	MarkType LastOccupationMark = MarkType::Up;
	CoordStruct LastMovingHereAsked{0, 0, 0};
	bool MovingHere = false;
	bool JumpsTracks = false;
	int ClsidAsked = 0;
};

using FakeDrive = FakeTracked<DriveLocomotionClass>;
using FakeShip = FakeTracked<ShipLocomotionClass>;

// The movie players' base (wave 14a, dialog pass): every slot recorded.
#include "movie/moviehandle.h"

class FakeMovieHandle : public MovieHandle
{
public:
	bool AdvanceFrame() override { return ++Advances, true; }
	bool Waiting() override { return false; }
	void Pause(int pause) override { LastPause = pause; }
	void Stop() override { ++Stops; }
	bool FramesLeft() override { return false; }
	void SetPosition(int x, int y) override { PositionX = x, PositionY = y; }
	void SeekToFrame(int frame) override { LastFrame = frame; }
	void InitSubtitles(SubtitleCallback callback) override { LastCallback = callback; }
	int Timing() override { return 0; }
	void Blit() override { ++Blits; }
	SubtitleCallback LastCallback = nullptr;
	int Advances = 0;
	int LastPause = 0;
	int Stops = 0;
	int PositionX = 0;
	int PositionY = 0;
	int LastFrame = 0;
	int Blits = 0;
};
