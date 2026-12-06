// Two type-selection helpers without a caller (wave 27b, batch 10), on the
// wave 10a world with the scene of w18u_typeselect_test (recorders of the
// player's, an ally's and an enemy's technos, a dead one, one of another
// type, a building and a non-techno). Expected values by hand from the
// disassembly:
// - ForEachTypeSelectable (0x732FF0; id in ECX, the action in EDX, its
//   parameter on the stack): a new list (0x18 bytes, CapacityIncrement
//   10) of, with TypeSelectWholeMap (0xB0FE64), every techno of
//   TechnoClass::Array (the count read once) that IsTypeSelectable
//   (0x732770: alive, the owner the player's (IsInPlayerControl in
//   GameMode 0, else IsControlledByCurrentPlayer), the type named `id`),
//   else of the objects drawn this frame (TacticalClass 0x6DC420 and
//   0x6DC430) every techno (AbstractFlags bit 0) that is; then the action
//   called for each, in order, with the parameter; the list deleted.
// - RebuildCommandSelection (0x7331B0): the old CommandSelection (0xB0FE6C)
//   deleted through its vtable; a new list of every techno of
//   ObjectClass::CurrentObjects (no other test: dead and foreign ones and
//   buildings too); when it is empty, it is deleted (CommandSelection
//   holding it meanwhile) and a list of the drawn technos that are alive,
//   the player's (as above) and not buildings (slot 11 not 6) taken
//   instead; that is CommandSelection.
// VERIFIES 0x732FF0
// VERIFIES 0x7331B0
#include "w10a_world.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/typeselecting.h"
#include "infantrytype/infantrytypeclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

using namespace W10a;

namespace {

template<class Base>
struct Recorder : Base
{
	using Base::Base;
};

using Pick = Recorder<FakeFoot>;
using Structure = Recorder<FakeBuilding>;
using Thing = Recorder<FakeObject>;

struct Scene
{
	Scene()
	{
		player = new HouseClass; // kept: the executable's houses live on
		player->ArrayIndex = 2;
		player->IsInPlayerControl = true;
		enemy = new HouseClass;
		enemy->ArrayIndex = 3;
		ally = new HouseClass; // in the player's control, not the player
		ally->ArrayIndex = 4;
		ally->IsInPlayerControl = true;
		HouseClass::CurrentPlayer = player;
		std::strcpy(type.ID, "TESTER");
		std::strcpy(otherType.ID, "OTHER");
		std::strcpy(plainType.ID, "TESTER");
		plainType.Shape = Foundation::_1x1;
		for (Pick * pick : {&mine, &mine2, &theirs, &dead, &stranger, &friendly}) {
			pick->TypePtr = &type;
			pick->Owner = player;
			pick->IsAlive = true;
			pick->InLimbo = false;
		}
		theirs.Owner = enemy;
		friendly.Owner = ally;
		dead.IsAlive = false;
		stranger.TypePtr = &otherType;
		thing.TypePtr = &type;
		thing.Owner = player;
		thing.IsAlive = true;
		plain.Owner = player;
		plain.IsAlive = true;
		plain.Type = &plainType;
	}

	~Scene()
	{
		ObjectClass::CurrentObjects.Clear();
		Drawn({});
		HouseClass::CurrentPlayer = nullptr;
		Retire(plain);
	}

	static void Drawn(std::initializer_list<ObjectClass *> objects)
	{
		int count = 0;
		for (ObjectClass * object : objects) {
			TacticalClass::TacticalSelectables[count++] = TacticalSelectableStruct{object, 0, 0};
		}
		TacticalClass::Instance->SelectableCount = count;
	}

	static void Selected(std::initializer_list<ObjectClass *> objects)
	{
		ObjectClass::CurrentObjects.Clear();
		for (ObjectClass * object : objects) {
			ObjectClass::CurrentObjects.AddItem(object);
		}
	}

