#pragma once

#include "abstract/abstractclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/structures.h"

class CellClass;
class HouseClass;
class ObjectTypeClass;
class TagClass;
class TechnoClass;
class TechnoTypeClass;

// The three health bands (YRpp HealthState), as GetHealthStatus numbers
// them.
enum class HealthState : int
{
	Red = 0,
	Yellow = 1,
	Green = 2,
};

// The drawing layers (YRpp Layer); ObjectClass::LastLayer holds one.
enum class Layer : int
{
	None = -1,
	Underground = 0,
	Surface = 1,
	Ground = 2,
	Air = 3,
	Top = 4,
};

// An object that can stand on the map, 0xAC bytes in the executable. Only
// what the converted functions touch is declared (MERGE: ObjectClass
// vtable and fields). The main vtable (0x7EF060, 122 slots) continues
// AbstractClass's 24; the slot offsets are given on each virtual. A slot
// whose body exists in the executable but is not converted yet is pure here
// (docs/PLAN.md, wave 4a); a vtable-only slot (no pseudocode) is written
// from its disassembly without a marker.
class ObjectClass : public AbstractClass
{
public:
	// Slots 20 and 21 (+0x50, +0x54): on the map and lower / not lower than
	// two cell levels above the ground.
	bool IsOnFloor() const override;
	bool IsInAir() const override;

	// Slot 18 (+0x48): copies Location to `result` and returns it.
	CoordStruct * GetCoords(CoordStruct * result) const override;

	// Slot 31 (+0x7C): higher than 20 leptons below the ground (not
	// submerged).
	virtual bool IsSurfaced() const;

	// Slot 32 (+0x80): whether the object is a strange one (a building that
	// is really a vehicle). ObjectClass's entry (0x4263B0) is `xor al, al`.
	virtual bool IsStrange() const { return false; }

	// Slot 33 (+0x84). ObjectClass's own answer is null (0x5F6BC0 is
	// vtable-only: xor eax, eax; ret).
	virtual TechnoTypeClass * GetTechnoType() const { return nullptr; }

	// Slot 34 (+0x88): the type this object is an instance of. ObjectClass's
	// own entry (0x4E0130) is `xor eax, eax; ret`, vtable-only; the concrete
	// classes answer their Type field.
	virtual ObjectTypeClass * GetType() const { return nullptr; }

	// Slot 36 (+0x90): the display name. ObjectClass's entry (0x4263C0)
	// answers the constant at 0x8182E0, L"No name".
	virtual WideChar const * GetUIName() const;

	// Slot 37 (+0x94). ObjectClass's entry (0x5F42B0) is `xor al, al`.
	virtual bool CanBeRepaired() const { return false; }

	// Slot 43 (+0xAC): where the object is drawn: GetCoords for an
	// ObjectClass.
	virtual CoordStruct * GetRenderCoords(CoordStruct * result) const;

	// Slot 44 (+0xB0): where weapon `weaponIndex` fires from, over `base`.
	// ObjectClass's entry (0x4263D0, vtable-only) ignores both and answers
	// GetCoords raised by 50 leptons.
	virtual CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const;

	// Slot 46 (+0xB8): the drawing order key: the render position's Y plus
	// its X.
	virtual int GetYSort() const;

	// Slot 48 (+0xC0). ObjectClass's entry (0x426410) is `mov al, 1`;
	// FootClass answers whether it is frozen still.
	virtual bool IsStandingStill() const { return true; }

	// Slot 53 (+0xD4): takes the object off the map. Pure here: ObjectClass's
	// own body (0x5F4D30, 398 bytes) and every override are not converted.
	virtual bool Limbo() = 0;

	// Slot 61 (+0xF4): clears the occupation bit of the cell under `coords`.
	// Pure here: ObjectClass's body (0x5F6120) needs MapClass::GetZPos, which
	// waits for CellClass::GetFloorHeight.
	virtual void UnmarkAllOccupationBits(CoordStruct const & coords) = 0;

