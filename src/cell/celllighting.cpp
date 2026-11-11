// CellClass: the light a cell is drawn under, and the LightConvertClass
// that goes with it. The __fastcall arguments of the callees (0x544E70,
// 0x555AC0, 0x5558E0), which the pseudocode drops, are from the
// disassembly.
#include "cell/cellclass.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "lighting/lightconvertclass.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

// ScenarioClass's lighting (YRpp: LightingStruct NormalLighting +0x3534,
// IonLighting +0x354C, NukeLighting +0x3564, DominatorLighting +0x3580;
// each a tint of three ints, then Ground, then Level):
// scenario/scenarioclass.h (the upper range's) does not declare all of
// them yet. NEEDS ScenarioClass::NormalLighting (+0x3534) and the three
// effect ones. MERGE: the code below takes effect once they exist; until
// then a call that needs them stops the program with a message, as a
// pending seam does.
template<class Scenario>
constexpr bool Has_Lighting = requires(Scenario const * scenario) {
	scenario->NormalLighting.Tint;
	scenario->NormalLighting.Ground;
	scenario->NormalLighting.Level;
	scenario->IonLighting.Ground;
	scenario->IonLighting.Level;
	scenario->NukeLighting.Ground;
	scenario->NukeLighting.Level;
	scenario->DominatorLighting.Ground;
	scenario->DominatorLighting.Level;
};

template<class Lighting>
void Read_Tint(Lighting const & lighting, int tint[3])
{
	if constexpr (requires { lighting.Tint.Red; lighting.Tint.Green; lighting.Tint.Blue; }) {
		tint[0] = lighting.Tint.Red;
		tint[1] = lighting.Tint.Green;
		tint[2] = lighting.Tint.Blue;
	} else {
		static_assert(requires { lighting.Tint[2]; },
			"ScenarioClass's lighting has a spelling celllighting.cpp does not know");
		tint[0] = lighting.Tint[0];
		tint[1] = lighting.Tint[1];
		tint[2] = lighting.Tint[2];
	}
}

// What ProcessColourComponents reads of the scenario.
struct SceneLight
{
	int Tint[3];     // NormalLighting.Tint            +0x3534
	int Ground;      // NormalLighting.Ground          +0x3540
	int Level;       // NormalLighting.Level           +0x3544
	int IonGround;   // IonLighting.Ground             +0x3558
	int IonLevel;    // IonLighting.Level              +0x355C
	int NukeGround;  // NukeLighting.Ground            +0x3570
	int NukeLevel;   // NukeLighting.Level             +0x3574
	int DomGround;   // DominatorLighting.Ground       +0x358C
	int DomLevel;    // DominatorLighting.Level        +0x3590
};

template<class Scenario>
SceneLight Read_Scene_Light(Scenario const * scenario)
{
	SceneLight light{};
	if constexpr (Has_Lighting<Scenario>) {
		Read_Tint(scenario->NormalLighting, light.Tint);
		light.Ground = scenario->NormalLighting.Ground;
		light.Level = scenario->NormalLighting.Level;
		light.IonGround = scenario->IonLighting.Ground;
		light.IonLevel = scenario->IonLighting.Level;
		light.NukeGround = scenario->NukeLighting.Ground;
		light.NukeLevel = scenario->NukeLighting.Level;
		light.DomGround = scenario->DominatorLighting.Ground;
		light.DomLevel = scenario->DominatorLighting.Level;
	} else {
		(void)scenario;
		std::fprintf(stderr,
			"CellClass::ProcessColourComponents needs ScenarioClass::NormalLighting, IonLighting, NukeLighting"
			" and DominatorLighting, which scenario/scenarioclass.h does not declare yet\n");
		std::abort();
	}
	return light;
}

// A cell at (0, 0) or (-1, -1): the map's stand-in cells, lit plainly.
bool Is_Stand_In(CellClass const & cell)
{
	return (cell.MapCoords.X == 0 && cell.MapCoords.Y == 0) || (cell.MapCoords.X == -1 && cell.MapCoords.Y == -1);
}

} // namespace

bool const CellClass::HasScenarioLighting = Has_Lighting<ScenarioClass>;

