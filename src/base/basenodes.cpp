// BaseClass: which nodes of an AI base stand, the next to build, and the
// plan written back to an INI (wave 17b, lower range).

#include "base/baseclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "session/sessionclass.h"

#include <cstdio>

// gamemd 0x42E6D0 BaseNodeClass::ShiftBy(CellStruct) (?)
void BaseNodeClass::ShiftBy(CellStruct delta)
{
	MapCoords.X = static_cast<short>(MapCoords.X + delta.X); // +0x04
	MapCoords.Y = static_cast<short>(MapCoords.Y + delta.Y);
}

// gamemd 0x42E800 BaseClass::IsNodePlaced(int) const (?)
bool BaseClass::IsNodePlaced(int index) const
{
	return BaseNodes.Items[index].Placed; // +0x08, +0x08
}

// gamemd 0x42E820 BaseClass::GetBuilding(int) const (?)
BuildingClass * BaseClass::GetBuilding(int index) const
{
	BaseNodeClass const & node = BaseNodes.Items[index]; // +0x08
	CellStruct const cell = node.MapCoords;
	if ((cell.X == 0 && cell.Y == 0) || node.BuildingTypeIndex < 0) {
		return nullptr;
	}
	BuildingTypeClass * const type = BuildingTypeClass::ArrayItems[node.BuildingTypeIndex]; // 0xA83C6C
	auto * const building = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(cell)->GetBuilding()); // 0x5657A0; 0x47C520
	if (building == nullptr) {
		return nullptr;
	}
	CellStruct buffer;
	CellStruct const & at = *building->GetMapCoords(&buffer); // slot 110
	if (at.X != node.MapCoords.X || at.Y != node.MapCoords.Y || building->Owner != Owner) { // +0x21C; +0x74
		return nullptr;
	}
	if (building->Type == type) { // +0x520
		return building;
	}
	if (type->PowersUpBuilding[0] == '\0') { // +0xE88: not an upgrade
		return nullptr;
	}
	// The upgrades it carries of that type, less the nodes before this one
	// that plan the same upgrade at the building's cell (from its
	// Location, rounded toward zero).
	int count = 0;
	for (BuildingTypeClass const * upgrade : building->Upgrades) { // +0x5EC
		if (upgrade == type) {
			++count;
		}
	}
	short const x = static_cast<short>(building->Location.X / 256); // +0x9C
	short const y = static_cast<short>(building->Location.Y / 256);
	for (int i = 0; i < index; ++i) {
		BaseNodeClass const & before = BaseNodes.Items[i];
		if (before.BuildingTypeIndex >= 0 && BuildingTypeClass::ArrayItems[before.BuildingTypeIndex] == type
			&& before.MapCoords.X == x && before.MapCoords.Y == y) {
			--count;
		}
	}
	return count > 0 ? building : nullptr;
}

// gamemd 0x42E780 BaseClass::IsBuilt(int) const (?)
bool BaseClass::IsBuilt(int index) const
{
	if (GetBuilding(index) != nullptr) { // 0x42E820
		return true;
	}
	BaseNodeClass const & node = BaseNodes.Items[index];
	if (node.BuildingTypeIndex < 0) {
		return false;
	}
	BuildingTypeClass const * const type = BuildingTypeClass::ArrayItems[node.BuildingTypeIndex];
	if (!type->Wall) { // +0x1571
		return false;
	}
	CellClass * const cell = MapClass::Instance.GetCellAt(node.MapCoords);
	if (cell->OverlayTypeIndex == type->ToOverlay->ArrayIndex) { // +0x44; +0xE54, +0x294
		return true;
	}
	return cell->GetBuilding() != nullptr;
}

// gamemd 0x42EB50 BaseClass::NextBuildableIndex(int) (?)
int BaseClass::NextBuildableIndex(int type)
{
	for (int i = 0; i < BaseNodes.Count; ++i) { // +0x14
		BaseNodeClass & node = BaseNodes.Items[i];
		if (type == -1) {
			if (IsBuilt(i)) {
				continue;
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta6 AI.BasePlan.Rebuild= (Phobos 0.6): a node
				// placed before is not built again.
				if (!Library::Delta6::Node_Rebuilds(node)) {
					continue;
				}
			}
			if (SessionClass::Instance.GameMode == 0 || !node.Placed) { // 0xA8B238; +0x08
				return i;
			}
			if (Owner->IsBaseNodeReady(node)) { // +0x74; 0x50CAD0
				node.MapCoords = CellStruct{InitialValues::g_89c310, InitialValues::g_89c312}; // 0x89C310
				return i;
			}
		} else if (node.BuildingTypeIndex == type && !IsBuilt(i)) {
			if constexpr (Library::Points) {
				// LIBRARY Delta6 AI.BasePlan.Rebuild= (the same, by type).
				if (!Library::Delta6::Node_Rebuilds(node)) {
					continue;
				}
			}
			return i;
		}
	}
	return -1;
}

