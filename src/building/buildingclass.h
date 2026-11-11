#pragma once

#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "techno/technoclass.h"

class AnimClass;
class BuildingLightClass;
class CellClass;
class FoggedObjectClass;
class BuildingTypeClass;
class InfantryClass;

// The animation slots of a building (YRpp BuildingAnimSlot), indexes of
// BuildingClass::Anims.
enum class BuildingAnimSlot : int
{
	All = -2,
	None = -1,
	Upgrade1 = 0,
	Upgrade2 = 1,
	Upgrade3 = 2,
	Active = 3,
	ActiveTwo = 4,
	ActiveThree = 5,
	ActiveFour = 6,
	PreProduction = 7,
	Production = 8,
	Turret = 9,
	Special = 10,
	SpecialTwo = 11,
	SpecialThree = 12,
	SpecialFour = 13,
	Super = 14,
	SuperTwo = 15,
	SuperThree = 16,
	SuperFour = 17,
	Idle = 18,
	LowPower = 19,
	SuperLowPower = 20,
	Count = 21,
};

// A placed building (YRpp BuildingClass.h): a TechnoClass (0x520 bytes)
// followed by the building state, 0x720 bytes in all. Only the fields the
// converted functions touch are declared, with their original offsets. The
// vtable (0x7E3EBC, 322 slots) adds 13 to TechnoClass's 309 (MERGE:
// BuildingClass vtable and fields). A slot whose body is not converted is
// pure here (docs/PLAN.md, wave 4a).
class BuildingClass : public TechnoClass
{
public:
	// gamemd 0x459EC0 BuildingClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Building; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x720).
	// gamemd 0x459E70 BuildingClass::Size() const
	int Size() const override { return 0x720; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 18 (+0x48): the centre of the footprint: Location plus half a
	// cell for every cell of the foundation beyond the first, in X by its
	// width and in Y by its height (without the bib).
	CoordStruct * GetCoords(CoordStruct * result) const override;

	// Slot 32 (+0x80): a jump into the type's IsVehicle.
	bool IsStrange() const override;

	// Slot 34 (+0x88).
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90): the type's UIName.
	WideChar const * GetUIName() const override;

	// Slot 37 (+0x94): some health left, a ClickRepairable type, not a
	// deployed vehicle, and TechnoClass's test.
	bool CanBeRepaired() const override;

	// Slot 43 (+0xAC): Location less half a cell in X and Y.
	CoordStruct * GetRenderCoords(CoordStruct * result) const override;

	// Slot 46 (+0xB8): ObjectClass's key, 32 more for a type whose turret
	// is a voxel, 16 less for a gate.
	int GetYSort() const override;

	// Slot 55 (+0xDC). Pure: BuildingClass's body (0x44EBF0) is not
	// converted.
	void Disappear(bool permanently) override = 0;

	// Slot 60 (+0xF0): marks the cell under `coords` as holding a building
	// (bit 0x80 of its OccupationFlags). Slot 60 of ObjectClass's vtable is
	// not declared in src/object/objectclass.h yet, so a plain method here
	// (MERGE).
	void MarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 61 (+0xF4): clears that bit.
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 73 (+0x124). Pure: BuildingClass's body (0x43F180, 2,443 bytes)
	// is not converted.
	bool Mark(MarkType mark) override = 0;

	// Slot 85 (+0x154): a planted C4 is dropped (its timer restarted with
	// nothing left, the planter forgotten) before TechnoClass's body.
	void IronCurtain(int duration, HouseClass * source, bool forceShield) override;

	// Slot 101 (+0x194). Pure: BuildingClass's body (0x43C2D0, 2,959
	// bytes) is not converted.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override = 0;

	// Slot 171 (+0x2AC): a firing garrison (slot 256) counts as armed;
	// otherwise TechnoClass's test.
	bool IsArmed() const override;

	// gamemd 0x454250 BuildingClass::ReadyToNextMission() const
	bool ReadyToNextMission() const override { return IsReadyToCommence != false; }

