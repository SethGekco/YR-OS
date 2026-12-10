// The weapon, warhead and techno type checksums, the terrain object's two draws, the
// toggle button's action and the side's load (wave 12b, upper range).
// VERIFIES 0x772AE0
// VERIFIES 0x75DEC0
// VERIFIES 0x71C1B0
// VERIFIES 0x71C360
// VERIFIES 0x723EC0
// VERIFIES 0x6A4780
// VERIFIES 0x7171A0
//
// Expected values by hand from the disassembly. The checksums are checked
// against a second CRCEngine fed, by hand, the documented values in the
// documented order (the engine is verified elsewhere), and against a change
// of a key that is not part of them. The draws run CC_Draw_Shape (0x4AED70,
// converted) into tests/w12u_shapespy.h's screen; DepthAt is that file's
// model of the depth formula. The cell's light is given, so the branch that
// makes one (CellClass::InitLightConvert, verified elsewhere) is not run.
#include "w10a_world.h"
#include "w12u_shapespy.h"

#include "bullettype/bullettypeclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "side/sideclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/toggleclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

// --- WeaponTypeClass::ComputeCRC / WarheadTypeClass::ComputeCRC ---

unsigned CrcOf(AbstractClass const & object)
{
	CRCEngine crc;
	object.ComputeCRC(crc);
	return crc();
}

void TestWeaponCrc()
{
	static BulletTypeClass projectile;
	static WarheadTypeClass warhead;
	projectile.UniqueID = 0x1111;
	warhead.UniqueID = 0x2222;
	static WeaponTypeClass weapon;
	std::strcpy(weapon.ID, "W12UGUN");
	weapon.UniqueID = 77;
	weapon.AmbientDamage = 3;
	weapon.IsSonic = true;
	weapon.TurboBoost = true;
	weapon.Camera = true;
	weapon.Burst = 2;
	weapon.Projectile = &projectile;
	weapon.Damage = 90;
	weapon.Speed = 40;
	weapon.Warhead = &warhead;
	weapon.ROF = 25;
	weapon.Range = 0x700;
	weapon.Report.AddItem(5);
	weapon.Report.AddItem(6);
	weapon.DownReport.AddItem(9);
	weapon.Lobber = true;
	weapon.LaserDuration = 15;
	weapon.Charges = true;
	weapon.DistributedWeaponFire = true;

	CRCEngine expected;
	weapon.AbstractTypeClass::ComputeCRC(expected);
	expected(3);           // AmbientDamage
	expected(true);        // IsSonic
	expected(true);        // TurboBoost
	expected(false);       // Supress
	expected(true);        // Camera
	expected(false);       // IsLaser
	expected(false);       // IsHouseColor
	expected(2);           // Burst
	expected(0x1111);      // the projectile's id
	expected(90);          // Damage
	expected(40);          // Speed
	expected(0x2222);      // the warhead's id
	expected(25);          // ROF
	expected(0x700);       // Range
	expected(2);           // the reports
	expected(1);           // the down reports
	expected(0);           // the animations
	expected(false);       // UseFireParticles
	expected(true);        // Lobber
	expected(static_cast<char>(15)); // LaserDuration, a char
	expected(false);       // IsBigLaser
	expected(false);       // IsRailgun
	expected(true);        // Charges
	expected(false);       // Bright
	expected(false);       // UseSparkParticles
	expected(false);       // OmniFire
	expected(true);        // DistributedWeaponFire
	unsigned const sum = CrcOf(weapon);
	CheckIs("weapon crc: the keys in order", static_cast<long long>(sum), static_cast<long long>(expected()));

	// Without the projectile and warhead their ids are left out.
	weapon.Projectile = nullptr;
	weapon.Warhead = nullptr;
	CRCEngine bare;
	weapon.AbstractTypeClass::ComputeCRC(bare);
	bare(3);
	bare(true);
	bare(true);
	bare(false);
	bare(true);
	bare(false);
	bare(false);
	bare(2);
	bare(90);
	bare(40);
	bare(25);
	bare(0x700);
	bare(2);
	bare(1);
	bare(0);
	bare(false);
	bare(true);
	bare(static_cast<char>(15));
	bare(false);
	bare(false);
	bare(true);
	bare(false);
	bare(false);
	bare(false);
	bare(true);
	CheckIs("weapon crc: no projectile, no warhead: no ids", static_cast<long long>(CrcOf(weapon)),
		static_cast<long long>(bare()));

	// Keys outside the checksum change nothing.
	unsigned const before = CrcOf(weapon);
	weapon.MinimumRange = 0x300;
	weapon.Suicide = true;
	weapon.IsMagBeam = true;
	CheckIs("weapon crc: MinimumRange, Suicide, IsMagBeam left out", static_cast<long long>(CrcOf(weapon)),
		static_cast<long long>(before));
	weapon.Report.Clear();
	weapon.DownReport.Clear();
}

