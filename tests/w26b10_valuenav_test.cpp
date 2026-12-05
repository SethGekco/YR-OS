// The value navigation of UICmnds.cpp (wave 26, w26b10): the type IDs of a
// list each once (0x733CD0), the type a press steps to by the total cost
// of its objects (0x733E10) and the command itself (0x7339B0), on the
// wave 10a world. Expected values by hand from the disassembly; the costs
// are the types' own GetActualCost answers for the player (the sums are
// what is tested). The objects are recorders (as in w20a_nav_test): their
// answer to CanBeSelectedNow (slot 79) is the test's, Select (slot 83)
// puts one into the selection and Deselect (slot 84) takes it out. The
// string table is empty (labels come out as MISSING:'<label>').
// VERIFIES 0x733CD0
// VERIFIES 0x733E10
// VERIFIES 0x7339B0
#include "w10a_world.h"

#include "bitfont/bitfont.h"
#include "game/typeselecting.h"
#include "game/uicommands.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "messagelist/messagelistclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "unittype/unittypeclass.h"
#include "w15a_ownedfont.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

using namespace W10a;

namespace {

int valueFailures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++valueFailures;
	}
}

template<class Base>
struct Recorder : Base
{
	using Base::Base;

	bool CanBeSelectedNow() const override { return Selectable; }
	bool Select() override
	{
		if (!this->IsSelected) {
			this->IsSelected = true;
			ObjectClass * const self = this;
			ObjectClass::CurrentObjects.AddItem(self);
		}
		return true;
	}
	void Deselect() override
	{
		this->IsSelected = false;
		ObjectClass * const self = this;
		int const index = ObjectClass::CurrentObjects.FindItemIndex(self);
		if (index >= 0) {
			ObjectClass::CurrentObjects.RemoveItem(index);
		}
	}

	bool Selectable = true;
};

using Pick = Recorder<FakeFoot>;

// The message list's font and lines (as w20a_nav_test), the string table
// empty.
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
		MessageListClass::Instance.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
	}
	~Lines()
	{
		MessageListClass::Instance.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
		BitFont::Instance = savedFont;
		StringTable::Labels = savedLabels;
		StringTable::LabelCount = savedCount;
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
		country.CostInfantryMult = 1.5f;
		player = new HouseClass; // kept: the executable's houses live on
		player->ArrayIndex = 2;
		player->IsInPlayerControl = true;
		player->ColorSchemeIndex = 6;
		player->Type = &country;
		HouseClass::CurrentPlayer = player;
		std::strcpy(infantry.ID, "TESTER");
		std::strcpy(vehicle.ID, "HAULER");
		infantry.Cost = 100;
		infantry.Strength = 100;
		vehicle.Cost = 200;
		vehicle.Strength = 100;
		static WideChar const testerName[] = {'T', 'e', 's', 't', 'e', 'r', 0};
		static WideChar const haulerName[] = {'H', 'a', 'u', 'l', 'e', 'r', 0};
		infantry.UIName = testerName;
		vehicle.UIName = haulerName;
		for (Pick * pick : All()) {
			pick->TypePtr = &infantry;
			pick->Owner = player;
			pick->IsAlive = true;
			pick->InLimbo = false;
			pick->Health = 100;
		}
		hauler.TypePtr = &vehicle;
	}

	std::vector<Pick *> All() { return {&first, &second, &hauler}; }

	void Fresh()
	{
		for (Pick * pick : All()) {
			pick->IsSelected = false;
			pick->Selectable = true;
		}
		ObjectClass::CurrentObjects.Clear();
		Game::DeleteCommandSelection();
		Game::LastSelectionCommand = 0;
		Game::LastValueTotal = 0;
		Game::LastValueName[0] = 0;
		Game::SelectionCommandFlag = true;
		SessionClass::Instance.MultiplayerObserver = 0;
	}

	static void Selected(std::initializer_list<ObjectClass *> objects)
	{
		for (ObjectClass * object : objects) {
			object->IsSelected = true;
			ObjectClass::CurrentObjects.AddItem(object);
		}
	}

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
	InfantryTypeClass infantry;
	UnitTypeClass vehicle;
	Pick first;
	Pick second;
	Pick hauler;
};

Scene * scene = nullptr;