// gamemd 0x42EB20 BaseClass::NextBuildable(int) (?)
BaseNodeClass * BaseClass::NextBuildable(int type)
{
	int const index = NextBuildableIndex(type); // 0x42EB50
	if (index != -1) {
		return &BaseNodes.Items[index];
	}
	return nullptr;
}

// gamemd 0x42ED60 BaseClass::Write_INI(CCINIClass &, char const *) (?)
void BaseClass::Write_INI(CCINIClass & ini, char const * section)
{
	ini.WriteInteger(section, "PercentBuilt", PercentBuilt, 0); // 0x5275C0; +0x1C
	ini.WriteInteger(section, "NodeCount", BaseNodes.Count, 0);
	for (int i = 0; i < BaseNodes.Count; ++i) {
		char key[12];
		char value[128];
		std::sprintf(key, "%03d", i); // 0x7C8EF4
		BaseNodeClass const & node = BaseNodes.Items[i];
		if (node.BuildingTypeIndex < 0) {
			std::sprintf(value, "%d,%d,%d", node.BuildingTypeIndex, node.MapCoords.X, node.MapCoords.Y);
		} else {
			// sprintf unbounded, as the executable's (an ID is at most 24
			// bytes, so the line fits the 128).
			std::sprintf(value, "%s,%d,%d", BuildingTypeClass::ArrayItems[node.BuildingTypeIndex]->ID,
				node.MapCoords.X, node.MapCoords.Y); // +0x24
		}
		ini.WriteString(section, key, value); // 0x528660
	}
}

// gamemd 0x42E990 BaseClass::IsNode(BuildingClass *) const (?)
bool BaseClass::IsNode(BuildingClass * building) const
{
	if (building->Owner == Owner) { // +0x21C, +0x74
		for (int i = 0; i < BaseNodes.Count; ++i) { // +0x14
			BaseNodeClass const * const node = &BaseNodes.Items[i];
			if (building->Type->ArrayIndex == node->BuildingTypeIndex) { // +0x520, +0xDF8
				CellStruct where;
				CellStruct const * const at = building->GetMapCoords(&where); // slot 110
				if (at->X == node->MapCoords.X && at->Y == node->MapCoords.Y) {
					// The node's address tested against null (never null
					// with a list to search).
					return node != nullptr;
				}
			}
		}
	}
	return false;
}

// gamemd 0x42EA30 BaseClass::GetNode(BuildingClass *) (?)
BaseNodeClass * BaseClass::GetNode(BuildingClass * building)
{
	if (building->Owner == Owner) { // +0x21C, +0x74
		for (int i = 0; i < BaseNodes.Count; ++i) {
			BaseNodeClass * const node = &BaseNodes.Items[i];
			if (building->Type->ArrayIndex == node->BuildingTypeIndex) { // +0x520, +0xDF8
				CellStruct where;
				CellStruct const * const at = building->GetMapCoords(&where); // slot 110
				if (at->X == node->MapCoords.X && at->Y == node->MapCoords.Y) {
					return node;
				}
			}
		}
	}
	return nullptr;
}

// gamemd 0x42EAD0 BaseClass::GetNode(CellStruct const &) (?)
BaseNodeClass * BaseClass::GetNode(CellStruct const & cell)
{
	for (int i = 0; i < BaseNodes.Count; ++i) {
		BaseNodeClass * const node = &BaseNodes.Items[i];
		if (cell.X == node->MapCoords.X && cell.Y == node->MapCoords.Y) { // +0x04
			return node;
		}
	}
	return nullptr;
}

// gamemd 0x42F340 BaseClass::FirstUnplacedNode(BuildingTypeClass const *) (?)
BaseNodeClass * BaseClass::FirstUnplacedNode(BuildingTypeClass const * type)
{
	for (int i = 0; i < BaseNodes.Count; ++i) {
		BaseNodeClass * const node = &BaseNodes.Items[i];
		if (node->BuildingTypeIndex == type->ArrayIndex && !node->Placed) { // +0xDF8; +0x08
			return node;
		}
	}
	return nullptr;
}
