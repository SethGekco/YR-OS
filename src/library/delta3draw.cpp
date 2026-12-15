// Delta 3 (Phobos 0.3 and 0.3.0.1): the drawing fixes. Thicker house-colour
// lasers, vehicles drawn through their own Palette=, animations' XDrawOffset=,
// the mind-control ring back after an uncloak, garrison muzzle flashes past
// the tenth, and translucent run-length shapes blended per channel
// ([General] FixTransparencyBlitters=). Clean room: modelled on the 0.3
// documentation and release notes only.
#include "library/delta3.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "game/initialvalues.h"
#include "graphics/rleblitters.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "runtime/classfactories.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

// XDrawOffset= by animation type (none: 0).
std::unordered_map<AnimTypeClass const *, int> xOffsets;

// The mind-control ring a techno was given: its type, how far above the
// techno, and whether drawn as a building's (nearer by 1024 leptons).
struct Ring {
	AnimTypeClass * Type = nullptr;
	int Raise = 0;
	bool Building = false;
};
std::unordered_map<TechnoClass const *, Ring> rings;

// MuzzleFlash10= on, by building type (the type's own ten before them).
std::unordered_map<BuildingTypeClass const *, std::vector<Point2D>> flashes;

// [General] FixTransparencyBlitters= (0.3: on unless turned off).
bool fixBlitters = true;

// A translucent run-length copy over the depth buffer, each channel of the
// pixel the weighted mean of the palette colour's and the one underneath,
// rounded (the executable's masks drop each channel's low bits first, which
// bands the colours and tints them green on a 5-6-5 surface: green keeps a
// bit more). `Weight` quarters of the palette colour: 1 for the 75 per cent
// translucent copy, 2 for the 50, 3 for the 25.
class Lucent final : public RLEBlitter
{
public:
	Lucent(unsigned short * data, unsigned short half, int weight) : PaletteData(data), Weight(weight)
	{
		// Each channel's lowest bit is a bit the half mask clears (the
		// mask is the pixel with those bits cleared, shifted down one).
		unsigned const lows = ~(static_cast<unsigned>(half) << 1) & 0xFFFFu;
		unsigned channel = 0;
		for (int bit = 0; bit < 16; ++bit) {
			unsigned const at = 1u << bit;
			if ((lows & at) != 0 && channel != 0) {
				Masks[Count++] = channel;
				channel = 0;
			}
			channel |= at;
		}
		if (channel != 0 && Count < 4) {
			Masks[Count++] = channel;
		}
		for (int i = 0; i < Count; ++i) {
			Lows[i] = Masks[i] & (~Masks[i] + 1); // the lowest bit
		}
	}

	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		(void)abuf; (void)alvl; (void)warp;
		RLE_Copy_Depth(static_cast<unsigned short *>(dst), src, len, line, zbase, zbuf, zadjust, RLEDepth::Read,
			[this](unsigned short * out, unsigned index) { *out = Blend(PaletteData[index], *out); });
	}

	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust, unsigned short tint) override
	{
		(void)tint; // as the executable's translucent copies
		Blit_Copy(dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust);
	}

	unsigned short Blend(unsigned source, unsigned under) const
	{
		unsigned result = 0;
		for (int i = 0; i < Count; ++i) {
			unsigned const mask = Masks[i];
			unsigned const sum = (source & mask) * static_cast<unsigned>(Weight)
				+ (under & mask) * static_cast<unsigned>(4 - Weight) + (Lows[i] << 1);
			result |= (sum >> 2) & mask;
		}
		return static_cast<unsigned short>(result);
	}

	unsigned short * PaletteData;
	int Weight;
	unsigned Masks[4] = {};
	unsigned Lows[4] = {};
	int Count = 0;
};

struct Lucents {
	Lucent * Blit[3] = {};
};
std::unordered_map<ConvertClass const *, Lucents> lucents;

void Drop_Lucents(Lucents & made)
{
	for (Lucent *& blit : made.Blit) {
		delete blit;
		blit = nullptr;
	}
}

} // namespace

void Read_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	fixBlitters = ini->ReadBool("General", "FixTransparencyBlitters", fixBlitters);
	Read_Building_General(ini); // batch d-6b
	Read_Heal_General(ini);     // batch d-6c
}

// Laser drawing allows thicker lasers in house-colour draw mode (0.3).
// Modelled: the side lines go on to Thickness, in the faintest colour the
// halving reached, where the executable stops them at that colour.
bool Laser_Thick()
{
	return In_Series();
}

// Voxel and SHP vehicles respect custom Palette= (0.3). Modelled: the
// finished picture through the type's palette in the owner's colour, as
// TechnoClass::GetRemapColour gives other objects.
LightConvertClass * Unit_Convert(UnitClass const * unit, LightConvertClass * stock)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr || unit->Type->Palette == nullptr
		|| unit->Owner == nullptr) {
		return stock;
	}
	return unit->Type->Palette->Items[unit->Owner->ColorSchemeIndex]->LightConvert;
}

void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	auto const found = xOffsets.find(type);
	int const x = ini->ReadInteger(type->ID, "XDrawOffset", found != xOffsets.end() ? found->second : 0);
	if (x != 0) {
		xOffsets[type] = x;
	} else if (found != xOffsets.end()) {
		xOffsets.erase(found);
	}
	Read_Anim_Keys(type, ini); // batch d-6a
}

