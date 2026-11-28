// InfantryClass::MouseOverCell (wave 20a): the action a soldier's cursor
// offers over a cell. Expected values by hand from the disassembly.
// FootClass's answer comes first (real since wave 13a): on the bare,
// mapped ground of the wave 12n world a soldier of the player's with no
// key down is offered Move (1), with force fire and a gun Attack (5), and
// when it is berserk None (0). The slots this body and TechnoClass's ask
// (controllable, armed, the weapon choice, the range, the occupation) are
// scripted by a small subclass that records what it was asked; the
// houses, map, tunnels, fog and keys are the real ones. Action names
// (YRpp): None 0, Move 1, NoMove 2, Attack 5, Capture 9, GuardArea 26,
// GRepair 29, NoGRepair 32, EnterTunnel 35, AttackSupport 59.
// VERIFIES 0x51F800
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "platform/keyboard.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tube/tubeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * me = nullptr;    // index 0, the human player at this computer
HouseClass * enemy = nullptr; // index 1, a computer house
HouseClass * houses[2] = {};

// A soldier whose answers to the cursor code's questions are scripted.
struct Soldier : FakeInfantry
{
	bool IsControllable() const override { return Controllable; }
	bool IsArmed() const override
	{
		++ArmedAsked;
		return Armed;
	}
	bool IsCloseEnough3D(CoordStruct const * coords, int weaponIndex) const override
	{
		++Close3DAsked;
		LastClose3D = *coords;
		LastClose3DWeapon = weaponIndex;
		return Close3D;
	}
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const override { return 0; }
	WeaponStruct * GetWeapon(int index) override { return index == 0 || index == 1 ? &Weapons[index] : nullptr; }
	int SelectWeapon(AbstractClass * target) const override
	{
		LastSelectedFor = target;
		return Chosen;
	}

	bool Controllable = true;
	bool Armed = true;
	mutable int ArmedAsked = 0;
	bool Close3D = false;
	mutable int Close3DAsked = 0;
	mutable CoordStruct LastClose3D{};
	mutable int LastClose3DWeapon = -9;
	WeaponStruct Weapons[2]{};
	int Chosen = 0;
	mutable AbstractClass * LastSelectedFor = reinterpret_cast<AbstractClass *>(1);
};

unsigned char const FootFlags = static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object)
	| static_cast<unsigned char>(AbstractFlag::Foot);

int const MoveKey = 0x10;
int const FireKey = 0x11;
int const SelectKey = 0x12;
short const Down = static_cast<short>(-0x8000);

void ForceFire(bool down)
{
	Platform::Keyboard_AsyncStates[FireKey] = down ? Down : 0;
}

WeaponTypeClass * Weapon(int damage)
{
	WeaponTypeClass * const weapon = new WeaponTypeClass; // never deleted
	weapon->Warhead = new WarheadTypeClass;
	weapon->Damage = damage;
	return weapon;
}

// A soldier on cell (5, 5), unarmed unless given a gun.
Soldier * Infantry(HouseClass * owner)
{
	Soldier * const soldier = new Soldier; // never deleted
	soldier->Type = new InfantryTypeClass;
	soldier->Type->LegalTarget = true;
	soldier->Type->Selectable = true;
	soldier->Type->Strength = 100;
	soldier->Owner = owner;
	soldier->AbstractFlags = FootFlags;
	Place(*soldier, Centre(5, 5));
	return soldier;
}

void Tunnel(int x, int y)
{
	world->At(x, y).Land = LandType::Tunnel;
	world->At(x, y).TubeIndex = 0;
}

// Bare ground, every cell mapped, no fog, no keys; the player's house in
// control in a campaign.
void Fresh()
{
	world->Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
			world->At(x, y).FoggedObjects = nullptr;
		}
	}
	ScenarioClass::Instance->SpecialFlags = 0;
	Platform::Keyboard_AsyncStates[MoveKey] = 0;
	Platform::Keyboard_AsyncStates[FireKey] = 0;
	Platform::Keyboard_AsyncStates[SelectKey] = 0;
	HouseClass::CurrentPlayer = me;
	me->IsHumanPlayer = true;
	me->IsInPlayerControl = false;
	enemy->IsHumanPlayer = false;
	enemy->IsInPlayerControl = false;
	SessionClass::Instance.GameMode = 0;
}

