// Library Delta 4 (Phobos 0.4): the veinhole monster and weeds back as
// Tiberian Sun had them (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// gamemd keeps the monster (VeinholeMonsterClass, made where a VEINHOLE
// overlay, the 168th, is placed), the vein growth and the weeders'
// docking and unloading (into the house's OwnedWeed, held under
// [General] WeedCapacity), but nothing steps, draws or loads the
// monster, the vein attack animation hurts nobody and no weeder harvests.
// Here:
// - Update_Veinholes (LogicClass::Update, each frame): every monster
//   steps (VeinholeMonsterClass::UpdateAllVeinholes: its animation, its
//   growth and shrinking, its veins spreading up to MaxVeinholeGrowth).
// - Draw_Veinholes (TacticalClass::Render, before the objects): every
//   live monster drawn (DrawAll).
// - Veinhole_Theater (DisplayClass::Read_INI, with the overlays'): the
//   monster's VEINHOLE.<theater> picture (TheaterInit; a loaded game
//   already does this).
// - Vein_Attack (AnimClass::Middle): the [AudioVisual] VeinAttack
//   animation (which a unit on veins sets off) deals [General]
//   VeinDamage with [CombatDamage] VeinholeWarhead, which must have
//   Veinhole=yes, to each techno in its cell lower than 6 leptons, as the
//   animation was set off for: not ImmuneToVeins, no VEIN_PROOF.
// - Weeders: a Weeder (Harvester= not needed) harvests a weeds cell
//   (Weeds land with OverlayData 48 or more) until full
//   (UnitClass::Harvesting), then heads for a dock as a full harvester
//   does (the harvest mission); one with the Teleport locomotor stops
//   heading off before it looks for weeds, as a chrono miner does; it
//   shows the ore gathering animation while harvesting (UnitClass's
//   drawing).
// - The weeds counter: uimd.ini [Sidebar] WeedsCounter.Show= (no) and
//   RA2MD.INI [Phobos] ShowWeedsCounter= (yes): the player's weeds beside
//   the credits, where the harvester counter is by default, moved by the
//   side's Sidebar.WeedsCounter.Offset= and in its
//   Sidebar.WeedsCounter.Color= (the credits' colour without one).
// - Weed superweapons: UseWeeds=yes charges a superweapon (not a
//   UseChargeDrain one) with weeds, not time: it is ready when its owner
//   holds UseWeeds.Amount= weeds ([General] WeedCapacity by default), and
//   takes them then, so two never spend the same weeds
//   (SuperClass::HasChargeProgressed). UseWeeds.StorageTimer=yes shows the
//   share of them held on the sidebar cameo's charge clock
//   (SuperClass::AnimStage; otherwise the recharge time's, as gamemd's).
//   The building shows the weapon ready (its charged animation, and when
//   placed) once that share reaches
//   UseWeeds.ReadinessAnimationPercentage= (0.9).

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "platform/com.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "saveload/classids.h"
#include "side/sideclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "terrain/veinholemonsterclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct SideWeeds
{
	Point2D Offset{0, 0};
	bool HasColor = false;
	ColorStruct Color{0, 0, 0};
};

WarheadTypeClass * veinWarhead = nullptr; // [CombatDamage] VeinholeWarhead=
bool uiRead = false;
bool counterShow = false; // uimd.ini WeedsCounter.Show=
std::unordered_map<std::string, SideWeeds> sides;
int shownWeeds = -1;

std::string Upper(char const * text)
{
	std::string out(text != nullptr ? text : "");
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

void Ensure_UI()
{
	if (uiRead) {
		return;
	}
	uiRead = true;
	CCINIClass ui;
	CCFileClass file("UIMD.INI");
	if (file.Exists(false)) {
		ui.ReadCCFile(&file, false, false);
	}
	counterShow = ui.ReadBool("Sidebar", "WeedsCounter.Show", counterShow);
}

SideWeeds const * Player_Side()
{
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (player == nullptr || player->Type == nullptr || sides.empty()) {
		return nullptr;
	}
	int const side = player->Type->SideIndex;
	if (side < 0 || side >= SideClass::Array.Count) {
		return nullptr;
	}
	auto const found = sides.find(Upper(SideClass::Array.Items[side]->ID));
	return found != sides.end() ? &found->second : nullptr;
}

struct WeedSuper
{
	bool Use = false;
	int Amount = -1; // -1: [General] WeedCapacity
	bool StorageTimer = false;
	double Percentage = 0.9;
};
std::unordered_map<SuperWeaponTypeClass const *, WeedSuper> weedSupers;

WeedSuper const * Weed_Super(SuperClass const * super)
{
	if (!In_Series() || super == nullptr || super->Type == nullptr || super->Owner == nullptr
		|| super->Type->UseChargeDrain) {
		return nullptr;
	}
	auto const found = weedSupers.find(super->Type);
	return found != weedSupers.end() && found->second.Use ? &found->second : nullptr;
}

int Amount_Of(WeedSuper const & weeds)
{
	if (weeds.Amount >= 0) {
		return weeds.Amount;
	}
	return RulesClass::Instance != nullptr ? RulesClass::Instance->WeedCapacity : 0;
}

// The share of the amount the owner holds, 0 to 1.
double Weed_Share(SuperClass const * super, WeedSuper const & weeds)
{
	int const amount = Amount_Of(weeds);
	if (amount <= 0) {
		return 1.0;
	}
	double const share = static_cast<double>(super->Owner->OwnedWeed.GetTotalAmount()) / amount;
	return share >= 1.0 ? 1.0 : (share > 0.0 ? share : 0.0);
}

bool Is_Weeder(UnitClass const * unit)
{
	return In_Series() && unit != nullptr && unit->Type != nullptr && unit->Type->Weeder;
}

} // namespace

