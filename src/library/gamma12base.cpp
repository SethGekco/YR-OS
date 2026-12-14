// Library Gamma 12 (Ares 3.0): the AI's base space and inner base
// (AIBaseNormal=, AIInnerBase=; new/aibasenormal, new/aiinnerbase) and
// the refinery's dock (the art's DockUnloadCell=, DockUnloadFacing=;
// new/dockunload); gamma12.h.

#include "library/gamma12.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma12 {

namespace {

struct BaseKeys
{
	int BaseNormal = -1;    // AIBaseNormal= (-1: gamemd's)
	int InnerBase = -1;     // AIInnerBase= (-1: CloakGenerator=)
	bool CellGiven = false; // the art's DockUnloadCell=
	short CellX = 3;
	short CellY = 1;
	int Facing = -1;        // the art's DockUnloadFacing= (facing32; -1: gamemd's east)
};
std::unordered_map<BuildingTypeClass const *, BaseKeys> Bases;

BaseKeys const * Keys_Of(BuildingTypeClass const * type)
{
	if (Bases.empty() || type == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = Bases.find(type);
	return found != Bases.end() ? &found->second : nullptr;
}

BaseKeys const * Keys_Of(TechnoClass const * techno)
{
	if (techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return nullptr;
	}
	return Keys_Of(static_cast<BuildingClass const *>(techno)->Type);
}

} // namespace

void Read_Base_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	BuildingTypeClass const * const building = static_cast<BuildingTypeClass const *>(type);
	char const * const section = type->ID;
	CCINIClass & art = CCINIClass::INI_Art;
	char const * const image = type->ImageFile;
	bool const artKeys = image[0] != '\0'
		&& (art.Exists(image, "DockUnloadCell") || art.Exists(image, "DockUnloadFacing"));
	if (!ini->Exists(section, "AIBaseNormal") && !ini->Exists(section, "AIInnerBase") && !artKeys) {
		return;
	}
	BaseKeys & keys = Bases[building];
	if (ini->Exists(section, "AIBaseNormal")) {
		keys.BaseNormal = ini->ReadBool(section, "AIBaseNormal", false) ? 1 : 0;
	}
	if (ini->Exists(section, "AIInnerBase")) {
		keys.InnerBase = ini->ReadBool(section, "AIInnerBase", false) ? 1 : 0;
	}
	if (artKeys) {
		if (art.Exists(image, "DockUnloadCell")) {
			Point2D fallback{keys.CellX, keys.CellY};
			Point2D cell{};
			art.ReadPoint2D(cell, image, "DockUnloadCell", fallback);
			keys.CellGiven = true;
			keys.CellX = static_cast<short>(cell.X);
			keys.CellY = static_cast<short>(cell.Y);
		}
		if (art.Exists(image, "DockUnloadFacing")) {
			// facing32: 0 north to 31 north west, kept in range.
			keys.Facing = art.ReadInteger(image, "DockUnloadFacing", 8) & 31;
		}
	}
}

bool AI_Base_Normal(BuildingTypeClass const * type)
{
	BaseKeys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->BaseNormal != -1) {
		return keys->BaseNormal == 1;
	}
	return type->UndeploysInto == nullptr || !type->ResourceGatherer;
}

bool AI_Inner_Base(BuildingTypeClass const * type)
{
	BaseKeys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->InnerBase != -1) {
		return keys->InnerBase == 1;
	}
	return type->CloakGenerator;
}

CellStruct Dock_Cell(BuildingClass const * building, CellStruct cell)
{
	BaseKeys const * const keys = building != nullptr ? Keys_Of(building->Type) : nullptr;
	if (keys == nullptr || !keys->CellGiven) {
		return cell;
	}
	return CellStruct{static_cast<short>(cell.X - 3 + keys->CellX), static_cast<short>(cell.Y - 1 + keys->CellY)};
}

BuildingClass * Dock_Of(TechnoClass * docker)
{
	if (!In_Series() || docker == nullptr) {
		return nullptr;
	}
	TechnoClass * const link = docker->GetNthLink(0);
	BaseKeys const * const keys = Keys_Of(link);
	return keys != nullptr && keys->CellGiven ? static_cast<BuildingClass *>(link) : nullptr;
}

unsigned Dock_Facing(TechnoClass const * dock, unsigned raw)
{
	BaseKeys const * const keys = Keys_Of(dock);
	if (keys == nullptr || keys->Facing == -1) {
		return raw;
	}
	return static_cast<unsigned>(keys->Facing) * 0x800u;
}

void Reset_Bases()
{
	Bases.clear();
}

} // namespace Gamma12
} // namespace Library
