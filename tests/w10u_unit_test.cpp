// VERIFIES 0x746E20 (UnitClass::WhatAmI)
// VERIFIES 0x746DD0 (UnitClass::Size)
// VERIFIES 0x746DE0 (UnitClass::GetClassID)
// VERIFIES 0x741490 (UnitClass::GetType)
// VERIFIES 0x746400 (UnitClass::IsStrange)
// VERIFIES 0x7465B0 (UnitClass::GetDisguise)
// VERIFIES 0x7465F0 (UnitClass::GetDisguiseHouse)
// VERIFIES 0x746720 (UnitClass::ClearDisguise)
// VERIFIES 0x746C90 (UnitClass::IsUnderEMP)
// VERIFIES 0x746CD0 (UnitClass::SelectWeapon)
// VERIFIES 0x746E30 (UnitClass::TurretFacing)
// VERIFIES 0x740F80 (UnitClass::GetRealFacing)
// VERIFIES 0x7414A0 (UnitClass::GetStoragePercentage)
// VERIFIES 0x744180 (UnitClass::IsDoorClosed)
// VERIFIES 0x746D00 (UnitClass::IsDeployFire)
// VERIFIES 0x746D10 (UnitClass::CanSimpleDeployHere)
// VERIFIES 0x746D80 (UnitClass::IsDeployed)
// VERIFIES 0x746D90 (UnitClass::IsDeployedOrDeploying)
// VERIFIES 0x73B0B0 (UnitClass::DrawIfVisible)
// VERIFIES 0x71CC50 (TerrainClass::DrawIfVisible)
// Expected values by hand from the pseudocode and the disassembly (the
// storage fraction 300 / 700 is compared with FPU::Chop_Divide's and
// bracketed by hand).
#include "w10a_world.h"

#include <cstring>

#include "library/library.h"
#include "runtime/fpu.h"
#include "unittype/unittypeclass.h"

using namespace W10a;

namespace
{

// The fakes record DrawIfVisible; these record DrawIt, which the converted
// bodies reach.
struct DrawnUnit : FakeUnit
{
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		++Drawn;
		LastPoint = *location;
		LastBounds = *bounds;
	}
	mutable int Drawn = 0;
	mutable Point2D LastPoint{};
	mutable RectangleStruct LastBounds{};
};

struct DrawnTerrain : FakeTerrain
{
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		++Drawn;
		LastPoint = *location;
		LastBounds = *bounds;
	}
	mutable int Drawn = 0;
	mutable Point2D LastPoint{};
	mutable RectangleStruct LastBounds{};
};

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

} // namespace