void TestWarheadCrc()
{
	static WarheadTypeClass warhead;
	std::strcpy(warhead.ID, "W12UWH");
	warhead.UniqueID = 12;
	warhead.Wall = true;
	warhead.Sonic = true;
	warhead.DirectRocker = true;
	warhead.CLDisableGreen = true;
	warhead.Deform = 0.25;
	warhead.DeformTreshold = 6;
	warhead.ProneDamage = 0.5;
	warhead.Veinhole = true;
	warhead.ShakeXlo = 1;
	warhead.ShakeXhi = 2;
	warhead.ShakeYlo = 3;
	warhead.ShakeYhi = 4;
	warhead.Locomotor = ClassID{0x4A582741, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	for (int i = 0; i < 11; ++i) {
		warhead.Verses[i] = 0.1 * i;
	}
	static AnimTypeClass * const anims[3] = {nullptr, nullptr, nullptr};
	for (AnimTypeClass * anim : anims) {
		warhead.AnimList.AddItem(anim);
	}
	warhead.InfDeath = 4;

	CRCEngine expected;
	warhead.AbstractTypeClass::ComputeCRC(expected);
	bool const flags[14] = {true, false, false, false, false, true, false, false, false, true, false, false, true, false};
	for (bool flag : flags) { // Wall, Wood, Tiberium, unknown_bool_149, Sparky, Sonic, Fire, Conventional,
		expected(flag);       // Rocker, DirectRocker, Bright, CLDisableRed, CLDisableGreen, CLDisableBlue
	}
	expected(0.25);
	expected(6);
	expected(0.5);
	expected(true);
	expected(1);
	expected(2);
	expected(3);
	expected(4);
	expected(&warhead.Locomotor, 16);
	for (int i = 0; i < 11; ++i) {
		expected(0.1 * i);
	}
	expected(3);
	expected(4);
	unsigned const sum = CrcOf(warhead);
	CheckIs("warhead crc: the keys in order", static_cast<long long>(sum), static_cast<long long>(expected()));

	warhead.WallAbsoluteDestroyer = true;
	warhead.PenetratesBunker = true;
	warhead.CellSpread = 3.0f;
	warhead.EMEffect = true;
	CheckIs("warhead crc: WallAbsoluteDestroyer, PenetratesBunker, CellSpread, EMEffect left out",
		static_cast<long long>(CrcOf(warhead)), static_cast<long long>(sum));
	warhead.Locomotor.Data4[7] = 0xD2;
	Check("warhead crc: the locomotor's last byte counts", CrcOf(warhead) != sum);
	warhead.AnimList.Clear();
}

// --- TechnoTypeClass::ComputeCRC ---

class PlainType : public TechnoTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::UnitType; }
};