	HouseClass * player = nullptr;
	HouseClass * enemy = nullptr;
	HouseClass * ally = nullptr;
	InfantryTypeClass type;
	InfantryTypeClass otherType;
	BuildingTypeClass plainType; // a building type of the same ID
	Pick mine;
	Pick mine2;
	Pick theirs;   // the enemy's
	Pick dead;
	Pick stranger; // of another type
	Pick friendly; // the ally's
	Thing thing{AbstractType::Terrain};
	Structure plain;
};

Scene * scene = nullptr;

struct Call
{
	TechnoClass * Techno;
	int Parameter;
};
std::vector<Call> calls;

void Record(TechnoClass * techno, int parameter)
{
	calls.push_back(Call{techno, parameter});
}

bool Calls(std::initializer_list<TechnoClass *> technos, int parameter)
{
	if (calls.size() != technos.size()) {
		return false;
	}
	std::size_t i = 0;
	for (TechnoClass * techno : technos) {
		if (calls[i].Techno != techno || calls[i].Parameter != parameter) {
			return false;
		}
		++i;
	}
	return true;
}

void TestForEach()
{
	Scene & s = *scene;
	SessionClass::Instance.GameMode = 0;

	// The screen: the drawn technos of the type the player controls (the
	// ally's too), in the drawn order; the non-techno and null skipped.
	Game::TypeSelectWholeMap = false;
	Scene::Drawn({&s.thing, &s.mine2, nullptr, &s.theirs, &s.dead, &s.stranger, &s.friendly, &s.plain, &s.mine});
	calls.clear();
	Game::ForEachTypeSelectable("TESTER", &Record, 77);
	Check("screen: the player's of the type, in order", Calls({&s.mine2, &s.friendly, &s.plain, &s.mine}, 77));

	calls.clear();
	Game::ForEachTypeSelectable("OTHER", &Record, -5);
	Check("screen: another id", Calls({&s.stranger}, -5));

	// The ID compared without case (AbstractTypeClass::IsNamed, 0x410A40:
	// the CRT's case-blind compare at 0x7C8D20).
	calls.clear();
	Game::ForEachTypeSelectable("tester", &Record, 1);
	Check("screen: case does not count", Calls({&s.mine2, &s.friendly, &s.plain, &s.mine}, 1));

	// A network game: the owner must be the current player.
	SessionClass::Instance.GameMode = 3;
	calls.clear();
	Game::ForEachTypeSelectable("TESTER", &Record, 2);
	Check("screen, network: only the current player's", Calls({&s.mine2, &s.plain, &s.mine}, 2));
	SessionClass::Instance.GameMode = 0;

	// The whole map: TechnoClass::Array's order, drawn or not.
	Game::TypeSelectWholeMap = true;
	Scene::Drawn({});
	calls.clear();
	Game::ForEachTypeSelectable("TESTER", &Record, 9);
	std::vector<TechnoClass *> expected;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == &s.mine || techno == &s.mine2 || techno == &s.friendly || techno == &s.plain) {
			expected.push_back(techno);
		}
	}
	bool same = calls.size() == expected.size() && expected.size() == 4;
	for (std::size_t i = 0; same && i < calls.size(); ++i) {
		same = calls[i].Techno == expected[i] && calls[i].Parameter == 9;
	}
	Check("map: every one of the array", same);

	// Nothing found: the action never called.
	calls.clear();
	Game::ForEachTypeSelectable("NOBODY", &Record, 9);
	Check("map: none", calls.empty());
	Game::TypeSelectWholeMap = false;
}

int listsDeleted = 0;

struct SpyList : DynamicVectorClass<ObjectClass *>
{
	~SpyList() override { ++listsDeleted; }
};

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

void TestRebuild()
{
	Scene & s = *scene;
	SessionClass::Instance.GameMode = 0;

	// The selection's technos, whatever they are, in order; the old list
	// deleted.
	listsDeleted = 0;
	Game::CommandSelection = new SpyList;
	Scene::Selected({&s.thing, &s.theirs, &s.dead, &s.plain, &s.mine});
	Scene::Drawn({&s.mine2});
	Game::RebuildCommandSelection();
	Check("selection: the old list deleted", listsDeleted == 1);
	Check("selection: every techno selected", Holds(Game::CommandSelection, {&s.theirs, &s.dead, &s.plain, &s.mine}));

	// No techno selected: the drawn ones the player controls that live and
	// are not buildings.
	Scene::Selected({&s.thing});
	Scene::Drawn({&s.thing, &s.dead, &s.plain, &s.theirs, &s.friendly, nullptr, &s.stranger, &s.mine2});
	Game::RebuildCommandSelection();
	Check("screen: the player's living units", Holds(Game::CommandSelection, {&s.friendly, &s.stranger, &s.mine2}));

	SessionClass::Instance.GameMode = 4;
	Scene::Selected({});
	Game::RebuildCommandSelection();
	Check("screen, network: the current player's only", Holds(Game::CommandSelection, {&s.stranger, &s.mine2}));
	SessionClass::Instance.GameMode = 0;

	// Nothing anywhere: an empty list, not null.
	Scene::Drawn({});
	Game::RebuildCommandSelection();
	Check("nothing: an empty list", Game::CommandSelection != nullptr && Game::CommandSelection->Count == 0);

	// No old list: none deleted.
	delete Game::CommandSelection;
	Game::CommandSelection = nullptr;
	Scene::Selected({&s.mine});
	Game::RebuildCommandSelection();
	Check("no old list", Holds(Game::CommandSelection, {&s.mine}));
	delete Game::CommandSelection;
	Game::CommandSelection = nullptr;
	ObjectClass::CurrentObjects.Clear();
}

} // namespace

int main()
{
	static World world;
	static Scene theScene;
	scene = &theScene;
	TestForEach();
	TestRebuild();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
