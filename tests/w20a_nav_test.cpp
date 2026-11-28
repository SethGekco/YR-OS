// The selection commands of UICmnds.cpp that wave 19b left as seams (wave
// 20a), on the wave 10a world: the type selection's key down and key up
// (0x732CA0, 0x732CC0), the combatant selection (0x732280) and its test
// (0x7325C0), the health and veterancy navigation (0x733380, 0x7336C0) and
// their helpers: the player's living unit test (0x7335F0), the drawn
// technos a filter takes (0x731F70), the selected technos (0x732050) and
// the navigation message (0x731D90).
//
// Expected values by hand from the disassembly. The objects are recorders
// (as in w18u_typeselect_test): their answer to CanBeSelectedNow (slot 79)
// is the test's, Select (slot 83) puts one into the selection and Deselect
// (slot 84) takes it out, each counted. The string table holds the
// messages' labels with texts of the test's own (the formats keep the
// executable's arguments: count, name and worth for MSG:UnitsWorth, the
// name for MSG:NoUnitsSel), so each message line can be read whole.
// VERIFIES 0x732CA0
// VERIFIES 0x732CC0
// VERIFIES 0x7325C0
// VERIFIES 0x732280
// VERIFIES 0x7335F0
// VERIFIES 0x731F70
// VERIFIES 0x732050
// VERIFIES 0x731D90
// VERIFIES 0x733380
// VERIFIES 0x7336C0
#include "w10a_world.h"

#include "runtime/fixes.h"
#include "bitfont/bitfont.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/typeselecting.h"
#include "game/uicommands.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/time.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "unittype/unittypeclass.h"
#include "w15a_ownedfont.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

using namespace W10a;

namespace {

bool SameText(WideChar const * left, char const * right)
{
	if (left == nullptr) {
		return false;
	}
	while (*left != 0 && *left == static_cast<WideChar>(static_cast<unsigned char>(*right))) {
		++left;
		++right;
	}
	return *left == static_cast<WideChar>(static_cast<unsigned char>(*right));
}

bool SameWide(WideChar const * left, char16_t const * right)
{
	if (left == nullptr) {
		return false;
	}
	for (int i = 0;; ++i) {
		if (left[i] != right[i]) {
			return false;
		}
		if (left[i] == 0) {
			return true;
		}
	}
}

// What the selection code asks of a techno and does to it.
template<class Base>
struct Recorder : Base
{
	using Base::Base;

	bool CanBeSelectedNow() const override { return Selectable; }
	bool Select() override
	{
		++Selects;
		if (!this->IsSelected) {
			this->IsSelected = true;
			ObjectClass * const self = this;
			ObjectClass::CurrentObjects.AddItem(self);
		}
		return true;
	}
	void Deselect() override
	{
		++Deselects;
		this->IsSelected = false;
		ObjectClass * const self = this;
		int const index = ObjectClass::CurrentObjects.FindItemIndex(self);
		if (index >= 0) {
			ObjectClass::CurrentObjects.RemoveItem(index);
		}
	}

	void Forget()
	{
		Selectable = true;
		Selects = Deselects = 0;
		this->IsSelected = false;
	}

	bool Selectable = true;
	int Selects = 0;
	int Deselects = 0;
};

using Pick = Recorder<FakeFoot>;          // a techno (kind Unit)
using Structure = Recorder<FakeBuilding>; // a building
using Thing = Recorder<FakeObject>;       // not a techno (kind Terrain)

// The message lines (as w18u_typeselect_test) and the string table.
struct Lines
{
	Lines()
	{
		static std::vector<unsigned short> symbols(0x10000, 1);
		static unsigned char bitmaps[32] = {4};
		static BitFont::InternalData data{};
		data.SymbolDataSize = 1;
		data.SymbolTable = symbols.data();
		data.Bitmaps = bitmaps;
		W15aFont::Own(font, data, sizeof bitmaps);
		font.DefaultGlyph = nullptr;
		font.LineHeight = 10;
		font.TabWidth = 8;
		font.CharSpacing = 1;
		savedFont = BitFont::Instance;
		BitFont::Instance = &font;
		savedLabels = StringTable::Labels;
		savedValues = StringTable::Values;
		savedExtra = StringTable::ExtraValues;
		savedLabelCount = StringTable::LabelCount;
		savedValueCount = StringTable::ValueCount;
		savedLoaded = StringTable::IsLoaded;
		Load();
		Clear();
	}
	~Lines()
	{
		Clear();
		BitFont::Instance = savedFont;
		StringTable::Labels = savedLabels;
		StringTable::Values = savedValues;
		StringTable::ExtraValues = savedExtra;
		StringTable::LabelCount = savedLabelCount;
		StringTable::ValueCount = savedValueCount;
		StringTable::IsLoaded = savedLoaded;
	}

