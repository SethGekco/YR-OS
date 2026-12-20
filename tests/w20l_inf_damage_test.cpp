// InfantryClass slot 91, ReceiveDamage (wave 20b, lower range): a
// soldier's damage, run by its qualified name on the wave 10a ground.
// Expected values by hand from the disassembly of 0x517FA0: the prone
// share is the damage times ProneDamage chopped (51 x 0.5 = 25), at least
// 1; the panic frames are 300 for a Fraidycat and 100 otherwise when
// attacked below 100, else 50, 25 above ConditionRed and halved (12)
// above ConditionYellow, capped at 300; the death switch (0x518D58) maps
// InfDeath 1..10 to Die1, Die2, InfantryExplode, FlamingInfantry, the
// second animation type, InfantryHeadPop, InfantryNuked, InfantryVirus,
// the mutation and InfantryBrute. The damage itself is FootClass's,
// TechnoClass's and ObjectClass's converted bodies (the health taken is
// the damage, with the defenses ignored or a Verses of 1.0); TechnoClass's
// death stuns the soldier once more.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "game/game.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/straw.h"
#include "session/sessionclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

struct Houses
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	Houses()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.Type = &Country;
		Enemy.ArrayIndex = 1;
	}
};

// A soldier whose scatter, stop and occupation marks are recorded (the
// sequence played, Destroyed, Stun, Crash, UnInit and the unmarking are
// the fake's recorders).
struct Soldier : FakeInfantry
{
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterFlags = (ignoreMission ? 1 : 0) | (ignoreDestination ? 2 : 0);
	}
	void StopMoving() override { ++StopsMoving; }
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++OccupationMarks;
		LastMarked = coords;
	}
	int Scatters = 0;
	CoordStruct LastScatter{};
	int LastScatterFlags = -1;
	int StopsMoving = 0;
	int OccupationMarks = 0;
	CoordStruct LastMarked{};
};

