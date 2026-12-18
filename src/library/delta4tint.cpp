// Library Delta 4 (Phobos 0.4): custom tint on TechnoTypes and shields.
//
// [TechnoType] and [ShieldType] Tint.Color= (8-bit R,G,B; none by
// default), Tint.Intensity= (added to the object's light, 1.0 being its
// normal light; 0.0) and Tint.VisibleToHouses= (none, owner/self,
// allies/ally, team, enemies/enemy, all; all, against the current player's
// house). The colour joins the object's other tints (the Iron Curtain's,
// the berzerk's: the words or'd) and the intensity its light, a shield's
// while it stands. Drawn by UnitClass::DrawAsVXL (Type_Light, Type_Tint),
// UnitClass::DrawAsSHP and AircraftClass::DrawIt (Delta 4's Effect_Light,
// Effect_Tint), and TechnoClass::DrawObject for every other techno
// (Shape_Light, Shape_Tint: a vehicle's shape is lit when it is put on
// the screen, not when it is drawn).

#include "library/delta4.h"

#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct TintKeys
{
	int Color = -1; // 0xRRGGBB
	double Intensity = 0.0;
	int Houses = Delta3::HousesAll;
};

std::unordered_map<TechnoTypeClass const *, TintKeys> tints;

bool Seen(int houses, TechnoClass const * techno)
{
	return houses == Delta3::HousesAll || Delta3::House_Affected(houses, techno->Owner, HouseClass::CurrentPlayer);
}

unsigned Color_Word(int color)
{
	return Pack_Tint(static_cast<unsigned>((color >> 16) & 0xFF) >> 3, static_cast<unsigned>((color >> 8) & 0xFF) >> 2,
		static_cast<unsigned>(color & 0xFF) >> 3);
}

} // namespace

bool Read_Tint(INIClass * ini, char const * section, int * color, double * intensity, int * houses)
{
	if (ini == nullptr || section == nullptr) {
		return false;
	}
	bool any = false;
	char value[0x80];
	if (ini->ReadString(section, "Tint.Color", "", value, sizeof(value)) > 0) {
		int red = 0;
		int green = 0;
		int blue = 0;
		if (std::sscanf(value, "%d , %d , %d", &red, &green, &blue) == 3) {
			auto const cut = [](int part) { return part < 0 ? 0 : part > 255 ? 255 : part; };
			*color = (cut(red) << 16) | (cut(green) << 8) | cut(blue);
			any = true;
		}
	}
	if (ini->Exists(section, "Tint.Intensity")) {
		*intensity = ini->ReadDouble(section, "Tint.Intensity", *intensity);
		any = true;
	}
	if (ini->ReadString(section, "Tint.VisibleToHouses", "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			*houses = mask;
			any = true;
		}
	}
	return any;
}

void Read_Tint_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	auto const found = tints.find(type);
	TintKeys keys = found != tints.end() ? found->second : TintKeys{};
	if (Read_Tint(ini, type->ID, &keys.Color, &keys.Intensity, &keys.Houses)) {
		tints[type] = keys;
	}
}

int Type_Tint(TechnoClass const * techno, int tint)
{
	if (!In_Series() || techno == nullptr) {
		return tint;
	}
	unsigned word = static_cast<unsigned>(tint);
	if (!tints.empty()) {
		auto const found = tints.find(techno->GetTechnoType());
		if (found != tints.end() && found->second.Color >= 0 && Seen(found->second.Houses, techno)) {
			word |= Color_Word(found->second.Color);
		}
	}
	int color = -1;
	double intensity = 0.0;
	int houses = Delta3::HousesAll;
	if (Delta2::Shield_Tint(techno, &color, &intensity, &houses) && color >= 0 && Seen(houses, techno)) {
		word |= Color_Word(color);
	}
	// The attached effects' (delta4effects.cpp).
	for (int i = 0; Attached_Tint(techno, i, &color, &intensity, &houses); ++i) {
		if (color >= 0 && Seen(houses, techno)) {
			word |= Color_Word(color);
		}
	}
	return static_cast<int>(word);
}

int Type_Light(TechnoClass const * techno, int light)
{
	if (!In_Series() || techno == nullptr) {
		return light;
	}
	if (!tints.empty()) {
		auto const found = tints.find(techno->GetTechnoType());
		if (found != tints.end() && Seen(found->second.Houses, techno)) {
			light += static_cast<int>(found->second.Intensity * 1000.0);
		}
	}
	int color = -1;
	double intensity = 0.0;
	int houses = Delta3::HousesAll;
	if (Delta2::Shield_Tint(techno, &color, &intensity, &houses) && Seen(houses, techno)) {
		light += static_cast<int>(intensity * 1000.0);
	}
	for (int i = 0; Attached_Tint(techno, i, &color, &intensity, &houses); ++i) {
		if (Seen(houses, techno)) {
			light += static_cast<int>(intensity * 1000.0);
		}
	}
	return light;
}

int Shape_Tint(TechnoClass const * techno, int tint)
{
	return techno != nullptr && techno->WhatAmI() == AbstractType::Unit ? tint : Type_Tint(techno, tint);
}

int Shape_Light(TechnoClass const * techno, int light)
{
	return techno != nullptr && techno->WhatAmI() == AbstractType::Unit ? light : Type_Light(techno, light);
}

void Reset_Tints()
{
	tints.clear();
}

} // namespace Delta4
} // namespace Library
