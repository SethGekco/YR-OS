// The sidebar's cameo order (BuildType::SortsBefore), its scroll buttons,
// its count of visible cameo slots and the select buttons' mouse-over
// slots and deleting destructor (wave 27, batch 20). Expected values by
// hand from the disassembly:
// - VisibleCameoSlots: (Bounds.Height - StripTop - (0x12 for a scenario
//   side other than 0, else 0x1A) + Bounds.Y - 7) / 50 (imul by
//   0x51EB851F, sar 4: toward zero), times 2.
// - UpdateScrollButtons: more cameos than slots (for the observer, four
//   times ObserverRowCount) enables both buttons, else disables them, each
//   only when GadgetClass::IsEnabled says the state differs.
// - SortsBefore: true for no second kind; two superweapons by recharge
//   time then name (wcscmp <= 0); two non-superweapons first by whether
//   each belongs to the player's side; then the groups superweapon,
//   ground, aircraft, naval (aircraft and naval asked only of unit and
//   aircraft types); in one group the lower tech level, the lower cost
//   (slot 33 with the player) and the names.
// - OnMouseEnter / OnMouseLeave: the tool tip delay saved and zeroed /
//   restored, IsMouseOver set / cleared, the strip flagged, a sidebar
//   redraw (mode 0: TacticalClass::Redrawing), both change flags.
// - ~SelectClass (deleting): GadgetClass's destructor, then the block
//   freed.
// VERIFIES 0x6A6610
// VERIFIES 0x6A8420
// VERIFIES 0x6AB990
// VERIFIES 0x6AB9E0
// VERIFIES 0x6AC430
// VERIFIES 0x6AC780
#include "aircrafttype/aircrafttypeclass.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A type whose slot 33 answers a set price.
template<class Base>
class Costed : public Base
{
public:
	explicit Costed(char const * id) : Base(id) {}
	int GetActualCost(HouseClass * house) const override
	{
		AskedHouse = house;
		return Price;
	}
	int Price = 0;
	mutable HouseClass * AskedHouse = nullptr;
};

struct Scene
{
	Scene()
	{
		ScenarioClass::Instance = &Scenario;
		TacticalClass::Instance = &Tactical;
	}
	ScenarioClass Scenario;
	TacticalClass Tactical{};
};

Scene & TheScene()
{
	static Scene * scene = new Scene; // never deleted
	return *scene;
}

void TestVisibleSlots()
{
	Scene & scene = TheScene();
	RectangleStruct const savedBounds = DSurface::SidebarBounds;
	int const savedTop = SidebarClass::StripTop;
	// 425 - 100 - 0x1A - 7 = 292: 5 rows of two.
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 425};
	SidebarClass::StripTop = 100;
	scene.Scenario.PlayerSideIndex = 0;
	Check("slots: side 0", SidebarClass::VisibleCameoSlots() == 10);
	// 425 - 100 - 0x12 - 7 = 300: 6 rows.
	scene.Scenario.PlayerSideIndex = 1;
	Check("slots: another side", SidebarClass::VisibleCameoSlots() == 12);
	// The top of the bounds is added: 415 + 10 gives 300 again.
	DSurface::SidebarBounds = RectangleStruct{0, 10, 168, 415};
	Check("slots: Y added", SidebarClass::VisibleCameoSlots() == 12);
	// Negative: 100 - 200 - 0x1A - 7 = -133, / 50 toward zero is -2.
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 100};
	SidebarClass::StripTop = 200;
	scene.Scenario.PlayerSideIndex = 0;
	Check("slots: toward zero", SidebarClass::VisibleCameoSlots() == -4);
	DSurface::SidebarBounds = savedBounds;
	SidebarClass::StripTop = savedTop;
}

void Set(GadgetClass & button, bool disabled)
{
	button.Disabled = disabled;
	button.NeedsRedraw = false;
}

