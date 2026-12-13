#include "library/gamma1.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "object/objectclass.h"
#include "platform/stricmp.h"
#include "runtime/fpu.h"
#include "runtime/vectorclass.h"

#include <cstdio>
#include <memory>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 1's custom building foundations
// ([Art] Foundation=Custom with Foundation.X=, Foundation.Y=, Foundation.#=,
// FoundationOutline.Length=, FoundationOutline.#=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

CellStruct const End{0x7FFF, 0x7FFF};

struct Custom
{
	int Width = 0;
	int Height = 0;
	int Count = 0;                  // cells of the footprint
	std::vector<CellStruct> Cells;   // the footprint, ended and padded with End
	std::vector<CellStruct> Outline; // the cells around it, likewise
	DynamicVectorClass<Point2D> Pixels; // on the radar, laid out for Scale
	float Scale = -1.0f;
};
std::unordered_map<BuildingTypeClass const *, std::unique_ptr<Custom>> Customs;

Custom const * Custom_Of(BuildingTypeClass const * type)
{
	if (Customs.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = Customs.find(type);
	return found != Customs.end() ? found->second.get() : nullptr;
}

bool Says_Custom(CCINIClass & art, char const * section)
{
	char value[0x20];
	return section != nullptr && section[0] != '\0'
		&& art.ReadString(section, "Foundation", "", value, sizeof value) > 0
		&& Platform_Stricmp(value, "Custom") == 0;
}

bool Read_Cell(CCINIClass & art, char const * section, char const * key, CellStruct & cell)
{
	char value[0x40];
	if (art.ReadString(section, key, "", value, sizeof value) <= 0) {
		return false;
	}
	int x = 0;
	int y = 0;
	if (std::sscanf(value, "%d,%d", &x, &y) != 2) {
		return false;
	}
	cell = CellStruct{static_cast<short>(x), static_cast<short>(y)};
	return true;
}

// A side of `cells` cells in radar pixels, as RadarClass lays out the
// foundation shapes (at least 1 for one cell, 2 for more).
int Radar_Side(int cells, float scale)
{
	double side;
	double floor;
	if (cells == 1) {
		side = static_cast<double>(scale) + 0.5;
		floor = 1.0;
	} else {
		side = static_cast<double>(cells) * static_cast<double>(scale) + 0.5;
		floor = 2.0;
	}
	if (side < floor) {
		side = floor;
	}
	return FPU::Ftol(side);
}

} // namespace

void Read_Custom_Foundation(BuildingTypeClass * type)
{
	if (type == nullptr) {
		return;
	}
	auto const old = Customs.find(type);
	if (old != Customs.end()) {
		Customs.erase(old); // the table's lists are in place again (LoadFromINI)
	}
	if (!In_Series()) {
		return;
	}
	CCINIClass & art = CCINIClass::INI_Art;
	char const * const image = type->ImageFile;
	char const * const section = type->ID;
	// As the shape is read: the image's section, then the type's own when
	// it names a shape other than the first.
	char const * from = nullptr;
	if (Says_Custom(art, section)) {
		from = section;
	} else if (Says_Custom(art, image) && art.ReadFoundation(section, "Foundation", 0) == 0) {
		from = image;
	}
	if (from == nullptr) {
		return;
	}
	auto custom = std::make_unique<Custom>();
	custom->Width = art.ReadInteger(from, "Foundation.X", 0);
	custom->Height = art.ReadInteger(from, "Foundation.Y", 0);
	if (custom->Width <= 0 || custom->Height <= 0) {
		return;
	}
	char key[0x30];
	for (int i = 0; i < Max_Custom_Cells; ++i) {
		std::snprintf(key, sizeof key, "Foundation.%d", i);
		CellStruct cell;
		if (!Read_Cell(art, from, key, cell)) {
			break;
		}
		custom->Cells.push_back(cell);
	}
	custom->Count = static_cast<int>(custom->Cells.size());
	int const outline = art.ReadInteger(from, "FoundationOutline.Length", -1);
	for (int i = 0; outline < 0 || i < outline; ++i) {
		std::snprintf(key, sizeof key, "FoundationOutline.%d", i);
		CellStruct cell;
		if (!Read_Cell(art, from, key, cell)) {
			if (outline < 0) {
				break;
			}
			cell = End; // a gap in a counted list ends it there
		}
		custom->Outline.push_back(cell);
	}
	// Ended, and padded: the placement preview copies 120 cells of the
	// footprint whatever its length, and war factories read the eleventh
	// cell of the outline unchecked.
	custom->Cells.resize(custom->Cells.size() + 1 < 120 ? 120 : custom->Cells.size() + 1, End);
	custom->Outline.resize(custom->Outline.size() + 1 < 30 ? 30 : custom->Outline.size() + 1, End);
	type->FoundationData = custom->Cells.data();
	type->FoundationOutside = custom->Outline.data();
	Customs[type] = std::move(custom);
}


int Custom_Width(BuildingTypeClass const * type)
{
	Custom const * const custom = Custom_Of(type);
	return custom != nullptr ? custom->Width : 0;
}

int Custom_Height(BuildingTypeClass const * type)
{
	Custom const * const custom = Custom_Of(type);
	return custom != nullptr ? custom->Height : 0;
}

DynamicVectorClass<Point2D> * Custom_Radar_Pixels(BuildingTypeClass const * type, float scale)
{
	if (Customs.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = Customs.find(type);
	if (found == Customs.end()) {
		return nullptr;
	}
	Custom & custom = *found->second;
	if (custom.Scale != scale) {
		// As RadarClass lays out the shapes: a diamond of the sides.
		custom.Pixels.Clear();
		int const wide = Radar_Side(custom.Width, scale);
		int const high = Radar_Side(custom.Height, scale);
		int const rows = wide - 1 + high;
		for (int y = 0; y < rows; ++y) {
			int const first = y < high ? -y : y - high * 2 + 2;
			int const last = y < wide ? y : wide * 2 - y - 2;
			for (int x = first; x <= last; ++x) {
				custom.Pixels.AddItem(Point2D{x, y});
			}
		}
		custom.Scale = scale;
	}
	return &custom.Pixels;
}

CellStruct const * Foundation_Rest(ObjectClass const * object)
{
	if (Customs.empty() || object == nullptr || object->WhatAmI() != AbstractType::Building) {
		return nullptr;
	}
	Custom const * const custom = Custom_Of(static_cast<BuildingClass const *>(object)->Type);
	if (custom == nullptr || custom->Count <= Map_Foundation_Cells) {
		return nullptr;
	}
	return custom->Cells.data() + Map_Foundation_Cells;
}

void Reset_Custom_Foundations()
{
	for (auto const & entry : Customs) {
		BuildingTypeClass * const type = const_cast<BuildingTypeClass *>(entry.first);
		int const shape = static_cast<int>(type->Shape);
		bool const listed = shape >= 0 && shape < 22;
		type->FoundationData = listed ? BuildingTypeClass::FoundationCells[shape] : nullptr;
		type->FoundationOutside = listed ? BuildingTypeClass::FoundationOutsideCells[shape] : nullptr;
	}
	Customs.clear();
}

} // namespace Gamma1
} // namespace Library
