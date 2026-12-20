// The command bar's select-by-type button and its helpers (wave 18b, upper
// range), on the wave 10a world: Game::TypeSelect (0x732950), the player's
// living techno test (0x732580), the techno test (0x7342C0), the named
// types test (0x732C30), the selected types' names (0x732D10) and the
// sidebar tab's object (0x734250).
//
// Expected values by hand from the pseudocode and the disassembly. The
// objects are recorders: their answer to CanBeSelectedNow (slot 79) is the
// test's, Select (slot 83) puts one into the selection and Deselect (slot
// 84) takes it out, each counted. TechnoClass's constructor puts every
// techno of the scene into TechnoClass::Array, which the whole-map
// selection walks. The string table is empty, so a message comes out as
// "MISSING:'<label>'" (as w16a_clicks_test sets it up).
// VERIFIES 0x732950
// VERIFIES 0x732580
// VERIFIES 0x7342C0
// VERIFIES 0x732C30
// VERIFIES 0x732D10
// VERIFIES 0x734250
#include "w10a_world.h"

#include "bitfont/bitfont.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/typeselecting.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "unittype/unittypeclass.h"
#include "w15a_ownedfont.h"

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
	while (*left != 0 && *left == static_cast<WideChar>(*right)) {
		++left;
		++right;
	}
	return *left == static_cast<WideChar>(*right);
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

using Pick = Recorder<FakeFoot>;        // a techno (kind Unit)
using Structure = Recorder<FakeBuilding>; // a building
using Thing = Recorder<FakeObject>;     // not a techno (kind Terrain)

// The message lines (as w16a_clicks_test).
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
		savedCount = StringTable::LabelCount;
		StringTable::Labels = &noLabel;
		StringTable::LabelCount = 0;
		Clear();
	}
	~Lines()
	{
		Clear();
		BitFont::Instance = savedFont;
		StringTable::Labels = savedLabels;
		StringTable::LabelCount = savedCount;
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
	static bool Only(char const * text, int scheme)
	{
		return Count() == 1 && SameText(Line(0)->Text, text) && Line(0)->ColorSchemeIndex == scheme;
	}

	BitFont font;
	BitFont * savedFont = nullptr;
	CSFLabel noLabel{};
	CSFLabel * savedLabels = nullptr;
	int savedCount = 0;
};

struct Scene
{
	Scene()
	{
		player = new HouseClass; // kept: the executable's houses live on
		player->ArrayIndex = 2;
		player->IsInPlayerControl = true;
		player->ColorSchemeIndex = 6;
		enemy = new HouseClass;
		enemy->ArrayIndex = 3;
		ally = new HouseClass; // in the player's control, not the player
		ally->ArrayIndex = 4;
		ally->IsInPlayerControl = true;
		HouseClass::CurrentPlayer = player;

		std::strcpy(type.ID, "TESTER");
		std::strcpy(otherType.ID, "OTHER");
		std::strcpy(vehicleType.ID, "PACKER");
		std::strcpy(yardType.ID, "UNPACKED");
		std::strcpy(plainType.ID, "PLAIN");
		std::strcpy(defenseType.ID, "TOWER");
		vehicleType.DeploysInto = &yardType;
		yardType.UndeploysInto = &vehicleType;
		yardType.Shape = Foundation::_1x1;
		plainType.Shape = Foundation::_1x1;
		defenseType.Shape = Foundation::_1x1;
		defenseType.BuildCat = 5; // a defense
		for (Pick * pick : {&mine, &mine2, &far, &theirs, &dead, &stranger, &friendly, &vehicle}) {
			pick->TypePtr = &type;
			pick->Owner = player;
			pick->IsAlive = true;
			pick->InLimbo = false;
		}
		theirs.Owner = enemy;
		friendly.Owner = ally;
		dead.IsAlive = false;
		stranger.TypePtr = &otherType;
		vehicle.TypePtr = &vehicleType;
		thing.TypePtr = &type;
		thing.Owner = player;
		thing.IsAlive = true;
		for (Structure * building : {&yard, &plain}) {
			building->Owner = player;
			building->IsAlive = true;
		}
		yard.Type = &yardType;
		plain.Type = &plainType;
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
		Retire(plain);
	}