void TestScrollButtons()
{
	Scene & scene = TheScene();
	SidebarClass & sidebar = TabClass::Instance;
	RectangleStruct const savedBounds = DSurface::SidebarBounds;
	int const savedTop = SidebarClass::StripTop;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	int const savedRows = SidebarClass::ObserverRowCount;
	int const savedTab = sidebar.ActiveTabIndex;
	// 10 slots.
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 425};
	SidebarClass::StripTop = 100;
	scene.Scenario.PlayerSideIndex = 0;
	HouseClass * const player = reinterpret_cast<HouseClass *>(0x1000);
	HouseClass * const observer = reinterpret_cast<HouseClass *>(0x2000);
	HouseClass::CurrentPlayer = player;
	HouseClass::Observer = observer;
	GadgetClass & up = InitialValues::g_b0b328;
	GadgetClass & down = InitialValues::g_b0b408;
	sidebar.ActiveTabIndex = 2;
	int const savedCount = sidebar.Tabs[2].CameoCount;

	// 11 cameos on the active tab: both enabled (both were disabled).
	sidebar.Tabs[2].CameoCount = 11;
	Set(up, true);
	Set(down, true);
	sidebar.SidebarClass::UpdateScrollButtons();
	Check("scroll: more, enabled", !up.Disabled && !down.Disabled && up.NeedsRedraw && down.NeedsRedraw);
	// Already enabled: left alone.
	Set(up, false);
	Set(down, false);
	sidebar.SidebarClass::UpdateScrollButtons();
	Check("scroll: more, already enabled", !up.Disabled && !down.Disabled && !up.NeedsRedraw && !down.NeedsRedraw);
	// 10 cameos (not more than the slots): disabled.
	sidebar.Tabs[2].CameoCount = 10;
	sidebar.SidebarClass::UpdateScrollButtons();
	Check("scroll: as many, disabled", up.Disabled && down.Disabled && up.NeedsRedraw && down.NeedsRedraw);
	Set(up, true);
	Set(down, false);
	sidebar.SidebarClass::UpdateScrollButtons();
	Check("scroll: each by its own state", up.Disabled && down.Disabled && !up.NeedsRedraw && down.NeedsRedraw);
	// Another tab is not looked at.
	sidebar.Tabs[1].CameoCount = 50;
	Set(up, true);
	Set(down, true);
	sidebar.SidebarClass::UpdateScrollButtons();
	Check("scroll: the active tab only", up.Disabled && down.Disabled);

	// The observer: four times the rows against the slots, the tab not
	// looked at.
	HouseClass::CurrentPlayer = observer;
	sidebar.Tabs[2].CameoCount = 99;
	SidebarClass::ObserverRowCount = 3; // 12 > 10
	sidebar.SidebarClass::UpdateScrollButtons();
	Check("scroll: observer, 12 > 10", !up.Disabled && !down.Disabled);
	SidebarClass::ObserverRowCount = 2; // 8
	sidebar.SidebarClass::UpdateScrollButtons();
	Check("scroll: observer, 8", up.Disabled && down.Disabled);

	Set(up, false);
	Set(down, false);
	sidebar.Tabs[1].CameoCount = 0;
	sidebar.Tabs[2].CameoCount = savedCount;
	sidebar.ActiveTabIndex = savedTab;
	SidebarClass::ObserverRowCount = savedRows;
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
	DSurface::SidebarBounds = savedBounds;
	SidebarClass::StripTop = savedTop;
}