// Animations can be offset horizontally with XDrawOffset= (0.3), as
// YDrawOffset= vertically, in pixels.
int X_Draw_Offset(AnimTypeClass const * type)
{
	if (!In_Series() || xOffsets.empty()) {
		return 0;
	}
	auto const found = xOffsets.find(type);
	return found != xOffsets.end() ? found->second : 0;
}

void Move_Ring(TechnoClass const * from, BuildingClass const * to)
{
	if (!In_Series() || from == nullptr || to == nullptr || to->Type == nullptr || rings.empty()) {
		return;
	}
	auto const found = rings.find(from);
	if (found == rings.end()) {
		return;
	}
	Ring ring = found->second;
	rings.erase(found);
	ring.Raise = to->Type->Height * InitialValues::g_89e178;
	ring.Building = true;
	rings[to] = ring;
}

void Note_Ring(TechnoClass const * techno, AnimClass const * ring, int raise, bool building)
{
	if (!In_Series() || techno == nullptr || ring == nullptr) {
		return;
	}
	rings[techno] = Ring{ring->Type, raise, building};
}

// Mind control indicator animations restore on mind-controlled objects when
// uncloaked (0.3). Modelled: the ring it was given, made again over it as it
// was, while it is still controlled and has none.
void Restore_Ring(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || rings.empty() || techno->MindControlRingAnim != nullptr
		|| !techno->IsMindControlled()) {
		return;
	}
	auto const found = rings.find(techno);
	if (found == rings.end() || found->second.Type == nullptr) {
		return;
	}
	Ring const ring = found->second;
	CoordStruct where;
	techno->GetCoords(&where);
	where.Z += ring.Raise;
	AnimClass * const made = GameNew<AnimClass>(ring.Type, where, 0, 1, 0x600u, 0, false);
	techno->MindControlRingAnim = made;
	if (made != nullptr) {
		made->SetOwnerObject(techno);
		if (ring.Building) {
			made->ZAdjust = -1024;
		}
	}
}

void Forget_Ring(TechnoClass const * techno)
{
	if (!rings.empty()) {
		rings.erase(techno);
	}
}

void Read_Muzzle_Flashes(BuildingTypeClass const * type, INIClass * art, char const * image)
{
	if (!In_Series() || type == nullptr || art == nullptr || image == nullptr) {
		return;
	}
	if (type->MaxNumberOccupants <= 10) {
		flashes.erase(type);
		return;
	}
	std::vector<Point2D> & list = flashes[type];
	list.clear();
	for (int i = 10; i < type->MaxNumberOccupants; ++i) {
		char name[0x20];
		std::snprintf(name, sizeof name, "MuzzleFlash%d", i);
		Point2D none{0xFFFF, 0xFFFF};
		Point2D flash;
		art->ReadPoint2D(flash, image, name, none);
		if (flash.X == 0xFFFF && flash.Y == 0xFFFF) {
			flash = Point2D{0, 0};
		}
		list.push_back(flash);
	}
}

// Occupied buildings' MuzzleFlashX past the tenth no longer at the
// building's corner (0.3): read as the first ten are.
Point2D const * Muzzle_Flash(BuildingTypeClass const * type, int index)
{
	if (!In_Series() || index < 10) {
		return &type->MuzzleFlash[index];
	}
	static Point2D const corner{0, 0};
	auto const found = flashes.find(type);
	if (found == flashes.end() || index - 10 >= static_cast<int>(found->second.size())) {
		return &corner;
	}
	return &found->second[static_cast<size_t>(index - 10)];
}

// Translucent RLE shapes drawn with a more precise algorithm without the
// green tint and banding (0.3; [General] FixTransparencyBlitters=no turns
// it off), over the depth buffer only, as 0.3 has it for now. Modelled:
// the 16-bit 75, 50 and 25 per cent depth-reading copies replaced by
// per-channel rounded means.
RLEBlitter * Lucent_RLE(ConvertClass const * convert, int translucency, RLEBlitter * stock)
{
	if (!In_Series() || !fixBlitters || convert == nullptr || convert->BytesPerPixel != 2
		|| convert->PaletteData == nullptr) {
		return stock;
	}
	int const slot = translucency == 75 ? 0 : translucency == 50 ? 1 : translucency == 25 ? 2 : -1;
	if (slot < 0) {
		return stock;
	}
	Lucents & made = lucents[convert];
	if (made.Blit[slot] == nullptr) {
		made.Blit[slot] = new Lucent(static_cast<unsigned short *>(convert->PaletteData),
			static_cast<unsigned short>(convert->HalfTranslucencyMask), slot + 1);
	}
	return made.Blit[slot];
}

void Forget_Convert(ConvertClass const * convert)
{
	if (lucents.empty()) {
		return;
	}
	auto const found = lucents.find(convert);
	if (found != lucents.end()) {
		Drop_Lucents(found->second);
		lucents.erase(found);
	}
}

void Reset_Draw()
{
	xOffsets.clear();
	rings.clear();
	flashes.clear();
	fixBlitters = true;
	for (auto & each : lucents) {
		Drop_Lucents(each.second);
	}
	lucents.clear();
}

} // namespace Delta3
} // namespace Library