void TestNames()
{
	Scene & s = *scene;
	DynamicVectorClass<ObjectClass *> list;
	for (ObjectClass * object : {static_cast<ObjectClass *>(&s.first), static_cast<ObjectClass *>(&s.hauler),
			 static_cast<ObjectClass *>(&s.second)}) {
		list.AddItem(object);
	}
	DynamicVectorClass<char const *> * const names = Game::DistinctTypeNames(&list);
	Check("DistinctTypeNames: each ID once, in order", names->Count == 2 && names->Items[0] == s.infantry.ID
		&& names->Items[1] == s.vehicle.ID && names->CapacityIncrement == 10);
	delete names;
	DynamicVectorClass<ObjectClass *> empty;
	DynamicVectorClass<char const *> * const none = Game::DistinctTypeNames(&empty);
	Check("DistinctTypeNames: an empty list", none->Count == 0);
	delete none;

	int const infantryCost = s.infantry.GetActualCost(s.player);
	int const vehicleCost = s.vehicle.GetActualCost(s.player);
	Check("the costs (the fixture)", infantryCost * 2 > vehicleCost && vehicleCost > infantryCost);
	int total = -1;
	char * name = Game::NextValueType(&list, nullptr, 0x7FFFFFFF, &total);
	Check("NextValueType: the greatest total", std::strcmp(name, "TESTER") == 0 && total == 2 * infantryCost);
	delete[] name;
	name = Game::NextValueType(&list, "TESTER", 2 * infantryCost, &total);
	Check("NextValueType: the next lower, another type", std::strcmp(name, "HAULER") == 0 && total == vehicleCost);
	delete[] name;
	name = Game::NextValueType(&list, "TESTER", vehicleCost, &total);
	Check("NextValueType: none below, the greatest again", std::strcmp(name, "TESTER") == 0
		&& total == 2 * infantryCost);
	delete[] name;
	name = Game::NextValueType(&list, "HAULER", 0x7FFFFFFF, &total);
	Check("NextValueType: the last name passed over", std::strcmp(name, "TESTER") == 0 && total == 2 * infantryCost);
	delete[] name;
	name = Game::NextValueType(&empty, "OLDNAME", 5, &total);
	Check("NextValueType: nothing, the last name kept", std::strcmp(name, "OLDNAME") == 0 && total == 0);
	delete[] name;
}

void TestValueNav()
{
	Scene & s = *scene;
	int const infantryCost = s.infantry.GetActualCost(s.player);
	int const vehicleCost = s.vehicle.GetActualCost(s.player);

	s.Fresh();
	Scene::Selected({&s.hauler, &s.first, &s.second});
	Game::ValueNav(false);
	Check("first press: the type of the greatest total", Scene::Selection({&s.first, &s.second}));
	Check("first press: the globals", Game::LastSelectionCommand == 5 && Game::LastValueTotal == 2 * infantryCost
		&& std::strcmp(Game::LastValueName, "TESTER") == 0 && !Game::SelectionCommandFlag);
	Check("first press: the list kept", Game::CommandSelection != nullptr && Game::CommandSelection->Count == 3);

	Game::SelectionCommandFlag = true;
	Game::ValueNav(true);
	Check("second press, shift up: the next lower total alone", Scene::Selection({&s.hauler}));
	Check("second press: the globals", Game::LastSelectionCommand == 5 && Game::LastValueTotal == vehicleCost
		&& std::strcmp(Game::LastValueName, "HAULER") == 0 && !Game::SelectionCommandFlag);

	Game::ValueNav(false);
	Check("third press: back to the greatest, added", Scene::Selection({&s.hauler, &s.first, &s.second}));
	Check("third press: the globals", Game::LastValueTotal == 2 * infantryCost
		&& std::strcmp(Game::LastValueName, "TESTER") == 0);

	// Not selectable now: nothing is selected, the command starts afresh.
	s.Fresh();
	Scene::Selected({&s.first});
	s.first.Selectable = false;
	Game::ValueNav(false);
	Check("unselectable: nothing selected", Scene::Selection({}));
	Check("unselectable: the command not kept", Game::LastSelectionCommand == 0
		&& std::strcmp(Game::LastValueName, "TESTER") == 0 && Game::LastValueTotal == infantryCost);

	// An observer: nothing.
	s.Fresh();
	Scene::Selected({&s.first});
	SessionClass::Instance.MultiplayerObserver = 1;
	Game::ValueNav(false);
	Check("observer: nothing done", Scene::Selection({&s.first}) && Game::LastSelectionCommand == 0
		&& Game::CommandSelection == nullptr && Game::SelectionCommandFlag);
	s.Fresh();
}

} // namespace

int main()
{
	static World world;
	static Scene theScene;
	scene = &theScene;
	static Lines lines;
	(void)lines;

	TestNames();
	TestValueNav();
	ObjectClass::CurrentObjects.Clear();
	Game::DeleteCommandSelection();
	HouseClass::CurrentPlayer = nullptr;
	if (valueFailures != 0) {
		std::printf("%d failure(s)\n", valueFailures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