// gamemd 0x484180 CellClass::ProcessColourComponents(int *, int *, int *, int *, int *, int *, int *, int *)
void CellClass::ProcessColourComponents(int * scale, int * lights, int * ambient, int * normal, int * terrain,
	int * red, int * green, int * blue)
{
	if (Is_Stand_In(*this)) {
		*scale = 0x10000;
		*lights = 0;
		*ambient = 1000;
		*normal = 1000;
		*terrain = 1000;
		*red = 1000;
		*green = 1000;
		*blue = 1000;
		return;
	}
	ScenarioClass const * const scenario = ScenarioClass::Instance; // 0xA8B230
	SceneLight const scene = Read_Scene_Light(scenario);
	*ambient = scenario->AmbientCurrent * 1000 / 100; // +0x352C
	*red = scene.Tint[0] * 1000 / 100;
	*green = scene.Tint[1] * 1000 / 100;
	*blue = scene.Tint[2] * 1000 / 100;
	*lights = 0;

	// Every light source that is on, counts at this detail level and
	// reaches the cell's centre adds its share: all of it at the source,
	// nothing at the edge of its reach.
	for (int i = 0; i < LightSourceClass::Array.Count; ++i) { // 0xABCA20
		LightSourceClass const * const light = LightSourceClass::Array.Items[i];
		if (!light->Activated || light->DetailLevel > GameOptionsClass::Instance.DetailLevel) { // +0x48, +0x34; 0xA8EB78
			continue;
		}
		int const x = MapCoords.X * 256 + 0x80;
		int const y = MapCoords.Y * 256 + 0x80;
		// The floor height at the centre is asked for and not used.
		Point2D const centre{0x80, 0x80};
		(void)GetFloorHeight(centre);
		unsigned const reach = static_cast<unsigned>(light->LightVisibility); // +0x44
		int const dx = x - light->Location.X; // +0x38
		int const dy = y - light->Location.Y;
		// The squares wrap in 32 bits, as in the original.
		unsigned const squared = static_cast<unsigned>(dy) * static_cast<unsigned>(dy)
			+ static_cast<unsigned>(dx) * static_cast<unsigned>(dx);
		if (squared > reach * reach) {
			continue;
		}
		double const fx = dx;
		double const fy = dy;
		unsigned const distance = static_cast<unsigned>(
			FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(fy, fy), FPU::Chop_Multiply(fx, fx)))));
		if (distance > reach) {
			continue;
		}
		// Deliberate: a source that reaches nowhere adds nothing (the
		// original divides by its reach of zero).
		if (reach == 0) {
			continue;
		}
		unsigned const share = (reach * 1000u - distance * 1000u) / reach;
		*lights += static_cast<int>(static_cast<unsigned>(light->LightIntensity) * share) / 1000; // +0x24
		*red += static_cast<int>(static_cast<unsigned>(light->LightTint[0]) * share) / 1000;       // +0x28
		*green += static_cast<int>(static_cast<unsigned>(light->LightTint[1]) * share) / 1000;
		*blue += static_cast<int>(static_cast<unsigned>(light->LightTint[2]) * share) / 1000;
	}

	int const base = *ambient + *lights;
	*ambient = base;
	*terrain = base;
	// The ground and level terms of the lighting in force. `terrain` is
	// lit as if four levels higher.
	int const level = Level; // +0x11B
	if (LightningStorm::IsActive()) {
		*ambient += scene.IonLevel * level - scene.IonGround;
		*terrain += (level + 4) * scene.IonLevel - scene.IonGround;
	} else if (PsyDom::Active()) {
		// Quirk kept: the first term multiplies by the nuclear flash's
		// level (+0x3574), not the dominator's (+0x3590).
		*ambient += scene.NukeLevel * level - scene.DomGround;
		*terrain += (level + 4) * scene.DomLevel - scene.DomGround;
	} else if (NukeFlash::IsFadingIn()) {
		*ambient += scene.NukeLevel * level - scene.NukeGround;
		*terrain += (level + 4) * scene.NukeLevel - scene.NukeGround;
	} else {
		*ambient += scene.Level * level - scene.Ground;
		*terrain += (level + 4) * scene.Level - scene.Ground;
	}
	if (*ambient >= 2000) {
		*ambient = 2000;
	}
	*normal = *ambient;
	Lighting::NormalizeTint(scale, normal, red, green, blue); // ECX, EDX, then the stack
	*terrain = (*terrain * *scale) >> 16;
	if (*terrain >= 2000) {
		*terrain = 2000;
	}
	if (*ambient <= 0) {
		*ambient = 0;
	}
	if (*normal <= 0) {
		*normal = 0;
	}
	if (*terrain <= 0) {
		*terrain = 0;
	}
}