	// The labels sorted as _stricmp sorts them (the table's bsearch).
	void Load()
	{
		struct Entry
		{
			char const * Label;
			char16_t const * Text;
		};
		std::vector<Entry> entries = {
			{"MSG:NothingSelected", u"Nothing selected"},
			{"MSG:SelAcrossMap", u"Across the map"},
			{"MSG:SelAcrossScreen", u"Across the screen"},
			{"MSG:NavEmpty", u"Nothing to navigate"},
			{"MSG:NoUnitsSel", u"No %s units"},
			{"MSG:UnitsWorth", u"%d %s worth %d"},
			{"MSG:Critical", u"Critical"},
			{"MSG:HeavilyDamaged", u"Heavily damaged"},
			{"MSG:Healthy", u"Healthy"},
			{"MSG:Mixed", u"Mixed"},
			{"MSG:Elite", u"Elite"},
			{"MSG:Veteran", u"Veteran"},
			{"MSG:LittleExperience", u"Little experience"},
		};
		auto const lower = [](char const * left, char const * right) {
			for (;; ++left, ++right) {
				int const l = std::tolower(static_cast<unsigned char>(*left));
				int const r = std::tolower(static_cast<unsigned char>(*right));
				if (l != r || l == 0) {
					return l < r;
				}
			}
		};
		std::sort(entries.begin(), entries.end(),
			[&](Entry const & left, Entry const & right) { return lower(left.Label, right.Label); });
		int const count = static_cast<int>(entries.size());
		labels.assign(static_cast<std::size_t>(count), CSFLabel{});
		values.clear();
		texts.assign(static_cast<std::size_t>(count), std::vector<WideChar>{});
		extras.assign(static_cast<std::size_t>(count), nullptr);
		for (int i = 0; i < count; ++i) {
			std::strcpy(labels[i].Name, entries[i].Label);
			labels[i].NumValues = 1;
			labels[i].FirstValueIndex = i;
			for (char16_t const * c = entries[i].Text;; ++c) {
				texts[i].push_back(static_cast<WideChar>(*c));
				if (*c == 0) {
					break;
				}
			}
		}
		for (std::vector<WideChar> & text : texts) {
			values.push_back(text.data());
		}
		StringTable::Labels = labels.data();
		StringTable::Values = values.data();
		StringTable::ExtraValues = extras.data();
		StringTable::LabelCount = count;
		StringTable::ValueCount = count;
		StringTable::IsLoaded = true;
	}

	static void Clear() { MessageListClass::Instance.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400); }
	static TextLabelClass * Line(int index)
	{
		TextLabelClass * label = MessageListClass::Instance.MessageList;
		while (label != nullptr && index-- > 0) {
			label = static_cast<TextLabelClass *>(label->GetNext());
		}
		return label;
	}
	static int Count()
	{
		int count = 0;
		while (Line(count) != nullptr) {
			++count;
		}
		return count;
	}
	// One line saying `text` in colour scheme `scheme`.
	static bool Only(char const * text, int scheme = 6)
	{
		return Count() == 1 && SameText(Line(0)->Text, text) && Line(0)->ColorSchemeIndex == scheme;
	}

