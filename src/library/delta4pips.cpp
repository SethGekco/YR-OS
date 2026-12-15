// Library Delta 4 (Phobos 0.4): PipScale pip customizations
// (docs/LIBRARIES.md "Delta 4"); delta4.h. All in
// TechnoClass::DrawPipScalePips.
//
// [AudioVisual] Pips.Generic.Size= (4,0) and Pips.Generic.Buildings.Size=
// (4,2): from one pip to the next for every row but the ammo's (Pip_Size);
// Pips.Ammo.Size= (4,0) and Pips.Ammo.Buildings.Size= (4,2) for the ammo's,
// a TechnoType's AmmoPipSize= in their place.
//
// Ammo (Draw_Ammo_Pips, PipScale=Ammo): AmmoPipFrame= (13) for a round,
// EmptyAmmoPipFrame= (-1: none drawn) for a spent one, PIPS2.SHP; with
// PipWrap= above 0, AmmoPipWrapStartFrame= (14) the empty frame and the
// rows of reload after it; AmmoPipOffset= (0,0) moves the row.
//
// Spawns (Draw_Spawn_Pips, a type with Spawns): ShowSpawnsPips= (yes),
// SpawnsPipFrame= (1) a docked spawn, EmptySpawnsPipFrame= (0) one away,
// PIPS.SHP for a building, PIPS2.SHP for others; SpawnsPipSize= (the
// generic size), SpawnsPipOffset= (0,0).
//
// Storage (Draw_Tiberium_Pips, PipScale=Tiberium): Pips.Tiberiums.Frames=
// (5 for the Tiberium type of index 1, else 2), Pips.Tiberiums.EmptyFrame=
// (0), Pips.Tiberiums.DisplayOrder= (0,2,3,1; the indices not listed
// follow in order), and for a Weeder=yes type Pips.Tiberiums.WeedFrame= (1)
// and Pips.Tiberiums.WeedEmptyFrame= (0). Modelled: gamemd's own storage
// row (the gems first, the other three together) is kept while none of
// the Pips.Tiberiums keys is given; each type's pips are its own share
// rounded (half up), as many as the row holds; a weeder's the whole load's.

#include "library/delta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "drawing/shapedraw.h"
#include "graphics/pipshapes.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "spawn/spawnmanagerclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "ui/shapebuttonclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

Point2D genericSize{4, 0};
Point2D genericBuildingSize{4, 2};
Point2D ammoSize{4, 0};
Point2D ammoBuildingSize{4, 2};
bool tiberiumSet = false; // any Pips.Tiberiums key
std::vector<int> tiberiumFrames;
std::vector<int> displayOrder{0, 2, 3, 1};
int emptyFrame = 0;
int weedFrame = 1;
int weedEmptyFrame = 0;

struct PipKeys
{
	int AmmoFrame = 13;
	int EmptyAmmoFrame = -1;
	int WrapStart = 14;
	bool AmmoSizeSet = false;
	Point2D AmmoSize{4, 0};
	Point2D AmmoOffset{0, 0};
	bool ShowSpawns = true;
	int SpawnFrame = 1;
	int EmptySpawnFrame = 0;
	bool SpawnSizeSet = false;
	Point2D SpawnSize{4, 0};
	Point2D SpawnOffset{0, 0};
};

std::unordered_map<TechnoTypeClass const *, PipKeys> pipTypes;

bool Read_Point(INIClass * ini, char const * section, char const * key, Point2D & point)
{
	char value[64];
	int x = 0;
	int y = 0;
	if (ini->ReadString(section, key, "", value, sizeof(value)) > 0 && std::sscanf(value, "%d , %d", &x, &y) == 2) {
		point = Point2D{x, y};
		return true;
	}
	return false;
}

bool Read_Numbers(INIClass * ini, char const * section, char const * key, std::vector<int> & numbers)
{
	char value[256];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return false;
	}
	numbers.clear();
	for (char * part = value; part != nullptr;) {
		char * const comma = std::strchr(part, ',');
		if (comma != nullptr) {
			*comma = 0;
		}
		char * end = nullptr;
		long const number = std::strtol(part, &end, 10);
		if (end != part) {
			numbers.push_back(static_cast<int>(number));
		}
		part = comma != nullptr ? comma + 1 : nullptr;
	}
	return true;
}

PipKeys const & Keys_Of(TechnoClass const * techno)
{
	static PipKeys const none;
	auto const found = pipTypes.find(techno->GetTechnoType());
	return found != pipTypes.end() ? found->second : none;
}

void Draw_Pip(SHPStruct * shape, int frame, Point2D const & where, RectangleStruct const * bounds)
{
	if (shape == nullptr || frame < 0 || frame >= shape->Frames) {
		return;
	}
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, shape, frame, &where, bounds, 0x600, nullptr, 0, 0,
		1000, 0, nullptr, 0, 0, 0);
}