void TestSortsBefore()
{
	TheScene();
	if (RulesClass::Instance == nullptr) {
		RulesClass::Instance = new RulesClass; // never deleted
	}
	HouseTypeClass & country = *new HouseTypeClass("W27B20C"); // never deleted
	country.SideIndex = 1;
	HouseClass * const player = new HouseClass(); // never deleted
	player->Type = &country;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player;

	auto unit = [](char const * id, int side, int tech, int price, wchar_t const *) {
		auto * type = new Costed<UnitTypeClass>(id); // never deleted
		type->AIBasePlanningSide = side;
		type->TechLevel = tech;
		type->Price = price;
		return type;
	};
	auto & tank = *unit("W27B20_TANK", 1, 5, 700, nullptr);
	tank.UIName = u"Tank";
	auto & other = *unit("W27B20_OTHER", 2, 1, 100, nullptr); // another side's
	other.UIName = u"Aaa";
	auto & cheap = *unit("W27B20_CHEAP", 1, 5, 500, nullptr);
	cheap.UIName = u"Zzz";
	auto & low = *unit("W27B20_LOW", 1, 4, 900, nullptr);
	low.UIName = u"Zzz";
	auto & twin = *unit("W27B20_TWIN", 1, 5, 700, nullptr);
	twin.UIName = u"Tank";
	auto & later = *unit("W27B20_LATER", 1, 5, 700, nullptr);
	later.UIName = u"Tbnk";
	auto & boat = *unit("W27B20_BOAT", 1, 1, 100, nullptr);
	boat.Naval = true;
	boat.UIName = u"Boat";
	auto & hover = *unit("W27B20_HOVER", 1, 9, 900, nullptr); // aircraft and naval
	hover.ConsideredAircraft = true;
	hover.Naval = true;
	hover.UIName = u"Hover";
	auto & jet = *new Costed<AircraftTypeClass>("W27B20_JET"); // never deleted
	jet.AIBasePlanningSide = 1;
	jet.TechLevel = 1;
	jet.ConsideredAircraft = true;
	jet.UIName = u"Jet";
	auto & frogman = *new Costed<InfantryTypeClass>("W27B20_FROG"); // never deleted
	frogman.AIBasePlanningSide = 1;
	frogman.TechLevel = 9;
	frogman.Naval = true; // not asked of an infantry type
	frogman.UIName = u"Frog";

	SuperWeaponTypeClass & nuke = *new SuperWeaponTypeClass; // never deleted
	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass;
	SuperWeaponTypeClass & spy = *new SuperWeaponTypeClass;
	nuke.RechargeTime = 9000;
	nuke.UIName = u"Nuke";
	storm.RechargeTime = 9000;
	storm.UIName = u"Storm";
	spy.RechargeTime = 100;
	spy.UIName = u"Spy";
	int const supers = SuperWeaponTypeClass::Array.Count;
	SuperWeaponTypeClass::Array.AddItem(&nuke);
	SuperWeaponTypeClass::Array.AddItem(&storm);
	SuperWeaponTypeClass::Array.AddItem(&spy);
	int const iNuke = supers;
	int const iStorm = supers + 1;
	int const iSpy = supers + 2;

	AbstractType const U = AbstractType::UnitType;
	AbstractType const A = AbstractType::AircraftType;
	AbstractType const I = AbstractType::InfantryType;
	auto sorts = [](AbstractType k1, int i1, AbstractType k2, int i2) {
		return BuildType::SortsBefore(k1, i1, k2, i2);
	};

	// No second kind: true, whatever the first.
	Check("sort: none second", sorts(U, tank.ArrayIndex, AbstractType::None, 0));
	Check("sort: none second after a superweapon", sorts(AbstractType::Super, iNuke, AbstractType::None, 0));

	// Superweapons (all three kinds): recharge time, then the names.
	Check("sort: shorter recharge first", sorts(AbstractType::Special, iSpy, AbstractType::Super, iNuke));
	Check("sort: longer recharge after", !sorts(AbstractType::SuperWeaponType, iNuke, AbstractType::Special, iSpy));
	Check("sort: same recharge, names", sorts(AbstractType::Super, iNuke, AbstractType::Super, iStorm)
		&& !sorts(AbstractType::Super, iStorm, AbstractType::Super, iNuke));
	Check("sort: same names: true", sorts(AbstractType::Super, iNuke, AbstractType::Super, iNuke));

	// A superweapon before any other cameo, and the other way round.
	Check("sort: superweapon before a unit", sorts(AbstractType::Super, iNuke, U, other.ArrayIndex));
	Check("sort: superweapon before an aircraft", sorts(AbstractType::Super, iNuke, A, jet.ArrayIndex));
	Check("sort: ground after a superweapon", !sorts(U, tank.ArrayIndex, AbstractType::Super, iNuke));
	Check("sort: aircraft after a superweapon", !sorts(A, jet.ArrayIndex, AbstractType::Special, iSpy));
	Check("sort: naval after a superweapon", !sorts(U, boat.ArrayIndex, AbstractType::Super, iNuke));
	Check("sort: the side not asked with a superweapon", !sorts(U, other.ArrayIndex, AbstractType::Super, iNuke));

	// The player's side first (the side asked before the groups).
	Check("sort: own side first", sorts(U, tank.ArrayIndex, U, other.ArrayIndex));
	Check("sort: other side after", !sorts(U, other.ArrayIndex, U, tank.ArrayIndex));
	Check("sort: own side first across groups", sorts(A, jet.ArrayIndex, U, other.ArrayIndex));

	// Groups: ground, aircraft, naval.
	Check("sort: ground before aircraft", sorts(U, tank.ArrayIndex, A, jet.ArrayIndex));
	Check("sort: ground before naval", sorts(U, tank.ArrayIndex, U, boat.ArrayIndex));
	Check("sort: aircraft after ground", !sorts(A, jet.ArrayIndex, U, tank.ArrayIndex));
	Check("sort: aircraft before naval", sorts(A, jet.ArrayIndex, U, boat.ArrayIndex));
	Check("sort: naval after ground", !sorts(U, boat.ArrayIndex, U, tank.ArrayIndex));
	Check("sort: naval after aircraft", !sorts(U, boat.ArrayIndex, A, jet.ArrayIndex));
	// A naval infantry type is ground (Naval not asked of it).
	Check("sort: naval infantry is ground", sorts(I, frogman.ArrayIndex, U, boat.ArrayIndex)
		&& !sorts(U, boat.ArrayIndex, I, frogman.ArrayIndex));
	// Aircraft and naval at once counts as aircraft first: before a boat,
	// after a tank, and against an aircraft by tech level.
	Check("sort: aircraft-and-naval before naval", sorts(U, hover.ArrayIndex, U, boat.ArrayIndex));
	Check("sort: aircraft-and-naval after ground", !sorts(U, hover.ArrayIndex, U, tank.ArrayIndex));
	Check("sort: aircraft-and-naval vs aircraft by tech", !sorts(U, hover.ArrayIndex, A, jet.ArrayIndex));
	Check("sort: aircraft vs aircraft-and-naval, naval second: true", sorts(A, jet.ArrayIndex, U, hover.ArrayIndex));

	// One group: tech level, then cost (asked with the player), then names.
	Check("sort: lower tech first", sorts(U, low.ArrayIndex, U, tank.ArrayIndex));
	Check("sort: higher tech after", !sorts(U, tank.ArrayIndex, U, low.ArrayIndex));
	tank.AskedHouse = nullptr;
	Check("sort: cheaper first", sorts(U, cheap.ArrayIndex, U, tank.ArrayIndex));
	Check("sort: cost asked with the player", tank.AskedHouse == player && cheap.AskedHouse == player);
	Check("sort: dearer after", !sorts(U, tank.ArrayIndex, U, cheap.ArrayIndex));
	Check("sort: same cost, names", sorts(U, tank.ArrayIndex, U, later.ArrayIndex)
		&& !sorts(U, later.ArrayIndex, U, tank.ArrayIndex));
	Check("sort: all the same: true", sorts(U, tank.ArrayIndex, U, twin.ArrayIndex)
		&& sorts(U, twin.ArrayIndex, U, tank.ArrayIndex));

	SuperWeaponTypeClass::Array.Count = supers;
	HouseClass::CurrentPlayer = savedPlayer;
}