	BitFont font;
	BitFont * savedFont = nullptr;
	std::vector<CSFLabel> labels;
	std::vector<WideChar *> values;
	std::vector<std::vector<WideChar>> texts;
	std::vector<char *> extras;
	CSFLabel * savedLabels = nullptr;
	WideChar ** savedValues = nullptr;
	char ** savedExtra = nullptr;
	int savedLabelCount = 0;
	int savedValueCount = 0;
	bool savedLoaded = false;
};

struct Scene
{
	Scene()
	{
		country.CostInfantryMult = 1.5f; // the infantry's 100 is worth 150
		player = new HouseClass; // kept: the executable's houses live on
		player->ArrayIndex = 2;
		player->IsInPlayerControl = true;
		player->ColorSchemeIndex = 6;
		player->Type = &country;
		enemy = new HouseClass;
		enemy->ArrayIndex = 3;
		enemy->Type = &country;
		ally = new HouseClass; // in the player's control, not the player
		ally->ArrayIndex = 4;
		ally->IsInPlayerControl = true;
		ally->Type = &country;
		HouseClass::CurrentPlayer = player;

		std::strcpy(type.ID, "TESTER");
		std::strcpy(vehicleType.ID, "HAULER");
		std::strcpy(yardType.ID, "YARD");
		type.Cost = 100;
		type.Strength = 100;
		type.IsSelectableCombatant = true;
		vehicleType.Cost = 200;
		vehicleType.Strength = 100;
		vehicleType.IsSelectableCombatant = false; // not a combatant
		yardType.Strength = 100;
		yardType.IsSelectableCombatant = true; // but a building
		yardType.Shape = Foundation::_1x1;
		for (Pick * pick : All()) {
			pick->TypePtr = &type;
			pick->Owner = player;
			pick->IsAlive = true;
			pick->InLimbo = false;
			pick->Health = 100;
		}
		theirs.Owner = enemy;
		friendly.Owner = ally;
		dead.IsAlive = false;
		vehicle.TypePtr = &vehicleType;
		thing.TypePtr = &type;
		thing.Owner = player;
		thing.IsAlive = true;
		yard.Owner = player;
		yard.IsAlive = true;
		yard.Type = &yardType;
		yard.Health = 100;
	}

	~Scene()
	{
		ObjectClass::CurrentObjects.Clear();
		TacticalClass::Instance->SelectableCount = 0;
		for (TacticalSelectableStruct & entry : TacticalClass::TacticalSelectables) {
			entry = TacticalSelectableStruct{};
		}
		HouseClass::CurrentPlayer = nullptr;
		Retire(yard);
	}

	std::vector<Pick *> All() { return {&mine, &mine2, &vehicle, &far, &theirs, &dead, &friendly}; }

	void Fresh()
	{
		for (Pick * pick : All()) {
			pick->Forget();
		}
		thing.Forget();
		yard.Forget();
		ObjectClass::CurrentObjects.Clear();
		Drawn({});
		HouseClass::CurrentPlayer = player;
		SessionClass::Instance.GameMode = 0;
		SessionClass::Instance.MultiplayerObserver = 0;
		Game::TypeSelecting = false;
		Game::TypeSelectWholeMap = false;
		Game::LastSelectionCommand = 0;
		Game::SelectionCommandFlag = true;
		Game::DeleteCommandSelection();
		Game::LastHealthLevel = -1;
		Game::LastVeterancyLevel = -1;
		Lines::Clear();
	}

	// The objects drawn this frame.
	static void Drawn(std::initializer_list<ObjectClass *> objects)
	{
		int count = 0;
		for (ObjectClass * object : objects) {
			TacticalClass::TacticalSelectables[count++] = TacticalSelectableStruct{object, 0, 0};
		}
		TacticalClass::Instance->SelectableCount = count;
	}

	// Into the selection without being asked.
	static void Selected(std::initializer_list<ObjectClass *> objects)
	{
		for (ObjectClass * object : objects) {
			object->IsSelected = true;
			ObjectClass::CurrentObjects.AddItem(object);
		}
	}

	// Whether the selection is exactly `objects`, in that order.
	static bool Selection(std::initializer_list<ObjectClass *> objects)
	{
		if (ObjectClass::CurrentObjects.Count != static_cast<int>(objects.size())) {
			return false;
		}
		int i = 0;
		for (ObjectClass * object : objects) {
			if (ObjectClass::CurrentObjects.Items[i++] != object) {
				return false;
			}
		}
		return true;
	}

