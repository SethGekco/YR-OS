#pragma once

#include "platform/systemcall.h"
#include "runtime/structures.h"

class CRCEngine;
class HouseClass;
class TechnoClass;
struct IStream;

// RTTI kinds (YRpp AbstractType), the 74 values of the executable's name
// table at 0x816EE0 (AbstractClass::GetRTTIName). The concrete classes'
// WhatAmI slots were read from their vtables: Unit 0x746E20 answers 1,
// Aircraft 0x41C180 2, Anim 0x426580 4, Building 0x459EC0 6, Bullet
// 0x46B550 8, Cell 0x487E60 11, House 0x50E360 13, Infantry 0x523340 15,
// Terrain 0x71D300 36.
enum class AbstractType : int
{
	None = 0,
	Unit = 1,
	Aircraft = 2,
	AircraftType = 3,
	Anim = 4,
	AnimType = 5,
	Building = 6,
	BuildingType = 7,
	Bullet = 8,
	BulletType = 9,
	Campaign = 10,
	Cell = 11,
	Factory = 12,
	House = 13,
	HouseType = 14,
	Infantry = 15,
	InfantryType = 16,
	Isotile = 17,
	IsotileType = 18,
	BuildingLight = 19,
	Overlay = 20,
	OverlayType = 21,
	Particle = 22,
	ParticleType = 23,
	ParticleSystem = 24,
	ParticleSystemType = 25,
	Script = 26,
	ScriptType = 27,
	Side = 28,
	Smudge = 29,
	SmudgeType = 30,
	Special = 31,
	SuperWeaponType = 32,
	TaskForce = 33,
	Team = 34,
	TeamType = 35,
	Terrain = 36,
	TerrainType = 37,
	Trigger = 38,
	TriggerType = 39,
	UnitType = 40,
	VoxelAnim = 41,
	VoxelAnimType = 42,
	Wave = 43,
	Tag = 44,
	TagType = 45,
	Tiberium = 46,
	Action = 47,
	Event = 48,
	WeaponType = 49,
	WarheadType = 50,
	Waypoint = 51,
	Abstract = 52,  // what TargetClass records for anything that is not a cell
	Tube = 53,
	LightSource = 54,
	EMPulse = 55,
	TacticalMap = 56,
	Super = 57,
	AITrigger = 58,
	AITriggerType = 59,
	Neuron = 60,
	FoggedObject = 61,
	AlphaShape = 62,
	VeinholeMonster = 63,
	NavyType = 64,
	SpawnManager = 65,
	CaptureManager = 66,
	Parasite = 67,
	Bomb = 68,
	RadSite = 69,
	Temporal = 70,
	Airstrike = 71,
	SlaveManager = 72,
	DiskLaser = 73,
};

// Bits of AbstractClass::AbstractFlags (YRpp AbstractFlags): which of the
// big base classes an object has.
enum class AbstractFlag : unsigned char
{
	Techno = 0x1,
	Object = 0x2,
	Foot = 0x4,
};

// The root of the game object hierarchy, 0x24 bytes in the executable: the
// main vtable at +0x00, three COM interface vtables (IRTTITypeInfo at +0x04,
// then +0x08, +0x0C), then the fields the constructor at 0x410170 sets. The
// main vtable has 24 slots (0x7E1F50). The slots declared here are the ones converted code calls; a
// slot whose function has no pseudocode (vtable-only) is written from its
// disassembly without a marker.
class AbstractClass
{
public:
	// Tag for the constructor that sets nothing but the vtables (YRpp's
	// noinit_t); the loading code uses it.
	struct NoInit {};

	AbstractClass();
	explicit AbstractClass(NoInit);

	// Slot 8 (+0x20): nothing but the vtables (see the definition).
	virtual ~AbstractClass();