void TestTechnoTypeCrc()
{
	static PlainType type;
	std::strcpy(type.ID, "W12UTANK");
	type.UniqueID = 31;
	// Every entry a value of its own (the list counts set straight, with no
	// items behind them); the expected sequence is the pseudocode's call
	// list in order, written out.
	type.ThreatAvoidanceCoefficient = 0.5;
	type.SlowdownDistance = 6;
	type.DecelerationFactor = 1.5;
	type.AccelerationFactor = 2.0;
	type.CloakingSpeed = 15;
	type.DebrisTypes.Count = 18;
	type.DebrisAnims.Count = 21;
	type.Dock.Count = 24;
	type.DebrisMaximums.Count = 27;
	type.Locomotor = ClassID{0x01020304, 0x0506, 0x0708, {9, 10, 11, 12, 13, 14, 15, 16}};
	type.VoxelScaleX = 5.5;
	type.VoxelScaleY = 6.0;
	type.Weight = 6.5;
	type.PhysicalSize = 7.0;
	type.Size = 7.5;
	type.SizeLimit = 8.0;
	type.HoverAttack = true;
	type.unknown_int_398 = 54;
	type.ImmuneToVeins = true;
	type.TiberiumHeal = false;
	type.TargetLaser = true;
	type.RollAngle = 11.0;
	type.PitchAngle = 11.5;
	type.PitchSpeed = 12.0;
	type.FlightLevel = 75;
	type.BuildLimit = 78;
	type.Category = 81;
	type.DeployTime = 14.0;
	type.FireAngle = 87;
	type.PipScale = 90;
	type.VoiceSelect.Count = 93;
	type.VoiceSelectEnslaved.Count = 96;
	type.VoiceMove.Count = 99;
	type.VoiceAttack.Count = 102;
	type.VoiceSpecialAttack.Count = 105;
	type.VoiceDie.Count = 108;
	type.VoiceFeedback.Count = 111;
	type.MoveSound.Count = 114;
	type.DieSound.Count = 117;
	type.DamageParticleSystems.Count = 120;
	type.DestroyParticleSystems.Count = 123;
	type.MovementZone = 126;
	type.GuardRange = 129;
	type.MaxDebris = 132;
	type.MinDebris = 135;
	type.Passengers = 138;
	type.Sight = 141;
	type.Cost = 144;
	type.Soylent = 147;
	type.TechLevel = 150;
	type.Prerequisite.Count = 153;
	type.PrerequisiteOverride.Count = 156;
	type.ThreatPosed = 159;
	type.Points = 162;
	type.Speed = 165;
	type.SpeedType = 168;
	type.Ammo = 171;
	type.AirRangeBonus = 174;
	type.OwnerFlags = 177u;
	type.AIBasePlanningSide = 180;
	type.RotCount = 183;
	type.ROT = 186;
	type.TurretOffset = 189;
	type.Points2 = 192;
	type.Explosion.Count = 195;
	type.DestroyAnim.Count = 198;
	type.ShadowIndex = 201;
	type.Storage = 204;
	type.IsTrain = true;
	type.IsDropship = false;
	type.ToProtect = true;
	type.Disableable = false;
	type.Unbuildable = true;
	type.DoubleOwned = false;
	type.Invisible = true;
	type.RadarVisible = false;
	type.HasPrimary = true;
	type.Sensors = false;
	type.Nominal = true;
	type.DontScore = false;
	type.DamageSelf = true;
	type.Turret = false;
	type.Repairable = true;
	type.Crewed = false;
	type.Remapable = true;
	type.Cloakable = false;
	type.GapGenerator = true;
	type.GapRadiusInCells = 88;
	type.SuperGapRadiusInCells = 89;
	type.Teleporter = false;
	type.SelfHealing = true;
	type.Explodes = false;
	type.NoAutoFire = true;
	type.TurretSpins = false;
	type.Normalized = true;
	type.ManualReload = false;
	type.VisibleLoad = true;
	type.LightningRod = false;
	type.DisableVoxelCache = true;
	type.DisableShadowCache = false;
	type.MobileFire = true;
	type.OpportunityFire = false;
	type.DistributedFire = true;
	ClassID const locomotor = type.Locomotor;
	CRCEngine expected;
	type.AbstractTypeClass::ComputeCRC(expected);
	expected(0.5); // ThreatAvoidanceCoefficient
	expected(6); // SlowdownDistance
	expected(1.5); // DecelerationFactor
	expected(2.0); // AccelerationFactor
	expected(15); // CloakingSpeed
	expected(18); // DebrisTypes.Count
	expected(21); // DebrisAnims.Count
	expected(24); // Dock.Count
	expected(27); // DebrisMaximums.Count
	expected(&locomotor, 16);
	expected(5.5); // VoxelScaleX
	expected(6.0); // VoxelScaleY
	expected(6.5); // Weight
	expected(7.0); // PhysicalSize
	expected(7.5); // Size
	expected(8.0); // SizeLimit
	expected(true); // HoverAttack
	expected(54); // unknown_int_398
	expected(true); // ImmuneToVeins
	expected(false); // TiberiumHeal
	expected(true); // TargetLaser
	expected(11.0); // RollAngle
	expected(11.5); // PitchAngle
	expected(12.0); // PitchSpeed
	expected(75); // FlightLevel
	expected(78); // BuildLimit
	expected(81); // Category
	expected(14.0); // DeployTime
	expected(87); // FireAngle
	expected(90); // PipScale
	expected(93); // VoiceSelect.Count
	expected(96); // VoiceSelectEnslaved.Count
	expected(99); // VoiceMove.Count
	expected(102); // VoiceAttack.Count
	expected(105); // VoiceSpecialAttack.Count
	expected(108); // VoiceDie.Count
	expected(111); // VoiceFeedback.Count
	expected(114); // MoveSound.Count
	expected(117); // DieSound.Count
	expected(120); // DamageParticleSystems.Count
	expected(123); // DestroyParticleSystems.Count
	expected(126); // MovementZone
	expected(129); // GuardRange
	expected(132); // MaxDebris
	expected(135); // MinDebris
	expected(138); // Passengers
	expected(141); // Sight
	expected(144); // Cost
	expected(147); // Soylent
	expected(150); // TechLevel
	expected(153); // Prerequisite.Count
	expected(156); // PrerequisiteOverride.Count
	expected(159); // ThreatPosed
	expected(162); // Points
	expected(165); // Speed
	expected(168); // SpeedType
	expected(171); // Ammo
	expected(174); // AirRangeBonus
	expected(177); // OwnerFlags
	expected(180); // AIBasePlanningSide
	expected(183); // RotCount
	expected(186); // ROT
	expected(189); // TurretOffset
	expected(192); // Points2
	expected(195); // Explosion.Count
	expected(198); // DestroyAnim.Count
	expected(201); // ShadowIndex
	expected(204); // Storage
	expected(true); // IsTrain
	expected(false); // IsDropship
	expected(true); // ToProtect
	expected(false); // Disableable
	expected(true); // Unbuildable
	expected(false); // DoubleOwned
	expected(true); // Invisible
	expected(false); // RadarVisible
	expected(true); // HasPrimary
	expected(false); // Sensors
	expected(true); // Nominal
	expected(false); // DontScore
	expected(true); // DamageSelf
	expected(false); // Turret
	expected(true); // Repairable
	expected(false); // Crewed
	expected(true); // Remapable
	expected(false); // Cloakable
	expected(true); // GapGenerator
	expected(static_cast<char>(88)); // GapRadiusInCells
	expected(static_cast<char>(89)); // SuperGapRadiusInCells
	expected(false); // Teleporter
	expected(true); // SelfHealing
	expected(false); // Explodes
	expected(true); // NoAutoFire
	expected(false); // TurretSpins
	expected(true); // Normalized
	expected(false); // ManualReload
	expected(true); // VisibleLoad
	expected(false); // LightningRod
	expected(true); // DisableVoxelCache
	expected(false); // DisableShadowCache
	expected(true); // MobileFire
	expected(false); // OpportunityFire
	expected(true); // DistributedFire
	unsigned const sum = CrcOf(type);
	CheckIs("techno type crc: the 103 entries in order", static_cast<long long>(sum),
		static_cast<long long>(expected()));
	// Entries outside it change nothing.
	type.VoiceSelectDeactivated.Count = 4;
	type.InitialAmmo = 9;
	type.IFVMode = 2;
	type.Strength = 600;
	type.Armor = 3;
	CheckIs("techno type crc: VoiceSelectDeactivated, InitialAmmo, IFVMode, Strength, Armor left out",
		static_cast<long long>(CrcOf(type)), static_cast<long long>(sum));
	type.SuperGapRadiusInCells = static_cast<char>(type.SuperGapRadiusInCells + 1);
	Check("techno type crc: the last char counts", CrcOf(type) != sum);
	for (DynamicVectorClass<int> * list : {&type.DebrisMaximums, &type.VoiceSelect, &type.VoiceSelectEnslaved,
			&type.VoiceSelectDeactivated, &type.VoiceMove, &type.VoiceAttack, &type.VoiceSpecialAttack, &type.VoiceDie,
			&type.VoiceFeedback, &type.MoveSound, &type.DieSound, &type.Prerequisite, &type.PrerequisiteOverride}) {
		list->Count = 0;
	}
	type.DebrisTypes.Count = 0;
	type.DebrisAnims.Count = 0;
	type.Dock.Count = 0;
	type.DamageParticleSystems.Count = 0;
	type.DestroyParticleSystems.Count = 0;
	type.Explosion.Count = 0;
	type.DestroyAnim.Count = 0;
}

