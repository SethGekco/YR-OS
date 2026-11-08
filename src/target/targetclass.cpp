#include "target/targetclass.h"

#include "abstracttype/abstracttypeclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "target/targetindex.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "terrain/terrainclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

CellStruct TargetClass::NullCell = {0, 0};

namespace {

unsigned char const KindCell = 11;      // AbstractType::Cell
unsigned char const KindAbstract = 52;  // AbstractType::Abstract

// The lookup every As_* shares: the registered object for `id`, the
// IndexClass's static null when the id is unknown or the registry empty.
// The archive check, the lazy qsort and the binary search are the
// IndexClass's, inlined in each As_* of the executable.
AbstractClass * Lookup(int id)
{
	return TargetIndex[id];
}

// A Cell-kind id back to its cell: X = id % 1000, Y = id / 1000, both
// truncated toward zero, as shorts.
CellStruct CellOf(int id)
{
	return CellStruct{static_cast<short>(id % 1000), static_cast<short>(id / 1000)};
}

} // namespace

// gamemd 0x6E6AB0 TargetClass::TargetClass(AbstractClass * item)
TargetClass::TargetClass(AbstractClass * item)
{
	if (item == nullptr) {
		m_ID = 0;
		m_RTTI = 0;
		return;
	}
	if (item->WhatAmI() == AbstractType::Cell) {
		CellStruct const & coords = static_cast<CellClass *>(item)->MapCoords;
		m_RTTI = KindCell;
		m_ID = coords.X + coords.Y * 1000;
		return;
	}
	m_RTTI = KindAbstract;
	m_ID = item->Fetch_ID();
}

// gamemd 0x6E6B20 TargetClass::TargetClass(const CellStruct&)
TargetClass::TargetClass(CellStruct const & cell)
{
	if (cell.X == NullCell.X && cell.Y == NullCell.Y) {
		m_RTTI = 0;
		m_ID = 0;  // left unwritten in the original
		return;
	}
	m_RTTI = KindCell;
	m_ID = cell.X + cell.Y * 1000;
}

// gamemd 0x6E6B70 TargetClass::TargetClass(const CoordStruct&)
TargetClass::TargetClass(CoordStruct const & coords)
{
	m_RTTI = KindCell;
	// Leptons to cells, divided by 256 toward zero (the original adds 255
	// to a negative value before the arithmetic shift).
	m_ID = coords.X / 256 + (coords.Y / 256) * 1000;
}

// gamemd 0x6E6E20 TargetClass::As_Abstract()
AbstractClass * TargetClass::As_Abstract() const
{
	if (m_RTTI != KindAbstract) {
		if (m_RTTI != KindCell) {
			return nullptr;
		}
		return MapClass::Instance.GetCellAt(CellOf(m_ID));
	}
	// dynamic_cast<AbstractClass *> of an AbstractClass * is the pointer.
	return Lookup(m_ID);
}

// gamemd 0x6E6F20 TargetClass::As_Techno()
TechnoClass * TargetClass::As_Techno() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	// The original answers null outright for an unknown id; AsTechno of the
	// registry's null gives the same.
	return AbstractClass::AsTechno(Lookup(m_ID));
}

// gamemd 0x6E6FF0 TargetClass::As_Object()
ObjectClass * TargetClass::As_Object() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<ObjectClass *>(Lookup(m_ID));
}

// gamemd 0x6E6BB0 TargetClass::As_AbstractType()
AbstractTypeClass * TargetClass::As_AbstractType() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<AbstractTypeClass *>(Lookup(m_ID));
}

// gamemd 0x6E7330 TargetClass::As_TechnoType()
TechnoTypeClass * TargetClass::As_TechnoType() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<TechnoTypeClass *>(Lookup(m_ID));
}

// gamemd 0x6E7190 TargetClass::As_Trigger()
TriggerClass * TargetClass::As_Trigger() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<TriggerClass *>(Lookup(m_ID));
}

// gamemd 0x6E7400 TargetClass::As_TriggerType()
TriggerTypeClass * TargetClass::As_TriggerType() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<TriggerTypeClass *>(Lookup(m_ID));
}

// gamemd 0x6E6C80 TargetClass::As_Tag()
TagClass * TargetClass::As_Tag() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<TagClass *>(Lookup(m_ID));
}

// gamemd 0x6E6D50 TargetClass::As_TagType()
TagTypeClass * TargetClass::As_TagType() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<TagTypeClass *>(Lookup(m_ID));
}

// gamemd 0x6E7810 TargetClass::As_Team()
TeamClass * TargetClass::As_Team() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<TeamClass *>(Lookup(m_ID));
}

// gamemd 0x6E74D0 TargetClass::As_TeamType()
TeamTypeClass * TargetClass::As_TeamType() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<TeamTypeClass *>(Lookup(m_ID));
}

// gamemd 0x6E75A0 TargetClass::As_Terrain()
TerrainClass * TargetClass::As_Terrain() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<TerrainClass *>(Lookup(m_ID));
}

// gamemd 0x6E7C20 TargetClass::As_Cell()
CellClass * TargetClass::As_Cell() const
{
	if (m_RTTI == KindCell) {
		return MapClass::Instance.GetCellAt(CellOf(m_ID));
	}
	return nullptr;
}

#include "aircraft/aircraftclass.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "bullet/bulletclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "unit/unitclass.h"

// gamemd 0x6E70C0 TargetClass::As_Foot()
FootClass * TargetClass::As_Foot() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<FootClass *>(Lookup(m_ID));
}

// gamemd 0x6E7260 TargetClass::As_House()
HouseClass * TargetClass::As_House() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<HouseClass *>(Lookup(m_ID));
}

// gamemd 0x6E7670 TargetClass::As_Bullet()
BulletClass * TargetClass::As_Bullet() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<BulletClass *>(Lookup(m_ID));
}

// gamemd 0x6E7740 TargetClass::As_Anim()
AnimClass * TargetClass::As_Anim() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<AnimClass *>(Lookup(m_ID));
}

// gamemd 0x6E78E0 TargetClass::As_Infantry()
InfantryClass * TargetClass::As_Infantry() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<InfantryClass *>(Lookup(m_ID));
}

// gamemd 0x6E79B0 TargetClass::As_Unit()
UnitClass * TargetClass::As_Unit() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<UnitClass *>(Lookup(m_ID));
}

// gamemd 0x6E7A80 TargetClass::As_Building()
BuildingClass * TargetClass::As_Building() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<BuildingClass *>(Lookup(m_ID));
}

// gamemd 0x6E7B50 TargetClass::As_Aircraft()
AircraftClass * TargetClass::As_Aircraft() const
{
	if (m_RTTI != KindAbstract) {
		return nullptr;
	}
	return dynamic_cast<AircraftClass *>(Lookup(m_ID));
}
