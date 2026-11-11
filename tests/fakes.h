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
#include "bullet/bulletclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "locomotion/hoverlocomotionclass.h"
#include "locomotion/locomotionclass.h"
#include "locomotion/mechlocomotionclass.h"
#include "mission/missionclass.h"
#include "object/objectclass.h"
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
	// Slot 54: counts and remembers what was asked. A techno's bodies are
	// not converted (pure from TechnoClass down): UnlimboResult there;
	// elsewhere the class's converted body (ObjectClass's, or the override
	// of BuildingLightClass, OverlayClass or TerrainClass).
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
	// Slots 55 and 62: ObjectClass's converted bodies, except where a
	// class of the chain has its own unconverted one (pure there).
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
	// FootClass slots 314 and 315 (0x4DE7B0, 0x4DE940, not converted):
	// record the cell asked about.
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
	virtual bool ForceCreate(CoordStruct & coord, unsigned)
	{
		++ForceCreates;
		LastForceCreate = coord;
		return ForceCreateResult;
	}
	// BuildingClass slot 311 (0x445F80, not converted).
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
		} else if constexpr (std::is_base_of_v<TechnoClass, Base>) {
			this->TechnoClass::IronCurtain(duration, source, forceShield);
		}
	}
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
	int ForceCreates = 0;
	CoordStruct LastForceCreate{};
	bool ForceCreateResult = false;
	int Marks = 0;
	MarkType LastMark = MarkType::Up;
	int IronCurtains = 0;
	int RadioCommandsReceived = 0;
	RadioCommand LastRadioCommandReceived = RadioCommand::AnswerInvalid;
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
using FakeBuilding = Concrete<BuildingClass>;
using FakeBullet = Concrete<BulletClass>;
using FakeAnim = Concrete<AnimClass>;
using FakeBuildingLight = Concrete<BuildingLightClass>;

using FakeTerrain = Concrete<TerrainClass>;

// Locomotors. LocomotionClass's Save (0x55AA60) is a pure slot, and the
// derived locomotors have more of them (their Load, and the slots whose
// bodies are not converted). The fakes answer each with the simplest value
// (the base's entry where there is one) and record what a test may want to
// see.
template<class Base>
class ConcreteLocomotion : public Base
{
public:
	using Base::Base;
	long Save(IStream *, int) override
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
	long Load(IStream *) override { return 0; }
	Matrix3D Draw_Matrix(VoxelIndexKey * key) override { return LocomotionClass::Draw_Matrix(key); }
	bool Process() override
	{
		++Processes;
		return true;
	}
	void Move_To(CoordStruct to) override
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
	long Load(IStream *) override { return 0; }
	bool Process() override
	{
		++Processes;
		return true;
	}
	void Move_To(CoordStruct to) override
	{
		++Moves;
		MovedTo = to;
	}
	int Processes = 0;
	int Moves = 0;
	CoordStruct MovedTo{0, 0, 0};
};