void TestSelectButtons()
{
	Scene & scene = TheScene();
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager tips;
	ToolTipManager::GameInstance = &tips;
	SidebarClass & sidebar = TabClass::Instance;
	SelectClass button;
	button.Strip = &sidebar.Tabs[0];

	tips.ToolTipDelay = 500;
	tips.LastToolTipDelay = 7;
	button.IsMouseOver = false;
	button.Strip->NeedsRedraw = false;
	scene.Tactical.Redrawing = false;
	SidebarClass::CameosChanged = false;
	SidebarClass::ActiveStripChanged = false;
	button.SelectClass::OnMouseEnter();
	Check("enter: the delay saved and zeroed", tips.LastToolTipDelay == 500 && tips.ToolTipDelay == 0);
	Check("enter: over, the strip flagged", button.IsMouseOver && button.Strip->NeedsRedraw);
	Check("enter: redraw, flags", scene.Tactical.Redrawing && SidebarClass::CameosChanged
		&& SidebarClass::ActiveStripChanged);

	tips.ToolTipDelay = 3;
	button.Strip->NeedsRedraw = false;
	scene.Tactical.Redrawing = false;
	SidebarClass::CameosChanged = false;
	SidebarClass::ActiveStripChanged = false;
	button.SelectClass::OnMouseLeave();
	Check("leave: the delay restored", tips.ToolTipDelay == 500 && tips.LastToolTipDelay == 500);
	Check("leave: not over, the strip flagged", !button.IsMouseOver && button.Strip->NeedsRedraw);
	Check("leave: redraw, flags", scene.Tactical.Redrawing && SidebarClass::CameosChanged
		&& SidebarClass::ActiveStripChanged);
	button.Strip->NeedsRedraw = false;
	button.Strip = nullptr;
	ToolTipManager::GameInstance = savedTips;

	// The deleting destructor: GadgetClass's (the focus and the stuck
	// button given up), then freed.
	SelectClass * const made = new SelectClass;
	GadgetClass * const savedFocus = GadgetClass::Focused;
	GadgetClass * const savedStuck = GadgetClass::StuckOn;
	GadgetClass::Focused = made;
	GadgetClass::StuckOn = made;
	GadgetClass * const asGadget = made;
	delete asGadget;
	Check("delete: focus and stuck button given up", GadgetClass::Focused == nullptr && GadgetClass::StuckOn == nullptr);
	GadgetClass::Focused = savedFocus;
	GadgetClass::StuckOn = savedStuck;
}

} // namespace

int main()
{
	TestVisibleSlots();
	TestScrollButtons();
	TestSortsBefore();
	TestSelectButtons();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
