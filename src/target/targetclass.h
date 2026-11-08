#pragma once

#include "abstract/abstractclass.h"
#include "cell/cellclass.h"
#include "runtime/structures.h"

class AbstractTypeClass;
class AircraftClass;
class AnimClass;
class BuildingClass;
class BulletClass;
class FootClass;
class HouseClass;
class InfantryClass;
class ObjectClass;
class TagClass;
class TagTypeClass;
class TeamClass;
class TeamTypeClass;
class TechnoClass;
class TechnoTypeClass;
class TerrainClass;
class TriggerClass;
class TriggerTypeClass;
class UnitClass;

// A saveable reference to a game object or a cell: 5 bytes, an id and the
// kind of thing it names. Names from YRpp's TargetClass.h; converted from
// the functions at 0x6E6AB0-0x6E7C20. Objects are resolved through the id
// registry (target/targetindex.h) and cast; a wrong kind or an unknown id
// yields null.
#pragma pack(push, 1)
class TargetClass
{
public:
	// A cell is encoded as X + 1000 * Y with kind Cell; anything else by its
	// Fetch_ID() with kind Abstract; null as {0, 0}.
	explicit TargetClass(AbstractClass * item);

	// A cell by its coordinates; a cell equal to NullCell gives the null
	// kind (the original then leaves m_ID unwritten; it is 0 here).
	explicit TargetClass(CellStruct const & cell);

	// The cell of a position in leptons (divided by 256 toward zero).
	explicit TargetClass(CoordStruct const & coords);

	// (?) The cell that encodes as the null target: a CellStruct global at
	// 0xB0E830, zero in the image; nothing converted writes it. Named by
	// behavior.
	static CellStruct NullCell;

	// The object of kind Abstract, or the cell of kind Cell; null otherwise.
	AbstractClass * As_Abstract() const;

	// The object when it is a unit, aircraft, building or infantry
	// (AbstractClass::AsTechno).
	TechnoClass * As_Techno() const;

	// The object as the named class, null when it is not one (the
	// executable's dynamic_cast).
	ObjectClass * As_Object() const;
	FootClass * As_Foot() const;
	UnitClass * As_Unit() const;
	InfantryClass * As_Infantry() const;
	AircraftClass * As_Aircraft() const;
	BuildingClass * As_Building() const;
	BulletClass * As_Bullet() const;
	AnimClass * As_Anim() const;
	HouseClass * As_House() const;
	AbstractTypeClass * As_AbstractType() const;
	TechnoTypeClass * As_TechnoType() const;
	TriggerClass * As_Trigger() const;
	TriggerTypeClass * As_TriggerType() const;
	TagClass * As_Tag() const;
	TagTypeClass * As_TagType() const;
	TeamClass * As_Team() const;
	TeamTypeClass * As_TeamType() const;
	TerrainClass * As_Terrain() const;

	// The map's cell for a Cell-kind target (X = id % 1000, Y = id / 1000),
	// null for any other kind.
	CellClass * As_Cell() const;

	int m_ID;              // +0x00
	unsigned char m_RTTI;  // +0x04
};
#pragma pack(pop)