	HouseTypeClass country;
	HouseClass * player = nullptr;
	HouseClass * enemy = nullptr;
	HouseClass * ally = nullptr;
	InfantryTypeClass type;
	UnitTypeClass vehicleType;
	BuildingTypeClass yardType;
	Pick mine;
	Pick mine2;
	Pick vehicle;  // of vehicleType: not a combatant
	Pick far;      // never drawn
	Pick theirs;   // the enemy's
	Pick dead;
	Pick friendly; // the ally's
	Thing thing{AbstractType::Terrain};
	Structure yard;
};

Scene * scene = nullptr;

// Whether `list` holds exactly `objects`, in that order.
bool Holds(DynamicVectorClass<ObjectClass *> const * list, std::initializer_list<ObjectClass *> objects)
{
	if (list == nullptr || list->Count != static_cast<int>(objects.size())) {
		return false;
	}
	int i = 0;
	for (ObjectClass * object : objects) {
		if (list->Items[i++] != object) {
			return false;
		}
	}
	return true;
}

int filterCalls = 0;
int filterParameter = 0;

bool Everything(TechnoClass * techno, int parameter)
{
	(void)techno;
	++filterCalls;
	filterParameter = parameter;
	return true;
}

void TestTypeSelectKeys()
{
	Scene & s = *scene;
	s.Fresh();

	// Key down: the clock read once, while not selecting already.
	unsigned const before = Platform_TimeGetTime();
	Game::BeginTypeSelect();
	unsigned const after = Platform_TimeGetTime();
	Check("begin: selecting", Game::TypeSelecting);
	Check("begin: the time taken", before <= Game::TypeSelectTime && Game::TypeSelectTime <= after);
	Game::TypeSelectTime = 12345;
	Game::BeginTypeSelect();
	Check("begin again: the first time kept", Game::TypeSelecting && Game::TypeSelectTime == 12345);

	// Key up within half a second: the type selection runs and the sidebar
	// is redrawn.
	s.Fresh();
	Scene::Drawn({&s.mine, &s.mine2});
	Scene::Selected({&s.mine});
	Game::TypeSelecting = true;
	Game::TypeSelectTime = Platform_TimeGetTime();
	TacticalClass::Instance->Redrawing = false;
	unsigned char const redraws = MapClass::Instance.Redraws;
	Game::EndTypeSelect();
	Check("end, quick: no longer selecting", !Game::TypeSelecting);
	Check("end, quick: the type selected on the screen", s.mine2.Selects == 1
		&& Scene::Selection({&s.mine, &s.mine2}) && Lines::Only("Across the screen"));
	Check("end, quick: TypeSelect's command", Game::LastSelectionCommand == 2 && !Game::SelectionCommandFlag);
	Check("end, quick: the sidebar redrawn", TacticalClass::Instance->Redrawing
		&& MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1));

	// Held longer (either way round the clock): only the flag.
	for (int sign : {1, -1}) {
		s.Fresh();
		Scene::Drawn({&s.mine, &s.mine2});
		Scene::Selected({&s.mine});
		Game::TypeSelecting = true;
		Game::TypeSelectTime = Platform_TimeGetTime() - static_cast<unsigned>(sign * 10000);
		unsigned char const held = MapClass::Instance.Redraws;
		Game::EndTypeSelect();
		Check(sign > 0 ? "end, held: no selection" : "end, clock went back: no selection", !Game::TypeSelecting
			&& s.mine2.Selects == 0 && Lines::Count() == 0 && Game::LastSelectionCommand == 0
			&& MapClass::Instance.Redraws == held);
	}

	// Not selecting: nothing.
	s.Fresh();
	Scene::Drawn({&s.mine, &s.mine2});
	Scene::Selected({&s.mine});
	Game::TypeSelectTime = Platform_TimeGetTime();
	Game::EndTypeSelect();
	Check("end, not selecting: nothing", !Game::TypeSelecting && s.mine2.Selects == 0 && Lines::Count() == 0
		&& Game::SelectionCommandFlag);
}