void Read_Weed_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char name[0x40] = {};
	if (ini->ReadString("CombatDamage", "VeinholeWarhead", "", name, sizeof(name)) > 0) {
		veinWarhead = Platform_Stricmp(name, "none") == 0 ? nullptr : WarheadTypeClass::FindOrAllocate(name);
	}
	for (int i = 0; i < SideClass::Array.Count; ++i) {
		char const * const section = SideClass::Array.Items[i]->ID;
		bool const offset = ini->Exists(section, "Sidebar.WeedsCounter.Offset");
		bool const color = ini->Exists(section, "Sidebar.WeedsCounter.Color");
		if (!offset && !color) {
			continue;
		}
		SideWeeds & side = sides[Upper(section)];
		char value[0x40] = {};
		if (offset && ini->ReadString(section, "Sidebar.WeedsCounter.Offset", "", value, sizeof(value)) > 0) {
			side.Offset.X = static_cast<int>(std::strtol(value, nullptr, 10));
			char const * const comma = std::strchr(value, ',');
			side.Offset.Y = comma != nullptr ? static_cast<int>(std::strtol(comma + 1, nullptr, 10)) : 0;
		}
		if (color && ini->ReadString(section, "Sidebar.WeedsCounter.Color", "", value, sizeof(value)) > 0) {
			int red = 0;
			int green = 0;
			int blue = 0;
			std::sscanf(value, "%d,%d,%d", &red, &green, &blue);
			side.HasColor = true;
			side.Color = ColorStruct{static_cast<unsigned char>(red), static_cast<unsigned char>(green),
				static_cast<unsigned char>(blue)};
		}
	}
}

void Update_Veinholes()
{
	if (In_Series()) {
		VeinholeMonsterClass::UpdateAllVeinholes();
	}
}

void Draw_Veinholes()
{
	if (In_Series()) {
		VeinholeMonsterClass::DrawAll();
	}
}

void Veinhole_Theater(int theater)
{
	if (In_Series()) {
		VeinholeMonsterClass::TheaterInit(theater);
	}
}

void Vein_Attack(AnimClass * anim)
{
	if (!In_Series() || anim == nullptr || anim->Type == nullptr || RulesClass::Instance == nullptr
		|| anim->Type != RulesClass::Instance->VeinAttack || veinWarhead == nullptr || !veinWarhead->Veinhole) {
		return;
	}
	CoordStruct at;
	anim->GetCoords(&at);
	CellStruct const position{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
	CellClass * const cell = MapClass::Instance.GetCellAt(position);
	if (cell == nullptr) {
		return;
	}
	// Gathered first: one that dies leaves the cell's list.
	std::vector<TechnoClass *> hit;
	for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) {
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0 || object->GetHeight() >= 6) {
			continue;
		}
		TechnoClass * const techno = static_cast<TechnoClass *>(object);
		if (techno->GetTechnoType() == nullptr || techno->GetTechnoType()->ImmuneToVeins || techno->HasAbility(8)) {
			continue;
		}
		hit.push_back(techno);
	}
	for (TechnoClass * const techno : hit) {
		int damage = RulesClass::Instance->VeinDamage;
		techno->ReceiveDamage(&damage, 0, veinWarhead, nullptr, false, false, nullptr);
	}
}

bool Harvest_Cell(UnitClass * unit, CellClass const * cell)
{
	if (unit == nullptr || cell == nullptr) {
		return false;
	}
	bool const roomy = !(unit->GetStoragePercentage() >= 1.0);
	if (Is_Weeder(unit)) {
		return roomy && cell->Land == LandType::Weeds && cell->OverlayData >= 0x30;
	}
	return unit->Type->Harvester && roomy && cell->Land == LandType::Tiberium;
}

bool Weeder_Docks(UnitClass const * unit)
{
	return Is_Weeder(unit);
}

void Weeder_Teleport(UnitClass * unit)
{
	if (!Is_Weeder(unit) || unit->Destination == nullptr
		|| !Platform_SameId(unit->Type->Locomotor, ClassIds::TeleportLocomotion)) {
		return;
	}
	unit->SetDestination(nullptr, true);
}

