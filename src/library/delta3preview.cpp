// Library Delta 3 (Phobos 0.3), batch d-8b: the building placement
// preview ([AudioVisual] PlacementPreview=, PlacementPreview.Translucency=,
// PlacementGrid.Translucency=; [BuildingType] PlacementPreview=,
// PlacementPreview.Shape=, .ShapeFrame=, .Offset=, .Remap=, .Palette=,
// .Translucency=; RA2MD.INI [Phobos] ShowPlacementPreview=) and the PCX
// loading screens of a campaign (missionmd.ini LS800BkgdName=) and of an
// observer (LS800OBS.PCX, LS640OBS.PCX); delta3.h. Delta 4 (Phobos 0.4),
// by Delta_Series(): [AudioVisual] PlacementGrid.TranslucencyWithPreview=
// (PlacementGrid.Translucency='s when not given) while the building being
// placed shows its preview.

#include "library/delta3.h"
#include "library/delta1.h"
#include "library/gamma1.h"
#include "library/library.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "drawing/shapedraw.h"
#include "file/ccfileclass.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "theater/theater.h"

#include <cstdio>
#include <string>
#include <unordered_map>

namespace Library {
namespace Delta3 {

namespace {

struct PreviewKeys
{
	bool Shown = true;       // PlacementPreview=
	std::string Shape;       // .Shape= (~~~: the theater)
	int Frame = -1;          // .ShapeFrame= (-1: the default)
	int Offset[3] = {0, -15, 1}; // .Offset= X,Y,Z
	bool Remap = true;       // .Remap=
	std::string Palette;     // .Palette= (~~~: the theater)
	int Translucency = -1;   // .Translucency= (-1: [AudioVisual]'s)
};

std::unordered_map<BuildingTypeClass const *, PreviewKeys> Previews;
bool PreviewOn = false;       // [AudioVisual] PlacementPreview=
int PreviewTranslucency = 75; // [AudioVisual] PlacementPreview.Translucency=
int GridTranslucency = 0;     // [AudioVisual] PlacementGrid.Translucency=
int GridWithPreview = -1;     // [AudioVisual] PlacementGrid.TranslucencyWithPreview= (Delta 4; -1 not given)
bool PreviewWanted = true;    // RA2MD.INI [Phobos] ShowPlacementPreview=

// Shapes read for .Shape=, by file name in upper case; kept.
std::unordered_map<std::string, SHPStruct *> Shapes;

std::string Upper(std::string text)
{
	for (char & c : text) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return text;
}

std::string Read_File(INIClass * ini, char const * section, char const * key)
{
	char value[0x80];
	ini->ReadString(section, key, "", value, sizeof(value));
	std::string file = value;
	while (!file.empty() && (file.back() == ' ' || file.back() == '\t')) {
		file.pop_back();
	}
	return Platform_Stricmp(file.c_str(), "<none>") == 0 ? std::string() : file;
}

// ~~~ in a file name: the scenario's theater's three letters (empty for
// a name that needs them without a theater).
std::string Theater_File(std::string file)
{
	std::size_t const marks = file.find("~~~");
	if (marks == std::string::npos) {
		return file;
	}
	int const theater = ScenarioClass::Instance != nullptr ? ScenarioClass::Instance->Theater : -1;
	if (theater < 0 || theater >= 6) {
		return std::string();
	}
	file.replace(marks, 3, Theater::Array[theater].Extension);
	return file;
}

SHPStruct * Shape_File(std::string const & name)
{
	if (name.empty()) {
		return nullptr;
	}
	std::string const key = Upper(name);
	auto const found = Shapes.find(key);
	if (found != Shapes.end()) {
		return found->second;
	}
	bool allocated = false;
	SHPStruct * const shape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(key.c_str(), allocated));
	Shapes[key] = shape;
	return shape;
}

// The blitter's translucency bits of a level (25, 50 or 75; else none).
unsigned Translucency_Bits(int level)
{
	return level == 25 ? 2u : level == 50 ? 4u : level == 75 ? 6u : 0u;
}

} // namespace

void Read_Preview_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		PreviewOn = false;
		PreviewTranslucency = 75;
		GridTranslucency = 0;
		GridWithPreview = -1;
		PreviewWanted = CCINIClass::INI_RA2MD.ReadBool("Phobos", "ShowPlacementPreview", true);
	}
	PreviewOn = ini->ReadBool("AudioVisual", "PlacementPreview", PreviewOn);
	PreviewTranslucency = ini->ReadInteger("AudioVisual", "PlacementPreview.Translucency", PreviewTranslucency);
	GridTranslucency = ini->ReadInteger("AudioVisual", "PlacementGrid.Translucency", GridTranslucency);
	if (Delta_Series() >= 4) {
		GridWithPreview = ini->ReadInteger("AudioVisual", "PlacementGrid.TranslucencyWithPreview", GridWithPreview);
	}
}