	// Slot 136 (+0x220): guarding an area is plain guarding for a
	// building: a jump through slot 135 (Mission_Guard).
	int Mission_AreaGuard() override;

	// Slot 161 (+0x284): a factory for anything but infantry and vehicles,
	// unless it repairs or clones units.
	bool IsUnitFactory() const override;

	// Slot 254 (+0x3F8). Pure: BuildingClass's body (0x4526F0, vtable-only,
	// the occupants' weapons) is not written.
	WeaponStruct * GetWeapon(int index) override = 0;

	// Slot 195 (+0x30C): a building that never changed hands gives an
	// Engineer ([General] Engineer) 25 times in 100 when its type is a
	// structure factory (Factory=BuildingType, a construction yard); the
	// number 0..99 is drawn from the scenario's generator before the type
	// is looked at, so every unchanged building costs one number.
	// Otherwise TechnoClass's crew.
	InfantryTypeClass * GetCrew() const override;

	// Slot 212 (+0x350): whether the building works. Not without power
	// (HasPower) unless two or more infantry overpower it; not while an
	// EMP holds it, with no health left, while a Powered type that drains
	// power stands in a house short of power (again unless overpowered
	// twice), while a PoweredSpecial type's house is blacked out or being
	// drained, while a NeedsEngineer type has none, and not while being
	// built or sold (GetCurrentMission, slot 97, is asked twice).
	bool IsPowerOnline() const override;

	// Slot 242 (+0x3C8): a building being sold or without power drops its
	// target. Otherwise a null target, a building without a weapon 0, one
	// whose weapon 0 fires an AA projectile and one close enough to attack
	// `target` (slot 235) take it through TechnoClass's body. A target out
	// of reach is dropped instead, and a TickTank or Artillary type
	// (a deployed vehicle) of a house no human controls that is not under
	// an EMP then sells itself to go after it (QueueMission(Selling) and
	// NextMission, slots 122 and 123).
	void SetTarget(AbstractClass * target) override;

	// gamemd 0x4581F0 BuildingClass::GetOccupantCount() const
	int GetOccupantCount() const override { return Occupants.Count; }

	// Slot 288 (+0x480): unless the building is being sold, a unit
	// factory or a construction yard also records the destination as its
	// archive target (a rally point); TechnoClass's body does nothing.
	void SetDestination(AbstractClass * destination, bool unknown) override;

	// Slot 292 (+0x490). Pure: BuildingClass's body (0x458A80, 809 bytes)
	// is not converted.
	bool ForceCreate(CoordStruct & coord, unsigned unknown) override = 0;