bool Weeds_Counted(int * weeds)
{
	if (!In_Series() || HouseClass::CurrentPlayer == nullptr) {
		return false;
	}
	Ensure_UI();
	if (!counterShow || !CCINIClass::INI_RA2MD.ReadBool("Phobos", "ShowWeedsCounter", true)) {
		return false;
	}
	*weeds = static_cast<int>(HouseClass::CurrentPlayer->OwnedWeed.GetTotalAmount());
	return true;
}

bool Weeds_Changed()
{
	int weeds = 0;
	return Weeds_Counted(&weeds) && weeds != shownWeeds;
}

void Draw_Weeds_Counter(unsigned normalColor)
{
	int weeds = 0;
	if (!Weeds_Counted(&weeds) || DSurface::Sidebar == nullptr) {
		return;
	}
	shownWeeds = weeds;
	char number[0x20];
	std::snprintf(number, sizeof(number), "%d", weeds);
	WideChar text[0x20] = {};
	for (int i = 0; number[i] != '\0' && i < 0x1F; ++i) {
		text[i] = static_cast<WideChar>(number[i]);
	}
	SideWeeds const * const side = Player_Side();
	Point2D const offset = side != nullptr ? side->Offset : Point2D{0, 0};
	unsigned const color = side != nullptr && side->HasColor
		? Drawing::RGB_To_Int(side->Color.R, side->Color.G, side->Color.B) : normalColor;
	// Where the harvester counter is by default (the documentation says
	// they overlap): 50 pixels right of the credits' centre.
	Point2D const position{DSurface::Sidebar->GetWidth() / 2 + 50 + offset.X, 2 + offset.Y};
	Point2D where;
	RectangleStruct bounds;
	Fancy_Text_Print_Wide(&where, text, DSurface::Sidebar, DSurface::Sidebar->GetRect(&bounds), &position, color, 0,
		0x4108);
}

void Read_Weed_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "UseWeeds") && !ini->Exists(section, "UseWeeds.Amount")
		&& !ini->Exists(section, "UseWeeds.StorageTimer") && !ini->Exists(section, "UseWeeds.ReadinessAnimationPercentage")) {
		return;
	}
	WeedSuper & weeds = weedSupers[type];
	weeds.Use = ini->ReadBool(section, "UseWeeds", weeds.Use);
	weeds.Amount = ini->ReadInteger(section, "UseWeeds.Amount", weeds.Amount);
	weeds.StorageTimer = ini->ReadBool(section, "UseWeeds.StorageTimer", weeds.StorageTimer);
	weeds.Percentage = ini->ReadDouble(section, "UseWeeds.ReadinessAnimationPercentage", weeds.Percentage);
}

int Weeds_Charge(SuperClass * super)
{
	WeedSuper const * const weeds = Weed_Super(super);
	if (weeds == nullptr) {
		return -1;
	}
	int const amount = Amount_Of(*weeds);
	StorageClass & held = super->Owner->OwnedWeed;
	if (held.GetTotalAmount() >= static_cast<float>(amount)) {
		// Taken, type by type, and the recharge timer run out: gamemd's
		// code makes the weapon ready.
		float left = static_cast<float>(amount);
		for (int i = 0; i < StorageClass::TiberiumCount && left > 0.0f; ++i) {
			left -= held.RemoveAmount(left, i);
		}
		super->RechargeTimer.StartTime = Unsorted::CurrentFrame;
		super->RechargeTimer.TimeLeft = 0;
		return -1;
	}
	int const stage = super->AnimStage();
	if (stage == super->CameoChargeState) {
		return 0;
	}
	super->CameoChargeState = stage;
	return 1;
}

int Weeds_Stage(SuperClass const * super)
{
	WeedSuper const * const weeds = Weed_Super(super);
	if (weeds == nullptr || !weeds->StorageTimer) {
		return -1;
	}
	int const stage = static_cast<int>(Weed_Share(super, *weeds) * 54.0);
	return stage >= 53 ? 53 : stage;
}

bool Weeds_Far(SuperClass const * super, bool far)
{
	WeedSuper const * const weeds = Weed_Super(super);
	if (weeds == nullptr) {
		return far;
	}
	return !super->IsReady && Weed_Share(super, *weeds) < weeds->Percentage;
}

bool Weeds_Near(SuperClass const * super, bool near)
{
	WeedSuper const * const weeds = Weed_Super(super);
	if (weeds == nullptr) {
		return near;
	}
	return super->IsReady || !(Weed_Share(super, *weeds) < weeds->Percentage);
}

void Reset_Weeds()
{
	weedSupers.clear();
	veinWarhead = nullptr;
	uiRead = false;
	counterShow = false;
	sides.clear();
	shownWeeds = -1;
}

} // namespace Delta4
} // namespace Library