// --- TerrainClass::DrawIt / DrawAgain ---

void TestTerrainDraw(World & world)
{
	ShapeSpy::Spy spy;
	ShapeSpy::Palette light;
	ShapeSpy::Palette ore;
	ShapeSpy::Sprite image(20, 10, 8);
	spy.Watch(image);
	bool const savedShadows = TechnoClass::DrawShadows;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	ConvertClass * const savedOre = TerrainClass::TiberiumPalette;
	TacticalClass::HeightToPixelFactor = 0.0; // AdjustForZ(800) is 1
	TerrainClass::TiberiumPalette = ore.Get();

	CellClass & cell = world.At(5, 5);
	LightConvertClass * const savedLight = cell.LightConvert;
	cell.LightConvert = light.Get();
	cell.Intensity_Terrain = 700;
	cell.Intensity_Normal = 600;

	static TerrainTypeClass type;
	static FakeTerrain tree;
	tree.Type = &type;
	tree.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 800};
	tree.Health = 50;
	tree.Animation.Value = 3;
	Point2D const where{100, 120};
	RectangleStruct const view{0, 0, 640, 400};

	TechnoClass::DrawShadows = false;
	tree.DrawIt(&where, &view);
	CheckIs("draw: no shape, nothing", static_cast<long long>(spy.Count()), 0);
	type.Image = image.Get();

	// A plain tree: frame 0 through the cell's light at its terrain
	// brightness, flags 0x4E00, 12 + 1 closer, gradient 2.
	tree.DrawIt(&where, &view);
	std::vector<ShapeSpy::Drawn> draws = spy.Draws();
	CheckIs("draw: one draw without shadows", static_cast<long long>(draws.size()), 1);
	if (draws.size() == 1) {
		ShapeSpy::Drawn const & d = draws[0];
		Check("draw: onto DSurface::Temp through the cell's light", d.Target == &spy.Screen && d.Convert == light.Get());
		Check("draw: frame 0 at `location`", d.Shape == image.Get() && d.Frame == 0 && d.Where.X == 100
			&& d.Where.Y == 120);
		CheckIs("draw: flags 0x4E00", d.Entry, light.EntryFor(0x4E00));
		CheckIs("draw: the depth -AdjustForZ(GetZ()) - 12, gradient 2", d.Depth, ShapeSpy::Spy::DepthAt(115, -13, 2));
		Check("draw: the terrain brightness, no remap or tint", d.Brightness == 700 && d.Remap == nullptr && d.Tint == 0);
	}

	// With shadows: the shadow frame half the frame count on, flags | 1,
	// 3 + 1 closer, gradient 0, brightness 1000, through the cell's light.
	TechnoClass::DrawShadows = true;
	spy.Clear();
	tree.DrawIt(&where, &view);
	draws = spy.Draws();
	CheckIs("draw: the shadow too", static_cast<long long>(draws.size()), 2);
	if (draws.size() == 2) {
		ShapeSpy::Drawn const & s = draws[1];
		Check("shadow: frame 4, same point, the cell's light", s.Frame == 4 && s.Where.X == 100 && s.Where.Y == 120
			&& s.Convert == light.Get());
		CheckIs("shadow: flags 0x4E01", s.Entry, light.EntryFor(0x4E01));
		CheckIs("shadow: depth -1 - 3, gradient 0", s.Depth, ShapeSpy::Spy::DepthAt(115, -4, 0));
		CheckIs("shadow: brightness 1000", s.Brightness, 1000);
	}

	// The frame: below 2 health 1; crumbling the stage plus one (flags
	// 0x2E00); an animated type the stage (0x2E00).
	TechnoClass::DrawShadows = false;
	tree.Health = 1;
	spy.Clear();
	tree.DrawIt(&where, &view);
	draws = spy.Draws();
	Check("draw: 1 health, frame 1, 0x4E00", draws.size() == 1 && draws[0].Frame == 1
		&& draws[0].Entry == light.EntryFor(0x4E00));
	tree.IsCrumbling = true;
	spy.Clear();
	tree.DrawIt(&where, &view);
	draws = spy.Draws();
	Check("draw: crumbling, the stage plus one, 0x2E00", draws.size() == 1 && draws[0].Frame == 4
		&& draws[0].Entry == light.EntryFor(0x2E00));
	tree.IsCrumbling = false;
	type.IsAnimated = true;
	spy.Clear();
	tree.DrawIt(&where, &view);
	draws = spy.Draws();
	Check("draw: animated, the stage, 0x2E00", draws.size() == 1 && draws[0].Frame == 3
		&& draws[0].Entry == light.EntryFor(0x2E00));
	Check("draw: 0x2E00 and 0x4E00 pick blitters of their own", light.EntryFor(0x2E00) != light.EntryFor(0x4E00));

	// An ore-spawning tree: the ore palette, the normal brightness, 16
	// pixels up; its shadow still through the cell's light.
	type.IsAnimated = false;
	type.SpawnsTiberium = true;
	tree.Health = 50;
	TechnoClass::DrawShadows = true;
	spy.Clear();
	tree.DrawIt(&where, &view);
	draws = spy.Draws();
	CheckIs("ore: two draws", static_cast<long long>(draws.size()), 2);
	if (draws.size() == 2) {
		Check("ore: the ore palette, 16 up, the normal brightness", draws[0].Convert == ore.Get()
			&& draws[0].Where.Y == 104 && draws[0].Where.X == 100 && draws[0].Brightness == 600);
		Check("ore: the shadow through the cell's light, 16 up too", draws[1].Convert == light.Get()
			&& draws[1].Where.Y == 104 && draws[1].Frame == 4);
	}

	// DrawAgain: frame 0 whatever the type and health, flags 0xE00 and
	// 4 + 1 closer; the shadow 0x601, 2 + 1 closer.
	type.SpawnsTiberium = false;
	type.IsAnimated = true;
	tree.Health = 1;
	spy.Clear();
	tree.DrawAgain(where, view);
	draws = spy.Draws();
	CheckIs("again: two draws", static_cast<long long>(draws.size()), 2);
	if (draws.size() == 2) {
		Check("again: frame 0 at `location`, the cell's light", draws[0].Frame == 0 && draws[0].Where.X == 100
			&& draws[0].Where.Y == 120 && draws[0].Convert == light.Get() && draws[0].Brightness == 700);
		CheckIs("again: flags 0xE00", draws[0].Entry, light.EntryFor(0xE00));
		CheckIs("again: depth -1 - 4, gradient 2", draws[0].Depth, ShapeSpy::Spy::DepthAt(115, -5, 2));
		Check("again: the shadow, frame 4, brightness 1000", draws[1].Frame == 4 && draws[1].Brightness == 1000
			&& draws[1].Convert == light.Get());
		CheckIs("again: shadow flags 0x601", draws[1].Entry, light.EntryFor(0x601));
		CheckIs("again: shadow depth -1 - 2, gradient 0", draws[1].Depth, ShapeSpy::Spy::DepthAt(115, -3, 0));
	}
	tree.IsCrumbling = true;
	type.SpawnsTiberium = true;
	TechnoClass::DrawShadows = false;
	spy.Clear();
	tree.DrawAgain(where, view);
	draws = spy.Draws();
	Check("again: crumbling, the stage plus one; ore: its palette, 16 up", draws.size() == 1 && draws[0].Frame == 4
		&& draws[0].Convert == ore.Get() && draws[0].Where.Y == 104 && draws[0].Brightness == 600);

	type.Image = nullptr;
	type.SpawnsTiberium = false;
	type.IsAnimated = false;
	cell.LightConvert = savedLight;
	TechnoClass::DrawShadows = savedShadows;
	TacticalClass::HeightToPixelFactor = savedFactor;
	TerrainClass::TiberiumPalette = savedOre;
}