// gamemd 0x484050 CellClass::GetLightConvert(LightConvertClass **, int *, int *, int *, int *, int *) (?)
void CellClass::GetLightConvert(LightConvertClass ** result, int * scale, int * lights, int * ambient, int * normal,
	int * terrain)
{
	*scale = 0x10000;
	*lights = 0;
	*ambient = 1000;
	*normal = 1000;
	*terrain = 1000;
	if (Is_Stand_In(*this)) {
		*result = LightConvertClass::InitLightConvert(1000, 1000, 1000);
		return;
	}
	int red;
	int green;
	int blue;
	ProcessColourComponents(scale, lights, ambient, normal, terrain, &red, &green, &blue);
	if (LightConvert != nullptr) { // +0x34
		int r = red;
		int g = green;
		int b = blue;
		ScenarioClass::ScenarioLighting(&r, &g, &b);
		if (LightConvert->Color1[0] == r && LightConvert->Color1[1] == g && LightConvert->Color1[2] == b) { // +0x198
			*result = LightConvert;
			return;
		}
	}
	*result = LightConvertClass::InitLightConvert(red, green, blue);
}

// gamemd 0x483E30 CellClass::InitLightConvert(LightConvertClass *, int, int, int, int, int)
void CellClass::InitLightConvert(LightConvertClass * convert, int scale, int lights, int ambient, int normal,
	int terrain)
{
	int red;
	int green;
	int blue;
	if (convert != nullptr) {
		if (LightConvert != nullptr && Game::IsActive) { // 0xA8E9A0
			--LightConvert->RefCount; // +0x194
		}
		LightConvert = convert;
		++convert->RefCount;
		red = convert->Color1[0];
		green = convert->Color1[1];
		blue = convert->Color1[2];
	} else {
		if (Is_Stand_In(*this)) {
			LightConvertClass * const plain = LightConvertClass::InitLightConvert(1000, 1000, 1000);
			LightConvert = plain;
			if (plain != nullptr) {
				++plain->RefCount;
			}
			Intensity_Normal = 1000;  // +0x10A
			Intensity_Terrain = 1000; // +0x10C
			Color1_Blue = 1000;       // +0x10E
			Color2_Red = 1000;        // +0x110
			Color2_Green = 1000;      // +0x112
			Color2_Blue = 1000;       // +0x114
			Intensity = 0x10000;      // +0x104
			Ambient = 0;              // +0x108
			return;
		}
		ProcessColourComponents(&scale, &lights, &ambient, &normal, &terrain, &red, &green, &blue);
		if (LightConvert != nullptr) {
			int r = red;
			int g = green;
			int b = blue;
			ScenarioClass::ScenarioLighting(&r, &g, &b);
			if (LightConvert->Color1[0] != r || LightConvert->Color1[1] != g || LightConvert->Color1[2] != b) {
				if (Game::IsActive) {
					--LightConvert->RefCount;
				}
				LightConvert = nullptr;
			}
		}
		if (LightConvert == nullptr) {
			LightConvertClass * const made = LightConvertClass::InitLightConvert(red, green, blue);
			LightConvert = made;
			if (made != nullptr) {
				++made->RefCount;
			}
		}
	}
	// The five numbers and the light's colour, cut to 16 bits each.
	Intensity = static_cast<unsigned>(scale);
	Ambient = static_cast<unsigned short>(lights);
	Intensity_Normal = static_cast<unsigned short>(ambient);
	Intensity_Terrain = static_cast<unsigned short>(normal);
	Color1_Blue = static_cast<unsigned short>(terrain);
	Color2_Red = static_cast<unsigned short>(red);
	Color2_Green = static_cast<unsigned short>(green);
	Color2_Blue = static_cast<unsigned short>(blue);
}

// gamemd 0x545000 LightConvertClass::ResetAll() (?)
void LightConvertClass::ResetAll()
{
	// Every object is deleted, first to last; the destructor does not
	// take it out of the vector, so the entry is removed here.
	while (Array.Count > 0) {
		delete Array.Items[0];
		if (Array.Count < 1) {
			break;
		}
		--Array.Count;
		for (int i = 0; i < Array.Count; ++i) {
			Array.Items[i] = Array.Items[i + 1];
		}
	}
	// The plain light of the theater's palette, 53 rows, with blitters;
	// appended even when the allocation failed.
	LightConvertClass * const plain = new (std::nothrow) LightConvertClass(
		&FileSystem::ISOx_PAL, &FileSystem::TEMPERAT_PAL, ScreenSurface::Primary, 1000, 1000, 1000, false, nullptr, 0x35);
	Array.AddItem(plain);
	// The map's stand-in cell takes the plain light; every other cell
	// forgets its own.
	MapClass::InvalidCell.LightConvert = nullptr; // 0xABDC84
	MapClass::InvalidCell.InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000);
	MapClass::Instance.CellIteratorReset();
	while (CellClass * const cell = MapClass::Instance.CellIteratorNext()) {
		cell->LightConvert = nullptr;
	}
}