bool SameCoords(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// The types of the animations made since `count`, in order.
// An INI's text, as a straw.
class TextStraw : public Straw
{
public:
	explicit TextStraw(char const * text) : Text(text) {}
	int Get(void * buffer, int length) override
	{
		int const left = static_cast<int>(Text.size()) - Position;
		int const count = length < left ? length : left;
		std::memcpy(buffer, Text.data() + Position, static_cast<std::size_t>(count));
		Position += count;
		return count;
	}
	std::string Text;
	int Position = 0;
};

std::vector<AnimTypeClass *> Made(int count)
{
	std::vector<AnimTypeClass *> types;
	for (int i = count; i < AnimClass::Array.Count; ++i) {
		types.push_back(AnimClass::Array.Items[i]->Type);
	}
	return types;
}

bool MadeOnly(int count, AnimTypeClass * type)
{
	std::vector<AnimTypeClass *> const types = Made(count);
	return types.size() == 1 && types[0] == type;
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World; // never freed, as the other tests on this world
	static Houses h;
	RulesClass & rules = *RulesClass::Instance;
	rules.MaxDamage = 10000;
	rules.ConditionYellow = 0.5;
	rules.ConditionRed = 0.25;
	// The missions the soldier is on neither scatter nor retaliate
	// (TechnoClass's damage would scatter it from nowhere), and the rules
	// do not make players scatter: every scatter seen is this body's.
	Mission const quiet[] = {Mission::Guard, Mission::Area_Guard, Mission::Move, Mission::Hunt};
	MissionControlClass saved[4];
	for (int i = 0; i < 4; ++i) {
		MissionControlClass & control = MissionControlClass::Array[static_cast<int>(quiet[i])];
		saved[i] = control;
		control.Scatter = false;
		control.Retaliate = false;
		control.NoThreat = false;
		control.Zombie = false;
	}
	rules.PlayerScatter = false;
	SessionClass::Instance.GameMode = 0;

	// The animation types the rules name, and the mutant's colours.
	static AnimTypeClass explode, flaming, headPop, nuked, virus, brute, mutate, wake, splash, second, first;
	rules.InfantryExplode = &explode;
	rules.FlamingInfantry = &flaming;
	rules.InfantryHeadPop = &headPop;
	rules.InfantryNuked = &nuked;
	rules.InfantryVirus = &virus;
	rules.InfantryBrute = &brute;
	rules.InfantryMutate = &mutate;
	rules.Wake = &wake;
	int const splashes = rules.SplashList.Count;
	rules.SplashList.AddItem(&splash);
	int paletteStandIn = 0;
	LightConvertClass * const palette = reinterpret_cast<LightConvertClass *>(&paletteStandIn);
	ColorScheme * const scheme = new ColorScheme(); // appends itself to ColorScheme::Array; never deleted
	scheme->LightConvert = palette;                // a stand-in: not the scheme's to free
	h.Enemy.ColorSchemeIndex = ColorScheme::Array.Count - 1;
	h.House.ColorSchemeIndex = ColorScheme::Array.Count - 1;
	Check("the scheme is at the enemy's index", ColorScheme::Array.Items[h.Enemy.ColorSchemeIndex] == scheme);

	InfantryTypeClass * const type = new InfantryTypeClass; // never deleted
	type->Strength = 200;
	WarheadTypeClass warhead;
	for (double & verses : warhead.Verses) {
		verses = 1.0;
	}
	warhead.AffectsAllies = true;
	Soldier soldier;
	soldier.Type = type;
	soldier.Owner = &h.House;
	UnitTypeClass enemyType;
	enemyType.Strength = 100;
	FakeUnit enemy;
	enemy.Type = &enemyType;
	enemy.Owner = &h.Enemy;
	Place(enemy, Centre(9, 9));
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	auto ready = [&](int health = 200) {
		Place(soldier, Centre(5, 5));
		soldier.Health = health;
		soldier.CurrentMission = Mission::Hunt;
		soldier.QueuedMission = Mission::None;
		soldier.Team = nullptr;
		soldier.Height = 0;
		soldier.Crawling = false;
		soldier.IsABomb = false;
		soldier.OnBridge = false;
		soldier.SequenceAnim = Sequence::Ready;
		soldier.PanicDurationLeft = 0;
		soldier.Transporter = nullptr;
		soldier.DestroyedCalls = 0;
		soldier.LastDestroyedBy = nullptr;
		soldier.UnInits = 0;
		soldier.Crashes = 0;
		soldier.Stuns = 0;
		soldier.AnimsPlayed = 0;
		soldier.LastAnimPlayed = Sequence::Nothing;
		soldier.Scatters = 0;
		soldier.LastScatterFlags = -1;
		soldier.StopsMoving = 0;
		soldier.OccupationMarks = 0;
		soldier.Unmarks = 0;
		soldier.GunnersRemoved = 0;
		warhead.InfDeath = 0;
		warhead.ProneDamage = 1.0;
	};
	auto hit = [&](int damage, ObjectClass * attacker, bool ignoreDefenses = true, HouseClass * house = nullptr) {
		return soldier.InfantryClass::ReceiveDamage(&damage, 0, &warhead, attacker, ignoreDefenses, false, house);
	};
	// A killing hit (50 points, 100 damage) by `attacker`.
	auto kill = [&](ObjectClass * attacker, HouseClass * house = nullptr) {
		soldier.Health = 50;
		return hit(100, attacker, true, house);
	};

	// The prone share: 51 x 0.5 = 25.5, chopped to 25.
	ready();
	soldier.Crawling = true;
	warhead.ProneDamage = 0.5;
	// VERIFIES 0x517FA0
	Check("prone: unchanged", hit(51, nullptr, false) == DamageState::Unchanged);
	CheckIs("prone: 25 taken", soldier.Health, 175);
	ready();
	warhead.ProneDamage = 0.5;
	hit(51, nullptr, false);
	CheckIs("standing: 51 taken", soldier.Health, 149);
	// At least 1 (51 x 0.01 = 0.51).
	ready();
	soldier.Crawling = true;
	warhead.ProneDamage = 0.01;
	hit(51, nullptr, false);
	CheckIs("prone: at least 1", soldier.Health, 199);
	// Not with the defenses ignored.
	ready();
	soldier.Crawling = true;
	warhead.ProneDamage = 0.5;
	hit(51, nullptr, true);
	CheckIs("prone, defenses ignored: 51 taken", soldier.Health, 149);

	// InfDeath 9 does nothing to a soldier above the ground.
	ready();
	warhead.InfDeath = 9;
	soldier.Height = 5;
	Check("InfDeath 9 in the air: unaffected", hit(50, nullptr) == DamageState::Unaffected && soldier.Health == 200);
	ready();
	warhead.InfDeath = 9;
	hit(50, nullptr);
	CheckIs("InfDeath 9 on the ground: hit", soldier.Health, 150);
	// Library Delta 4 (Phobos 0.4): above the ground too.
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	ready();
	warhead.InfDeath = 9;
	soldier.Height = 5;
	hit(50, nullptr);
	CheckIs("delta4: InfDeath 9 in the air: hit", soldier.Health, 150);
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	ready();
	warhead.InfDeath = 9;
	soldier.Height = 5;
	Check("delta3: InfDeath 9 in the air: unaffected", hit(50, nullptr) == DamageState::Unaffected && soldier.Health == 200);
	Library::Clear();

	// No attacker: no scatter; the panic grows by 12 (above yellow), 25
	// (above red) or 50, up to 300.
	ready();
	hit(50, nullptr);
	Check("no attacker: no scatter", soldier.Scatters == 0);
	CheckIs("panic above yellow: 12", soldier.PanicDurationLeft, 12);
	ready();
	hit(100, nullptr);
	CheckIs("panic at yellow: 25", soldier.PanicDurationLeft, 25);
	ready();
	hit(160, nullptr);
	CheckIs("panic below red: 50", soldier.PanicDurationLeft, 50);
	ready();
	soldier.PanicDurationLeft = 295;
	hit(50, nullptr);
	CheckIs("panic capped at 300", soldier.PanicDurationLeft, 300);
	ready();
	type->Fearless = true;
	hit(50, nullptr);
	CheckIs("fearless: no panic", soldier.PanicDurationLeft, 0);
	type->Fearless = false;

	// An attacker: the soldier scatters from where it stands; under 100
	// frames of panic it panics 100 (a Fraidycat 300) and no more.
	ready();
	hit(50, &enemy);
	Check("attacked: scatters from the attacker, both flags false",
		soldier.Scatters == 1 && SameCoords(soldier.LastScatter, enemy.Location) && soldier.LastScatterFlags == 0);
	CheckIs("attacked: panic 100", soldier.PanicDurationLeft, 100);
	ready();
	type->Fraidycat = true;
	hit(50, &enemy);
	CheckIs("attacked fraidycat: panic 300", soldier.PanicDurationLeft, 300);
	type->Fraidycat = false;
	ready();
	type->Fearless = true;
	hit(50, &enemy);
	Check("attacked fearless: scatters, no panic", soldier.Scatters == 1 && soldier.PanicDurationLeft == 0);
	type->Fearless = false;
	// At 100 or more the panic grows as without an attacker.
	ready();
	soldier.PanicDurationLeft = 150;
	hit(50, &enemy);
	CheckIs("attacked in a panic: 150 + 12", soldier.PanicDurationLeft, 162);

	// A computer player's engineer guarding goes hunting; a human's does
	// not.
	type->Engineer = true;
	h.House.IsHumanPlayer = false;
	h.House.IsInPlayerControl = false;
	for (Mission mission : {Mission::Guard, Mission::Area_Guard}) {
		ready();
		soldier.CurrentMission = mission;
		hit(50, nullptr);
		Check("computer's engineer guarding: hunt queued", soldier.QueuedMission == Mission::Hunt);
	}
	ready();
	soldier.CurrentMission = Mission::Move;
	hit(50, nullptr);
	Check("computer's engineer moving: nothing queued", soldier.QueuedMission == Mission::None);
	h.House.IsHumanPlayer = true;
	ready();
	soldier.CurrentMission = Mission::Guard;
	hit(50, nullptr);
	Check("human's engineer guarding: nothing queued", soldier.QueuedMission == Mission::None);
	h.House.IsHumanPlayer = false;
	type->Engineer = false;

	// Killed with InfDeath 0: destroyed by the attacker, stopped, stunned
	// (TechnoClass's death and this), guarding, no animation, UnInit.
	ready();
	Check("killed: now dead", kill(&enemy) == DamageState::NowDead);
	Check("killed: destroyed by the attacker", soldier.DestroyedCalls == 1 && soldier.LastDestroyedBy == &enemy);
	CheckIs("killed: stopped", soldier.StopsMoving, 1);
	CheckIs("killed: stunned twice", soldier.Stuns, 2);
	Check("killed: guarding", soldier.CurrentMission == Mission::Guard && soldier.QueuedMission == Mission::None);
	Check("killed: no animation, uninit", Made(anims).empty() && soldier.UnInits == 1 && soldier.AnimsPlayed == 0);
	Check("killed: no scatter", soldier.Scatters == 0);
	DropAnims(anims, destroyed);

	// Die1 and Die2: the sequence plays (forced), the soldier stays.
	ready();
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("InfDeath 1: Die1 forced, no uninit", soldier.LastAnimPlayed == Sequence::Die1 && soldier.AnimsPlayed == 1
		&& soldier.LastAnimForced && soldier.UnInits == 0 && Made(anims).empty());
	ready();
	warhead.InfDeath = 2;
	kill(&enemy);
	Check("InfDeath 2: Die2, no uninit", soldier.LastAnimPlayed == Sequence::Die2 && soldier.UnInits == 0);

	// The animations of 3, 4, 6, 7 and 10; the soldier goes. (Outside a
	// running game an animation stays in limbo: where it was made is
	// checked only for the splash below.)
	struct
	{
		int death;
		AnimTypeClass * type;
	} const deaths[] = {{3, &explode}, {4, &flaming}, {6, &headPop}, {7, &nuked}, {10, &brute}};
	for (auto const & death : deaths) {
		ready();
		warhead.InfDeath = death.death;
		kill(&enemy);
		Check("InfDeath animation: made, uninit", MadeOnly(anims, death.type) && soldier.UnInits == 1
			&& soldier.AnimsPlayed == 0);
		DropAnims(anims, destroyed);
	}
	// 5: the second animation type of the list; none with fewer.
	AnimTypeClass * lent[2] = {&first, &second};
	AnimTypeClass ** const oldItems = AnimTypeClass::Array.Items;
	int const oldCount = AnimTypeClass::Array.Count;
	AnimTypeClass::Array.Items = lent;
	AnimTypeClass::Array.Count = 2;
	ready();
	warhead.InfDeath = 5;
	kill(&enemy);
	Check("InfDeath 5: the second animation type", MadeOnly(anims, &second) && soldier.UnInits == 1);
	DropAnims(anims, destroyed);
	// With one type the executable reads past the list; FIX
	// InfantryDeathAnimBound makes nothing.
	if constexpr (Fixes::Enabled) {
		AnimTypeClass::Array.Count = 1;
		ready();
		warhead.InfDeath = 5;
		kill(&enemy);
		Check("InfDeath 5, one type: nothing made, uninit (fix)", Made(anims).empty() && soldier.UnInits == 1);
		AnimTypeClass::Array.Count = 2;
	}
	// A laser fence attacker makes it 5 whatever the warhead says.
	BuildingTypeClass fenceType;
	fenceType.LaserFence = true;
	fenceType.Strength = 100;
	Concrete<BuildingClass> fence;
	fence.Type = &fenceType;
	fence.Owner = &h.Enemy;
	Place(fence, Centre(9, 5));
	ready();
	warhead.InfDeath = 1;
	kill(&fence);
	Check("laser fence: the second animation type, no Die1", MadeOnly(anims, &second) && soldier.AnimsPlayed == 0
		&& soldier.UnInits == 1);
	DropAnims(anims, destroyed);
	fenceType.LaserFence = false;
	ready();
	warhead.InfDeath = 1;
	kill(&fence);
	Check("another building: Die1", soldier.LastAnimPlayed == Sequence::Die1 && Made(anims).empty());
	AnimTypeClass::Array.Items = oldItems;
	AnimTypeClass::Array.Count = oldCount;

	// 8: the virus animation, the killer's house.
	ready();
	warhead.InfDeath = 8;
	kill(&enemy);
	Check("InfDeath 8: the virus, the killer's house", MadeOnly(anims, &virus)
		&& AnimClass::Array.Items[anims]->Owner == &h.Enemy && soldier.UnInits == 1);
	DropAnims(anims, destroyed);
	// Without an attacker the attacking house.
	ready();
	warhead.InfDeath = 8;
	kill(nullptr, &h.House);
	Check("InfDeath 8, no attacker: the attacking house", MadeOnly(anims, &virus)
		&& AnimClass::Array.Items[anims]->Owner == &h.House);
	DropAnims(anims, destroyed);

	// Parachuting: 8 lets the virus out (its animation made and deleted
	// again), then every death is an explosion. The test has no particle
	// system: the executable spawns the particle through null; FIX
	// InfantryVirusUnchecked lets none out.
	if constexpr (Fixes::Enabled) {
		ready();
		soldier.SequenceAnim = Sequence::Paradrop;
		warhead.InfDeath = 8;
		kill(&enemy);
		Check("paradrop, InfDeath 8: the virus gone again, an explosion (fix)", MadeOnly(anims, &explode)
			&& soldier.UnInits == 1);
		DropAnims(anims, destroyed);
	}
	ready();
	soldier.SequenceAnim = Sequence::Paradrop;
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("paradrop, InfDeath 1: an explosion, no Die1", MadeOnly(anims, &explode) && soldier.AnimsPlayed == 0);
	DropAnims(anims, destroyed);

	// DeathAnims: the type's own list, at InfDeath (0 when out of range or
	// null there), and the soldier goes.
	AnimTypeClass * const deathA = &first;
	AnimTypeClass * const deathB = &second;
	type->DeathAnims.AddItem(deathA);
	type->DeathAnims.AddItem(deathB);
	ready();
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("DeathAnims: item 1", MadeOnly(anims, deathB) && soldier.AnimsPlayed == 0 && soldier.UnInits == 1);
	DropAnims(anims, destroyed);
	ready();
	warhead.InfDeath = 7;
	kill(&enemy);
	Check("DeathAnims: out of range, item 0", MadeOnly(anims, deathA));
	DropAnims(anims, destroyed);
	type->DeathAnims.Items[1] = nullptr;
	ready();
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("DeathAnims: null item, item 0", MadeOnly(anims, deathA));
	DropAnims(anims, destroyed);
	type->DeathAnims.Items[0] = nullptr;
	ready();
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("DeathAnims: all null, nothing, uninit", Made(anims).empty() && soldier.AnimsPlayed == 0 && soldier.UnInits == 1);
	type->DeathAnims.Count = 0;

	// NotHuman: Die1 whatever the death; 8 lets the virus out as well.
	type->NotHuman = true;
	ready();
	warhead.InfDeath = 3;
	kill(&enemy);
	Check("NotHuman: Die1, no explosion, stays", soldier.LastAnimPlayed == Sequence::Die1 && Made(anims).empty()
		&& soldier.UnInits == 0);
	if constexpr (Fixes::Enabled) { // no particle system: as for the paradrop
		ready();
		warhead.InfDeath = 8;
		kill(&enemy);
		Check("NotHuman, InfDeath 8: Die1, the virus gone again (fix)", soldier.LastAnimPlayed == Sequence::Die1
			&& Made(anims).empty() && soldier.UnInits == 0);
	}
	// Under its parachute: gamemd's Die1 all the same. LIBRARY Delta6
	// (Phobos 0.5's fix): unless Crashable, the paratrooper's explosion,
	// and the soldier goes.
	for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
		ready();
		soldier.SequenceAnim = Sequence::Paradrop;
		warhead.InfDeath = 1;
		Library::Select(id);
		kill(&enemy);
		Library::Clear();
		if (id == Library::Id::Delta6) {
			Check("NotHuman, paradrop, delta6: an explosion, gone", MadeOnly(anims, &explode) && soldier.AnimsPlayed == 0
				&& soldier.UnInits == 1);
		} else {
			Check("NotHuman, paradrop, delta5: Die1, stays", soldier.LastAnimPlayed == Sequence::Die1 && Made(anims).empty()
				&& soldier.UnInits == 0);
		}
		DropAnims(anims, destroyed);
	}
	type->Crashable = true;
	ready();
	soldier.SequenceAnim = Sequence::Paradrop;
	warhead.InfDeath = 1;
	Library::Select(Library::Id::Delta6);
	kill(&enemy);
	Library::Clear();
	Check("NotHuman, paradrop, Crashable, delta6: Die1, stays", soldier.LastAnimPlayed == Sequence::Die1
		&& Made(anims).empty() && soldier.UnInits == 0);
	type->Crashable = false;
	type->NotHuman = false;

	// A jumpjet soldier and a crawling cyborg explode.
	type->JumpJet = true;
	ready();
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("jumpjet: an explosion, no Die1", MadeOnly(anims, &explode) && soldier.AnimsPlayed == 0 && soldier.UnInits == 1);
	DropAnims(anims, destroyed);
	type->JumpJet = false;
	type->Cyborg = true;
	ready();
	soldier.Crawling = true;
	warhead.InfDeath = 1;
	soldier.Health = 50;
	hit(100, &enemy, false);
	Check("crawling cyborg: an explosion", MadeOnly(anims, &explode) && soldier.AnimsPlayed == 0 && soldier.UnInits == 1);
	DropAnims(anims, destroyed);
	// A cyborg killed with the defenses ignored leaves no body: Die1 plays
	// and it goes all the same; dropped as a bomb it explodes first.
	ready();
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("cyborg, defenses ignored: Die1 and uninit", soldier.LastAnimPlayed == Sequence::Die1 && soldier.UnInits == 1
		&& Made(anims).empty());
	ready();
	soldier.IsABomb = true;
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("cyborg bomb: an explosion, Die1, uninit", MadeOnly(anims, &explode)
		&& soldier.LastAnimPlayed == Sequence::Die1 && soldier.UnInits == 1);
	DropAnims(anims, destroyed);
	type->Cyborg = false;

	// A bomb coming down on water: a wake, a splash 3 leptons up (in a
	// running game, so that the animations are put down where made).
	world->At(5, 5).Land = LandType::Water;
	ready();
	soldier.IsABomb = true;
	warhead.InfDeath = 1;
	Game::IsActive = true;
	kill(&enemy);
	Game::IsActive = false;
	{
		std::vector<AnimTypeClass *> const types = Made(anims);
		Check("water bomb: wake and splash, no Die1", types.size() == 2 && types[0] == &wake && types[1] == &splash
			&& soldier.AnimsPlayed == 0 && soldier.UnInits == 1);
		if (types.size() == 2) {
			CoordStruct const at = AnimClass::Array.Items[anims]->Location;
			CoordStruct const up = AnimClass::Array.Items[anims + 1]->Location;
			Check("water bomb: the wake at the soldier, the splash 3 up", SameCoords(at, soldier.Location)
				&& at.X == up.X && at.Y == up.Y && up.Z == at.Z + 3);
		}
	}
	DropAnims(anims, destroyed);
	// Above 10 leptons it dies as usual.
	ready();
	soldier.IsABomb = true;
	soldier.Height = 11;
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("bomb above water: Die1", soldier.LastAnimPlayed == Sequence::Die1 && Made(anims).empty());
	// Not a bomb: as usual.
	ready();
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("not a bomb on water: Die1", soldier.LastAnimPlayed == Sequence::Die1 && Made(anims).empty());
	world->At(5, 5).Land = LandType::Clear;

	// Mutation (9): the soldier gives up its spot; the foot cost of clear
	// ground is 0 here, so there is no room: Die2.
	ready();
	warhead.InfDeath = 9;
	kill(&enemy);
	Check("mutation, unwalkable: unmarked, Die2, stays", soldier.Unmarks == 1
		&& SameCoords(soldier.LastUnmarked, soldier.Location) && soldier.LastAnimPlayed == Sequence::Die2
		&& Made(anims).empty() && soldier.OccupationMarks == 0 && soldier.UnInits == 0);
	// Walkable: the mutant, in the killer's house and colours, and the
	// soldier marks its spot again and goes.
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;
	ready();
	warhead.InfDeath = 9;
	kill(&enemy);
	Check("mutation: the mutant in the killer's colours", MadeOnly(anims, &mutate)
		&& AnimClass::Array.Items[anims]->Owner == &h.Enemy && AnimClass::Array.Items[anims]->LightConvert == palette);
	Check("mutation: marked again, no Die2, uninit", soldier.OccupationMarks == 1
		&& SameCoords(soldier.LastMarked, soldier.Location) && soldier.AnimsPlayed == 0 && soldier.UnInits == 1);
	DropAnims(anims, destroyed);
	// No attacker: the attacking house.
	ready();
	warhead.InfDeath = 9;
	kill(nullptr, &h.House);
	Check("mutation, no attacker: the attacking house", MadeOnly(anims, &mutate)
		&& AnimClass::Array.Items[anims]->Owner == &h.House && AnimClass::Array.Items[anims]->LightConvert == palette);
	DropAnims(anims, destroyed);

	// Library Alpha 1 (RockPatch 1.00 to 1.04c, docs/LIBRARIES.md):
	// [NewInfDeaths] n is InfDeath 100 + n, a death animation (the soldier
	// goes); [NewInfMutations] n is InfDeath 10 + n, a mutation as 9 makes,
	// into that animation. 10 stays the brute; without the library, or
	// without the entry, the executable's: nothing made.
	{
		static AnimTypeClass newDeath("RPDIE");
		static AnimTypeClass newMutant("RPMUT");
		CCINIClass ini;
		TextStraw straw("[NewInfDeaths]\n1=RPDIE\n[NewInfMutations]\n1=RPMUT\n");
		Check("alpha1: the lists load", ini.Load(straw, false));
		Library::Select(Library::Id::Alpha1);
		Library::Read_General(&ini);
		ready();
		warhead.InfDeath = 101;
		kill(&enemy);
		Check("alpha1 InfDeath 101: the new death, uninit", MadeOnly(anims, &newDeath) && soldier.UnInits == 1
			&& soldier.AnimsPlayed == 0);
		DropAnims(anims, destroyed);
		ready();
		warhead.InfDeath = 11;
		kill(&enemy);
		Check("alpha1 InfDeath 11: the new mutant in the killer's colours", MadeOnly(anims, &newMutant)
			&& AnimClass::Array.Items[anims]->Owner == &h.Enemy && AnimClass::Array.Items[anims]->LightConvert == palette
			&& soldier.OccupationMarks == 1 && soldier.UnInits == 1);
		DropAnims(anims, destroyed);
		ready();
		warhead.InfDeath = 10;
		kill(&enemy);
		Check("alpha1 InfDeath 10: still the brute", MadeOnly(anims, &brute));
		DropAnims(anims, destroyed);
		ready();
		warhead.InfDeath = 102;
		kill(&enemy);
		Check("alpha1 InfDeath 102, no entry: nothing made, uninit", Made(anims).empty() && soldier.UnInits == 1);
		Library::Clear();
		ready();
		warhead.InfDeath = 101;
		kill(&enemy);
		Check("no library, InfDeath 101: nothing made", Made(anims).empty() && soldier.UnInits == 1);
		ready();
		warhead.InfDeath = 11;
		kill(&enemy);
		Check("no library, InfDeath 11: nothing made", Made(anims).empty() && soldier.UnInits == 1);
	}
	// Library Alpha 5 (RockPatch 1.08): the lists withdrawn; the warhead's
	// InfDeathAnim= plays in place of its InfDeath's choice (the soldier
	// goes), or mutates as 9 does when the animation makes infantry.
	{
		static AnimTypeClass ownDeath("A5DIE");
		static AnimTypeClass ownMutant("A5MUT");
		ownMutant.MakeInfantry = 0;
		char oldID[sizeof(warhead.ID)];
		std::memcpy(oldID, warhead.ID, sizeof(oldID));
		std::strcpy(warhead.ID, "W20LA5WH");
		CCINIClass ini;
		ini.WriteString("NewInfDeaths", "1", "RPDIE");
		ini.WriteString("W20LA5WH", "InfDeathAnim", "A5DIE");
		Library::Select(Library::Id::Alpha5);
		Library::Read_General(&ini);
		Library::Read_Warhead_Type(&warhead, &ini);
		ready();
		warhead.InfDeath = 101;
		kill(&enemy);
		Check("alpha5 InfDeath 101: the warhead's own, not the list", MadeOnly(anims, &ownDeath)
			&& soldier.UnInits == 1 && soldier.AnimsPlayed == 0);
		DropAnims(anims, destroyed);
		ini.WriteString("W20LA5WH", "InfDeathAnim", "A5MUT");
		Library::Read_Warhead_Type(&warhead, &ini);
		ready();
		warhead.InfDeath = 1;
		kill(&enemy);
		Check("alpha5: a mutant's animation mutates, in the killer's colours", MadeOnly(anims, &ownMutant)
			&& AnimClass::Array.Items[anims]->Owner == &h.Enemy && soldier.OccupationMarks == 1
			&& soldier.UnInits == 1);
		DropAnims(anims, destroyed);
		Library::Clear();
		ready();
		warhead.InfDeath = 1;
		kill(&enemy);
		Check("no library, InfDeath 1: Die1 again", Made(anims).empty() && soldier.AnimsPlayed == 1
			&& soldier.LastAnimPlayed == Sequence::Die1);
		std::memcpy(warhead.ID, oldID, sizeof(oldID));
	}
	// A building on the cell leaves no room.
	BuildingTypeClass hutType;
	hutType.Strength = 100;
	Concrete<BuildingClass> hut;
	hut.Type = &hutType;
	hut.Owner = &h.House;
	Place(hut, Centre(5, 5));
	hut.NextObject = nullptr;
	world->At(5, 5).FirstObject = &hut;
	ready();
	warhead.InfDeath = 9;
	kill(&enemy);
	Check("mutation beside a building: Die2", soldier.LastAnimPlayed == Sequence::Die2 && Made(anims).empty()
		&& soldier.OccupationMarks == 0);
	world->At(5, 5).FirstObject = nullptr;
	Retire(hut); // a type left: every pointer announced reaches its PointerExpired
	// Unwalkable ground on a bridge has room.
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 0.0f;
	ready();
	soldier.OnBridge = true;
	warhead.InfDeath = 9;
	kill(&enemy);
	Check("mutation on a bridge: the mutant", MadeOnly(anims, &mutate) && soldier.OccupationMarks == 1);
	DropAnims(anims, destroyed);
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = savedCost;

	// A Crashable soldier crashes (TechnoClass's Crash: false), then goes.
	type->Crashable = true;
	ready();
	kill(&enemy);
	Check("crashable: crash with no killer, then uninit", soldier.Crashes == 1 && soldier.LastCrashKiller == nullptr
		&& soldier.UnInits == 1);
	// A death sequence keeps it: no crash.
	ready();
	warhead.InfDeath = 1;
	kill(&enemy);
	Check("crashable, Die1: no crash", soldier.Crashes == 0 && soldier.UnInits == 0);
	type->Crashable = false;

	// A gunner leaves its vehicle's turret.
	UnitTypeClass ifvType;
	ifvType.Strength = 100;
	ifvType.Gunner = true;
	FakeUnit ifv;
	ifv.Type = &ifvType;
	ifv.Owner = &h.House;
	ready();
	soldier.Transporter = &ifv;
	kill(&enemy);
	Check("gunner: removed from the vehicle", ifv.GunnersRemoved == 1 && ifv.LastGunnerRemoved == &soldier);
	ifvType.Gunner = false;
	ready();
	soldier.Transporter = &ifv;
	kill(&enemy);
	Check("passenger of a vehicle without a gunner: stays", ifv.GunnersRemoved == 1);
	soldier.Transporter = nullptr;
	ifv.Type = nullptr;
	ifv.Owner = nullptr;
	DropAnims(anims, destroyed);

	rules.SplashList.Count = splashes;
	for (int i = 0; i < 4; ++i) {
		MissionControlClass::Array[static_cast<int>(quiet[i])] = saved[i];
	}
	soldier.Type = nullptr;
	soldier.Owner = nullptr;
	soldier.InLimbo = true;
	enemy.Type = nullptr;
	enemy.Owner = nullptr;
	enemy.InLimbo = true;
	Retire(fence); // a type left: every pointer announced reaches its PointerExpired
	world->Reset();
	if (failures == 0) {
		std::printf("w20l_inf_damage: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
