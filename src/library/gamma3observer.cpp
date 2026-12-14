#include "library/gamma3.h"

#include "drawing/shapedraw.h"
#include "file/filesystem.h"
#include "graphics/sidebarpalette.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "ui/ownerdraw.h"

#include <cctype>
#include <string>
#include <unordered_map>

// Not game functions: library Gamma 3, Ares 0.3, the observer's country
// pictures (new/sidescountries); gamma3.h.

namespace Library {
namespace Gamma3 {

namespace {

struct ObserverKeys
{
	std::string Back;        // File.ObserverBackground= (lower case)
	std::string Flag;        // File.ObserverFlag=
	bool AltPalette = false; // File.ObserverFlagAltPalette=
};

// By the country's ID, upper case.
std::unordered_map<std::string, ObserverKeys> Observers;

// The SHP files read, by name (kept for the session, as gamemd's observer
// shapes); null for one that could not be read.
std::unordered_map<std::string, SHPStruct *> Shapes;

std::string Cased(char const * text, bool upper)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		unsigned char const u = static_cast<unsigned char>(c);
		c = static_cast<char>(upper ? std::toupper(u) : std::tolower(u));
	}
	return out;
}

bool Ends_With(std::string const & name, char const * extension)
{
	std::string const tail(extension);
	return name.size() > tail.size() && name.compare(name.size() - tail.size(), tail.size(), tail) == 0;
}

SHPStruct * Shape(std::string const & name)
{
	auto const found = Shapes.find(name);
	if (found != Shapes.end()) {
		return found->second;
	}
	bool allocated = false;
	SHPStruct * const shape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name.c_str(), allocated));
	Shapes[name] = shape;
	return shape;
}

} // namespace

void Read_Observer_Keys(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char value[0x100];
	for (int country = 0; country < HouseTypeClass::Array.Count; ++country) {
		char const * const section = HouseTypeClass::Array.Items[country]->ID;
		if (ini->GetSection(section) == nullptr) {
			continue;
		}
		bool const back = ini->ReadString(section, "File.ObserverBackground", "", value, sizeof value) != 0;
		std::string const backName = back ? Cased(value, false) : std::string();
		bool const flag = ini->ReadString(section, "File.ObserverFlag", "", value, sizeof value) != 0;
		std::string const flagName = flag ? Cased(value, false) : std::string();
		bool const alt = ini->Exists(section, "File.ObserverFlagAltPalette");
		if (!back && !flag && !alt) {
			continue;
		}
		ObserverKeys & keys = Observers[Cased(section, true)];
		if (back) {
			keys.Back = backName;
		}
		if (flag) {
			keys.Flag = flagName;
		}
		keys.AltPalette = ini->ReadBool(section, "File.ObserverFlagAltPalette", keys.AltPalette);
	}
}

char const * Observer_File(HouseTypeClass const * country, bool flag)
{
	if (!In_Series() || country == nullptr) {
		return nullptr;
	}
	auto const found = Observers.find(Cased(country->ID, true));
	if (found == Observers.end()) {
		return nullptr;
	}
	std::string const & name = flag ? found->second.Flag : found->second.Back;
	return name.empty() ? nullptr : name.c_str();
}

bool Observer_Alt_Palette(HouseTypeClass const * country)
{
	if (!In_Series() || country == nullptr) {
		return false;
	}
	auto const found = Observers.find(Cased(country->ID, true));
	return found != Observers.end() && found->second.AltPalette;
}

bool Draw_Observer_Piece(HouseTypeClass const * country, bool flag, Point2D const & where)
{
	char const * const file = Observer_File(country, flag);
	if (file == nullptr) {
		return false;
	}
	std::string const name(file);
	if (Ends_With(name, ".pcx")) {
		BSurface * const picture = Gamma2::Cameo_Picture(file);
		if (picture == nullptr) {
			return false;
		}
		RectangleStruct const clip{0, 0, picture->GetWidth() + where.X, picture->GetHeight() + where.Y};
		return Gamma2::Blit_Cameo(DSurface::Sidebar, picture, where, clip);
	}
	if (Ends_With(name, ".shp")) {
		SHPStruct * const shape = Shape(name);
		if (shape == nullptr) {
			return false;
		}
		ConvertClass * const convert = flag && Observer_Alt_Palette(country) ? OwnerDraw::GetYuriFlagConvert()
			: FileSystem::OBSERVER_PAL;
		RectangleStruct const clip{0, 0, shape->Width + where.X, shape->Height + where.Y};
		CC_Draw_Shape(DSurface::Sidebar, convert, shape, 0, &where, &clip, 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0,
			0, 0);
		return true;
	}
	return false;
}

void Reset_Observer()
{
	Observers.clear();
}

} // namespace Gamma3
} // namespace Library