bool Weeder(TechnoClass const * techno)
{
	if (techno->WhatAmI() == AbstractType::Unit) {
		return static_cast<UnitClass const *>(techno)->Type->Weeder;
	}
	if (techno->WhatAmI() == AbstractType::Building) {
		return static_cast<BuildingClass const *>(techno)->Type->Weeder;
	}
	return false;
}

int Share_Pips(double amount, double storage, int pips)
{
	return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Divide(amount, storage), static_cast<double>(pips)), 0.5));
}

} // namespace

// Where a pip goes (a test may watch it).
void (*Pip_Drawer)(SHPStruct *, int, Point2D const &, RectangleStruct const *) = &Draw_Pip;

void Read_Pip_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Point(ini, "AudioVisual", "Pips.Generic.Size", genericSize);
	Read_Point(ini, "AudioVisual", "Pips.Generic.Buildings.Size", genericBuildingSize);
	Read_Point(ini, "AudioVisual", "Pips.Ammo.Size", ammoSize);
	Read_Point(ini, "AudioVisual", "Pips.Ammo.Buildings.Size", ammoBuildingSize);
	static char const * const keys[] = {"Pips.Tiberiums.EmptyFrame", "Pips.Tiberiums.Frames",
		"Pips.Tiberiums.DisplayOrder", "Pips.Tiberiums.WeedEmptyFrame", "Pips.Tiberiums.WeedFrame"};
	for (char const * const key : keys) {
		tiberiumSet = tiberiumSet || ini->Exists("AudioVisual", key);
	}
	emptyFrame = ini->ReadInteger("AudioVisual", "Pips.Tiberiums.EmptyFrame", emptyFrame);
	Read_Numbers(ini, "AudioVisual", "Pips.Tiberiums.Frames", tiberiumFrames);
	Read_Numbers(ini, "AudioVisual", "Pips.Tiberiums.DisplayOrder", displayOrder);
	weedEmptyFrame = ini->ReadInteger("AudioVisual", "Pips.Tiberiums.WeedEmptyFrame", weedEmptyFrame);
	weedFrame = ini->ReadInteger("AudioVisual", "Pips.Tiberiums.WeedFrame", weedFrame);
}

void Read_Pip_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"AmmoPipFrame", "EmptyAmmoPipFrame", "AmmoPipWrapStartFrame", "AmmoPipSize",
		"AmmoPipOffset", "ShowSpawnsPips", "SpawnsPipFrame", "EmptySpawnsPipFrame", "SpawnsPipSize", "SpawnsPipOffset"};
	bool any = false;
	for (char const * const name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	PipKeys & keys = pipTypes[type];
	keys.AmmoFrame = ini->ReadInteger(section, "AmmoPipFrame", keys.AmmoFrame);
	keys.EmptyAmmoFrame = ini->ReadInteger(section, "EmptyAmmoPipFrame", keys.EmptyAmmoFrame);
	keys.WrapStart = ini->ReadInteger(section, "AmmoPipWrapStartFrame", keys.WrapStart);
	keys.AmmoSizeSet = Read_Point(ini, section, "AmmoPipSize", keys.AmmoSize) || keys.AmmoSizeSet;
	Read_Point(ini, section, "AmmoPipOffset", keys.AmmoOffset);
	keys.ShowSpawns = ini->ReadBool(section, "ShowSpawnsPips", keys.ShowSpawns);
	keys.SpawnFrame = ini->ReadInteger(section, "SpawnsPipFrame", keys.SpawnFrame);
	keys.EmptySpawnFrame = ini->ReadInteger(section, "EmptySpawnsPipFrame", keys.EmptySpawnFrame);
	keys.SpawnSizeSet = Read_Point(ini, section, "SpawnsPipSize", keys.SpawnSize) || keys.SpawnSizeSet;
	Read_Point(ini, section, "SpawnsPipOffset", keys.SpawnOffset);
}

void Pip_Size(TechnoClass const * techno, int * stepX, int * stepY)
{
	if (!In_Series() || techno == nullptr) {
		return;
	}
	Point2D const & size = techno->WhatAmI() == AbstractType::Building ? genericBuildingSize : genericSize;
	*stepX = size.X;
	*stepY = size.Y;
}

