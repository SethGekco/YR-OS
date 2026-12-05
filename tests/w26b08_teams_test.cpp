// Wave 26, batch 08: two loops of the keyboard commands (Game,
// src/game/uicommands.cpp) the executable keeps as functions of their own
// beside the commands that inline them: whether the selection is exactly a
// team (0x731130, SelectTeam's test) and whether every selected techno can
// attack on the move (0x731AA0, AttackMoveRequested's and
// BeginAttackMove's loop). Expected values by hand from the disassembly.
// VERIFIES 0x731130
// VERIFIES 0x731AA0
#include "w10a_world.h"

#include "game/uicommands.h"
#include "house/houseclass.h"
#include "object/objectclass.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

// A foot (of the kind Aircraft) whose slot 304 answers AttacksMoving.
struct Mover : FakeFoot
{
	using FakeFoot::FakeFoot;
	bool CanAttackOnTheMove() const override { return AttacksMoving; }
	bool AttacksMoving = true;
};

// Made once and kept (TechnoClass's constructor puts each into
// TechnoClass::Array: a, b, c, d, e in this order).
struct Scene
{
	Scene()
	{
		player = new HouseClass;
		player->ArrayIndex = 2;
		player->IsInPlayerControl = true;
		enemy = new HouseClass;
		enemy->ArrayIndex = 3;
		ally = new HouseClass; // in the player's control, not the player
		ally->ArrayIndex = 4;
		ally->IsInPlayerControl = true;
		HouseClass::CurrentPlayer = player;
		for (Mover * mover : {&a, &b, &c, &d, &e}) {
			mover->Owner = player;
		}
		d.Owner = enemy;
		e.Owner = ally;
	}

	void Fresh()
	{
		for (Mover * mover : {&a, &b, &c, &d, &e}) {
			mover->Group = -1;
			mover->IsSelected = false;
			mover->InLimbo = false;
			mover->AttacksMoving = true;
		}
		ObjectClass::CurrentObjects.Clear();
		SessionClass::Instance.GameMode = 0;
	}

	static void Selected(std::initializer_list<ObjectClass *> objects)
	{
		for (ObjectClass * object : objects) {
			ObjectClass::CurrentObjects.AddItem(object);
			if (object != nullptr) {
				object->IsSelected = true;
			}
		}
	}

	HouseClass * player = nullptr;
	HouseClass * enemy = nullptr;
	HouseClass * ally = nullptr;
	Mover a{AbstractType::Aircraft};
	Mover b{AbstractType::Aircraft};
	Mover c{AbstractType::Aircraft};
	Mover d{AbstractType::Aircraft};
	Mover e{AbstractType::Aircraft};
	FakeObject thing{AbstractType::Terrain};
};

void TestExactlySelected(Scene & s)
{
	s.Fresh();
	// Team 1: a, b, d (the enemy's), e (the ally's, in the player's
	// control).
	for (Mover * mover : {&s.a, &s.b, &s.d, &s.e}) {
		mover->Group = 0;
	}
	Check("exact: nothing selected", !Game::IsTeamExactlySelected(1));
	s.a.IsSelected = true;
	s.b.IsSelected = true;
	Check("exact: the ally's member not selected", !Game::IsTeamExactlySelected(1));
	s.e.IsSelected = true;
	Check("exact: every controlled member selected", Game::IsTeamExactlySelected(1));
	s.c.IsSelected = true;
	Check("exact: a selected one not of the team", !Game::IsTeamExactlySelected(1));
	s.c.InLimbo = true;
	Check("exact: off the map, not looked at", Game::IsTeamExactlySelected(1));
	s.c.InLimbo = false;
	s.c.IsSelected = false;
	s.d.IsSelected = true;
	Check("exact: the enemy's selected member, not looked at", Game::IsTeamExactlySelected(1));
	s.d.IsSelected = false;
	s.e.IsSelected = false;
	SessionClass::Instance.GameMode = 3;
	Check("exact, LAN: the ally's not the player's", Game::IsTeamExactlySelected(1));
	SessionClass::Instance.GameMode = 0;
	Check("exact, campaign: the ally's again", !Game::IsTeamExactlySelected(1));
	s.a.IsSelected = false;
	s.b.IsSelected = false;
	Check("exact: an empty team, nothing selected", Game::IsTeamExactlySelected(3));
	s.a.IsSelected = true;
	Check("exact: an empty team, one selected", !Game::IsTeamExactlySelected(3));
	s.Fresh();
}

void TestCanAttackMove(Scene & s)
{
	s.Fresh();
	Check("attack move: nothing selected", Game::SelectionCanAttackMove());
	Scene::Selected({&s.a, &s.b});
	Check("attack move: both can", Game::SelectionCanAttackMove());
	s.b.AttacksMoving = false;
	Check("attack move: one cannot", !Game::SelectionCanAttackMove());
	s.Fresh();
	Scene::Selected({nullptr, &s.thing, &s.a});
	Check("attack move: no techno and null skipped", Game::SelectionCanAttackMove());
	s.a.AttacksMoving = false;
	Check("attack move: the techno after them cannot", !Game::SelectionCanAttackMove());
	s.Fresh();
}

} // namespace

int main()
{
	static World theWorld;
	static Scene scene;
	TestExactlySelected(scene);
	TestCanAttackMove(scene);
	ObjectClass::CurrentObjects.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26b08_teams_test: all passed\n");
	return 0;
}