// --- ToggleClass::Action ---

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
};

struct Peer : GadgetClass
{
	void PeerToPeer(unsigned flags, unsigned * key, GadgetClass *) override
	{
		++Calls;
		LastFlags = flags;
		LastKey = *key;
	}
	int Calls = 0;
	unsigned LastFlags = 0;
	unsigned LastKey = 0;
};

struct Probe : ToggleClass
{
	Probe() : ToggleClass(7, 10, 20, 30, 40) {}
	void MarkRedraw() override { ++Redraws; }
	void StickyProcess(unsigned flags) override
	{
		++Stickies;
		LastSticky = flags;
	}
	int Redraws = 0;
	int Stickies = 0;
	unsigned LastSticky = 0;
};

void TestToggleAction()
{
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	Peer peer;
	Probe button;
	button.SendTo = &peer;
	unsigned key = 0;

	// No event: pressed follows the mouse; a redraw on each change only.
	mouse.XY1 = Point2D{10, 20};
	Check("idle: over the corner, pressed, a redraw", !button.Action(0, &key, KeyModifier::None) && button.IsPressed
		&& button.Redraws == 1 && button.Stickies == 1 && button.LastSticky == 0);
	button.Action(0, &key, KeyModifier::None);
	Check("idle: still over, no second redraw", button.IsPressed && button.Redraws == 1);
	mouse.XY1 = Point2D{40, 59};
	button.Action(0, &key, KeyModifier::None);
	Check("idle: one column past the right edge, let go", !button.IsPressed && button.Redraws == 2);
	mouse.XY1 = Point2D{39, 60};
	button.Action(0, &key, KeyModifier::None);
	Check("idle: one row past the bottom, still out", !button.IsPressed && button.Redraws == 2);
	mouse.XY1 = Point2D{9, 30};
	button.Action(0, &key, KeyModifier::None);
	Check("idle: left of it (the unsigned compare), out", !button.IsPressed && button.Redraws == 2);
	Check("idle: ControlClass told the peer of no event", peer.Calls == 5 && peer.LastFlags == 0);

	// A press: pressed, a redraw, ControlClass without the press bits,
	// the key cleared, true.
	key = 0x55;
	int const stickies = button.Stickies;
	Check("press: true", button.Action(0x11 | 0x100, &key, KeyModifier::Shift));
	// The sticky handling runs twice: here with the whole flags, then in
	// GadgetClass::Action (under ControlClass's) with what was left.
	Check("press: pressed, a redraw, the sticky handling twice", button.IsPressed
		&& button.Redraws == 3 && button.Stickies == stickies + 2 && button.LastSticky == 0x100);
	Check("press: ControlClass had the rest, the key it made cleared after", peer.Calls == 6
		&& peer.LastFlags == 0x100 && peer.LastKey == (7u | 0x8000u) && key == 0);

	// A release while pressed and over: let go, a redraw; ToggleType 0
	// leaves IsOn.
	mouse.XY1 = Point2D{12, 22};
	button.Action(0x04, &key, KeyModifier::None);
	Check("release: let go, a redraw, IsOn kept", !button.IsPressed && !button.IsOn && button.Redraws == 4
		&& peer.LastFlags == 0x04 && key == (7u | 0x8000u));
	// While not pressed: the release is dropped.
	key = 0;
	button.Action(0x44, &key, KeyModifier::None);
	Check("release: not pressed, dropped", peer.LastFlags == 0 && key == 0 && button.Redraws == 4);

	// ToggleType 1 flips IsOn on a release over the button.
	button.ToggleType = 1;
	button.IsPressed = true;
	button.Action(0x40, &key, KeyModifier::None);
	Check("type 1: on", button.IsOn && !button.IsPressed && peer.LastFlags == 0x40);
	button.IsPressed = true;
	button.Action(0x04, &key, KeyModifier::None);
	Check("type 1: off again", !button.IsOn && !button.IsPressed);
	// Released away from the button: no flip.
	mouse.XY1 = Point2D{200, 200};
	button.IsPressed = true;
	button.Action(0x04, &key, KeyModifier::None);
	Check("type 1: away, no flip, still let go", !button.IsOn && !button.IsPressed && peer.LastFlags == 0x04);

	// ToggleType 2 only turns it on.
	mouse.XY1 = Point2D{12, 22};
	button.ToggleType = 2;
	button.IsPressed = true;
	button.Action(0x04, &key, KeyModifier::None);
	Check("type 2: on", button.IsOn && !button.IsPressed);
	button.IsPressed = true;
	button.Action(0x04, &key, KeyModifier::None);
	Check("type 2: stays on", button.IsOn && !button.IsPressed);

	WWMouseClass::Instance = savedMouse;
}