int main()
{
	World world;
	static UnitTypeClass type;
	static UnitTypeClass costume;
	static HouseClass owner;
	static HouseClass enemy;
	static HouseClass mask;
	owner.ArrayIndex = 1;
	enemy.ArrayIndex = 2;
	mask.ArrayIndex = 3;
	int window = 0;

	{
		DrawnUnit unit;
		unit.Type = &type;
		unit.Owner = &owner;

		Check("WhatAmI: a unit", unit.WhatAmI() == AbstractType::Unit);
		CheckIs("Size", unit.Size(), 0x8E8);
		ClassID id{};
		CheckIs("GetClassID: S_OK", unit.GetClassID(&id), 0);
		static unsigned char const tail[8] = {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1};
		Check("GetClassID: {0E272DCA-9C0F-11D1-B709-00A024DDAFD1}", id.Data1 == 0x0E272DCAu && id.Data2 == 0x9C0F
			&& id.Data3 == 0x11D1 && std::memcmp(id.Data4, tail, 8) == 0);
		Check("GetClassID: E_POINTER without a buffer", static_cast<int>(unit.GetClassID(nullptr)) == static_cast<int>(0x80004003u));
		Check("GetType: the unit's type", unit.GetType() == &type);

		type.NonVehicle = false;
		Check("IsStrange: a vehicle type", unit.IsStrange());
		type.NonVehicle = true;
		Check("IsStrange: not a NonVehicle type", !unit.IsStrange());
		type.NonVehicle = false;

		// The disguise: the player's allies see through it unless asked.
		unit.Disguise = &costume;
		unit.DisguisedAsHouse = &mask;
		HouseClass::CurrentPlayer = &owner;
		Check("disguise: an ally sees the real type and house", unit.GetDisguise(false) == &type
			&& unit.GetDisguiseHouse(false) == &owner);
		Check("disguise: unless the disguise is asked for", unit.GetDisguise(true) == &costume
			&& unit.GetDisguiseHouse(true) == &mask);
		HouseClass::CurrentPlayer = &enemy;
		Check("disguise: an enemy sees the disguise", unit.GetDisguise(false) == &costume && unit.GetDisguiseHouse(false) == &mask);
		// Library Delta 4 (Phobos 0.4): the observer sees through it.
		{
			HouseClass * const savedObserver = HouseClass::Observer;
			HouseClass::Observer = &enemy;
			Library::Clear();
			Library::Select(Library::Id::Delta4);
			Check("delta4 disguise: the observer sees the real type and house", unit.GetDisguise(false) == &type
				&& unit.GetDisguiseHouse(false) == &owner);
			Check("delta4 disguise: unless the disguise is asked for", unit.GetDisguise(true) == &costume);
			Library::Clear();
			Check("disguise: the observer, no library: the disguise", unit.GetDisguise(false) == &costume);
			HouseClass::Observer = savedObserver;
		}
		HouseClass::CurrentPlayer = nullptr;
		Check("disguise: no player sees the disguise", unit.GetDisguise(false) == &costume && unit.GetDisguiseHouse(false) == &mask);

		unit.Disguised = true;
		unit.UnitClass::ClearDisguise();
		Check("ClearDisguise: flag, type and house gone, the radar flashed", !unit.Disguised && unit.Disguise == nullptr
			&& unit.DisguisedAsHouse == nullptr && unit.RadarFlashes == 1);

		// IsUnderEMP.
		unit.DeathFrameCounter = -1;
		unit.EMPLockRemaining = 0;
		Check("EMP: neither dying nor locked", !unit.IsUnderEMP());
		unit.EMPLockRemaining = 5;
		Check("EMP: locked", unit.IsUnderEMP());
		unit.EMPLockRemaining = 0;
		unit.DeathFrameCounter = 0;
		Check("EMP: a dying unit counts", unit.IsUnderEMP());
		unit.DeathFrameCounter = -1;

		// SelectWeapon.
		type.DeployFire = true;
		type.DeployFireWeapon = 1;
		unit.Deployed = true;
		CheckIs("SelectWeapon: deployed DeployFire uses the deploy weapon", unit.UnitClass::SelectWeapon(nullptr), 1);
		unit.Deployed = false;
		CheckIs("SelectWeapon: not deployed: TechnoClass's (no target, 0)", unit.UnitClass::SelectWeapon(nullptr), 0);
		unit.Deployed = true;
		type.DeployFire = false;
		CheckIs("SelectWeapon: no DeployFire: TechnoClass's", unit.UnitClass::SelectWeapon(nullptr), 0);

		Check("IsDeployFire: the type's flag", !unit.IsDeployFire());
		type.DeployFire = true;
		Check("IsDeployFire: set", unit.IsDeployFire());
		Check("IsDeployed: the flag", unit.IsDeployed());
		unit.Deployed = false;
		unit.Deploying = false;
		unit.Undeploying = true;
		Check("IsDeployedOrDeploying: undeploying alone is neither", !unit.IsDeployedOrDeploying() && !unit.IsDeployed());
		unit.Deploying = true;
		Check("IsDeployedOrDeploying: deploying", unit.IsDeployedOrDeploying());
		unit.Deploying = false;
		unit.Deployed = true;
		Check("IsDeployedOrDeploying: deployed", unit.IsDeployedOrDeploying());
		unit.Deployed = false;
		unit.Undeploying = false;

		// CanSimpleDeployHere: Height is the fake's slot 114 answer.
		type.IsSimpleDeployer = false;
		unit.Height = 0;
		Check("simple deploy: not a simple deployer", !unit.CanSimpleDeployHere());
		type.IsSimpleDeployer = true;
		Check("simple deploy: on the ground", unit.CanSimpleDeployHere());
		unit.Height = 10;
		type.DeployToLand = false;
		Check("simple deploy: not in the air", !unit.CanSimpleDeployHere());
		type.DeployToLand = true;
		Check("simple deploy: in the air with DeployToLand", unit.CanSimpleDeployHere());
		unit.Height = 0;

		// The facings.
		DirStruct body{};
		body.Raw = 0x2000;
		DirStruct turret{};
		turret.Raw = 0x6000;
		unit.PrimaryFacing.SetCurrent(body);
		unit.SecondaryFacing.SetCurrent(turret);
		DirStruct answer{};
		type.Turret = false;
		Check("TurretFacing: the body without a turret", unit.UnitClass::TurretFacing(&answer) == &answer
			&& answer.Raw == unit.PrimaryFacing.Current().Raw);
		Check("GetRealFacing: the body without a turret", unit.UnitClass::GetRealFacing(&answer) == &answer
			&& answer.Raw == unit.PrimaryFacing.Current().Raw);
		type.Turret = true;
		unit.UnitClass::TurretFacing(&answer);
		Check("TurretFacing: the turret", answer.Raw == unit.SecondaryFacing.Current().Raw
			&& answer.Raw != unit.PrimaryFacing.Current().Raw);
		unit.UnitClass::GetRealFacing(&answer);
		Check("GetRealFacing: the turret", answer.Raw == unit.SecondaryFacing.Current().Raw);
		type.Turret = false;

		// GetStoragePercentage.
		type.Harvester = false;
		type.Weeder = false;
		type.Storage = 700;
		unit.Tiberium.Tiberiums[0] = 100.0f;
		unit.Tiberium.Tiberiums[1] = 200.0f;
		Check("storage: 0 for a type that gathers nothing", unit.UnitClass::GetStoragePercentage() == 0.0);
		type.Harvester = true;
		double const share = unit.UnitClass::GetStoragePercentage();
		Check("storage: a harvester's share, chopped", share == FPU::Chop_Divide(300.0, 700.0) && share > 0.428571
			&& share < 0.428572);
		type.Harvester = false;
		type.Weeder = true;
		Check("storage: a weeder's too", unit.UnitClass::GetStoragePercentage() == share);
		type.Weeder = false;

		// IsDoorClosed: only state 00.
		unit.UnloadTimer.State1 = false;
		unit.UnloadTimer.State2 = false;
		Check("door: closed in state 00", unit.IsDoorClosed());
		unit.UnloadTimer.State2 = true;
		Check("door: not in state 01", !unit.IsDoorClosed());
		unit.UnloadTimer.State1 = true;
		Check("door: not in state 11", !unit.IsDoorClosed());
		unit.UnloadTimer.State2 = false;
		Check("door: not in state 10", !unit.IsDoorClosed());
		unit.UnloadTimer.State1 = false;

		// DrawIfVisible: a unit on the screen is drawn through
		// ObjectClass's body...
		Game::hWnd = &window;
		unit.InLimbo = false;
		unit.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		unit.NeedsRedraw = true;
		RectangleStruct bounds{0, 0, 640, 400};
		Check("draw: an untethered unit goes to ObjectClass's body", unit.UnitClass::DrawIfVisible(&bounds, false, 0)
			&& unit.Drawn == 1 && !unit.NeedsRedraw);
		// ... but not while it is tethered to a building that unloads.
		FakeBuilding factory;
		unit.IsTether = true;
		unit.RadioLinks.Items[0] = &factory;
		factory.CurrentMission = Mission::Unload;
		unit.NeedsRedraw = true;
		bounds = RectangleStruct{0, 0, 640, 400};
		Check("draw: not while its building unloads", !unit.UnitClass::DrawIfVisible(&bounds, true, 0) && unit.Drawn == 1
			&& unit.NeedsRedraw);
		factory.CurrentMission = Mission::Guard;
		factory.QueuedMission = Mission::Unload;
		Check("draw: nor while the unload is queued", !unit.UnitClass::DrawIfVisible(&bounds, true, 0) && unit.Drawn == 1);
		factory.QueuedMission = Mission::None;
		Check("draw: a building doing something else does not hide it", unit.UnitClass::DrawIfVisible(&bounds, true, 0)
			&& unit.Drawn == 2);
		FakeUnit carrier;
		carrier.CurrentMission = Mission::Unload;
		unit.RadioLinks.Items[0] = &carrier;
		unit.NeedsRedraw = true;
		bounds = RectangleStruct{0, 0, 640, 400};
		Check("draw: only a building hides it", unit.UnitClass::DrawIfVisible(&bounds, true, 0) && unit.Drawn == 3);
		unit.RadioLinks.Items[0] = nullptr;
		unit.NeedsRedraw = true;
		bounds = RectangleStruct{0, 0, 640, 400};
		Check("draw: tethered without a link", unit.UnitClass::DrawIfVisible(&bounds, true, 0) && unit.Drawn == 4);
		unit.IsTether = false;
		Game::hWnd = nullptr;
	}

	// TerrainClass::DrawIfVisible.
	{
		DrawnTerrain tree;
		tree.InLimbo = false;
		tree.IsOnMap = true;
		tree.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		tree.RenderDimensions = RectangleStruct{100, 100, 50, 60};
		CoordStruct render;
		Point2D expected{};
		world.Tactical.CoordsToClient(tree.GetRenderCoords(&render), &expected);
		Game::hWnd = &window;

		RectangleStruct bounds{0, 0, 640, 400};
		tree.NeedsRedraw = false;
		Check("tree: not flagged, not forced: nothing", !tree.TerrainClass::DrawIfVisible(&bounds, false, 0) && tree.Drawn == 0
			&& Same(bounds, 0, 0, 640, 400));
		tree.NeedsRedraw = true;
		tree.IsOnMap = false;
		Check("tree: not on the map: nothing", !tree.TerrainClass::DrawIfVisible(&bounds, false, 0) && tree.NeedsRedraw);
		tree.IsOnMap = true;
		tree.InLimbo = true;
		Check("tree: in limbo: nothing", !tree.TerrainClass::DrawIfVisible(&bounds, true, 0) && tree.NeedsRedraw);
		tree.InLimbo = false;

		Check("tree: flagged: drawn", tree.TerrainClass::DrawIfVisible(&bounds, false, 0) && tree.Drawn == 1 && !tree.NeedsRedraw);
		Check("tree: at its render position, within the battlefield", tree.LastPoint.X == expected.X
			&& tree.LastPoint.Y == expected.Y && Same(tree.LastBounds, 0, 0, 640, 400));
		Check("tree: forced", tree.TerrainClass::DrawIfVisible(&bounds, true, 0) && tree.Drawn == 2);

		// Bounds that start inside the battlefield move the point.
		bounds = RectangleStruct{50, 30, 200, 300};
		tree.NeedsRedraw = true;
		Check("tree: cut bounds", tree.TerrainClass::DrawIfVisible(&bounds, false, 0) && tree.Drawn == 3
			&& Same(tree.LastBounds, 50, 30, 200, 300));
		Check("tree: the point moves by what the bounds start beyond the corner", tree.LastPoint.X == expected.X - 50
			&& tree.LastPoint.Y == expected.Y - 30);

		// A render rectangle outside the bounds: flag cleared, bounds cut,
		// nothing drawn.
		tree.RenderDimensions = RectangleStruct{700, 100, 50, 60};
		bounds = RectangleStruct{-20, -10, 700, 500};
		tree.NeedsRedraw = true;
		Check("tree: outside: not drawn", !tree.TerrainClass::DrawIfVisible(&bounds, false, 0) && tree.Drawn == 3);
		Check("tree: outside: flag cleared, bounds cut to the battlefield", !tree.NeedsRedraw && Same(bounds, 0, 0, 640, 400));
		// Touching edges do not count.
		tree.RenderDimensions = RectangleStruct{640, 0, 10, 10};
		bounds = RectangleStruct{0, 0, 640, 400};
		Check("tree: only touching the right edge", !tree.TerrainClass::DrawIfVisible(&bounds, true, 0));
		tree.RenderDimensions = RectangleStruct{639, 399, 10, 10};
		Check("tree: one pixel inside", tree.TerrainClass::DrawIfVisible(&bounds, true, 0) && tree.Drawn == 4);

		// Without a window everything is drawn.
		Game::hWnd = nullptr;
		tree.RenderDimensions = RectangleStruct{100, 100, 50, 60};
		tree.NeedsRedraw = false;
		tree.InLimbo = true;
		bounds = RectangleStruct{0, 0, 640, 400};
		Check("tree: no window: drawn whatever its flags", tree.TerrainClass::DrawIfVisible(&bounds, false, 0) && tree.Drawn == 5);
		tree.InLimbo = false;
		Unsorted::ArmageddonMode = true;
		Game::hWnd = &window;
		Check("tree: Armageddon: drawn whatever its flags", tree.TerrainClass::DrawIfVisible(&bounds, false, 0) && tree.Drawn == 6);
		Unsorted::ArmageddonMode = false;
		Game::hWnd = nullptr;
	}

	HouseClass::CurrentPlayer = nullptr;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
