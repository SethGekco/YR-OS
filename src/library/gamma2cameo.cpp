// Not game functions: library Gamma 2 (Ares 0.2), PCX cameos: [UnitArt]
// CameoPCX=, AltCameoPCX=; [SuperWeapon] SidebarPCX= (docs/LIBRARIES.md,
// "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "super/superweapontypeclass.h"
#include "types/technotypeclass.h"
#include "ui/pcx.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Gamma2 {

namespace {

struct CameoNames
{
	std::string Cameo; // CameoPCX=
	std::string Alt;   // AltCameoPCX=
};

std::unordered_map<TechnoTypeClass const *, CameoNames> TechnoPCX;
std::unordered_map<SuperWeaponTypeClass const *, std::string> SuperPCX;
std::unordered_set<std::string> Missing; // files that could not be read

// PCX caches its pictures by lower-case names.
std::string Lower(char const * text)
{
	std::string lower(text != nullptr ? text : "");
	for (char & c : lower) {
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return lower;
}

BSurface * Picture(char const * name)
{
	if (name == nullptr || name[0] == 0 || Missing.count(name) != 0) {
		return nullptr;
	}
	BSurface * surface = PCX::Instance.GetSurface(name, nullptr);
	if (surface == nullptr && PCX::Instance.ForceLoadFile(name, 2, 0)) {
		surface = PCX::Instance.GetSurface(name, nullptr);
	}
	if (surface == nullptr) {
		Missing.insert(name);
	}
	return surface;
}

// Magenta in the screen's 16-bit format: left as it is.
unsigned short Magenta()
{
	return static_cast<unsigned short>(((0xFFu >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))
		| ((0xFFu >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31)));
}

} // namespace

void Read_Cameo_PCX(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return;
	}
	CCINIClass & art = CCINIClass::INI_Art;
	char value[0x40];
	CameoNames names = TechnoPCX.count(type) != 0 ? TechnoPCX[type] : CameoNames{};
	if (art.ReadString(type->ImageFile, "CameoPCX", "", value, sizeof(value)) > 0) {
		names.Cameo = Lower(value);
	}
	if (art.ReadString(type->ImageFile, "AltCameoPCX", "", value, sizeof(value)) > 0) {
		names.Alt = Lower(value);
	}
	if (names.Cameo.empty() && names.Alt.empty()) {
		TechnoPCX.erase(type);
	} else {
		TechnoPCX[type] = names;
	}
}

void Read_Sidebar_PCX(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char value[0x40];
	if (ini->ReadString(type->ID, "SidebarPCX", "", value, sizeof(value)) > 0) {
		SuperPCX[type] = Lower(value);
	}
}

char const * Cameo_PCX(TechnoTypeClass const * type, SuperWeaponTypeClass const * super)
{
	if (!In_Series()) {
		return nullptr;
	}
	if (super != nullptr) {
		auto const found = SuperPCX.find(super);
		return found != SuperPCX.end() && !found->second.empty() ? found->second.c_str() : nullptr;
	}
	if (type == nullptr) {
		return nullptr;
	}
	auto const found = TechnoPCX.find(type);
	if (found == TechnoPCX.end()) {
		return nullptr;
	}
	// The veteran picture for what the player builds veteran, as the SHP.
	if (!found->second.Alt.empty() && Gamma1::Veteran_Cameo(type)) {
		return found->second.Alt.c_str();
	}
	return !found->second.Cameo.empty() ? found->second.Cameo.c_str() : nullptr;
}

bool Blit_Cameo(Surface * dest, Surface * source, Point2D const & where, RectangleStruct const & clip)
{
	if (dest == nullptr || source == nullptr) {
		return false;
	}
	unsigned short * const to = static_cast<unsigned short *>(dest->Lock(0, 0));
	if (to == nullptr) {
		return false;
	}
	unsigned short const * const from = static_cast<unsigned short const *>(source->Lock(0, 0));
	if (from == nullptr) {
		dest->Unlock();
		return false;
	}
	int const toStride = dest->GetPitch() / 2;
	int const fromStride = source->GetPitch() / 2;
	int const left = std::max(clip.X, 0);
	int const top = std::max(clip.Y, 0);
	int const right = std::min(clip.X + clip.Width, dest->GetWidth());
	int const bottom = std::min(clip.Y + clip.Height, dest->GetHeight());
	unsigned short const key = Magenta();
	for (int row = 0; row < source->GetHeight(); ++row) {
		int const y = where.Y + row;
		if (y < top || y >= bottom) {
			continue;
		}
		for (int column = 0; column < source->GetWidth(); ++column) {
			int const x = where.X + column;
			unsigned short const pixel = from[row * fromStride + column];
			if (x >= left && x < right && pixel != key) {
				to[y * toStride + x] = pixel;
			}
		}
	}
	source->Unlock();
	dest->Unlock();
	return true;
}

BSurface * Cameo_Picture(char const * name)
{
	return Picture(name);
}

bool Draw_Cameo_PCX(TechnoTypeClass const * type, SuperWeaponTypeClass const * super, Point2D const & where,
	RectangleStruct const & clip)
{
	BSurface * const picture = Picture(Cameo_PCX(type, super));
	return picture != nullptr && Blit_Cameo(DSurface::Sidebar, picture, where, clip);
}

void Reset_Cameos()
{
	TechnoPCX.clear();
	SuperPCX.clear();
	Missing.clear();
}

} // namespace Gamma2
} // namespace Library