CellStruct const Here{6, 6};

void TestOwnerAndLast()
{
	Fresh();
	Soldier * const foe = Infantry(enemy);
	foe->Weapons[0].WeaponType = Weapon(50);
	ForceFire(true);
	CheckIs("not the player's: none", foe->MouseOverCell(&Here, false, false), 0);
	ForceFire(false);

	Soldier * const soldier = Infantry(me);
	CheckIs("plain ground: move", soldier->MouseOverCell(&Here, false, false), 1);
	soldier->Berzerk = true;
	CheckIs("berserk: none becomes NoMove", soldier->MouseOverCell(&Here, false, false), 2);
	soldier->Type->JumpJet = true;
	CheckIs("berserk jumpjet: none stays", soldier->MouseOverCell(&Here, false, false), 0);
	soldier->Type->JumpJet = false;
	soldier->Controllable = false;
	CheckIs("berserk, not controllable: none stays", soldier->MouseOverCell(&Here, false, false), 0);
	soldier->Controllable = true;
	soldier->Berzerk = false;
}

void TestWeapons()
{
	Fresh();
	Soldier * const soldier = Infantry(me);
	soldier->Weapons[0].WeaponType = Weapon(50);
	ForceFire(true);
	CheckIs("force fire, armed: attack", soldier->MouseOverCell(&Here, false, false), 5);
	Check("force fire, armed: asked armed once", soldier->ArmedAsked == 1);
	soldier->Armed = false;
	CheckIs("force fire, not armed: AttackSupport", soldier->MouseOverCell(&Here, false, false), 0x3B);
	soldier->Weapons[0].WeaponType = Weapon(-50);
	soldier->ArmedAsked = 0;
	CheckIs("a healer: GuardArea", soldier->MouseOverCell(&Here, false, false), 0x1A);
	Check("a healer: armed not asked", soldier->ArmedAsked == 0);
	ForceFire(false);
	CheckIs("a healer, no key: move", soldier->MouseOverCell(&Here, false, false), 1);
}

void TestTunnels()
{
	TubeClass * tubes[1] = {nullptr};
	LentArray<TubeClass *> lent(TubeClass::Array, tubes, 1);

	Fresh();
	Soldier * const soldier = Infantry(me);
	Tunnel(6, 6);
	CheckIs("walking into a tunnel: EnterTunnel", soldier->MouseOverCell(&Here, false, false), 0x23);
	soldier->Weapons[0].WeaponType = Weapon(50);
	ForceFire(true);
	CheckIs("attacking a tunnel cell: attack", soldier->MouseOverCell(&Here, false, false), 5);
	ForceFire(false);

	soldier->Type->JumpJet = true;
	CheckIs("jumpjet at a tunnel: none", soldier->MouseOverCell(&Here, false, false), 0);
	Fresh();
	Tunnel(8, 8); // two cells south-east: near
	CheckIs("jumpjet near a tunnel: none", soldier->MouseOverCell(&Here, false, false), 0);
	Fresh();
	Tunnel(6, 5); // one north: a tunnel mouth
	CheckIs("jumpjet at a tunnel mouth: none", soldier->MouseOverCell(&Here, false, false), 0);
	Fresh();
	CheckIs("jumpjet, no tunnel: move", soldier->MouseOverCell(&Here, false, false), 1);
	Tunnel(8, 8);
	ForceFire(true);
	CheckIs("jumpjet attacking near a tunnel: attack", soldier->MouseOverCell(&Here, false, false), 5);
	ForceFire(false);
	soldier->Type->JumpJet = false;
}