	// Slot 63 (+0xFC): the object is bumped, damaged or detected. ObjectClass's
	// entry (0x5F4310) is a bare `ret`; TechnoClass uncloaks.
	virtual void Reveal() {}

	// Slot 88 (+0x160). ObjectClass's entry (0x426490) is `xor al, al`.
	virtual bool IsIronCurtained() const { return false; }

	// Slot 97 (+0x184). ObjectClass's entry (0x5F43E0) is `or eax, -1`: no
	// mission; MissionClass answers its current one.
	virtual Mission GetCurrentMission() const { return Mission::None; }

	// Slot 110 (+0x1B8): Location as a cell, each coordinate divided by 256
	// toward zero.
	virtual CellStruct * GetMapCoords(CellStruct * result) const;

	// Slot 111 (+0x1BC): the map cell under Location (MapClass::InvalidCell
	// off the map).
	virtual CellClass * GetCell() const;

	// Slot 114 (+0x1C8): Location.Z over the ground (less the bridge height
	// when on a bridge). Pure here: the body (0x5F5F40, vtable-only) calls
	// MapClass::GetZPos, which waits for CellClass::GetFloorHeight.
	virtual int GetHeight() const = 0;

	// Slot 116 (+0x1D0): Location.Z (0x5F5F30 is vtable-only: mov eax,
	// [ecx+0xA4]; ret).
	virtual int GetZ() const { return Location.Z; }

	// Slot 117 (+0x1D4). ObjectClass's entry (0x4264E0) is `xor al, al`;
	// TechnoClass answers its BeingWarpedOut flag.
	virtual bool IsBeingWarpedOut() const { return false; }

	// (?) Health over the type's Strength, as the x87 divides it. Named by
	// behavior (YRpp does not list 0x5F5C60); the other health functions
	// below inline the same quotient.
	double GetHealthPercentage() const;

	// Health = Strength * percentage truncated, at least 1; zero or less
	// (or a NaN) empties it.
	void SetHealthPercentage(double percentage);

	// The band of the health fraction against [AudioVisual] ConditionRed
	// and ConditionYellow: red at or below ConditionRed with some health
	// left, yellow above red up to ConditionYellow, green above that.
	bool IsRedHP() const;
	bool IsYellowHP() const;
	bool IsGreenHP() const;
	HealthState GetHealthStatus() const;

	// The level of the cell under the object, plus the four levels of a
	// bridge when the object stands on one.
	int GetCellLevel() const;

	// Replaces the attached tag: the old one loses an instance, `tag` (when
	// given) gains one. True when a tag was attached. ReplaceTag is the
	// executable's second entry point into the same body.
	bool AttachTrigger(TagClass * tag);
	bool ReplaceTag(TagClass * tag);

	// Whether `crusher` may run this object over: an OmniCrusher crushes any
	// techno that is not OmniCrushResistant, not a building, not an ally's
	// and not iron-curtained; otherwise the object's type must be Crushable,
	// the object a techno that is not Uncrushable, not an ally's and not
	// iron-curtained.
	bool IsCrushable(TechnoClass const * crusher) const;

	// Next object in the same cell (or transport): a singly linked list
	// threaded through the objects themselves.
	ObjectClass * NextObject = nullptr; // +0x30
	TagClass * AttachedTag = nullptr;   // +0x34
	int Health = 0;                     // +0x6C
	bool IsOnMap = false;               // +0x74  placed on the map
	bool InLimbo = false;               // +0x81  off the map (loaded, in production, dead)
	bool InOpenToppedTransport = false; // +0x82
	bool IsSelected = false;            // +0x83  by the player at this computer
	bool OnBridge = false;              // +0x8C
	bool IsAlive = false;               // +0x90
	Layer LastLayer = Layer::None;      // +0x94
	CoordStruct Location{};             // +0x9C  position in leptons
};