	// Slots 0 to 7 are the COM interface's (IUnknown, IPersist,
	// IPersistStream): __stdcall in the executable, `this` on the stack and
	// the arguments popped by the callee (OPENYR_SYSTEM_CALL), as are
	// Fetch_ID and What_Am_I and the non-virtual Create_ID, Internal_Load
	// and Internal_Save below. Every override is declared the same way.
	//
	// Slot 0 (+0x00), IUnknown: 0x80004003 (E_POINTER) without `out`;
	// `*out` is cleared, then set to the object for IUnknown,
	// IPersistStream, IPersist or IRTTITypeInfo (the interface at +0x04;
	// one object stands for both pointers here), with one more reference
	// (through the AddRef slot), answering 0; any other id answers
	// 0x80004002 (E_NOINTERFACE) and leaves `*out` null. HouseClass,
	// HouseTypeClass and AircraftClass have their own bodies.
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out);

	// Slots 1 and 2 (+0x04, +0x08), IUnknown: game objects are not reference
	// counted through COM; both answer 1 and change nothing. (BulletClass
	// counts, HouseClass repeats the 1.) The second address of each is its
	// entry through the interface at +0x04 (`this` moved back four bytes,
	// then a jump); one object stands for both pointers here.
	// gamemd 0x410300 AbstractClass::AddRef()
	// gamemd 0x4105F0 AbstractClass::AddRef()
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() { return 1; }
	// gamemd 0x410310 AbstractClass::Release()
	// gamemd 0x410600 AbstractClass::Release()
	virtual unsigned long OPENYR_SYSTEM_CALL Release() { return 1; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	// AbstractClass's own vtable, like every abstract class's, holds the
	// shared return-zero stub 0x4C9150 here, which nothing can call (it
	// does not pop the argument): answering 0 and leaving `id` alone is its
	// effect.
	virtual long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const
	{
		(void)id;
		return 0;
	}

	// Slot 4 (+0x10), IPersistStream: 0 (S_OK) when the object changed
	// since it was saved, 1 (S_FALSE) when not.
	// gamemd 0x410450 AbstractClass::IsDirty() const
	virtual long OPENYR_SYSTEM_CALL IsDirty() const { return Dirty ? 0 : 1; }

	// Slots 5 and 6 (+0x14, +0x18), IPersistStream: reads the object from
	// a saved game / writes it to one. AbstractClass's own vtable, like
	// ObjectClass's and MissionClass's for Save, holds the shared
	// return-zero stub 0x4C9150 in both; answering 0 is its effect.
	// Each class whose own Load / Save the executable has overrides them
	// (all converted; about a hundred classes); the others answer this.
	virtual long OPENYR_SYSTEM_CALL Load(IStream * stream)
	{
		(void)stream;
		return 0;
	}
	virtual long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty)
	{
		(void)stream;
		(void)clearDirty;
		return 0;
	}

	// Slot 7 (+0x1C), IPersistStream: the most bytes a save of the object
	// takes, its Size() and the four bytes of the id in front (the sum
	// wraps as a 32-bit integer; the high half is always 0). 0x80004003
	// (E_POINTER) for null.
	// gamemd 0x4103E0 AbstractClass::GetSizeMax(ULARGE_INTEGER *) const
	virtual long OPENYR_SYSTEM_CALL GetSizeMax(unsigned long long * size) const
	{
		if (size == nullptr) {
			return static_cast<long>(0x80004003u);
		}
		*size = static_cast<unsigned int>(Size()) + 4u;
		return 0;
	}

	// Slot 9 (+0x24): a second initialization step after loading.
	// gamemd 0x410470 AbstractClass::Init()
	virtual void Init() {}

	// Slot 10 (+0x28): `object` is about to go away (removed from the game
	// when `removed`); references to it are to be dropped.
	// gamemd 0x410480 AbstractClass::PointerExpired(AbstractClass *, bool)
	virtual void PointerExpired(AbstractClass * object, bool removed) { (void)object; (void)removed; }

	// Slot 11 (+0x2C). Pure here: every abstract class's vtable (Abstract,
	// Object, Mission, Radio, Techno, Foot) holds the shared return-zero
	// stub 0x4C9150 in this slot; the concrete classes answer their kind.
	virtual AbstractType WhatAmI() const = 0;

	// Slot 12 (+0x30): the object's size in the executable. The abstract
	// classes hold the shared return-zero stub 0x4C9150 here as well; 0 is
	// what it answers (not pure, so that a class whose Size is not converted
	// yet stays instantiable).
	// gamemd 0x4C9150 AbstractClass::Size() const
	virtual int Size() const { return 0; }

	// Slot 13 (+0x34): feeds what decides the game's synchronization
	// checksum into `crc`: the id and the dirty flag here.
	virtual void ComputeCRC(CRCEngine & crc) const;

	// Slot 14 (+0x38): the ArrayIndex of the owning house; none here.
	// gamemd 0x410490 AbstractClass::GetOwningHouseIndex() const
	virtual int GetOwningHouseIndex() const { return -1; }

	// The id that saving and targeting use. In the executable this is slot 4
	// (+0x10) of the IRTTITypeInfo interface vtable at +0x04, a __stdcall
	// that receives the interface pointer; here a virtual of the main
	// vtable with the same convention.
	virtual int OPENYR_SYSTEM_CALL Fetch_ID() const;

	// Slot 3 (+0x0C) of the same interface vtable (YRpp What_Am_I), a
	// __stdcall that receives the interface pointer: the object's kind
	// through the main vtable (WhatAmI, slot 11). CellClass answers its kind
	// itself. A virtual of the main vtable here, like Fetch_ID.
	// gamemd 0x410210 AbstractClass::What_Am_I() const
	virtual AbstractType OPENYR_SYSTEM_CALL What_Am_I() const { return WhatAmI(); }

	// Slot 5 (+0x14) of the same interface vtable: gives the object a new
	// id, the scenario's next number (0 while there is no scenario). Every
	// class's interface vtable holds this one function, so it is a
	// non-virtual method here (still __stdcall).
	void OPENYR_SYSTEM_CALL Create_ID();

	// Slot 15 (+0x3C): the house that owns the object. AbstractClass's own
	// entry is `xor eax, eax; ret`: no house. TechnoClass answers its Owner.
	// gamemd 0x4104A0 AbstractClass::GetOwningHouse() const
	virtual HouseClass * GetOwningHouse() const { return nullptr; }

	// Slot 16 (+0x40): the object's index in its class array. AbstractClass's
	// entry is `xor eax, eax; ret`; HouseClass answers ArrayIndex.
	// gamemd 0x4104B0 AbstractClass::GetArrayIndex() const
	virtual int GetArrayIndex() const { return 0; }

	// Slot 17 (+0x44). Quirk: AbstractClass's own answer is `mov al, 1`, so
	// anything that does not override it counts as dead.
	// gamemd 0x410440 AbstractClass::IsDead() const
	virtual bool IsDead() const { return true; }

	// Slot 18 (+0x48): where the object is, written into `coords` and
	// returned. AbstractClass's own entry copies the CoordStruct at
	// 0x887680, storage nothing initializes, so (0, 0, 0).
	// gamemd 0x4104C0 AbstractClass::GetCoords(CoordStruct *) const
	virtual CoordStruct * GetCoords(CoordStruct * coords) const
	{
		*coords = CoordStruct{0, 0, 0};
		return coords;
	}

	// Slot 19 (+0x4C): where a unit heading for this object should go
	// (`docker`: the unit asking). AbstractClass answers its GetCoords.
	virtual CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const;

	// Slot 20 (+0x50): whether the object rests on the ground. AbstractClass's
	// entry is `xor al, al; ret`.
	// gamemd 0x410520 AbstractClass::IsOnFloor() const
	virtual bool IsOnFloor() const { return false; }

	// Slot 21 (+0x54): whether the object is flying. AbstractClass's entry
	// is `xor al, al; ret` as above.
	// gamemd 0x410530 AbstractClass::IsInAir() const
	virtual bool IsInAir() const { return false; }

	// Slot 22 (+0x58): the object's centre; AbstractClass answers its
	// GetCoords, CellClass raises a bridge head's.
	virtual CoordStruct * GetCenterCoords(CoordStruct * result) const;

	// Slot 23 (+0x5C): one logic frame. Nothing here.
	// gamemd 0x410570 AbstractClass::Update()
	virtual void Update() {}

	// (?) The part every class's Load (slot 5) starts with; not a vtable
	// slot itself (a __stdcall taking the object and the stream), named
	// by behavior. 0x80004003 (E_POINTER) without a stream. Reads four
	// bytes, the address the object had when it was saved, and tells the
	// swizzle manager that this object now stands for it (Here_I_Am);
	// then reads Size() bytes (slot 12) of object image; RefCount is kept
	// across that. A failed read is answered as it is (after the first,
	// nothing more is done).
	//
	// Modelling: the executable reads the image straight over the
	// object's memory (the caller then runs the no-init constructor to
	// put the vtables back). An object here does not have the
	// executable's layout (a 64-bit build), so the image is read into a
	// block and handed to Unpack_Image, which takes the fields it knows
	// out of it; after a failed read the object keeps its fields.
	long OPENYR_SYSTEM_CALL Internal_Load(IStream * stream);

	// (?) The part every class's Save (slot 6) starts with, likewise not
	// a slot: 0x80004003 without a stream; writes four bytes, the
	// object's address (cut to 32 bits here), then Size() bytes of object
	// image, and with `clearDirty` and both writes done clears Dirty.
	//
	// Modelling, as in Internal_Load (the layout differs): the image
	// written is the block Pack_Image fills, not the object's memory.
	long OPENYR_SYSTEM_CALL Internal_Save(IStream * stream, int clearDirty);

	// Not game functions: the object as the executable has it in memory,
	// `Size()` bytes, for Internal_Save and Internal_Load (the same pair
	// LocomotionClass has). Pack_Image fills a zeroed block with the
	// fields at their original offsets; what a class does not declare
	// stays zero, the four vtable pointers at +0x00 .. +0x0C included.
	// Unpack_Image takes them back. A derived class extends both with its
	// own fields and calls its base's. A class whose Size() is below
	// AbstractClass's 0x24 bytes (the abstract ones answer 0) has no
	// image and neither is called.
	virtual void Pack_Image(unsigned char * image) const;
	virtual void Unpack_Image(unsigned char const * image);

	// `object` when it is one of the four TechnoClass kinds (unit, aircraft,
	// building, infantry), otherwise null. Null in gives null out (?).
	static TechnoClass * AsTechno(AbstractClass * object);

	// Tells everything that may hold a pointer to `object` that it is
	// going away (`removed`: for good, as opposed to leaving the map). The
	// building being placed is forgotten when it is the object or its
	// type. Then, by kind: a house goes to the house list and the logic
	// layer, an anim to the anim list and no further; any other object
	// (AbstractFlag::Object) to the object list, the bombs, the kamikaze
	// tracker, the disk lasers, the command selection, the tactical view
	// and the logic layer; a type class to the type list and the rules;
	// a factory, team, trigger, tag, action, event, waypoint or neuron to
	// the list of its kind (a factory and a tag to the map as well, a tag
	// to the logic layer too). Each list is walked from its first entry
	// with the count read again every step, calling slot 10. A __fastcall
	// static in the original (object in ECX, `removed` in DL).
	static void AnnounceExpiredPointer(AbstractClass * object, bool removed);

	// YRpp's name (a __fastcall static). Walks DestroyedObjects (0xB0F698)
	// with the count read again each step: an object that is not dead
	// (slot 17) is passed over; a dead one has every entry of it removed
	// (found through the vector's slot 4, the remove in line) and is then
	// Released (slot 2); when that answers anything but 0, an object whose
	// class is exactly BuildingClass, UnitClass, InfantryClass or
	// AircraftClass (the RTTI names compared) has IsAlive (+0x90) set
	// first, and the object is deleted (slot 8, flag 1). The step does not
	// move past a removed object (the next has taken its place).
	static void RemoveAllInactive();

	// The distance in leptons to `that` (both positions through slot 18,
	// the other's first), the square root truncated; 0 for null. A
	// building's footprint shrinks it by 64 per cell of width plus height
	// (without the bib), to no less than 0. DistanceFrom3D counts Z,
	// DistanceFrom only X and Y.
	int DistanceFrom3D(AbstractClass * that) const;
	int DistanceFrom(AbstractClass * that) const;

	// (?) The squared distance in X and Y to `that` (this object's
	// position first; 0 for null) or to a position, in wrapping integer
	// arithmetic. Named by behavior after DistanceFrom.
	int DistanceFromSquared(AbstractClass * that) const;
	int DistanceFromSquared(CoordStruct const & coords) const;

	// The facing from this object toward `target` (both positions through
	// slot 18, the target's first): atan2 of (this Y - target Y, target X -
	// this X), less a quarter turn, scaled by -65536 / 2 pi, truncated to
	// a word. Quirk kept: the result's padding word receives the high word
	// of the target's X coordinate (the executable reuses that stack slot).
	DirStruct * GetTargetDirection(DirStruct * result, AbstractClass * target) const;

	// The name of a kind ("Unit", "Cell", ...), "Unknown" for one the table
	// at 0x816EE0 does not list.
	static char const * GetRTTIName(AbstractType type);

	// (?) The other way round: the kind the table at 0x816EE0 names
	// `name` (case-insensitively, the first match in table order),
	// AbstractType::None for a name it does not list ("<none>" is None
	// too). The name arrives in ECX. Named by behavior.
	static AbstractType GetRTTIType(char const * name);

	int UniqueID;                // +0x10  the constructor at 0x410170 sets it to -1
	unsigned char AbstractFlags; // +0x14  AbstractFlag bits
	// YRpp: unknown_18. A pointer (ObjectClass::Load has the swizzle
	// manager fix it up); what it points to is not known yet.
	void * Unknown18;            // +0x18
	int RefCount;                // +0x1C
	bool Dirty;                  // +0x20  for IPersistStream
};