	void Fresh()
	{
		for (Pick * pick : {&mine, &mine2, &far, &theirs, &dead, &stranger, &friendly, &vehicle}) {
			pick->Forget();
		}
		thing.Forget();
		yard.Forget();
		plain.Forget();
		ObjectClass::CurrentObjects.Clear();
		Drawn({});
		HouseClass::CurrentPlayer = player;
		SessionClass::Instance.GameMode = 0;
		SessionClass::Instance.MultiplayerObserver = 0;
		Game::TypeSelectWholeMap = false;
		Game::LastSelectionCommand = 0;
		Game::SelectionCommandFlag = true;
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

	// The selects each pick saw, in the scene's order.
	std::vector<int> Selects() const
	{
		std::vector<int> counts;
		for (Pick const * pick : {&mine, &mine2, &far, &theirs, &dead, &stranger, &friendly, &vehicle}) {
			counts.push_back(pick->Selects);
		}
		return counts;
	}

	HouseClass * player = nullptr;
	HouseClass * enemy = nullptr;
	HouseClass * ally = nullptr;
	InfantryTypeClass type;
	InfantryTypeClass otherType;
	UnitTypeClass vehicleType;     // deploys into yardType
	BuildingTypeClass yardType;    // undeploys into vehicleType
	BuildingTypeClass plainType;
	BuildingTypeClass defenseType;
	Pick mine;
	Pick mine2;
	Pick far;      // never drawn
	Pick theirs;   // the enemy's
	Pick dead;
	Pick stranger; // of another type
	Pick friendly; // the ally's
	Pick vehicle;  // of vehicleType
	Thing thing{AbstractType::Terrain};
	Structure yard;
	Structure plain;
};

Scene * scene = nullptr;

bool Names(DynamicVectorClass<char const *> const * names, std::initializer_list<char const *> expected)
{
	if (names == nullptr || names->Count != static_cast<int>(expected.size())) {
		return false;
	}
	int i = 0;
	for (char const * name : expected) {
		if (std::strcmp(names->Items[i++], name) != 0) {
			return false;
		}
	}
	return true;
}

void TestHelpers()
{
	Scene & s = *scene;
	s.Fresh();

	Check("techno: none", !Game::IsTechno(nullptr));
	Check("techno: a foot", Game::IsTechno(&s.mine));
	Check("techno: a building", Game::IsTechno(&s.yard));
	Check("techno: not an object of another kind", !Game::IsTechno(&s.thing));

	Check("living: none", !Game::IsPlayersLiving(nullptr));
	Check("living: the player's", Game::IsPlayersLiving(&s.mine));
	Check("living: dead", !Game::IsPlayersLiving(&s.dead));
	Check("living: the enemy's", !Game::IsPlayersLiving(&s.theirs));
	Check("living: campaign, a house in the player's control", Game::IsPlayersLiving(&s.friendly));
	SessionClass::Instance.GameMode = 1;
	Check("living: LAN, the current player's", Game::IsPlayersLiving(&s.mine));
	Check("living: LAN, another house in control", !Game::IsPlayersLiving(&s.friendly));
	SessionClass::Instance.GameMode = 0;

	DynamicVectorClass<char const *> names;
	Check("named: no names", !Game::IsOfNamedTypes(&s.mine, names));
	names.AddItem("OTHER");
	Check("named: another type", !Game::IsOfNamedTypes(&s.mine, names));
	names.AddItem("tester");
	Check("named: its type, in any case", Game::IsOfNamedTypes(&s.mine, names));
	s.mine.Selectable = false;
	Check("named: not selectable now", !Game::IsOfNamedTypes(&s.mine, names));
	s.mine.Selectable = true;
	names.AddItem("UNPACKED");
	names.AddItem("PLAIN");
	s.yard.Selectable = false;
	s.plain.Selectable = false;
	Check("named: a building that undeploys, not selectable", Game::IsOfNamedTypes(&s.yard, names));
	Check("named: another building, not selectable", !Game::IsOfNamedTypes(&s.plain, names));
	s.plain.Selectable = true;
	Check("named: another building, selectable", Game::IsOfNamedTypes(&s.plain, names));

	// Each type once, in the selection's order, with the deploy types of
	// an object whose own type was not listed yet.
	Scene::Selected({&s.mine, &s.mine2, &s.vehicle, &s.yard, &s.stranger});
	DynamicVectorClass<char const *> * listed = Game::SelectedTypeNames();
	Check("names: each once, the deploy type after its vehicle",
		Names(listed, {"TESTER", "PACKER", "UNPACKED", "OTHER"}));
	delete listed;
	ObjectClass::CurrentObjects.Clear();
	Scene::Selected({&s.yard, &s.vehicle});
	listed = Game::SelectedTypeNames();
	Check("names: the vehicle a building undeploys into", Names(listed, {"UNPACKED", "PACKER"}));
	delete listed;
	ObjectClass::CurrentObjects.Clear();
	Scene::Selected({&s.thing});
	listed = Game::SelectedTypeNames();
	Check("names: an object that is no techno, its own type", Names(listed, {"TESTER"}));
	delete listed;
	ObjectClass::CurrentObjects.Clear();
	listed = Game::SelectedTypeNames();
	Check("names: nothing selected", Names(listed, {}));
	delete listed;

	TechnoClass::SidebarTabObjects[0] = nullptr;
	TechnoClass::SidebarTabObjects[1] = nullptr;
	Structure & tower = s.plain;
	tower.Type = &s.defenseType;
	Game::SetSidebarTabObject(&tower);
	Check("tab: a defense, the second", TechnoClass::SidebarTabObjects[1] == &tower
		&& TechnoClass::SidebarTabObjects[0] == nullptr);
	tower.Type = &s.plainType;
	Game::SetSidebarTabObject(&tower);
	Check("tab: another building, the first", TechnoClass::SidebarTabObjects[0] == &tower
		&& TechnoClass::SidebarTabObjects[1] == &tower);
	TechnoClass::SidebarTabObjects[0] = nullptr;
	TechnoClass::SidebarTabObjects[1] = nullptr;
}

void TestTypeSelect()
{
	Scene & s = *scene;

	// On the screen: one drawn of the type is not selected yet. The whole
	// map flag is cleared after another command.
	s.Fresh();
	Scene::Selected({&s.mine});
	Scene::Drawn({&s.mine, &s.mine2, &s.theirs, &s.stranger, &s.thing});
	Game::TypeSelectWholeMap = true;
	Game::TypeSelect();
	Check("screen: the drawn ones of the type", s.Selects() == std::vector<int>({1, 1, 0, 0, 0, 0, 0, 0}));
	Check("screen: the flags", !Game::TypeSelectWholeMap && Game::LastSelectionCommand == 2
		&& !Game::SelectionCommandFlag);
	Check("screen: told", Lines::Only("MISSING:'MSG:SelAcrossScreen'", 6));

	// Again: all drawn of the type are selected, so the whole map (the
	// ally's is in the player's control in a campaign).
	Lines::Clear();
	Game::TypeSelect();
	Check("map: every living one of the player's", s.Selects() == std::vector<int>({2, 2, 1, 0, 0, 0, 1, 0}));
	Check("map: the flags", Game::TypeSelectWholeMap && Game::LastSelectionCommand == 2);
	Check("map: told", Lines::Only("MISSING:'MSG:SelAcrossMap'", 6));

	// Once more right after: the whole map at once, the drawn ones not
	// looked at.
	Lines::Clear();
	Scene::Drawn({});
	Game::TypeSelect();
	Check("map again: the whole map", s.Selects() == std::vector<int>({3, 3, 2, 0, 0, 0, 2, 0}));
	Check("map again: told", Game::TypeSelectWholeMap && Lines::Only("MISSING:'MSG:SelAcrossMap'", 6));

	// After another command the flag is cleared: the screen again.
	s.Fresh();
	Scene::Selected({&s.mine});
	Scene::Drawn({&s.mine, &s.mine2});
	Game::TypeSelectWholeMap = true;
	Game::LastSelectionCommand = 5;
	Game::TypeSelect();
	Check("cleared: the screen", s.Selects() == std::vector<int>({1, 1, 0, 0, 0, 0, 0, 0})
		&& !Game::TypeSelectWholeMap && Lines::Only("MISSING:'MSG:SelAcrossScreen'", 6));

	// A building that undeploys counts even when it cannot be selected
	// now: the vehicle's names take in its building.
	s.Fresh();
	Scene::Selected({&s.vehicle});
	Scene::Drawn({&s.vehicle, &s.yard, &s.mine});
	s.yard.Selectable = false;
	Game::TypeSelect();
	Check("deployed: the building selected", s.yard.Selects == 1 && s.vehicle.Selects == 1 && s.mine.Selects == 0
		&& !Game::TypeSelectWholeMap);

	// A single foreign object is dropped first: nothing is named, nothing
	// selected, and the player is told so (the whole map flag set on the
	// way).
	s.Fresh();
	Scene::Selected({&s.theirs});
	Scene::Drawn({&s.mine});
	Game::TypeSelect();
	Check("foreign: dropped", s.theirs.Deselects == 1 && ObjectClass::CurrentObjects.Count == 0);
	Check("foreign: nothing selected", s.Selects() == std::vector<int>({0, 0, 0, 0, 0, 0, 0, 0}));
	Check("foreign: told", Game::TypeSelectWholeMap && Lines::Only("MISSING:'MSG:NothingSelected'", 6));

	// Without a current player the message's colour scheme is 3.
	s.Fresh();
	Scene::Selected({&s.mine});
	Scene::Drawn({&s.mine, &s.mine2});
	HouseClass::CurrentPlayer = nullptr;
	Game::TypeSelect();
	Check("no player: scheme 3", s.mine2.Selects == 1 && Lines::Only("MISSING:'MSG:SelAcrossScreen'", 3));
	HouseClass::CurrentPlayer = s.player;

	// A multiplayer observer: nothing at all.
	s.Fresh();
	Scene::Selected({&s.theirs});
	Scene::Drawn({&s.mine, &s.mine2});
	SessionClass::Instance.MultiplayerObserver = 1;
	Game::LastSelectionCommand = 5;
	Game::TypeSelectWholeMap = true;
	Game::TypeSelect();
	Check("observer: nothing", s.theirs.Deselects == 0 && s.Selects() == std::vector<int>({0, 0, 0, 0, 0, 0, 0, 0})
		&& Game::LastSelectionCommand == 5 && Game::TypeSelectWholeMap && Game::SelectionCommandFlag
		&& Lines::Count() == 0);
	s.Fresh();
	Game::SelectionCommandFlag = false;
}

} // namespace