void TestDeployed()
{
	Fresh();
	Soldier * const soldier = Infantry(me);
	soldier->Type->Deployer = true;
	soldier->SequenceAnim = Sequence::Deployed;
	CheckIs("deployed: NoMove", soldier->MouseOverCell(&Here, false, false), 2);
	soldier->Weapons[0].WeaponType = Weapon(50);
	ForceFire(true);
	CheckIs("deployed, not DeployFire: attack becomes NoMove", soldier->MouseOverCell(&Here, false, false), 2);
	Check("deployed, not DeployFire: range not asked", soldier->Close3DAsked == 0);
	soldier->Type->DeployFire = true;
	soldier->Chosen = 1;
	CheckIs("deployed DeployFire, out of range: NoMove", soldier->MouseOverCell(&Here, false, false), 2);
	Check("deployed DeployFire: the cell's middle on the ground, the weapon chosen for nothing",
		soldier->Close3DAsked == 1 && soldier->LastClose3D.X == 6 * 256 + 128 && soldier->LastClose3D.Y == 6 * 256 + 128
			&& soldier->LastClose3D.Z == 0 && soldier->LastClose3DWeapon == 1 && soldier->LastSelectedFor == nullptr);
	soldier->Close3D = true;
	CheckIs("deployed DeployFire, in range: attack", soldier->MouseOverCell(&Here, false, false), 5);
	soldier->SequenceAnim = Sequence::Deploy;
	CheckIs("deploying, in range: attack", soldier->MouseOverCell(&Here, false, false), 5);
	soldier->Close3D = false;
	CheckIs("deploying, out of range: NoMove", soldier->MouseOverCell(&Here, false, false), 2);
	soldier->SequenceAnim = Sequence::DeployedFire;
	CheckIs("firing deployed, out of range: NoMove", soldier->MouseOverCell(&Here, false, false), 2);
	soldier->SequenceAnim = Sequence::DeployedIdle;
	CheckIs("idle deployed, out of range: NoMove", soldier->MouseOverCell(&Here, false, false), 2);
	soldier->SequenceAnim = Sequence::Undeploy;
	CheckIs("undeploying: attack", soldier->MouseOverCell(&Here, false, false), 5);
	ForceFire(false);
	CheckIs("undeploying: move", soldier->MouseOverCell(&Here, false, false), 1);

	// Deployed over a tunnel: NoMove; the tunnel is not offered.
	TubeClass * tubes[1] = {nullptr};
	LentArray<TubeClass *> lent(TubeClass::Array, tubes, 1);
	Tunnel(6, 6);
	soldier->SequenceAnim = Sequence::Deployed;
	CheckIs("deployed at a tunnel: NoMove", soldier->MouseOverCell(&Here, false, false), 2);
	soldier->Type->Deployer = false;
	CheckIs("not a deployer at a tunnel: EnterTunnel", soldier->MouseOverCell(&Here, false, false), 0x23);
}

// The cell's fogged objects, `count` of them, for the fog scan.
DynamicVectorClass<FoggedObjectClass *> * Fog(int x, int y)
{
	DynamicVectorClass<FoggedObjectClass *> * const list = new DynamicVectorClass<FoggedObjectClass *>; // never deleted
	world->At(x, y).FoggedObjects = list;
	return list;
}

FoggedObjectClass * Fogged(AbstractType kind, BuildingTypeClass * picture, bool flag = true)
{
	FoggedObjectClass * const fogged = new FoggedObjectClass; // never deleted
	fogged->CoveredType = kind;
	fogged->Owner = me;
	fogged->unknown_74 = flag;
	if (picture != nullptr) {
		FoggedObjectClass::DrawRecord record;
		record.Type = picture;
		fogged->DrawRecords.AddItem(record);
	}
	return fogged;
}