void TestHelpers()
{
	Scene & s = *scene;
	s.Fresh();

	Check("combatant: one", Game::IsSelectableCombatant(&s.mine));
	Check("combatant: not of its type", !Game::IsSelectableCombatant(&s.vehicle));
	Check("combatant: a building is not", !Game::IsSelectableCombatant(&s.yard));
	s.mine.Selectable = false;
	Check("combatant: not selectable now", !Game::IsSelectableCombatant(&s.mine));
	s.mine.Selectable = true;

	Check("living unit: none", !Game::IsPlayersLivingUnit(nullptr, 0));
	Check("living unit: the player's", Game::IsPlayersLivingUnit(&s.mine, 0));
	Check("living unit: dead", !Game::IsPlayersLivingUnit(&s.dead, 0));
	Check("living unit: the enemy's", !Game::IsPlayersLivingUnit(&s.theirs, 0));
	Check("living unit: not a building", !Game::IsPlayersLivingUnit(&s.yard, 0));
	Check("living unit: campaign, a house in the player's control", Game::IsPlayersLivingUnit(&s.friendly, 7));
	SessionClass::Instance.GameMode = 1;
	Check("living unit: LAN, the current player's", Game::IsPlayersLivingUnit(&s.mine, 0));
	Check("living unit: LAN, another house in control", !Game::IsPlayersLivingUnit(&s.friendly, 0));
	SessionClass::Instance.GameMode = 0;

	// The drawn technos the filter takes, in drawing order.
	Scene::Drawn({&s.thing, &s.mine, &s.theirs, &s.yard, &s.dead, &s.vehicle});
	DynamicVectorClass<ObjectClass *> * list = Game::ScreenTechnos(Game::IsPlayersLivingUnit, 0);
	Check("screen: the player's living units", Holds(list, {&s.mine, &s.vehicle}));
	delete list;
	filterCalls = 0;
	list = Game::ScreenTechnos(Everything, 9);
	Check("screen: every techno asked, with the parameter", filterCalls == 5 && filterParameter == 9
		&& Holds(list, {&s.mine, &s.theirs, &s.yard, &s.dead, &s.vehicle}));
	delete list;
	Scene::Drawn({});
	list = Game::ScreenTechnos(Everything, 0);
	Check("screen: nothing drawn, an empty list", Holds(list, {}));
	delete list;

	// The selected technos, in selection order (a building too).
	Scene::Selected({&s.thing, &s.yard, &s.theirs});
	list = Game::SelectedTechnos();
	Check("selected: the technos", Holds(list, {&s.yard, &s.theirs}));
	Check("selected: the selection left", Scene::Selection({&s.thing, &s.yard, &s.theirs}));
	delete list;
	ObjectClass::CurrentObjects.Clear();
	list = Game::SelectedTechnos();
	Check("selected: nothing, an empty list", Holds(list, {}));
	delete list;
	s.Fresh();
}

void TestNavigationMessage()
{
	Scene & s = *scene;
	s.Fresh();
	WideChar out[256];

	// No list (FIX NavMessageNoSelection; the executable reads through
	// null), an empty list, no label: MSG:NavEmpty.
	if constexpr (Fixes::Enabled) {
		Game::NavigationMessage(out, u"Label");
		Check("message: no list (FIX)", SameText(out, "Nothing to navigate"));
	}
	Game::CommandSelection = new DynamicVectorClass<ObjectClass *>;
	Game::NavigationMessage(out, u"Label");
	Check("message: an empty list", SameText(out, "Nothing to navigate"));
	ObjectClass * const listed = &s.mine;
	Game::CommandSelection->AddItem(listed);
	Game::NavigationMessage(out, nullptr);
	Check("message: no label", SameText(out, "Nothing to navigate"));

	// Nothing selected: the label upper-cased (a to z only).
	Game::NavigationMessage(out, u"élite troops");
	Check("message: nothing selected", SameWide(out, u"No éLITE TROOPS units"));

	// The selection's count (every object) and the technos' worth to
	// their owners (the country's 1.5 for infantry).
	Scene::Selected({&s.mine, &s.thing, &s.vehicle, &s.theirs});
	Game::NavigationMessage(out, u"Mixed");
	Check("message: count and worth", SameText(out, "4 MIXED worth 500"));
	s.Fresh();
}