void Read_Preview_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"PlacementPreview", "PlacementPreview.Shape", "PlacementPreview.ShapeFrame",
		"PlacementPreview.Offset", "PlacementPreview.Remap", "PlacementPreview.Palette",
		"PlacementPreview.Translucency"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return; // a later read without the keys keeps them
	}
	PreviewKeys & keys = Previews[static_cast<BuildingTypeClass const *>(type)];
	keys.Shown = ini->ReadBool(section, names[0], keys.Shown);
	if (ini->Exists(section, names[1])) {
		keys.Shape = Read_File(ini, section, names[1]);
	}
	keys.Frame = ini->ReadInteger(section, names[2], keys.Frame);
	char value[0x40];
	if (ini->ReadString(section, names[3], "", value, sizeof(value)) > 0) {
		int offset[3] = {0, 0, 0};
		if (std::sscanf(value, "%d,%d,%d", &offset[0], &offset[1], &offset[2]) >= 1) {
			keys.Offset[0] = offset[0];
			keys.Offset[1] = offset[1];
			keys.Offset[2] = offset[2];
		}
	}
	keys.Remap = ini->ReadBool(section, names[4], keys.Remap);
	if (ini->Exists(section, names[5])) {
		keys.Palette = Read_File(ini, section, names[5]);
	}
	keys.Translucency = ini->ReadInteger(section, names[6], keys.Translucency);
}

unsigned Grid_Translucency()
{
	if (!In_Series()) {
		return 0u;
	}
	// Delta 4: its own level while the preview shows (PlacementPreview= on,
	// wanted, and not off for the building being placed).
	if (Delta_Series() >= 4 && GridWithPreview >= 0 && PreviewOn && PreviewWanted) {
		ObjectClass const * const object = DisplayClass::Instance.CurrentBuilding;
		if (object != nullptr && object->WhatAmI() == AbstractType::Building) {
			auto const found = Previews.find(static_cast<BuildingClass const *>(object)->Type);
			if (found == Previews.end() || found->second.Shown) {
				return Translucency_Bits(GridWithPreview);
			}
		}
	}
	return Translucency_Bits(GridTranslucency);
}