// LIBRARY Delta6 BuildingTypeSelectable= (with an Ares series) and
// BuildingWaypoints= (Phobos 0.5).
void TestDelta6Buildings()
{
	Scene & s = *scene;
	s.Fresh();
	CCINIClass ini;
	ini.WriteString("General", "BuildingTypeSelectable", "yes");
	ini.WriteString("General", "BuildingWaypoints", "yes");
	auto read = [&](std::initializer_list<Library::Id> ids) {
		Library::Clear();
		for (Library::Id id : ids) {
			Library::Select(id);
		}
		Library::Read_General(&ini);
	};
	DynamicVectorClass<char const *> names;
	names.AddItem("PLAIN");
	s.plain.Selectable = false; // gamemd's answer for a building that is no vehicle
	BuildingTypeClass * const plainType = static_cast<BuildingTypeClass *>(s.plain.Type);
	bool const savedSelectable = plainType->Selectable;
	plainType->Selectable = true; // Selectable= (yes for a real type)

	read({Library::Id::Gamma12, Library::Id::Delta5});
	Check("delta5: another building, not selectable", !Game::IsOfNamedTypes(&s.plain, names));
	Check("delta5: no waypoints for a building", !s.plain.CanUseWaypoint());
	read({Library::Id::Delta6});
	Check("delta6 without Ares: still not", !Game::IsOfNamedTypes(&s.plain, names));
	Check("delta6: waypoints for a building", s.plain.CanUseWaypoint());
	Check("delta6: a foot keeps its type's answer", s.mine.CanUseWaypoint());
	read({Library::Id::Gamma12, Library::Id::Delta6});
	Check("delta6 with Ares: the building of the type", Game::IsOfNamedTypes(&s.plain, names));
	s.plain.Deactivated = true;
	Check("delta6 with Ares: not a deactivated one", !Game::IsOfNamedTypes(&s.plain, names));
	s.plain.Deactivated = false;
	names.Clear();
	names.AddItem("OTHER");
	Check("delta6 with Ares: not one of another type", !Game::IsOfNamedTypes(&s.plain, names));
	Library::Clear();
	plainType->Selectable = savedSelectable;
	s.plain.Selectable = true;
}

int main()
{
	static World world;
	static Scene theScene;
	scene = &theScene;
	static Lines lines;
	(void)lines;

	TestHelpers();
	TestTypeSelect();
	TestDelta6Buildings();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