// The health bands: mine red (20 of 100, at or below 0.25), mine2 yellow
// (40, at or below 0.5), vehicle green.
void Bands(Scene & s)
{
	RulesClass::Instance->ConditionRed = 0.25;
	RulesClass::Instance->ConditionYellow = 0.5;
	s.mine.Health = 20;
	s.mine2.Health = 40;
	s.vehicle.Health = 100;
}

void TestHealthNav()
{
	Scene & s = *scene;
	double const red = RulesClass::Instance->ConditionRed;
	double const yellow = RulesClass::Instance->ConditionYellow;

	// First press, nothing selected: the player's living units drawn are
	// the list, the red ones selected.
	s.Fresh();
	Bands(s);
	Scene::Drawn({&s.thing, &s.mine, &s.mine2, &s.vehicle, &s.theirs, &s.yard});
	Game::HealthNav(false);
	Check("health 1: the list", Holds(Game::CommandSelection, {&s.mine, &s.mine2, &s.vehicle}));
	Check("health 1: the red ones", Scene::Selection({&s.mine}) && Lines::Only("1 CRITICAL worth 150"));
	Check("health 1: remembered", Game::LastHealthLevel == 0 && Game::LastSelectionCommand == 3
		&& !Game::SelectionCommandFlag);

	// Second press: the yellow ones added, the label mixed.
	Lines::Clear();
	Game::SelectionCommandFlag = true;
	Game::HealthNav(false);
	Check("health 2: yellow added", Scene::Selection({&s.mine, &s.mine2}) && Lines::Only("2 MIXED worth 300"));
	Check("health 2: remembered", Game::LastHealthLevel == 1 && Game::LastSelectionCommand == 3
		&& !Game::SelectionCommandFlag);

	// Third, with the shift key up: the selection dropped first.
	Lines::Clear();
	Game::HealthNav(true);
	Check("health 3: only the green", Scene::Selection({&s.vehicle}) && s.mine.Deselects == 1
		&& s.mine2.Deselects == 1 && Lines::Only("1 HEALTHY worth 200"));
	Check("health 3: remembered", Game::LastHealthLevel == 2 && Game::LastSelectionCommand == 3);

	// Fourth: round to red again.
	Lines::Clear();
	Game::HealthNav(true);
	Check("health 4: red again", Scene::Selection({&s.mine}) && Lines::Only("1 CRITICAL worth 150")
		&& Game::LastHealthLevel == 0);

	// A band out of range starts at red.
	Lines::Clear();
	Game::LastHealthLevel = 7;
	Game::HealthNav(true);
	Check("health: band 7 goes to red", Scene::Selection({&s.mine}) && Game::LastHealthLevel == 0);

	// The selection is the list when there is one (a building too, and not
	// the other objects); none of it red: none selected.
	s.Fresh();
	Bands(s);
	Scene::Drawn({&s.mine});
	Scene::Selected({&s.mine2, &s.thing, &s.yard});
	Game::HealthNav(false);
	Check("health, selection: the list", Holds(Game::CommandSelection, {&s.mine2, &s.yard}));
	Check("health, selection: dropped, none red", Scene::Selection({}) && s.thing.Deselects == 1
		&& s.mine.Selects == 0 && Lines::Only("No CRITICAL units"));
	Check("health, selection: still the command", Game::LastSelectionCommand == 3 && Game::LastHealthLevel == 0);
	Lines::Clear();
	Game::HealthNav(false);
	Check("health, selection: the yellow one", Scene::Selection({&s.mine2})
		&& Lines::Only("1 HEAVILY DAMAGED worth 150") && Game::LastHealthLevel == 1);

	// Nothing selected or drawn: an empty list, and the command forgotten.
	s.Fresh();
	Bands(s);
	Game::HealthNav(false);
	Check("health, nothing: empty", Holds(Game::CommandSelection, {}) && Lines::Only("Nothing to navigate"));
	Check("health, nothing: not the command", Game::LastSelectionCommand == 0 && Game::LastHealthLevel == 0);

	// After another command: a fresh list from band red.
	s.Fresh();
	Bands(s);
	Scene::Drawn({&s.mine, &s.mine2});
	Game::LastHealthLevel = 1;
	Game::LastSelectionCommand = 4;
	Game::HealthNav(false);
	Check("health after veterancy: from red", Scene::Selection({&s.mine}) && Game::LastHealthLevel == 0
		&& Game::LastSelectionCommand == 3);

	// The list gone (deleted since): nothing selected (FIX
	// NavigateNoSelection; the executable reads through null).
	if constexpr (Fixes::Enabled) {
		s.Fresh();
		Bands(s);
		Scene::Drawn({&s.mine});
		Game::LastSelectionCommand = 3;
		Game::LastHealthLevel = -1;
		Game::HealthNav(false);
		Check("health, no list: nothing (FIX)", Scene::Selection({}) && Lines::Only("Nothing to navigate")
			&& Game::LastSelectionCommand == 0 && Game::LastHealthLevel == 0);
	}

	// An observer: nothing.
	s.Fresh();
	Bands(s);
	Scene::Drawn({&s.mine});
	SessionClass::Instance.MultiplayerObserver = 1;
	Game::HealthNav(false);
	Check("health, observer: nothing", Game::CommandSelection == nullptr && Scene::Selection({})
		&& Lines::Count() == 0 && Game::LastHealthLevel == -1 && Game::SelectionCommandFlag);

	s.Fresh();
	s.mine.Health = s.mine2.Health = s.vehicle.Health = 100;
	RulesClass::Instance->ConditionRed = red;
	RulesClass::Instance->ConditionYellow = yellow;
}

