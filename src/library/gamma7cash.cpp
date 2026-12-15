// Library Gamma 7 (Ares 0.9, 0.B): cash production (new/producecash,
// new/buildings/producecash, bugfixes/type2/producecash): ProduceCash* on
// upgrades with their own timers, a negative ProduceCashStartup, the full
// ProduceCashDelay always restarted, [BuildingType] ProduceCashDisplay=
// and [AudioVisual] DisplayCreditsDelay=; gamma7.h.

#include "library/gamma7.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "tactical/tacticalclass.h"

#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Library {
namespace Gamma7 {

namespace {

int const Slots = 4; // the building's type and its three upgrades

// A building's cash (by its UniqueID): each slot's type and next payday;
// what it made since its last text, and when the next may show.
struct CashState
{
	BuildingTypeClass const * Types[Slots] = {};
	int Due[Slots] = {};
	int Pending = 0;
	int NextText = 0;
};

std::unordered_map<int, CashState> Cash;
std::unordered_set<TechnoTypeClass const *> Displays; // ProduceCashDisplay=yes
double DisplayDelay = 0.02;                          // DisplayCreditsDelay= (minutes)

// A rising text: where, how much, since when.
struct CashText
{
	CoordStruct Where;
	int Amount;
	int Born;
	int OffsetX = 0; // pixels (Delta 3's TransactMoney.Display.Offset=)
	int OffsetY = 0;
	bool Plain = false; // no sign, in Color (Delta 3's damage numbers)
	unsigned Color = 0;
};

std::vector<CashText> Texts;

int const TextLife = 45; // frames; the text rises a pixel each third

BuildingTypeClass const * Slot_Type(BuildingClass const * building, int slot)
{
	return slot == 0 ? building->Type : building->Upgrades[slot - 1];
}

void Pay(HouseClass * house, int amount)
{
	if (amount > 0) {
		house->GiveMoney(amount);
	} else {
		house->TakeMoney(-amount);
	}
}

} // namespace

void Read_Cash_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (In_Series() && type != nullptr && ini != nullptr && type->WhatAmI() == AbstractType::BuildingType
		&& ini->Exists(type->ID, "ProduceCashDisplay")) {
		if (ini->ReadBool(type->ID, "ProduceCashDisplay", false)) {
			Displays.insert(type);
		} else {
			Displays.erase(type);
		}
	}
}

void Read_Cash_General(CCINIClass * ini)
{
	if (In_Series() && ini != nullptr) {
		DisplayDelay = ini->ReadDouble("AudioVisual", "DisplayCreditsDelay", DisplayDelay);
	}
}

bool Cash_Update(BuildingClass * building)
{
	if (!In_Series()) {
		return building->CashProductionTimer.GetTimeLeft() == 1; // gamemd's
	}
	bool any = false;
	for (int slot = 0; slot < Slots && !any; ++slot) {
		BuildingTypeClass const * const type = Slot_Type(building, slot);
		any = type != nullptr && type->ProduceCashDelay > 0;
	}
	if (!any && Cash.count(building->UniqueID) == 0) {
		return false; // nothing to pay, nothing pending
	}
	int const now = Unsorted::CurrentFrame;
	CashState & state = Cash[building->UniqueID];
	bool const pays = !building->Owner->Type->MultiplayPassive && building->IsPowerOnline();
	for (int slot = 0; slot < Slots; ++slot) {
		BuildingTypeClass const * const type = Slot_Type(building, slot);
		if (type == nullptr || type->ProduceCashDelay <= 0) {
			state.Types[slot] = type;
			continue;
		}
		// A new type in the slot starts its timer (with or without a
		// startup); the full delay, restarted whenever it runs out.
		if (state.Types[slot] != type) {
			state.Types[slot] = type;
			state.Due[slot] = now + type->ProduceCashDelay;
			continue;
		}
		if (now < state.Due[slot]) {
			continue;
		}
		state.Due[slot] = now + type->ProduceCashDelay;
		if (pays && type->ProduceCashAmount != 0) {
			Pay(building->Owner, type->ProduceCashAmount);
			state.Pending += type->ProduceCashAmount;
		}
	}
	// The main type's ProduceCashDisplay= for all.
	if (state.Pending != 0 && now >= state.NextText) {
		if (Displays.count(building->Type) != 0) {
			CoordStruct where;
			building->GetCoords(&where);
			Texts.push_back(CashText{where, state.Pending, now});
		}
		state.Pending = 0;
		state.NextText = now + FPU::Ftol(FPU::Chop_Multiply(DisplayDelay, 900.0));
	}
	return false;
}