bool Draw_Spawn_Pips(TechnoClass const * techno, Point2D const & start, RectangleStruct const * bounds)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	PipKeys const & keys = Keys_Of(techno);
	if (!keys.ShowSpawns) {
		return true;
	}
	bool const building = techno->WhatAmI() == AbstractType::Building;
	Point2D const size = keys.SpawnSizeSet ? keys.SpawnSize : building ? genericBuildingSize : genericSize;
	SHPStruct * const shape = building ? FileSystem::PIPS_SHP : FileSystem::PIPS2_SHP;
	int const spawns = techno->GetTechnoType()->SpawnsNumber;
	int const docked = techno->SpawnManager != nullptr ? techno->SpawnManager->CountDockedSpawns() : 0;
	for (int i = 0; i < spawns; ++i) {
		Point2D const where{start.X + keys.SpawnOffset.X + i * size.X, start.Y + keys.SpawnOffset.Y + i * size.Y};
		Pip_Drawer(shape, i < docked ? keys.SpawnFrame : keys.EmptySpawnFrame, where, bounds);
	}
	return true;
}

bool Draw_Ammo_Pips(TechnoClass const * techno, Point2D const & start, int filled, int pips, RectangleStruct const * bounds)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	PipKeys const & keys = Keys_Of(techno);
	bool const building = techno->WhatAmI() == AbstractType::Building;
	Point2D const size = keys.AmmoSizeSet ? keys.AmmoSize : building ? ammoBuildingSize : ammoSize;
	int const x = start.X + keys.AmmoOffset.X;
	int const y = start.Y - 3 + keys.AmmoOffset.Y;
	int const wrap = techno->GetTechnoType()->PipWrap;
	if (wrap == 0) {
		for (int i = 0; i < pips; ++i) {
			Pip_Drawer(FileSystem::PIPS2_SHP, i < filled ? keys.AmmoFrame : keys.EmptyAmmoFrame,
				Point2D{x + i * size.X, y + i * size.Y}, bounds);
		}
		return true;
	}
	if (wrap > 0) {
		int const rows = pips / wrap;
		for (int i = 0; i < wrap; ++i) {
			int frame = keys.WrapStart;
			for (int row = rows - 1; row >= 0; --row) {
				if (row * wrap + i < techno->Ammo) {
					frame = keys.WrapStart + 1 + row;
					break;
				}
			}
			Pip_Drawer(FileSystem::PIPS2_SHP, frame, Point2D{x + i * size.X, y + i * size.Y}, bounds);
		}
	}
	return true;
}

bool Draw_Tiberium_Pips(TechnoClass const * techno, Point2D const & start, Point2D const & step, int pips,
	RectangleStruct const * bounds)
{
	if (!In_Series() || techno == nullptr || !tiberiumSet) {
		return false;
	}
	SHPStruct * const shape = techno->WhatAmI() == AbstractType::Building ? FileSystem::PIPS_SHP : FileSystem::PIPS2_SHP;
	double const storage = static_cast<double>(techno->GetTechnoType()->Storage);
	std::vector<int> frames;
	if (storage > 0.0) {
		if (Weeder(techno)) {
			int const load = Share_Pips(techno->Tiberium.GetTotalAmount(), storage, pips);
			for (int i = 0; i < load; ++i) {
				frames.push_back(weedFrame);
			}
		} else {
			std::vector<int> order;
			for (int index : displayOrder) {
				bool seen = index < 0 || index >= 4;
				for (int listed : order) {
					seen = seen || listed == index;
				}
				if (!seen) {
					order.push_back(index);
				}
			}
			for (int index = 0; index < 4; ++index) {
				bool seen = false;
				for (int listed : order) {
					seen = seen || listed == index;
				}
				if (!seen) {
					order.push_back(index);
				}
			}
			for (int index : order) {
				int const frame = index < static_cast<int>(tiberiumFrames.size())
					? tiberiumFrames[static_cast<std::size_t>(index)] : index == 1 ? 5 : 2;
				int const count = Share_Pips(techno->Tiberium.GetAmount(index), storage, pips);
				for (int i = 0; i < count; ++i) {
					frames.push_back(frame);
				}
			}
		}
	}
	int const empty = Weeder(techno) ? weedEmptyFrame : emptyFrame;
	for (int i = 0; i < pips; ++i) {
		int const frame = i < static_cast<int>(frames.size()) ? frames[static_cast<std::size_t>(i)] : empty;
		Pip_Drawer(shape, frame, Point2D{start.X + i * step.X, start.Y + i * step.Y}, bounds);
	}
	return true;
}

void Reset_Pips()
{
	genericSize = Point2D{4, 0};
	genericBuildingSize = Point2D{4, 2};
	ammoSize = Point2D{4, 0};
	ammoBuildingSize = Point2D{4, 2};
	tiberiumSet = false;
	tiberiumFrames.clear();
	displayOrder = std::vector<int>{0, 2, 3, 1};
	emptyFrame = 0;
	weedFrame = 1;
	weedEmptyFrame = 0;
	pipTypes.clear();
}

} // namespace Delta4
} // namespace Library