void TestVeterancyNav()
{
	Scene & s = *scene;
	s.Fresh();
	s.mine.Veterancy = VeterancyStruct(2.0f);  // elite
	s.mine2.Veterancy = VeterancyStruct(1.0f); // veteran
	s.vehicle.Veterancy = VeterancyStruct(0.5f); // a rookie
	Scene::Drawn({&s.mine, &s.mine2, &s.vehicle});

	Game::VeterancyNav(false);
	Check("veterancy 1: the elite", Scene::Selection({&s.mine}) && Lines::Only("1 ELITE worth 150"));
	Check("veterancy 1: remembered", Game::LastVeterancyLevel == 0 && Game::LastSelectionCommand == 4
		&& Game::LastHealthLevel == -1);
	Lines::Clear();
	Game::VeterancyNav(true);
	Check("veterancy 2: the veteran", Scene::Selection({&s.mine2}) && Lines::Only("1 VETERAN worth 150")
		&& Game::LastVeterancyLevel == 1);
	Lines::Clear();
	Game::VeterancyNav(false);
	Check("veterancy 3: the rookie added, mixed", Scene::Selection({&s.mine2, &s.vehicle})
		&& Lines::Only("2 MIXED worth 350") && Game::LastVeterancyLevel == 2);

	// Health navigation in between starts over, and so does this after it.
	Lines::Clear();
	Game::HealthNav(true);
	Check("veterancy, health in between", Game::LastSelectionCommand == 3 && Game::LastVeterancyLevel == 2);
	Lines::Clear();
	Game::VeterancyNav(true);
	Check("veterancy after health: from elite", Scene::Selection({&s.mine}) && Lines::Only("1 ELITE worth 150")
		&& Game::LastVeterancyLevel == 0 && Game::LastSelectionCommand == 4);

	SessionClass::Instance.MultiplayerObserver = 1;
	Lines::Clear();
	Game::VeterancyNav(false);
	Check("veterancy, observer: nothing", Scene::Selection({&s.mine}) && Lines::Count() == 0
		&& Game::LastVeterancyLevel == 0);
	SessionClass::Instance.MultiplayerObserver = 0;

	s.mine.Veterancy = VeterancyStruct();
	s.mine2.Veterancy = VeterancyStruct();
	s.vehicle.Veterancy = VeterancyStruct();
	s.Fresh();
}