bool Preview_Of(TacticalClass const * tactical, PreviewDraw * draw)
{
	if (!In_Series() || !PreviewOn || !PreviewWanted || tactical == nullptr || draw == nullptr) {
		return false;
	}
	DisplayClass const & display = DisplayClass::Instance;
	ObjectClass * const object = display.CurrentBuilding;
	if (object == nullptr || object->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(object);
	BuildingTypeClass * const type = building->Type;
	if (type == nullptr) {
		return false;
	}
	PreviewKeys const defaults;
	auto const found = Previews.find(type);
	PreviewKeys const & keys = found != Previews.end() ? found->second : defaults;
	if (!keys.Shown) {
		return false;
	}
	// The shape: .Shape=, else the art's Buildup (read now when it is
	// read on demand), else the building's own; the frame: .ShapeFrame=,
	// else the build-up's last frame before its shadows, else the first.
	SHPStruct * const buildup = type->Buildup != nullptr ? type->Buildup : type->LoadBuildup();
	int const last = buildup != nullptr && buildup->Frames >= 2 ? buildup->Frames / 2 - 1 : 0;
	SHPStruct * shape = nullptr;
	int frame = keys.Frame;
	if (!keys.Shape.empty()) {
		shape = Shape_File(Theater_File(keys.Shape));
		frame = frame < 0 ? last : frame;
	} else if (buildup != nullptr) {
		shape = buildup;
		frame = frame < 0 ? last : frame;
	} else {
		shape = type->GetImage();
		frame = frame < 0 ? 0 : frame;
	}
	if (shape == nullptr) {
		return false;
	}
	if (frame >= shape->Frames) {
		frame = 0;
	}
	// The house's colours with .Remap=yes; else .Palette=, else the
	// units' palette without them (modelled).
	ConvertClass * convert = nullptr;
	if (keys.Remap) {
		convert = building->GetRemapColour();
	} else {
		std::string const palette = Theater_File(keys.Palette);
		convert = palette.empty() ? nullptr : Gamma1::File_Palette(palette.c_str());
		if (convert == nullptr) {
			convert = FileSystem::UNITx_PAL;
		}
	}
	if (convert == nullptr) {
		return false;
	}
	// Where a building placed there stands (the foundation's first cell's
	// corner at the ground's height, as Armageddon mode puts the building
	// drawn there), moved by .Offset= X and Y in pixels; Z is the depth
	// adjust (modelled).
	CellStruct const first{
		static_cast<short>(display.CurrentFoundation_CenterCell.X + display.CurrentFoundation_TopLeftOffset.X),
		static_cast<short>(display.CurrentFoundation_CenterCell.Y + display.CurrentFoundation_TopLeftOffset.Y)};
	CoordStruct coords{first.X * 256, first.Y * 256, 0};
	coords.Z = MapClass::Instance.GetZPos(coords);
	Point2D screen;
	tactical->CoordsToScreen(&screen, &coords);
	int const level = keys.Translucency >= 0 ? keys.Translucency : PreviewTranslucency;
	draw->Shape = shape;
	draw->Frame = frame;
	draw->Convert = convert;
	draw->Flags = 0x600u | Translucency_Bits(level);
	draw->Where = Point2D{screen.X - tactical->TacticalPos.X + keys.Offset[0],
		screen.Y - tactical->TacticalPos.Y + keys.Offset[1]};
	draw->ZAdjust = keys.Offset[2];
	return true;
}

void Draw_Placement_Preview(TacticalClass const * tactical)
{
	PreviewDraw draw{};
	if (!Preview_Of(tactical, &draw) || DSurface::Temp == nullptr) {
		return;
	}
	CC_Draw_Shape(DSurface::Temp, draw.Convert, draw.Shape, draw.Frame, &draw.Where, &DSurface::ViewBounds, draw.Flags,
		nullptr, draw.ZAdjust, 0, 1000, 0, nullptr, 0, 0, 0);
}

bool Campaign_PCX(char const * name)
{
	return In_Series() && Delta1::Is_PCX(name);
}

void Draw_Campaign_Screen(Surface * surface, RectangleStruct const & area, char const * name)
{
	if (Campaign_PCX(name)) {
		Delta1::Draw_Load_Screen(surface, area, name);
	}
}

bool Observer_Screen(char const * size, char * name, unsigned length)
{
	if (!In_Series() || size == nullptr || name == nullptr || length == 0) {
		return false;
	}
	char pcx[0x20];
	std::snprintf(pcx, sizeof(pcx), "ls%sobs.pcx", size);
	CCFileClass file(pcx);
	if (!file.Exists(false)) {
		return false;
	}
	std::snprintf(name, length, "%s", pcx);
	return true;
}

void Reset_Preview()
{
	Previews.clear();
	PreviewOn = false;
	PreviewTranslucency = 75;
	GridTranslucency = 0;
	PreviewWanted = true;
}

} // namespace Delta3
} // namespace Library
