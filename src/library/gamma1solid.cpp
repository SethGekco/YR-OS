#include "library/gamma1.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <string>
#include <unordered_map>
#include <unordered_set>

// Not game functions: library Gamma 1's solid buildings ([Projectile]
// SubjectToBuildings=, [BuildingArt] SolidHeight=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

std::unordered_set<std::string> Stopped_By_Buildings;  // projectile IDs, upper case
std::unordered_map<std::string, int> Solid_Heights;     // building type IDs, upper case: cells, negative the full Height

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

} // namespace

void Read_Solid_Bullet(BulletTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	char value[0x10];
	if (ini->ReadString(type->ID, "SubjectToBuildings", "", value, sizeof value) > 0) {
		if (ini->ReadBool(type->ID, "SubjectToBuildings", false)) {
			Stopped_By_Buildings.insert(Upper(type->ID));
		} else {
			Stopped_By_Buildings.erase(Upper(type->ID));
		}
	}
}

void Read_Solid_Height(TechnoTypeClass const * type)
{
	if (type == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	// In the art, the type's image section (as Height= and Foundation=).
	char const * const image = type->ImageFile[0] != '\0' ? type->ImageFile : type->ID;
	CCINIClass & art = CCINIClass::INI_Art;
	char value[0x10];
	if (art.ReadString(image, "SolidHeight", "", value, sizeof value) > 0) {
		int const height = art.ReadInteger(image, "SolidHeight", 0);
		if (height != 0) {
			Solid_Heights[Upper(type->ID)] = height;
		} else {
			Solid_Heights.erase(Upper(type->ID));
		}
	}
}

bool Hits_Solid_Building(BulletClass const * bullet, CellClass const * cell)
{
	if (Stopped_By_Buildings.empty() || Solid_Heights.empty() || !In_Series() || bullet == nullptr
		|| bullet->Type == nullptr || cell == nullptr) {
		return false;
	}
	if (Stopped_By_Buildings.find(Upper(bullet->Type->ID)) == Stopped_By_Buildings.end()) {
		return false;
	}
	ObjectClass * const object = cell->GetBuilding();
	if (object == nullptr || object == bullet->Owner) {
		return false; // nothing there, or the building that fired it
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(object);
	auto const found = Solid_Heights.find(Upper(building->Type->ID));
	if (found == Solid_Heights.end()) {
		return false;
	}
	// Cells of 256 leptons; negative, the building's whole Height.
	int const solid = (found->second < 0 ? building->Type->Height : found->second) * 256;
	return bullet->GetHeight() < solid;
}

void Reset_Solid()
{
	Stopped_By_Buildings.clear();
	Solid_Heights.clear();
}

} // namespace Gamma1
} // namespace Library