bool Cash_Captured(BuildingClass * building, HouseClass * house)
{
	if (!In_Series()) {
		return building->Owner->Type->MultiplayPassive && building->Type->ProduceCashStartup != 0; // gamemd's
	}
	if (!building->Owner->Type->MultiplayPassive) {
		return false;
	}
	// Taken from a neutral house: each slot's startup to the new owner
	// (not a neutral one; what a negative one cannot cover is let go), and
	// the timers start over.
	CashState & state = Cash[building->UniqueID];
	for (int slot = 0; slot < Slots; ++slot) {
		BuildingTypeClass const * const type = Slot_Type(building, slot);
		if (type == nullptr) {
			continue;
		}
		if (type->ProduceCashStartup != 0 && !house->Type->MultiplayPassive) {
			Pay(house, type->ProduceCashStartup);
		}
		state.Types[slot] = nullptr;
	}
	return false;
}

void Draw_Cash_Texts(Surface * surface)
{
	// Texts come only from Gamma 7, Delta 3 or Delta 4 in series (and go with
	// Reset).
	if (Texts.empty() || surface == nullptr || TacticalClass::Instance == nullptr) {
		return;
	}
	int const now = Unsorted::CurrentFrame;
	std::size_t kept = 0;
	for (std::size_t i = 0; i < Texts.size(); ++i) {
		CashText const text = Texts[i];
		int const age = now - text.Born;
		if (age < 0 || age >= TextLife) {
			continue;
		}
		Texts[kept++] = text;
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{text.Where.X, text.Where.Y});
		if (cell == nullptr || (cell->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) == 0) {
			continue;
		}
		Point2D client;
		if (!TacticalClass::Instance->CoordsToClient(&text.Where, &client)) {
			continue;
		}
		// "+N" in green, "-N" in red.
		WideChar line[16];
		unsigned value = text.Amount < 0 ? 0u - static_cast<unsigned>(text.Amount) : static_cast<unsigned>(text.Amount);
		WideChar digits[12];
		int count = 0;
		do {
			digits[count++] = static_cast<WideChar>(u'0' + value % 10);
			value /= 10;
		} while (value != 0);
		int at = 0;
		if (!text.Plain) {
			line[at++] = text.Amount < 0 ? u'-' : u'+';
		}
		while (count > 0) {
			line[at++] = digits[--count];
		}
		line[at] = 0;
		Point2D const position{client.X + text.OffsetX, client.Y + text.OffsetY - age / 3};
		unsigned const color = text.Plain ? text.Color
			: text.Amount < 0                ? Drawing::RGB_To_Int(255, 0, 0)
											 : Drawing::RGB_To_Int(0, 255, 0);
		Point2D printed;
		Simple_Text_Print_Wide(&printed, line, surface, &DSurface::ViewBounds, &position, color, 0, 0x100, true);
	}
	Texts.resize(kept);
}

void Add_Cash_Text(int x, int y, int z, int amount)
{
	if (In_Series() && amount != 0) {
		Texts.push_back(CashText{CoordStruct{x, y, z}, amount, Unsorted::CurrentFrame});
	}
}

void Add_Shown_Text(int x, int y, int z, int amount, int offsetX, int offsetY)
{
	if (amount != 0) {
		Texts.push_back(CashText{CoordStruct{x, y, z}, amount, Unsorted::CurrentFrame, offsetX, offsetY});
	}
}

void Merge_Shown_Text(int x, int y, int z, int amount, int offsetX, int offsetY, int window)
{
	if (amount == 0) {
		return;
	}
	int const now = Unsorted::CurrentFrame;
	int const within = window >= 0 && window < TextLife ? window : TextLife;
	for (CashText & text : Texts) {
		int const age = now - text.Born;
		if (age >= 0 && age < within && text.Where.X == x && text.Where.Y == y && text.Where.Z == z
			&& text.OffsetX == offsetX && text.OffsetY == offsetY) {
			text.Amount += amount;
			return;
		}
	}
	Texts.push_back(CashText{CoordStruct{x, y, z}, amount, now, offsetX, offsetY});
}

void Add_Number_Text(int x, int y, int z, int amount, int red, int green, int blue)
{
	if (amount == 0) {
		return;
	}
	CashText text{CoordStruct{x, y, z}, amount, Unsorted::CurrentFrame};
	text.Plain = true;
	text.Color = Drawing::RGB_To_Int(red, green, blue);
	Texts.push_back(text);
}

bool Last_Shown_Text(int * amount, unsigned * color)
{
	if (Texts.empty()) {
		return false;
	}
	*amount = Texts.back().Amount;
	*color = Texts.back().Plain ? Texts.back().Color : 0u;
	return true;
}

int Cash_Texts()
{
	return static_cast<int>(Texts.size());
}

void Reset_Cash()
{
	Cash.clear();
	Displays.clear();
	DisplayDelay = 0.02;
	Texts.clear();
}

} // namespace Gamma7
} // namespace Library