void TestFog()
{
	BuildingTypeClass * const hut = new BuildingTypeClass; // never deleted
	hut->BridgeRepairHut = true;
	BuildingTypeClass * const depot = new BuildingTypeClass;
	depot->Repairable = true;
	BuildingTypeClass * const plain = new BuildingTypeClass;
	plain->Repairable = false;

	Fresh();
	Soldier * const engineer = Infantry(me); // unarmed: TechnoClass offers Move under the fog
	engineer->Type->Engineer = true;
	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	DynamicVectorClass<FoggedObjectClass *> * list = Fog(6, 6);
	list->AddItem(Fogged(AbstractType::Building, hut));
	CheckIs("fogged hut, no bridge near (0, 0): NoGRepair", engineer->MouseOverCell(&Here, true, false), 0x20);
	world->At(1, 1).OverlayTypeIndex = 0x64; // a wood bridge's gap piece near cell (0, 0)
	CheckIs("fogged hut, a broken bridge near (0, 0): GRepair", engineer->MouseOverCell(&Here, true, false), 0x1D);
	world->At(1, 1).OverlayTypeIndex = -1;
	world->At(7, 6).OverlayTypeIndex = 0x64; // next to the hut: not where the original looks
	CheckIs("fogged hut, a broken bridge beside it: NoGRepair", engineer->MouseOverCell(&Here, true, false), 0x20);
	CheckIs("fogged hut, the fog not checked: move", engineer->MouseOverCell(&Here, false, false), 1);
	ScenarioClass::Instance->SpecialFlags = 0;
	CheckIs("fogged hut, no fog of war: move", engineer->MouseOverCell(&Here, true, false), 1);
	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	engineer->Type->Engineer = false;
	CheckIs("fogged hut, not an engineer: move", engineer->MouseOverCell(&Here, true, false), 1);
	engineer->Type->Engineer = true;

	Fresh();
	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	list = Fog(6, 6);
	list->AddItem(Fogged(AbstractType::Building, depot));
	CheckIs("fogged repairable building: capture", engineer->MouseOverCell(&Here, true, false), 9);
	Fresh();
	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	list = Fog(6, 6);
	list->AddItem(Fogged(AbstractType::Building, plain));
	CheckIs("fogged plain building: move", engineer->MouseOverCell(&Here, true, false), 1);

	// The scan: the first entry with the flag at +0x74 that is a building.
	Fresh();
	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	list = Fog(6, 6);
	list->AddItem(Fogged(AbstractType::Building, plain, false));
	list->AddItem(Fogged(AbstractType::Overlay, plain));
	list->AddItem(Fogged(AbstractType::Building, depot));
	list->AddItem(Fogged(AbstractType::Building, hut));
	CheckIs("scan: the unflagged building and the overlay skipped", engineer->MouseOverCell(&Here, true, false), 9);
	// A fogged building without a picture: its empty records are read in
	// the executable; FIX InfantryFoggedNoRecord counts it as no type.
	if constexpr (Fixes::Enabled) {
		Fresh();
		ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
		list = Fog(6, 6);
		list->AddItem(Fogged(AbstractType::Building, nullptr));
		list->AddItem(Fogged(AbstractType::Building, depot));
		CheckIs("scan: the first building has no picture: move (fix)", engineer->MouseOverCell(&Here, true, false), 1);
	}

	// The engineer's answers are not the last word for a soldier of the
	// player's: an unarmed engineer told to attack is offered support.
	Fresh();
	engineer->Weapons[0].WeaponType = Weapon(50);
	engineer->Armed = false;
	ForceFire(true);
	CheckIs("engineer, force fire, not armed: AttackSupport", engineer->MouseOverCell(&Here, false, false), 0x3B);
	ForceFire(false);
}

} // namespace

int main()
{
	RulesToTheEnd(); // building and infantry types die announcing themselves to the rules
	world = new World;
	me = new HouseClass;    // never deleted
	enemy = new HouseClass; // never deleted
	me->ArrayIndex = 0;
	enemy->ArrayIndex = 1;
	houses[0] = me;
	houses[1] = enemy;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	GameOptionsClass::Instance.KeyForceMove1 = MoveKey;
	GameOptionsClass::Instance.KeyForceFire1 = FireKey;
	GameOptionsClass::Instance.KeyForceSelect1 = SelectKey;
	GameOptionsClass::Instance.KeyForceMove2 = 0x20;
	GameOptionsClass::Instance.KeyForceFire2 = 0x21;
	GameOptionsClass::Instance.KeyForceSelect2 = 0x22;

	TestOwnerAndLast();
	TestWeapons();
	TestTunnels();
	TestDeployed();
	TestFog();

	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