	// Slots of TechnoClass's and ObjectClass's vtables that
	// src/techno/technoclass.h and src/object/objectclass.h do not declare
	// yet; plain methods here (MERGE).
	//
	// Slot 41 (+0xA4): the position plus the type's TargetCoordOffset.
	CoordStruct * GetTargetCoords(CoordStruct * result) const override;
	// Slot 45 (+0xB4): the position plus the type's ExitCoord, or the
	// position itself when the type has none.
	CoordStruct * GetExitCoords(CoordStruct * result, int unused) const override;
	// Slot 256 (+0x400): garrisoned by someone and allowed to fire.
	bool CanOccupyFire() const override;
	// Slot 257 (+0x404): half the smaller side of the foundation.
	int GetOccupyRangeBonus() const override;
	// Slot 27 (+0x6C): the type's shape once the building is past its
	// build-up state and placed on the map (ActuallyPlacedOnMap), else
	// the type's build-up shape (which may be read from its file now).
	SHPStruct * GetImage() const override;
	// Slots 181 to 183 (+0x2D4 .. +0x2DC): what the AI's threat sums count
	// the building as against aircraft, armor and infantry: the type's
	// three values.
	int GetAntiAirValue() const override;
	int GetAntiArmorValue() const override;
	int GetAntiInfantryValue() const override;
	// Slot 187 (+0x2EC): what is added to the building's depth when it is
	// drawn: less the screen height of its altitude (TacticalClass::
	// AdjustForZ of slot 116, GetZ), plus the turret animation's ZAdjust
	// for a type whose turret is a voxel.
	int GetZAdjustment() const override;
	// Slot 255 (+0x3FC): the type has a turret, or one of the placed
	// upgrades does.
	bool HasTurret() const override;
	// Slot 281 (+0x464): the brightness the building is drawn with while
	// it flashes: on every other pair of frames (bit 1 of the flash count)
	// `intensity` goes up by 500, or down by 500 when it is over 1500.
	// TechnoClass declares this slot, so this one is a real override.
	int GetFlashingIntensity(int intensity) const override;
	// Slot 9 (+0x24): TechnoClass's body; the owner's country index is
	// noted (OwnerCountryIndex) and the owner counts the building
	// (HouseClass::AddTracking). With a type: Health and EstimatedHealth
	// take its Strength, Ammo its InitialAmmo (its Ammo when that is -1),
	// the facing its ROT; when the type has a build-up shape (slot 48,
	// which may read it from its file) the shape is dropped again
	// (BuildingTypeClass::ClearBuildUp) and HasBuildUp set, otherwise
	// AI_Sellable is cleared; a Trainable type that unpacks into a vehicle
	// and is not Naval starts veteran in a house whose war factory a spy
	// entered. A SecretLab type joins SecretLabs.
	void Init() override;
	// Slot 75 (+0x12C). Pure: BuildingClass's body (0x455C20) waits for
	// 0x465570.
	RectangleStruct * GetRenderDimensions(RectangleStruct * result) override = 0;
	// Slot 65 (+0x104): draws the building when it has to be drawn.
	// Outside Armageddon mode and with a game window, nothing happens (and
	// false is answered) unless the building is flagged for redraw or
	// `force` is set, and is on the map (IsOnMap) and not in limbo. Then
	// the redraw flag is cleared and `*bounds` becomes its overlap with the
	// battlefield's rectangle (Drawing::Intersect). False when that
	// overlap misses the building's picture (slot 75, GetRenderDimensions,
	// moved by the battlefield's corner). Otherwise the building's screen
	// position (slot 43 through TacticalClass::CoordsToClient) is moved
	// left and up by as much as `*bounds` starts right of and below the
	// battlefield's corner, and the building is drawn there: with the low
	// byte of `unknown` clear through slot 69 (DrawIt), with it set through
	// BuildingClass's own slot 313 (Draw) unless the building is fogged;
	// the answer is true either way.
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown) override;
	// Slot 313 (+0x4E4), one of BuildingClass's own (YRpp: Draw). Pure:
	// the body (0x43DA80) is not converted.
	virtual void Draw(Point2D const & point, RectangleStruct const & rect) = 0;
	// Slot 91 (+0x16C). Pure: BuildingClass's body (0x442230) is not
	// converted.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override = 0;
	// Slot 168 (+0x2A0): TechnoClass's test, and no Sensors type of
	// another house on the foundation or the ring of cells around it: on
	// each cell from one before the building's own cell to its width and
	// height past it, the techno nearest the cell's corner
	// (CellClass::FindTechnoNearestTo; the cell's infantry instead when
	// that is the building itself) must not be a sensing techno of another
	// house.
	bool IsReadyToCloak() const override;
	// Slot 245 (+0x3D4). Pure: BuildingClass's body (0x448260) is not
	// converted.
	bool SetOwningHouse(HouseClass * house, bool announce) override = 0;
	// Slot 311 (+0x4DC), one of BuildingClass's own (YRpp: Place): what a
	// building does once it stands on the map (`captured` for one that
	// changed hands). Pure: the body (0x445F80, 4160 bytes) is not
	// converted; map action 0x6E4200 calls it after ForceCreate.
	virtual void Place(bool captured) = 0;
	// Slots 317 and 318 (+0x4F4, +0x4F8), YRpp's names: a building counts
	// its sensors, for its owner, on (and off) the cells around `cell`
	// (walked like the disguise detector's, below), and every unit,
	// infantry and aircraft standing on such a cell is told
	// (TechnoClass::Sensed, slot 264). Activate only when the building
	// works (IsPowerOnline, slot 212), over the type's SensorsSight.
	// Quirk kept: Deactivate walks the type's CloakRadiusInCells (the byte
	// at +0x1707, sign-extended), not SensorsSight, and does not ask
	// whether the owner senses the cell.
	virtual void SensorArrayActivate(CellStruct cell);
	virtual void SensorArrayDeactivate(CellStruct cell);
	// Slots 319 and 320 (+0x4FC, +0x500), YRpp's names: a building whose
	// type detects disguises (DetectDisguiseRange) counts itself, for its
	// owner, on every cell less than that many cells from `cell` (the cell
	// of its own position, slot 18, when `cell` is the zero cell): a
	// square of offsets -range .. range - 1 in X and Y, of which those
	// inside the circle are taken. Activate only when the building works
	// (IsPowerOnline, slot 212); Deactivate always. Cells off the map all
	// count on the map's one stand-in cell.
	virtual void DisguiseDetectorActivate(CellStruct cell);
	virtual void DisguiseDetectorDeactivate(CellStruct cell);
	// Slot 321 (+0x504), the last of BuildingClass's own (YRpp:
	// AlwaysZero).
	// gamemd 0x452250 BuildingClass::AlwaysZero()
	int AlwaysZero() { return 0; }

	// Whether units may pass: always for anything but a gate; a gate only
	// while it stands open (mission Open with the gate's transition timer
	// in its "0, 1" state).
	bool IsTraversable() const;

	// Asks a gate to open: unless it is opening already (mission Open and
	// the timer in neither its "1, 0" nor its "0, 0" state) the Open
	// mission is started from scratch, and the answer is no; otherwise the
	// answer is IsTraversable's. Always yes for anything but a gate.
	bool MakeTraversable();

	// The power this building makes: the type's Power, plus
	// ExtraPowerBonus when flagged, plus ExtraPowerBonus per passenger of
	// an absorber (bio reactor), plus the upgrades' Power; scaled by the
	// health fraction when the type is Powered (HasPower); nothing while
	// being warped out.
	int GetPowerOutput() const;

	// Whether every cell of the footprint is fogged for the player.
	bool IsAllFogged() const;

	// Lets the unit out of this tank bunker: its locomotor is switched on
	// and sent one cell toward the south-west, its speed restored, the
	// link cut on both sides and the radio told.
	void UnloadBunker();

	// One bit per side (0 north, 1 east, 2 south, 3 west) whose neighbour
	// cell holds a live, placed FirestormWall building.
	unsigned GetFWFlags() const;

	// Whether the type absorbs units or infantry (YRpp lists this as
	// TechnoClass::IsAbsorbAllowed; it reads the building type's flags).
	bool IsAbsorbAllowed() const;

	// Deletes the animation in a slot (All: every slot) and clears it.
	void DestroyNthAnim(BuildingAnimSlot slot);

	// When the building is warped out by a temporal weapon: power off and
	// every animation paused at its frame.
	void DisableTemporal();
	// When it comes back: power on and the animations resume.
	void EnableTemporal();

	// The power this building draws: the type's Drain, plus ExtraPowerDrain
	// when flagged, plus the upgrades' Drain when upgraded; nothing while
	// unpowered or being warped out.
	int GetPowerDrain() const;

	// Whether `infantry` may walk in: never into a building that cannot
	// be occupied, is being built or sold, stands outside the playable
	// area or is being warped out. An Occupier gets in when the building
	// is its owner's or a passive country's, has room left, is not in the
	// red and the soldier is not mind controlled; an Assaulter when the
	// building is not an ally's and somebody is inside. Nobody else.
	bool CanBeOccupiedBy(InfantryClass const * infantry) const;

	// The frame of the type's shape the building is drawn with (see the
	// definition for the cases).
	int GetShapeNumber() const;

	// What a secret lab lets its owner build: the type's SecretInfantry,
	// else its SecretUnit, else its SecretBuilding, else the boon this
	// building was given (SecretProduction); null for none.
	TechnoTypeClass * GetSecretProduction() const;

	// The superweapon type the building grants (Type->SuperWeapon), or -1
	// when there is none or when that weapon needs a second building
	// (SuperWeaponTypeClass::AuxBuilding) of which the owner has no active
	// one (HouseClass::ActiveBuildingTypes). The type is found through
	// SuperClass::Array at the type's index, unchecked: the array holds
	// every house's instances in type order, so the first house's
	// instance answers for all.
	int FirstActiveSWIdx() const;

	// The same for the second weapon (Type->SuperWeapon2).
	int SecondActiveSWIdx() const;

	// The building goes under the fog: it is deselected (slot 84) and a
	// FoggedObjectClass is made of it (0x4D0EF0, with `flag`). For every
	// cell of the type's foundation (without the bib) around the
	// building's own cell, the fogged object is added to `list` when the
	// cell is `cell` (and `cell` is given), else to the cell's
	// FoggedObjects, a vector made on demand with room for one and a step
	// of one.
	void FreezeInFog(DynamicVectorClass<FoggedObjectClass *> * list, CellClass * cell, bool flag);

	// Every building alive (YRpp BuildingClass::Array, 0xA8EB40): the
	// generated BuildingClass_Array of game/initialvalues.h.
	static DynamicVectorClass<BuildingClass *> & Array;

	// (?) Every building of a SecretLab type (the vector at 0x8B41E0, the
	// generated g_8b41e0 of game/initialvalues.h). Named by behavior.
	static DynamicVectorClass<BuildingClass *> & SecretLabs;

	BuildingTypeClass * Type = nullptr;    // +0x520
	CDTimerClass C4Timer;                  // +0x528  until a planted C4 goes off
	int BState = 0;                        // +0x534  the state animation playing (YRpp BStateType)
	int OwnerCountryIndex = 0;             // +0x53C  the owning country's ArrayIndex when Init ran
	InfantryClass * C4AppliedBy = nullptr; // +0x540
	AnimClass * Anims[21] = {};            // +0x55C  one per BuildingAnimSlot
	BuildingTypeClass * Upgrades[3] = {};  // +0x5EC
	BuildingLightClass * Spotlight = nullptr; // +0x600  the searchlight of a HasSpotlight type
	unsigned LaserFenceFrame = 0;          // +0x618
	unsigned FirestormWallFrame = 0;       // +0x61C
	bool HasPower = false;                 // +0x660
	bool IsOverpowered = false;            // +0x661
	bool HasExtraPowerBonus = false;       // +0x668
	bool HasExtraPowerDrain = false;       // +0x669
	DynamicVectorClass<InfantryClass *> Overpowerers; // +0x66C  the infantry overpowering it (two or more: powered whatever the house has)
	DynamicVectorClass<InfantryClass *> Occupants; // +0x684  garrisoned infantry
	bool HasEngineer = false;              // +0x6CC  passes the type's NeedsEngineer test
	bool AI_Sellable = false;              // +0x6DC  YRpp's name (AI_SELLABLE under [Structures])
	bool IsReadyToCommence = false;        // +0x6DD
	bool C4Applied = false;                // +0x6DF
	bool HasBeenCaptured = false;          // +0x6E3  changed hands at least once
	bool ActuallyPlacedOnMap = false;      // +0x6E4
	bool IsFogged = false;                 // +0x6E7  a FoggedObjectClass stands in for it
	bool HasBuildUp = false;               // +0x6E9
	char Translucency = 0;                 // +0x6ED  YRpp's name
	TechnoTypeClass * SecretProduction = nullptr; // +0x6F4  the boon a secret lab was given
	unsigned char UpgradeLevel = 0;        // +0x702  how many upgrades are placed
};
