// Library Gamma 3 (Ares 0.3), the Whiteboy fix: a sidebar tab lists any
// number of cameos (gamma3sidebar.cpp; StripClass::AddCameo, AddUnique,
// Recalc, Flash_Cameo, Set_Factory, Init_Clear; the load's cut). On the
// wave 10a world, as the strip recalc test (w18g): the strips show 4 rows.
// Superweapon cameos, their types' recharge times falling with the index,
// so each new one goes first and the list moves down through the 75th.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "display/displayclass.h"
#include "event/eventclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/gamma3.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

int const Frame = 77;
int const Many = 100;

HouseClass * player = nullptr;
SuperWeaponTypeClass * types[Many];

// Every strip empty and quiet, tab 3 showing.
void Calm()
{
	TabClass & tab = TabClass::Instance;
	for (int k = 0; k < 4; ++k) {
		StripClass & strip = tab.Tabs[k];
		strip.Index = k;
		strip.AllowedToDraw = false;
		strip.NeedsRedraw = false;
		strip.TopRowIndex = 0;
		strip.Init_Clear();
		SidebarClass::TabButtons[k].IsOn = false;
		SidebarClass::TabButtons[k].GadgetClass::Enable();
	}
	tab.ActiveTabIndex = 3;
	tab.unknown_5394 = 0;
	tab.unknown_5398 = 0;
	tab.unknown_53A0 = 0;
	SidebarClass::CameosChanged = false;
	TacticalClass::Instance->Redrawing = false;
	for (int i = 0; i < 240; ++i) {
		DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[i]);
	}
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
}

// Superweapons 0 .. count - 1 added in order.
int AddAll(StripClass & strip, int count)
{
	int added = 0;
	for (int i = 0; i < count; ++i) {
		added += strip.AddUnique(AbstractType::Special, i) ? 1 : 0;
	}
	return added;
}

// The list from slot 0: `count` - 1 down to 0 (the latest first), less
// the indices in `gone`.
bool Falling(StripClass const & strip, int count, std::vector<int> const & gone = {})
{
	std::vector<int> want;
	for (int i = count - 1; i >= 0; --i) {
		bool kept = true;
		for (int g : gone) {
			kept = kept && g != i;
		}
		if (kept) {
			want.push_back(i);
		}
	}
	if (strip.CameoCount != static_cast<int>(want.size())) {
		return false;
	}
	for (int k = 0; k < strip.CameoCount; ++k) {
		BuildType const & cameo = Library::Gamma3::Cameo_Read(strip, k);
		if (cameo.ItemType != AbstractType::Special || cameo.ItemIndex != want[static_cast<std::size_t>(k)]) {
			return false;
		}
	}
	return true;
}

// The player's superweapons 0 .. Many - 1, present unless named.
struct Supers
{
	explicit Supers(std::vector<int> const & absent)
	{
		for (int i = 0; i < Many; ++i) {
			Items[i] = &Storage[i];
			Storage[i].IsPresent = true;
		}
		for (int i : absent) {
			Storage[i].IsPresent = false;
		}
	}
	SuperClass Storage[Many];
	SuperClass * Items[Many];
};

void TestGamemd()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Calm();
	StripClass & strip = TabClass::Instance.Tabs[3];
	Check("gamma2: 75 listed", AddAll(strip, 75) == 75 && strip.CameoCount == 75 && strip.Cameos[0].ItemIndex == 74);
	// Past 75 gamemd writes past the array; the count alone is tried.
	strip.CameoCount = 76;
	strip.NeedsRedraw = false;
	Check("gamma2: more than 75 listed, refused", !strip.AddUnique(AbstractType::Special, 80) && strip.CameoCount == 76
		&& !strip.NeedsRedraw);
	Check("gamma2: unbounded off, the flash looks at 75", !Library::Gamma3::Cameos_Unbounded()
		&& Library::Gamma3::Flash_Bound(strip) == 75);
	Calm();
}

