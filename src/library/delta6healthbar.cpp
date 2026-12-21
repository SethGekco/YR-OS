// Library Delta 6 (Phobos 0.5): "Health bar permanently displayed" (the
// notes' "Custom health bars display"); delta6.h.
//
// gamemd draws a techno's health bar (TechnoClass::DrawHealthBar: the
// health pips, Delta 2's shield bar, the pip-scale pips with the group
// number, Delta 4's digits) only while it is selected or under the mouse
// (TechnoClass::DrawExtras). From Delta 6 a [TechnoType] with
// HealthBar.Permanent=yes has its health shown at all times and one with
// HealthBar.Permanent.PipScale=yes its pip-scale pips and group number
// (Draw_Permanent_Bar, from DrawExtras for one neither selected nor
// hovered, under the hovered bar's disguise test); HealthBar.HidePips=yes
// leaves out the health pips alone, wherever the bar is drawn.
//
// Modelled: in the permanent drawing the shield bar and the digits go
// with the health (Permanent=), the pip-scale pips and the group number
// with PipScale=; the selection bracket is drawn only for a selected one
// as before; any house's techno (as the hovered bar).

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	bool HidePips = false;  // HealthBar.HidePips=
	bool Permanent = false; // HealthBar.Permanent=
	bool PipScale = false;  // HealthBar.Permanent.PipScale=
};

std::unordered_map<TechnoTypeClass const *, Keys> types;
bool permanentPass = false; // within Draw_Permanent_Bar

Keys const * Keys_Of(TechnoClass const * techno)
{
	if (types.empty() || !In_Series() || techno == nullptr) {
		return nullptr;
	}
	auto const found = types.find(techno->GetTechnoType());
	return found != types.end() ? &found->second : nullptr;
}

} // namespace

void Read_Health_Bar_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "HealthBar.HidePips") && !ini->Exists(section, "HealthBar.Permanent")
		&& !ini->Exists(section, "HealthBar.Permanent.PipScale")) {
		return;
	}
	Keys & keys = types[type];
	keys.HidePips = ini->ReadBool(section, "HealthBar.HidePips", keys.HidePips);
	keys.Permanent = ini->ReadBool(section, "HealthBar.Permanent", keys.Permanent);
	keys.PipScale = ini->ReadBool(section, "HealthBar.Permanent.PipScale", keys.PipScale);
}

bool Permanent_Bar(TechnoClass const * techno)
{
	Keys const * const keys = Keys_Of(techno);
	return keys != nullptr && (keys->Permanent || keys->PipScale);
}

void Draw_Permanent_Bar(TechnoClass const * techno, Vector2D<int> const * location, RectangleStruct const * bounds)
{
	if (!Permanent_Bar(techno)) {
		return;
	}
	permanentPass = true;
	techno->DrawHealthBar(location, bounds, true); // slot 275
	permanentPass = false;
}

bool Bar_Pips_Hidden(TechnoClass const * techno)
{
	Keys const * const keys = Keys_Of(techno);
	return keys != nullptr && (keys->HidePips || (permanentPass && !keys->Permanent));
}

bool Bar_Health_Off(TechnoClass const * techno)
{
	Keys const * const keys = Keys_Of(techno);
	return keys != nullptr && permanentPass && !keys->Permanent;
}

bool Bar_Scale_Off(TechnoClass const * techno)
{
	Keys const * const keys = Keys_Of(techno);
	return keys != nullptr && permanentPass && !keys->PipScale;
}

void Reset_Health_Bar()
{
	types.clear();
	permanentPass = false;
}

} // namespace Delta6
} // namespace Library