// --- SideClass::Load ---

struct Stream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (Fail) {
			return static_cast<long>(0x80004005u);
		}
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long, unsigned long *) override { return 0; }
	void Word(unsigned value)
	{
		for (int i = 0; i < 4; ++i) {
			Bytes.push_back(static_cast<unsigned char>(value >> (8 * i)));
		}
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	bool Fail = false;
};

WideChar const Stale[] = u"stale";

void TestSideLoad()
{
	Stream stream;
	stream.Word(0x00ABC000); // the saved address
	std::vector<unsigned char> image(0xB4, 0);
	image[0x10] = 0x34; // the unique id
	image[0x11] = 0x12;
	stream.Bytes.insert(stream.Bytes.end(), image.begin(), image.end());
	stream.Word(3);
	stream.Word(4);
	stream.Word(0);
	stream.Word(9);
	stream.Word(0xEE); // not read

	SideClass side;
	side.HouseTypes.AddItem(1);
	side.HouseTypes.CapacityIncrement = 2;
	side.UIName = Stale;
	int const swizzles = SwizzleManagerClass::Instance.Swizzles_New.Count;
	CheckIs("side load: 0", side.Load(&stream), 0);
	Check("side load: the image's id, UIName made again", side.UniqueID == 0x1234 && side.UIName != Stale
		&& side.UIName != nullptr && side.UIName[0] == 0);
	Check("side load: the old list dropped, the three indices", side.HouseTypes.Count == 3
		&& side.HouseTypes.Items[0] == 4 && side.HouseTypes.Items[1] == 0 && side.HouseTypes.Items[2] == 9);
	Check("side load: the list's increment 10", side.HouseTypes.CapacityIncrement == 10
		&& side.HouseTypes.Capacity == 10 && side.HouseTypes.IsInitialized && side.HouseTypes.IsAllocated);
	CheckIs("side load: the count and three words read", static_cast<long long>(stream.Position),
		static_cast<long long>(4 + 0xB4 + 16));
	Check("side load: here I am", SwizzleManagerClass::Instance.Swizzles_New.Count == swizzles + 1);

	// The indices run out: what was not delivered is read as the last.
	Stream shortStream;
	shortStream.Word(1);
	shortStream.Bytes.insert(shortStream.Bytes.end(), image.begin(), image.end());
	shortStream.Word(3);
	shortStream.Word(8);
	SideClass shortSide;
	CheckIs("side load: a short stream, still 0", shortSide.Load(&shortStream), 0);
	Check("side load: the missing words repeat the last", shortSide.HouseTypes.Count == 3
		&& shortSide.HouseTypes.Items[1] == 8 && shortSide.HouseTypes.Items[2] == 8);

	// Internal_Load's error is answered; nothing else happens.
	Stream failing;
	failing.Fail = true;
	SideClass failed;
	failed.HouseTypes.AddItem(5);
	failed.UIName = Stale;
	Check("side load: a failed read answered", static_cast<int>(failed.Load(&failing)) < 0
		&& failed.HouseTypes.Count == 1 && failed.UIName == Stale);
	failed.UIName = nullptr;
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
}

} // namespace

int main()
{
	static World world;
	TestWeaponCrc();
	TestWarheadCrc();
	TestTechnoTypeCrc();
	TestTerrainDraw(world);
	TestToggleAction();
	TestSideLoad();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