void TestList()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Calm();
	StripClass & strip = TabClass::Instance.Tabs[3];
	Check("gamma3: unbounded", Library::Gamma3::Cameos_Unbounded());
	Check("gamma3: all 100 listed", AddAll(strip, Many) == Many && strip.CameoCount == Many && strip.NeedsRedraw);
	Check("gamma3: in order through the 75th", Falling(strip, Many));
	Check("gamma3: the first 75 in the strip's own slots", strip.Cameos[0].ItemIndex == Many - 1
		&& strip.Cameos[74].ItemIndex == Many - 75);
	strip.NeedsRedraw = false;
	Check("gamma3: one past the 75th listed already", !strip.AddUnique(AbstractType::Special, 3)
		&& strip.CameoCount == Many && !strip.NeedsRedraw);
	Check("gamma3: the flash looks at the whole list", Library::Gamma3::Flash_Bound(strip) == Many);

	// The flash and the factory of a cameo past the 75th (slot 96 holds
	// superweapon 3).
	strip.Flash_Cameo(3, 30);
	Check("gamma3: a flash past the 75th", Library::Gamma3::Cameo_Read(strip, 96).FlashEndFrame == Frame + 30);
	alignas(FactoryClass) static unsigned char storage[sizeof(FactoryClass)];
	FactoryClass * const factory = reinterpret_cast<FactoryClass *>(storage); // only its address is kept
	Check("gamma3: a factory set past the 75th", strip.Set_Factory(factory, AbstractType::Special, 3)
		&& Library::Gamma3::Cameo_Read(strip, 96).CurrentFactory == factory);
	Library::Gamma3::Cameo(strip, 96).CurrentFactory = nullptr;

	// Recalc drops the absent ones before and past the 75th; the rest move
	// up through the strip's slots and the list.
	{
		Supers supers({90, 50, 3, 0});
		LentArray<SuperClass *> lent(player->Supers, supers.Items, Many);
		Check("gamma3: recalc drops before and past the 75th", strip.Recalc()
			&& Falling(strip, Many, {90, 50, 3, 0}));
		BuildType const & freed = Library::Gamma3::Cameo_Read(strip, Many - 1);
		Check("gamma3: the freed last slot emptied", freed.ItemType == AbstractType::None && freed.ItemIndex == 0);
		Check("gamma3: no events", EventClass::OutList.Count == 0);
	}

	// Init_Clear forgets the list past the 75th.
	strip.Init_Clear();
	Check("gamma3: cleared", strip.CameoCount == 0
		&& Library::Gamma3::Cameo_Read(strip, 80).ItemType == AbstractType::None);
	Calm();
}

void TestLoad()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma3);
	Calm();
	StripClass & strip = TabClass::Instance.Tabs[3];
	AddAll(strip, 90);
	// A loaded game: the count from the image, the list past the 75th not
	// there; without a player nothing is listed again.
	HouseClass * const saved = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	Library::Gamma3::Cameos_After_Load();
	HouseClass::CurrentPlayer = saved;
	Check("load: the count cut at 75, the rest forgotten", strip.CameoCount == 75
		&& Library::Gamma3::Cameo_Read(strip, 75).ItemType == AbstractType::None
		&& strip.Cameos[0].ItemIndex == 89 && strip.Cameos[74].ItemIndex == 15);
	Library::Clear();
	Check("load: Clear forgets the list", Library::Gamma3::Cameo_Read(strip, 75).ItemType == AbstractType::None);
	Calm();
}

} // namespace

int main()
{
	static World theWorld;
	RulesToTheEnd();
	Unsorted::CurrentFrame = Frame;
	theWorld.Scenario.PlayerSideIndex = 0;
	SessionClass::Instance.GameMode = 0;

	RectangleStruct const savedSidebar = DSurface::SidebarBounds;
	DSurface::SidebarBounds = RectangleStruct{640, 0, 168, 400};
	int const savedTop = SidebarClass::StripTop;
	SidebarClass::StripTop = 167;

	auto * const country = new HouseTypeClass; // kept with the world
	player = new HouseClass;
	player->Type = country;
	player->ArrayIndex = 2;
	player->IsInPlayerControl = true;
	HouseClass::CurrentPlayer = player;
	HouseClass::Observer = nullptr;

	// The superweapon types, recharge falling with the index (kept).
	for (int i = 0; i < Many; ++i) {
		char name[16];
		std::snprintf(name, sizeof(name), "G3SB%d", i);
		types[i] = new SuperWeaponTypeClass(name);
		types[i]->RechargeTime = 1000 - i;
	}
	LentArray<SuperWeaponTypeClass *> lentTypes(SuperWeaponTypeClass::Array, types, Many);

	TestGamemd();
	TestList();
	TestLoad();

	Library::Clear();
	DSurface::SidebarBounds = savedSidebar;
	SidebarClass::StripTop = savedTop;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