void TestCombatantSelect()
{
	Scene & s = *scene;

	// The screen's combatants (not the vehicle, not the building, not the
	// enemy's); far is not drawn.
	s.Fresh();
	Scene::Drawn({&s.thing, &s.mine, &s.mine2, &s.vehicle, &s.theirs, &s.yard});
	Game::CombatantSelect(false);
	Check("combatant 1: the screen's", Scene::Selection({&s.mine, &s.mine2}) && s.vehicle.Selects == 0
		&& s.yard.Selects == 0 && s.theirs.Selects == 0 && s.far.Selects == 0);
	Check("combatant 1: message and command", Lines::Only("Across the screen") && !Game::TypeSelectWholeMap
		&& Game::LastSelectionCommand == 1 && !Game::SelectionCommandFlag);

	// Again, every one on the screen selected: across the map (the ally's
	// in the player's control too; not the dead).
	Lines::Clear();
	Game::SelectionCommandFlag = true;
	Game::CombatantSelect(false);
	Check("combatant 2: across the map", Scene::Selection({&s.mine, &s.mine2, &s.far, &s.friendly})
		&& s.dead.Selects == 0 && s.vehicle.Selects == 0 && s.yard.Selects == 0);
	Check("combatant 2: message and command", Lines::Only("Across the map") && Game::TypeSelectWholeMap
		&& Game::LastSelectionCommand == 1 && !Game::SelectionCommandFlag);

	// Once across the map it stays there, whatever is drawn; the shift key
	// up drops the selection first.
	Lines::Clear();
	Scene::Drawn({});
	Scene::Selected({&s.vehicle});
	Game::CombatantSelect(true);
	Check("combatant 3: the map again, the vehicle dropped", s.vehicle.Deselects == 1
		&& Scene::Selection({&s.mine, &s.mine2, &s.far, &s.friendly}) && Lines::Only("Across the map")
		&& Game::TypeSelectWholeMap && Game::LastSelectionCommand == 1);

	// After another command the screen again.
	s.Fresh();
	Game::TypeSelectWholeMap = true;
	Game::LastSelectionCommand = 2;
	Scene::Drawn({&s.mine});
	Game::CombatantSelect(false);
	Check("combatant after another command: the screen", Scene::Selection({&s.mine})
		&& !Game::TypeSelectWholeMap && Lines::Only("Across the screen"));

	// A single foreign object selected is let go.
	s.Fresh();
	Scene::Drawn({&s.mine});
	Scene::Selected({&s.theirs});
	Game::CombatantSelect(false);
	Check("combatant: the enemy's let go", s.theirs.Deselects == 1 && Scene::Selection({&s.mine}));

	// No combatant can be selected: nothing, across the map.
	s.Fresh();
	for (Pick * pick : s.All()) {
		pick->Selectable = false;
	}
	Scene::Drawn({&s.mine, &s.vehicle});
	Game::CombatantSelect(false);
	Check("combatant: none selectable", Scene::Selection({}) && Lines::Only("Nothing selected")
		&& Game::TypeSelectWholeMap && Game::LastSelectionCommand == 1);

	// An observer: nothing.
	s.Fresh();
	Scene::Drawn({&s.mine});
	SessionClass::Instance.MultiplayerObserver = 1;
	Game::CombatantSelect(false);
	Check("combatant, observer: nothing", Scene::Selection({}) && Lines::Count() == 0
		&& Game::LastSelectionCommand == 0 && Game::SelectionCommandFlag);
	s.Fresh();
	Game::SelectionCommandFlag = false;
}

} // namespace

int main()
{
	static World world;
	static Scene theScene;
	scene = &theScene;
	static Lines lines;
	(void)lines;

	TestTypeSelectKeys();
	TestHelpers();
	TestNavigationMessage();
	TestHealthNav();
	TestVeterancyNav();
	TestCombatantSelect();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
