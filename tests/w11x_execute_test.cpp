// VERIFIES 0x6DD8B0 (TActionClass::Execute)
// VERIFIES 0x653810 (RadarClass::MapCell)
// VERIFIES 0x6E1FF0 (TActionClass::AllToHunt, through kind 6)
// VERIFIES 0x6E1330 (TActionClass::RevealAllMap, through kind 0x10)
// VERIFIES 0x6E0EF0 (TActionClass::SetAutoBaseBuilding, through kind 0x1E)
// VERIFIES 0x6E2660 (TActionClass::DisableUserInput, through kind 0x2E)
// VERIFIES 0x6E26C0 (TActionClass::EnableUserInput, through kind 0x2F)
// VERIFIES 0x6E26D0 (TActionClass::PanToWaypoint, through kind 0x30)
// VERIFIES 0x6E2950 (TActionClass::ReshroudMap, through kind 0x33)
// VERIFIES 0x6E0110 (TActionClass::ParticleAnimAtWP, through kind 0x58)
// VERIFIES 0x6E2790 (TActionClass::JumpCameraToWaypoint, through kind 0x70)
// (Wave 25b: the out-of-line copies of those cases, which Execute now
// calls; the same instructions as the cases checked by hand below.)
// (Through kind 0x10: every cell of the map's walk goes on to
// DisplayClass's MapCell with the player, by hand from the disassembly.)
// The dispatch, every kind from 1 to 0x91 and the kinds outside the table.
// Method: a stage with something for every handler to do, and a print of
// everything the handlers can change (the seams' calls, the houses, the
// scenario, the rules, the objects' recorders, the lists). For each kind
// the stage is set twice: once the handler the executable's case runs is
// called by name, once Execute is called with that kind; the two prints
// must be equal, and no other handler may leave the same print. The cases
// without a handler of their own (6, 0x10, 0x1E, 0x2E, 0x2F, 0x30, 0x33,
// 0x58, 0x70) are checked by hand from the disassembly. Not pinned: that an
// attached object that is no longer alive is passed on as none (no handler
// reads the object); kinds 0x13 (PlayAudio) and 0x15 (PlayEVA) need a
// sound device to leave a trace: for those two only "true, and nothing
// else changes" is checked. Kind 0x58 makes a particle system of type
// Value (0x62DC50, for nobody, aimed nowhere; in limbo, the game not
// running), deleted again. Kind
// 0x2B makes a voxel piece (VoxelAnimClass is concrete since wave 25a): its
// type flies at most 15 leptons a frame across, as the constructor divides
// by twice that (a type of 0 there is a fault, not run here).
#include "w11x_world.h"
#include "w12a_typerules.h"
#include "w11y_common.h"
#include "w14a_teamprobe.h"
#include "w27c2_systems.h"

#include "anim/animclass.h"
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "bitfont/bitfont.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "crate/crate.h"
#include "display/displayclass.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "ionblast/ionblastclass.h"
#include "messagelist/messagelistclass.h"
#include "overlay/overlayclass.h"
#include "platform/com.h"
#include "particle/particlesystemclass.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/tiberiumclass.h"
#include "smudge/smudgetypeclass.h"
#include "spotlight/spotlightclass.h"
#include "super/chronoscreeneffect.h"
#include "w13s_ddraw.h"
#include "ui/ownerdraw.h"
#include "super/lightningstorm.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "theme/themeclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggertypeclass.h"
#include "ui/textlabelclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "rules/rulesclass.h"
#include "w15a_ownedfont.h"

#include <functional>
#include <map>
#include <vector>

using namespace W11x;
using W10a::LentArray;
using W10a::World;

namespace {

World * worldPointer = nullptr;
Houses * housesPointer = nullptr;
#define world (*worldPointer)
#define houses (*housesPointer)

using Handler = bool (TActionClass::*)(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &);
using Print = std::vector<long long>;

// A game object that records the virtual calls the actions make and dies
// of damage that is at least its health.
template<class Base>
struct Rec : Base
{
	using Base::Base;
	void Sell(int control) override { Sold += 10 + control; }
	void Cheer(bool force) override { Cheers += force ? 100 : 1; }
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		Base::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses, preventPassengerEscape, attackingHouse);
		if (*damage >= this->Health) {
			this->Health = 0;
		}
		return DamageState::NowDead;
	}
	int Sold = 0;
	int Cheers = 0;
};

// A foot whose chrono warp (FootClass slot 322: 0x4DF7F0, converted; the
// recorder replaces the handler the seam had) is noted under 0x4DF7F0.
struct Warper : Rec<FakeFoot>
{
	bool ChronoWarpTo(CoordStruct coords) override
	{
		Note(0x4DF7F0u, static_cast<FootClass *>(this), coords.X, coords.Y, coords.Z);
		return true;
	}
};

struct Soldier : Rec<FakeInfantry>
{
	void GoBerzerk() override { ++Berzerks; }
	int Berzerks = 0;
};

// A building type whose CreateObject only counts.
struct Garage : BuildingTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		LastOwner = owner;
		++Asked;
		return nullptr;
	}
	HouseClass * LastOwner = nullptr;
	int Asked = 0;
};

// A projectile whose launch (BulletClass slot 124, MoveTo: the converted
// body 0x468670 is tested by its qualified name) is recorded.
struct Missile : FakeBullet
{
	bool MoveTo(CoordStruct const & where, Vector3D<double> const &) override
	{
		++Launches;
		Source = where;
		return true;
	}
	int Launches = 0;
	CoordStruct Source{0, 0, 0};
};

// BulletTypeClass::CreateBullet asks the COM registry for its BulletClass:
// the stage's projectile.
Missile * nextMissile = nullptr;
long MakeMissile(ClassID const &, void ** out)
{
	*out = static_cast<BulletClass *>(nextMissile);
	return nextMissile != nullptr ? 0 : static_cast<long>(0x8007000Eu);
}

struct Fountain : ParticleSystemClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		return DamageState::Unaffected;
	}
};

// Whether HouseClass declares the two fields case 0x1E reaches through
// `requires` guards.
template<class House>
bool HasAutoBase(House const * house)
{
	(void)house;
	return requires { house->AutoBaseBuilding; house->ConYards; };
}

WideChar const Caption[] = u"old";
unsigned slept = 0;
void RecordSleep(unsigned milliseconds) { slept += milliseconds; }

// The reinforcements of the team type the actions name (SpawnTeam,
// SpawnTeamAtWP, ChronoInTeam: Reinforcements::Send 0x65D8E0 and ChronoIn
// 0x65EC30, converted in wave 14a; before, seams the world noted). Its
// task force is a probe vehicle type (w14a_teamprobe.h) that always makes
// one; the vehicle notes the cell it is put on (Unlimbo, slot 54) and its
// Ammo then (ChronoIn takes one), and stays off the map (false), every
// neighbour occupied (slot 107), so it is deleted. At waypoint 3 (5,5),
// inside the usable area, it is tried on the nearest free place
// (NearByLocation); without a waypoint (the zero cell) Place deletes it at
// once.
std::vector<long long> arrivals;

struct Arriver : FakeUnit
{
	bool Unlimbo(CoordStruct const & coords, DirType) override
	{
		arrivals.push_back((coords.X / 256) * 1000LL + coords.Y / 256);
		arrivals.push_back(Ammo);
		return false;
	}
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const override { return 1; }
};

struct ArriverType : W14a::ProbeType
{
	FakeUnit * Make() override { return new Arriver; }
};

void WireReinforcements(TeamTypeClass & type)
{
	static W14a::TeamProbe * const probe = [] {
		W14a::TeamProbe * const made = new W14a::TeamProbe(new ArriverType);
		made->Type->Answer = [](W14a::ProbeType *) { return true; };
		// Speed type 1 (Track): the one the stage's clear ground lets
		// through (GroundType Cost[1]), so a nearby place is found.
		made->Type->SpeedType = 1;
		return made;
	}();
	probe->Wire(type);
}

// The composite surface ChronoScreenEffect::Start (converted, wave 12a)
// measures for its snapshot; nothing is drawn on it here.
class Composite : public Surface
{
public:
	Composite() : Surface(300, 200) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
};

// Everything the handlers work on.
struct Stage
{
	// Types and other objects that never leave their lists: static.
	struct Fixed
	{
		Garage garage;                 // ID "HTNK", in BuildingTypeClass's array
		UnitTypeClass tank, boat;      // tank: ID "HTNK"; boat: Naval
		InfantryTypeClass trooper;
		AnimTypeClass flare, curtain, listedA, listedB;
		WarheadTypeClass c4, warhead;
		BulletTypeClass projectile;
		WeaponTypeClass filler, weapon, chem; // weapon: ID "NukePayload"; chem: "ChemLauncher"
		AnimTypeClass bolt, cloud;     // the rules' one lightning bolt and cloud
		SuperWeaponTypeClass superType;
		SuperClass superA, superB;
		TeamTypeClass teamType;
		TagTypeClass tagType;
		TriggerTypeClass triggerType;
		TActionClass nested;           // the action of triggerType: global 9 set
		TriggerClass trigger;          // of triggerType
		VoxelAnimTypeClass voxelType;
		SmudgeTypeClass crater;        // one cell, in SmudgeTypeClass's array
		TiberiumClass ore;             // drawn with crateType (which kind 0x3B makes a Tiberium overlay)
		OverlayTypeClass crateType;
		StartingTechnoStruct start;
		Composite composite;           // DSurface::Composite while the stage stands
		bool voices = VocClass::VoicesEnabled;
		int announcerOff = VoxClass::DisableCount;
		// The trigger type's destructor (wave 12t) deletes its chains: the
		// member action is unlinked first.
		~Fixed() { triggerType.FirstAction = nullptr; }
	};
	static Fixed & F()
	{
		static Fixed fixed;
		return fixed;
	}

	Stage()
		: lentBuildingTypes(BuildingTypeClass::Array, buildingTypes, 1), lentTechnoTypes(TechnoTypeClass::Array, technoTypes, 2),
		lentWeapons(WeaponTypeClass::Array, weapons, 3), lentBuildings(BuildingClass::Array, buildings, 3),
		lentInfantry(InitialValues::InfantryClass_Array, infantry, 1), lentA(houses.HouseA.Buildings, buildingsA, 1),
		lentB(houses.HouseB.Buildings, buildingsB, 2), lentSupers(houses.HouseA.Supers, supers, 2),
		lentVoxels(VoxelAnimTypeClass::Array, voxelTypes, 1), lentOverlays(OverlayTypeClass::Array, overlayTypes, 1),
		// (The starting unit's type makes no techno here: the executable
		// calls ForceCreate through null, so the entry is lent only with
		// the fix HouseRespawnNoTechno.)
		lentStart(houses.HouseB.StartingUnits, starts, Fixes::Enabled ? 1 : 0), lentSystems(ParticleSystemClass::Array, systems, 1),
		lentTriggers(TriggerClass::Array, triggers, 1), lentSmudges(SmudgeTypeClass::Array, smudgeTypes, 1),
		lentUnitTypes(UnitTypeClass::Array, unitTypes, 1)
	{
		Fixed & f = F();
		WireReinforcements(f.teamType);
		std::strcpy(f.garage.ID, "HTNK");
		std::strcpy(f.tank.ID, "HTNK");
		std::strcpy(f.boat.ID, "BOAT");
		f.boat.Naval = true;
		f.garage.HasSpotlight = true;
		f.garage.Powered = true; // GoOffline acts only on a building that needs power
		f.garage.Strength = 500;
		for (AnimTypeClass * type : {&f.flare, &f.curtain, &f.listedA, &f.listedB}) {
			type->End = 10;
			type->LoopEnd = 8;
			type->LoopCount = 2;
			type->Rate = 3;
			type->MiddleFrameIndex = 5;
		}
		// MapClass::DamageArea is real: both warheads reach one cell, so
		// the witness in the waypoint's cell sees the blasts.
		f.c4.CellSpread = 1.0f;
		f.warhead.CellSpread = 1.0f;
		for (WeaponTypeClass * each : {&f.weapon, &f.chem}) {
			each->Damage = 250;
			each->Warhead = &f.warhead;
			each->Projectile = &f.projectile;
		}
		// The converted callees find these by name (WeaponTypeClass::
		// FindIndex, AnimTypeClass::FindIndexUnlessNone).
		std::strcpy(f.filler.ID, "Filler");
		std::strcpy(f.weapon.ID, "NukePayload");
		std::strcpy(f.chem.ID, "ChemLauncher");
		std::strcpy(f.listedA.ID, "METSMALL");
		std::strcpy(f.listedB.ID, "METLARGE");
		// LightningStorm::Strike (converted) needs the rules' bolt (its
		// picture's height) and a cloud type; LightningStorm::Start
		// (converted) only books a storm while the rules defer it.
		static W11y::Shape boltPicture(30, 40, 1);
		for (AnimTypeClass * type : {&f.bolt, &f.cloud}) {
			type->End = 10;
			type->LoopEnd = 8;
			type->LoopCount = 2;
			type->Rate = 3;
			type->MiddleFrameIndex = 5;
		}
		f.bolt.Image = boltPicture.Get();
		boltTypes[0] = &f.bolt;
		cloudTypes[0] = &f.cloud;
		world.Rules.LightningDeferment = 25;
		// The storm's random place is drawn within the map's cell bounds.
		savedBounds = MapClass::Instance.MapCoordBounds;
		MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, World::Side - 1, World::Side - 1};
		world.Rules.LightningStormDuration = 400;
		nextMissile = &bullet;
		Platform_RegisterComClass(ClassID{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}},
			MakeMissile);
		for (int i = 0; i < 4; ++i) {
			savedCameos[i] = TabClass::Instance.Tabs[i].CameoCount;
		}
		// SidebarClass::AddCameo (converted) sorts superweapon cameos by
		// their types: both numbers are of the stage's one type.
		f.superType.UIName = u"Bolt";
		superTypes[0] = superTypes[1] = &f.superType;
		savedSuperTypes = SuperWeaponTypeClass::ArrayItems;
		savedSuperCount = SuperWeaponTypeClass::ArrayCount;
		SuperWeaponTypeClass::ArrayItems = superTypes;
		SuperWeaponTypeClass::ArrayCount = 2;
		f.superType.RechargeTime = 300;
		f.teamType.Owner = nullptr;
		f.nested.ActionKind = 0x1C;
		f.nested.Value = 9;
		f.triggerType.FirstAction = &f.nested;
		f.triggerType.Difficulty[0] = f.triggerType.Difficulty[1] = f.triggerType.Difficulty[2] = true;
		f.trigger.Type = &f.triggerType;
		f.crateType.ArrayIndex = 0;
		f.crater.Width = 1;
		f.crater.Height = 1;
		smudgeTypes[0] = &f.crater;
		f.ore.ArrayIndex = 0;
		f.ore.Image = &f.crateType;
		f.ore.NumImages = 1;
		ores[0] = &f.ore;
		savedOreItems = TiberiumClass::Array.Items;
		savedOreCount = TiberiumClass::Array.Count;
		TiberiumClass::Array.Items = ores;
		TiberiumClass::Array.Count = 1;
		unitTypes[0] = &f.tank;
		f.start.Unit = &f.garage;
		f.start.Cell = CellStruct{8, 8};
		buildingTypes[0] = &f.garage;
		technoTypes[0] = &f.tank;
		technoTypes[1] = &f.boat;
		weapons[0] = &f.filler;
		weapons[1] = &f.weapon;
		weapons[2] = &f.chem;
		buildings[0] = &attachedOn;
		buildings[1] = &attachedOff;
		buildings[2] = &ownA;
		infantry[0] = &soldier;
		buildingsA[0] = &ownA;
		buildingsB[0] = &attachedOn;
		buildingsB[1] = &attachedOff;
		supers[0] = &f.superA;
		supers[1] = &f.superB;
		voxelTypes[0] = &f.voxelType;
		f.voxelType.MaxXYVel = 15.0;
		f.voxelType.MinZVel = 3.5;
		f.voxelType.MaxZVel = 5.0;
		f.voxelType.StartSound = -1;
		f.voxelType.Duration = 30;
		overlayTypes[0] = &f.crateType;
		starts[0] = &f.start;
		systems[0] = &fountain;
		triggers[0] = &f.trigger;
		animTypes[0] = &f.listedA;
		animTypes[1] = &f.listedB;
		savedAnimItems = AnimTypeClass::ArrayItems;
		savedAnimCount = AnimTypeClass::ArrayCount;
		AnimTypeClass::ArrayItems = animTypes;
		AnimTypeClass::ArrayCount = 2;
		savedSleep = TActionClass::SystemSleep;
		TActionClass::SystemSleep = &RecordSleep;
		world.Rules.C4Warhead = &f.c4;
		world.Rules.DropZoneAnim = &f.flare;
		world.Rules.IronCurtainInvokeAnim = &f.curtain;
		world.Rules.IronCurtainDuration = 60;
		world.Rules.RevealTriggerRadius = 1;
		world.Rules.CheerSound = -1;
		world.Rules.SavourDelay = 0.5; // the grace period of HouseClass::Win / Lose: 450 frames
		world.Rules.WoodCrateImg = &f.crateType;
		world.Rules.WaterCrateImg = &f.crateType;
		world.Rules.CrateRegen = 1.0;
		GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
		SessionClass::Instance.GameMode = 0;
		baseAnims = AnimClass::Array.Count;
		baseVoxels = VoxelAnimClass::Array.Count;
		baseDestroyed = DestroyedObjects.Count;
		baseBlasts = IonBlastClass::Array.Count;
		baseEvents = RadarEventClass::Array.Count;
		baseOverlays = OverlayClass::Array.Count;
		baseTeams = TeamClass::Array.Count;
		baseSpots = SpotlightClass::Array.Count;
		baseManifesting = LightningStorm::CloudsManifesting.Count;
		basePresent = LightningStorm::CloudsPresent.Count;
		// The light flashes show with a bright warhead at full detail.
		f.c4.Bright = true;
		f.c4.CombatLightSize = 0.0f;
		Detail::MinFrameRate = 20;
		Detail::BufferZoneWidth = 0;
		FPSCounter::ReducedEffects = false;
		FPSCounter::CurrentFrameRate = 30;
		GameOptionsClass::Instance.DetailLevel = 2;
		// A font whose every character is one pixel wide, for the message
		// list.
		static std::vector<unsigned short> symbols(0x10000, 1);
		static unsigned char bitmaps[4] = {1, 1, 1, 1};
		static BitFont::InternalData data{};
		data.SymbolDataSize = 1;
		data.SymbolTable = symbols.data();
		data.Bitmaps = bitmaps;
		static BitFont font;
		// Data of its own: the destructor frees it.
		W15aFont::Own(font, data, sizeof bitmaps);
		font.DefaultGlyph = nullptr;
		font.LineHeight = 10;
		font.TabWidth = 8;
		font.CharSpacing = 1;
		savedFont = BitFont::Instance;
		BitFont::Instance = &font;
	}

	~Stage()
	{
		Clean();
		if (team != nullptr) {
			team->FirstUnit = nullptr;
			delete team;
		}
		delete tag;
		AnimTypeClass::ArrayItems = savedAnimItems;
		AnimTypeClass::ArrayCount = savedAnimCount;
		TActionClass::SystemSleep = savedSleep;
		world.At(8, 8).FirstObject = nullptr;
		BitFont::Instance = savedFont;
		Platform_ClearComClasses();
		nextMissile = nullptr;
		MapClass::Instance.MapCoordBounds = savedBounds;
		SuperWeaponTypeClass::ArrayItems = savedSuperTypes;
		SuperWeaponTypeClass::ArrayCount = savedSuperCount;
		TiberiumClass::Array.Items = savedOreItems;
		TiberiumClass::Array.Count = savedOreCount;
		for (int i = 0; i < 4; ++i) {
			TabClass::Instance.Tabs[i].CameoCount = savedCameos[i];
		}
	}

	// What the handlers made goes away.
	void Clean()
	{
		while (AnimClass::Array.Count > baseAnims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (!anim->InLimbo) {
				anim->Limbo();
			}
			delete anim;
		}
		while (IonBlastClass::Array.Count > baseBlasts) {
			delete IonBlastClass::Array.Items[IonBlastClass::Array.Count - 1];
		}
		// A voxel piece the action made (kind 0x2B; out of the map: the
		// game is not running, so it was never placed).
		while (VoxelAnimClass::Array.Count > baseVoxels) {
			delete VoxelAnimClass::Array.Items[VoxelAnimClass::Array.Count - 1];
		}
		while (SpotlightClass::Array.Count > baseSpots) {
			delete SpotlightClass::Array.Items[SpotlightClass::Array.Count - 1];
		}
		MessageListClass::Instance.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 2000);
		RadarEventClass::Array.Count = baseEvents;
		OverlayClass::Array.Count = baseOverlays;
		// A team the action made (the stage's own is kept or made anew).
		for (int i = TeamClass::Array.Count - 1; i >= 0; --i) {
			TeamClass * const each = TeamClass::Array.Items[i];
			if (each != team) {
				each->FirstUnit = nullptr;
				delete each;
			}
		}
		DestroyedObjects.Count = baseDestroyed;
		LightningStorm::CloudsManifesting.Count = baseManifesting;
		LightningStorm::CloudsPresent.Count = basePresent;
	}

	static bool Listed(TagClass * tag)
	{
		for (int i = 0; i < TagClass::Array.Count; ++i) {
			if (TagClass::Array.Items[i] == tag) {
				return true;
			}
		}
		return false;
	}

	static bool Listed(TeamClass * team)
	{
		for (int i = 0; i < TeamClass::Array.Count; ++i) {
			if (TeamClass::Array.Items[i] == team) {
				return true;
			}
		}
		return false;
	}

	// The same starting point for every run.
	void Reset()
	{
		Fixed & f = F();
		HouseClass & a = houses.HouseA;
		HouseClass & b = houses.HouseB;
		Clean();
		Drawing::DirtyAreas.Count = 0;
		calls.clear();
		slept = 0;
		arrivals.clear();
		nextMissile = &bullet;
		bullet.SetWeaponType(nullptr);
		bullet.Launches = 0;
		bullet.Source = CoordStruct{0, 0, 0};
		// What the converted callees change: the storm's booking, the
		// alliances, the sidebar's strips, the talk bubble.
		LightningStorm::Coords = CellStruct{0, 0};
		LightningStorm::Owner = nullptr;
		LightningStorm::Deferment = 0;
		LightningStorm::Duration = -1;
		TechnoClass::TalkBubbleKind = 0;
		TechnoClass::TalkBubbleObject = nullptr;
		for (int i = 0; i < 4; ++i) {
			TabClass::Instance.Tabs[i].CameoCount = savedCameos[i];
			TabClass::Instance.Tabs[i].AllowedToDraw = i == 0;
		}
		TabClass::Instance.ActiveTabIndex = 0;
		TabClass::Instance.unknown_53A0 = 0;
		blasts.clear();
		Unsorted::CurrentFrame = 100;
		Unsorted::UserInputLocked = false;
		LightningStorm::Active = false;
		LightningStorm::TimeToEnd = false;

		for (HouseClass * house : {&a, &b}) {
			house->Production = false;
			house->AutocreateAllowed = false;
			house->AITriggersActive = false;
			house->AIMode = 0;
			house->PreferredTargetType = 0;
			house->RatioAITriggerTeam = house->RatioTeamAircraft = house->RatioTeamInfantry = house->RatioTeamBuildings = 0;
			house->Visionary = 0;
			house->RadarBlackoutTimer = CDTimerClass{};
			house->PreferredTargetCell = CellStruct{9, 9};
			house->PreferredDefensiveCell = CellStruct{9, 9};
			house->BaseCenter = CellStruct{9, 9};
			house->BaseSpawnCell = CellStruct{9, 9};
			house->RecheckTechTree = false;
			house->Base.BaseNodes.Count = 0;
			house->Allies = 0;
			house->AllToHunt = false;
			house->MapIsClear = false;
			house->Base.Center = CellStruct{9, 9};
			// HouseClass::Win / Lose / ForceEnd are real: computer houses
			// in the campaign, undecided, no grace period running.
			house->IsHumanPlayer = false;
			house->IsInPlayerControl = false;
			house->IsWinner = false;
			house->IsLoser = false;
			house->IsGameOver = false;
			house->BorrowedTime = CDTimerClass{};
		}
		houses.Owner.RecheckTechTree = false;

		ScenarioClass & scenario = world.Scenario;
		scenario.Random = Randomizer(4242u);
		scenario.ClearWaypoints();
		scenario.Waypoints[3] = CellStruct{5, 5};
		scenario.Waypoints[4] = CellStruct{6, 6};
		scenario.TrainCrate = scenario.TiberiumGrowthEnabled = scenario.VeinGrowthEnabled = scenario.IceGrowthEnabled = false;
		scenario.AmbientOriginal = scenario.AmbientTarget = 0;
		scenario.MissionTimer.StartTime = -1;
		scenario.MissionTimer.TimeLeft = 1000;
		scenario.MissionTimerTextCSF = Caption;
		scenario.MissionTimerText[0] = 'x';
		scenario.NormalLighting.Tint = LightingTint{11, 22, 33};
		scenario.UserInputLocked = false;
		scenario.PauseCount = 0;
		scenario.IsGamePaused = false;
		// ChronoScreenEffect::Start (converted, wave 12a): the effect off,
		// voices and the announcer as they were. Its snapshot (a DSurface,
		// 0x4BA5A0, converted in wave 13a) is left behind each time.
		ChronoScreenEffect::Status = 0;
		ChronoScreenEffect::Duration = 0;
		ChronoScreenEffect::FullDuration = 0;
		ChronoScreenEffect::Snapshot = nullptr;
		VocClass::VoicesEnabled = f.voices;
		VoxClass::DisableCount = f.announcerOff;
		DSurface::Composite = &f.composite;
		scenario.PauseTimer = CDTimerClass{};
		for (int index : {7, 9}) {
			scenario.GlobalVariables[index].Value = false;
			scenario.LocalVariables[index].Value = false;
		}
		world.Rules.AmbientChangeRate = world.Rules.AmbientChangeStep = 0.0;
		ThemeClass::Instance.QueuedTheme = 0;

		MapClass & map = MapClass::Instance;
		map.VisibleRect = RectangleStruct{-10, -2, 30, 30};
		map.Redraws = 0;
		for (Crate & crate : map.Crates) {
			crate.Location = CellStruct{1, 1};
		}
		map.Crates[9].Location = CellStruct{0, 0};
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				world.At(x, y).Flags = static_cast<unsigned>(CellFlag::IsPlot);
				world.At(x, y).ShroudCounter = 0;
				world.At(x, y).AltFlags = 0;
				world.At(x, y).Visibility = 0;
				world.At(x, y).SmudgeTypeIndex = -1;
				world.At(x, y).OverlayData = 0;
				world.At(x, y).OverlayTypeIndex = -1;
			}
		}
		// A one-cell smudge and a mapped cell in fog: MapClass::ClearAllSmudges
		// and DisplayClass::GrowShroud (both converted) each have something
		// of their own to do.
		world.At(6, 6).SmudgeTypeIndex = 0;
		world.At(6, 6).SmudgeData = 0;
		world.At(7, 7).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
		// The witness is off the map until a kind that blasts it puts it
		// there (the real callees that walk TechnoClass::Array pass over a
		// techno in limbo). It belongs to house B: the tactical passes of
		// the screen ZoomIn and ZoomOut draw (real since wave 19g) ask every
		// techno's owner whether the player controls it, as the executable,
		// whose technos all have one.
		witness.InLimbo = true;
		witness.IsOnMap = false;
		witness.NextObject = nullptr;
		witness.Owner = &b;
		// Ore only for kind 0x3B; an index for BuildingClass::EjectOccupants
		// (converted) to reset.
		f.crateType.Tiberium = false;
		for (FakeBuilding * building : {&attachedOn, &attachedOff, &ownA}) {
			building->FiringOccupantIndex = 3;
		}
		world.Tactical.VisibleCellCount = 0;
		world.Tactical.Redrawing = false;
		world.Tactical.Point_D0 = Point2D{-1, -1};
		world.Tactical.field_D8 = -1.0f;
		DisplayClass & display = DisplayClass::Instance;
		display.CurrentBuilding = &attachedOn;
		display.CurrentBuildingType = &f.garage;
		display.RepairMode = display.SellMode = false;
		display.PowerToggleMode = display.PlanningMode = display.PlaceBeaconMode = true;
		TabClass::Instance.Tabs[2].CameoCount = 1;

		f.garage.Asked = 0;
		f.tank.TechLevel = 0;
		for (SuperClass * super : {&f.superA, &f.superB}) {
			super->Type = &f.superType;
			super->Owner = &a;
			super->IsPresent = true;
			super->IsOneTime = false;
			super->IsReady = false;
			super->IsSuspended = false;
			super->CanHold = true;
			super->CustomChargeTime = -1;
			super->RechargeTimer = CDTimerClass{};
			super->RechargeTimer.TimeLeft = 150;
			super->ChargeDrainState = 0;
		}
		SuperClass::ShowTimers.Count = 0;

		// The trigger of the type the actions name.
		f.trigger.Enabled = true;
		f.trigger.Destroyed = false;

		// A tag of the tag type and a team of the team type, made anew when
		// an action deleted them.
		if (tag == nullptr || !Listed(tag)) {
			tag = new TagClass(&f.tagType);
		}
		if (team == nullptr || !Listed(team)) {
			team = new TeamClass;
			team->Type = &f.teamType;
			TeamClass::Array.AddItem(team);
		}
		team->FirstUnit = nullptr;

		// The objects. Attached to the houses' tag: two buildings of house
		// B (one with power), a soldier and a foot; loose: a building of
		// house A and three more feet, one for each wake-up action.
		auto place = [](TechnoClass & techno, HouseClass * owner, TagClass * attachedTag) {
			techno.Health = 40;
			techno.IsAlive = true;
			techno.IsOnMap = true;
			techno.InLimbo = false;
			techno.Owner = owner;
			techno.AttachedTag = attachedTag;
			techno.Flashing.DurationRemaining = 0;
			techno.Group = 0;
		};
		for (Rec<FakeBuilding> * building : {&attachedOn, &attachedOff, &ownA}) {
			place(*building, &b, &houses.Tag);
			building->Type = &f.garage;
			building->HasPower = true;
			building->Spotlight = nullptr;
			building->MindControlledByHouse = nullptr;
			building->OriginallyOwnedByHouse = nullptr;
			building->Sold = building->Cheers = 0;
			building->OwningHousesSet = building->DamagesReceived = 0;
			building->LastDamage = 0;
			building->LastDamagePreventedEscape = false;
			building->CustomSound = -1;
		}
		attachedOn.Spotlight = &light;
		light.BehaviourMode = SpotlightBehaviour::None;
		attachedOff.HasPower = false;
		ownA.Owner = &a;
		ownA.AttachedTag = nullptr;
		// The house B building that stands where the house started.
		world.At(8, 8).FirstObject = nullptr;
		place(soldier, &b, &houses.Tag);
		soldier.Type = &f.trooper;
		soldier.Berzerks = soldier.Sold = soldier.Cheers = 0;
		soldier.OwningHousesSet = soldier.DamagesReceived = 0;
		struct Row { Rec<FakeFoot> * Foot; HouseClass * Owner; TagClass * Tag; Mission Sleeping; int Group; UnitTypeClass * Type; };
		Row const rows[4] = {
			{&attachedHarmless, &b, &houses.Tag, Mission::Harmless, 0, &f.tank},
			{&sleeper, &b, nullptr, Mission::Sleep, 0, &f.tank},
			{&harmlessOfA, &a, nullptr, Mission::Harmless, 0, &f.tank},
			{&grouped, &b, nullptr, Mission::Harmless, 7, &f.boat},
		};
		for (Row const & row : rows) {
			place(*row.Foot, row.Owner, row.Tag);
			row.Foot->CurrentMission = row.Sleeping;
			row.Foot->QueuedMission = Mission::None;
			row.Foot->Group = row.Group;
			row.Foot->TypePtr = row.Type;
			row.Foot->Sold = row.Foot->Cheers = 0;
			row.Foot->OwningHousesSet = row.Foot->DamagesReceived = 0;
			row.Foot->LastDamagePreventedEscape = false;
		}
		fountain.IsAlive = true;
		fountain.TimeToDie = false;
		fountain.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	}

	// Everything a handler can have changed.
	Print Take(bool answer)
	{
		Fixed & f = F();
		Print print;
		auto add = [&print](long long value) { print.push_back(value); };
		add(answer ? 1 : 0);
		add(static_cast<long long>(calls.size()));
		for (SeamCall const & call : calls) {
			add(call.Address);
			for (std::intptr_t const arg : call.Args) {
				add(arg);
			}
		}
		add(bullet.Launches);
		add(bullet.Source.X);
		add(bullet.Source.Z);
		add(bullet.GetWeaponType() == &f.weapon ? 1 : bullet.GetWeaponType() == &f.chem ? 2 : 0);
		add(LightningStorm::Coords.X * 1000 + LightningStorm::Coords.Y);
		add(LightningStorm::Owner == &houses.HouseB ? 2 : LightningStorm::Owner == &houses.HouseA ? 1 : 0);
		add(LightningStorm::Deferment);
		add(LightningStorm::Duration);
		add(LightningStorm::CloudsManifesting.Count - baseManifesting);
		add(TechnoClass::TalkBubbleKind);
		add(static_cast<long long>(arrivals.size()));
		for (long long const cell : arrivals) {
			add(cell);
		}
		add(TechnoClass::TalkBubbleObject != nullptr);
		for (int i = 0; i < 4; ++i) {
			add(TabClass::Instance.Tabs[i].CameoCount);
		}
		add(TabClass::Instance.ActiveTabIndex);
		add(TabClass::Instance.unknown_53A0);
		add(slept);
		add(Unsorted::UserInputLocked);
		add(LightningStorm::TimeToEnd);
		for (HouseClass * house : {&houses.HouseA, &houses.HouseB, &houses.Owner}) {
			add(house->Production);
			add(house->AutocreateAllowed);
			add(house->AITriggersActive);
			add(house->AIMode);
			add(house->PreferredTargetType);
			add(house->RatioAITriggerTeam);
			add(house->RatioTeamAircraft);
			add(house->RatioTeamInfantry);
			add(house->RatioTeamBuildings);
			add(house->Visionary);
			add(house->RadarBlackoutTimer.TimeLeft);
			add(house->PreferredTargetCell.X * 1000 + house->PreferredTargetCell.Y);
			add(house->PreferredDefensiveCell.X * 1000 + house->PreferredDefensiveCell.Y);
			add(house->BaseCenter.X * 1000 + house->BaseCenter.Y);
			add(house->BaseSpawnCell.X * 1000 + house->BaseSpawnCell.Y);
			add(house->RecheckTechTree);
			add(house->Allies);
			add(house->AllToHunt);
			add(house->MapIsClear);
			add(house->Base.Center.X * 1000 + house->Base.Center.Y);
			add(house->IsWinner);
			add(house->IsLoser);
			add(house->BorrowedTime.StartTime);
			add(house->BorrowedTime.TimeLeft);
		}
		// What the witness of the blasts took (MapClass::DamageArea).
		add(static_cast<long long>(blasts.size()));
		for (Blast const & blast : blasts) {
			add(blast.Distance);
			add(blast.Damage);
			add(blast.Warhead == &f.c4 ? 1 : blast.Warhead == &f.warhead ? 2 : 0);
		}
		ScenarioClass & scenario = world.Scenario;
		Randomizer peek = scenario.Random;
		add(peek.Random());
		add(scenario.TrainCrate);
		add(scenario.TiberiumGrowthEnabled);
		add(scenario.VeinGrowthEnabled);
		add(scenario.IceGrowthEnabled);
		add(scenario.AmbientOriginal);
		add(scenario.AmbientTarget);
		add(scenario.MissionTimer.StartTime);
		add(scenario.MissionTimer.TimeLeft);
		add(scenario.MissionTimerTextCSF == Caption ? 1 : scenario.MissionTimerTextCSF[0] == 0 ? 2 : 3);
		add(scenario.MissionTimerText[0]);
		add(scenario.NormalLighting.Tint.Red * 10000 + scenario.NormalLighting.Tint.Green * 100 + scenario.NormalLighting.Tint.Blue);
		add(scenario.UserInputLocked);
		add(scenario.PauseCount);
		add(ChronoScreenEffect::Status);
		add(ChronoScreenEffect::Duration);
		add(ChronoScreenEffect::FullDuration);
		add(VocClass::VoicesEnabled);
		add(VoxClass::DisableCount);
		add(scenario.PauseTimer.TimeLeft);
		for (int index : {7, 9}) {
			add(scenario.GlobalVariables[index].Value);
			add(scenario.LocalVariables[index].Value);
		}
		add(static_cast<long long>(world.Rules.AmbientChangeRate * 1000.0));
		add(static_cast<long long>(world.Rules.AmbientChangeStep * 1000.0));
		add(ThemeClass::Instance.QueuedTheme);

		MapClass & map = MapClass::Instance;
		add(map.VisibleRect.X * 1000 + map.VisibleRect.Width);
		add(map.Redraws);
		add(map.Crates[9].Location.X);
		add(world.At(5, 5).OverlayData);
		long long shroud = 0;
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				shroud = shroud * 31 + world.At(x, y).Flags;
			}
		}
		add(shroud);
		long long alt = 0;
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				alt = alt * 31 + world.At(x, y).AltFlags;
			}
		}
		add(alt);
		add(world.At(6, 6).SmudgeTypeIndex);
		add(world.Tactical.Redrawing);
		add(world.Tactical.Point_D0.X * 100000LL + world.Tactical.Point_D0.Y);
		add(static_cast<long long>(world.Tactical.field_D8 * 100000.0f));
		DisplayClass & display = DisplayClass::Instance;
		add(display.CurrentBuilding != nullptr);
		add(display.CurrentBuildingType != nullptr);
		add(display.PowerToggleMode + 2 * display.PlanningMode + 4 * display.PlaceBeaconMode);

		add(f.garage.Asked);
		add(f.tank.TechLevel);
		for (SuperClass * super : {&f.superA, &f.superB}) {
			add(super->IsPresent);
			add(super->IsOneTime);
			add(super->IsReady);
			add(super->CanHold);
			add(super->CustomChargeTime);
			add(super->RechargeTimer.StartTime);
			add(super->RechargeTimer.TimeLeft);
		}
		add(f.trigger.Enabled);
		add(f.trigger.Destroyed);
		add(Listed(tag));
		add(Listed(team));
		add(TeamClass::Array.Count - baseTeams);
		add(AnimClass::Array.Count - baseAnims);
		if (AnimClass::Array.Count > baseAnims) {
			AnimClass const * const newest = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			add(newest->Type == &f.flare ? 1 : newest->Type == &f.curtain ? 2 : newest->Type == &f.listedA ? 3
				: newest->Type == &f.listedB ? 4 : 5);
			add(newest->IsInert);
			add(newest->Location.Z);
		}
		add(IonBlastClass::Array.Count - baseBlasts);
		add(SpotlightClass::Array.Count - baseSpots);
		if (SpotlightClass::Array.Count > baseSpots) {
			add(SpotlightClass::Array.Items[SpotlightClass::Array.Count - 1]->Size);
		}
		int lines = 0;
		for (GadgetClass * line = MessageListClass::Instance.MessageList; line != nullptr; line = line->GetNext()) {
			++lines;
		}
		add(lines);
		add(RadarEventClass::Array.Count - baseEvents);
		add(OverlayClass::Array.Count - baseOverlays);
		add(VoxelAnimClass::Array.Count - baseVoxels);
		if (VoxelAnimClass::Array.Count > baseVoxels) {
			VoxelAnimClass const * const piece = VoxelAnimClass::Array.Items[VoxelAnimClass::Array.Count - 1];
			add(piece->Type == &F().voxelType);
			add(piece->OwnerHouse != nullptr);
			add(piece->Duration);
		}
		add(DestroyedObjects.Count - baseDestroyed);
		for (Rec<FakeBuilding> * building : {&attachedOn, &attachedOff, &ownA}) {
			add(building->Sold);
			add(building->HasPower);
			add(building->OwningHousesSet);
			add(building->DamagesReceived);
			add(building->LastDamage);
			add(building->LastDamagePreventedEscape);
			add(building->Flashing.DurationRemaining);
			add(building->MindControlledByHouse != nullptr);
			add(building->Cheers);
			add(building->CustomSound);
		}
		add(static_cast<long long>(light.BehaviourMode));
		add(soldier.Berzerks);
		add(soldier.OwningHousesSet);
		add(soldier.DamagesReceived);
		add(soldier.Cheers);
		for (Rec<FakeFoot> * foot : {&attachedHarmless, &sleeper, &harmlessOfA, &grouped}) {
			add(static_cast<long long>(foot->QueuedMission));
			add(foot->OwningHousesSet);
			add(foot->DamagesReceived);
			add(foot->LastDamagePreventedEscape);
			add(foot->Flashing.DurationRemaining);
			add(foot->Cheers);
		}
		add(fountain.TimeToDie);
		for (FakeBuilding const * building : {&attachedOn, &attachedOff, &ownA}) {
			add(building->FiringOccupantIndex);
		}
		add(Drawing::DirtyAreas.Count);
		return print;
	}

	BuildingTypeClass * buildingTypes[1];
	TechnoTypeClass * technoTypes[2];
	WeaponTypeClass * weapons[3];
	AnimTypeClass * boltTypes[1];
	AnimTypeClass * cloudTypes[1];
	BuildingClass * buildings[3];
	InfantryClass * infantry[1];
	BuildingClass * buildingsA[1];
	BuildingClass * buildingsB[2];
	SuperClass * supers[2];
	VoxelAnimTypeClass * voxelTypes[1];
	OverlayTypeClass * overlayTypes[1];
	StartingTechnoStruct * starts[1];
	ParticleSystemClass * systems[1];
	TriggerClass * triggers[1];
	AnimTypeClass * animTypes[2];
	Rec<FakeBuilding> attachedOn, attachedOff, ownA;
	FakeBuildingLight light;
	Soldier soldier;
	Warper attachedHarmless, sleeper, harmlessOfA, grouped;
	Missile bullet;
	Fountain fountain;
	Witness witness; // stands in the waypoint's cell for the kinds that blast it
	TagClass * tag = nullptr;
	TeamClass * team = nullptr;
	LentArray<BuildingTypeClass *> lentBuildingTypes;
	LentArray<TechnoTypeClass *> lentTechnoTypes;
	LentArray<WeaponTypeClass *> lentWeapons;
	LentArray<BuildingClass *> lentBuildings;
	LentArray<InfantryClass *> lentInfantry;
	LentArray<BuildingClass *> lentA;
	LentArray<BuildingClass *> lentB;
	LentArray<SuperClass *> lentSupers;
	LentArray<VoxelAnimTypeClass *> lentVoxels;
	LentArray<OverlayTypeClass *> lentOverlays;
	LentArray<StartingTechnoStruct *> lentStart;
	LentArray<ParticleSystemClass *> lentSystems;
	LentArray<TriggerClass *> lentTriggers;
	SmudgeTypeClass * smudgeTypes[1];
	LentArray<SmudgeTypeClass *> lentSmudges;
	UnitTypeClass * unitTypes[1];
	LentArray<UnitTypeClass *> lentUnitTypes;
	TiberiumClass * ores[1];
	TiberiumClass ** savedOreItems;
	int savedOreCount;
	LentArray<AnimTypeClass *> lentBolts{world.Rules.WeatherConBolts, boltTypes, 1};
	LentArray<AnimTypeClass *> lentClouds{world.Rules.WeatherConClouds, cloudTypes, 1};
	AnimTypeClass ** savedAnimItems;
	int savedAnimCount;
	void (*savedSleep)(unsigned);
	int baseAnims, baseVoxels, baseDestroyed, baseBlasts, baseEvents, baseOverlays, baseTeams, baseSpots;
	int baseManifesting = 0;
	int basePresent = 0;
	int savedCameos[4] = {};
	LTRBStruct savedBounds{};
	SuperWeaponTypeClass * superTypes[2] = {};
	SuperWeaponTypeClass ** savedSuperTypes = nullptr;
	int savedSuperCount = 0;
	BitFont * savedFont;
};

Stage * stagePointer = nullptr;
#define stage (*stagePointer)

// One row of the table: the kind, the handler its case runs, the number
// the action carries (Value), and what the stage needs beyond its
// starting point for the handler to leave a trace.
struct Row
{
	int Kind;
	Handler Run;
	int Value;
	std::function<void()> Prepare;
};

void Arm(TActionClass & action, Row const & row)
{
	Stage::Fixed & f = Stage::F();
	action.ActionKind = row.Kind;
	action.Value = row.Value;
	action.Value2 = 50;
	action.Waypoint = 3;
	action.TeamType = &f.teamType;
	action.TagType = &f.tagType;
	action.TriggerType = &f.triggerType;
	action.Param3 = -9;
	action.Param4 = -2;
	action.Param5 = 28;
	action.Param6 = 30;
	std::strcpy(action.TechnoID, "HTNK");
	action.Text[0] = '\0';
	// PlayMovie's frame loader (OwnerDraw::LoadFrame, 0x72DDB0, converted
	// in wave 13b) has no files to load here: the frame counts as loaded
	// before each row (PlayMovie unloads it again at its end).
	OwnerDraw::FrameLoaded = true;
}

void TestTable()
{
	static TActionClass action;
	Stage::Fixed & f = Stage::F();
	GameOptionsClass const & options = GameOptionsClass::Instance;
	int const savedSizes[4] = {options.ScreenWidth, options.ScreenHeight, options.ShellWidth, options.ShellHeight};
	HouseClass * const a = &houses.HouseA;
	HouseClass * const b = &houses.HouseB;
	(void)b;
	using T = TActionClass;
	auto none = std::function<void()>();
	std::vector<Row> rows = {
		{0x01, &T::WinnerIs, 5, none},
		{0x02, &T::LoserIs, 5, none},
		{0x03, &T::EnableProductionForHouse, 7, none},
		{0x04, &T::CreateTeam, 7, [&] { f.teamType.Owner = b; }},
		{0x05, &T::DestroyAllInstancesOfTeam, 7, none},
		{0x07, &T::SpawnTeam, 7, none},
		{0x08, &T::DiplayDropFlare, 7, none},
		{0x09, &T::FireSale, 7, none},
		// The window both the game's and the shell's size already: the
		// display mode around the movie (Game::ChangeVideoMode, 0x560BF0,
		// converted in wave 15a) is left alone.
		{0x0A, &T::PlayMovie, 7, [] {
			GameOptionsClass & options = GameOptionsClass::Instance;
			options.ScreenWidth = options.ShellWidth = DSurface::WindowBounds.Width;
			options.ScreenHeight = options.ShellHeight = DSurface::WindowBounds.Height;
		}},
		{0x0B, &T::PrintMessage, 7, [&] { std::strcpy(action.Text, "TXT_SOMETHING"); }},
		{0x0C, &T::DeleteTrigger, 7, none},
		{0x0D, &T::EnableAutocreateForHouse, 7, none},
		{0x0E, &T::SwitchAttachedObjectsToHouse, 7, none},
		{0x11, &T::RevealAroundWaypoint, 3, none},
		{0x12, &T::RevealZoneOfWaypoint, 3, none},
		{0x14, &T::PlayTheme, 7, none},
		{0x16, &T::ForceTrigger, 7, none},
		{0x17, &T::MissionTimerStart, 7, none},
		{0x18, &T::MissionTimerStop, 7, [&] { world.Scenario.MissionTimer.StartTime = 60; }},
		{0x19, &T::MissionTimerExtend, 7, none},
		{0x1A, &T::MissionTimerShorten, 7, none},
		{0x1B, &T::MissionTimerStartWithText, 7, none},
		{0x1C, &T::GlobalSet, 7, none},
		{0x1D, &T::GlobalClear, 7, [&] { world.Scenario.GlobalVariables[7].Value = true; }},
		{0x1F, &T::GrowShroud, 7, none},
		{0x20, &T::DestroyAttached, 7, none},
		{0x21, &T::Grant1ShotSW, 1, none},
		{0x22, &T::GrantPermanentSW, 1, none},
		{0x23, &T::SetTargetCell, 7, none},
		{0x24, &T::SwitchAllObjectsToHouse, 7, none},
		{0x25, &T::MakeTwoHousesAlly, 7, none},
		// HouseClass::MakeEnemy is converted: only an alliance can end.
		{0x26, &T::MakeTwoHousesEnemy, 7, [] { houses.HouseA.Allies = houses.HouseB.Allies = ~0u; }},
		{0x28, &T::ResizePlayerView, 7, none},
		{0x29, &T::PlayAnimAtWP, 1, none},
		{0x2A, &T::FireWeaponAtWP, 1, [&] { stage.witness.Put(CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0}); }},
		{0x2B, &T::PlayVoxelAnimAtWP, 0, none},
		{0x2C, &T::LightningStormStart, 7, none},
		{0x2D, &T::LightningStormStop, 7, [&] { LightningStorm::Active = true; }},
		{0x31, &T::ZoomIn, 7, none},
		{0x32, &T::ZoomOut, 7, none},
		{0x34, &T::SetAttachedSpotlightBehaviour, 2, none},
		{0x35, &T::EnableTrigger, 7, [&] { f.trigger.Enabled = false; }},
		{0x36, &T::DisableTrigger, 7, none},
		{0x37, &T::RadarEventAdd, 1, none},
		{0x38, &T::LocalSet, 7, none},
		{0x39, &T::LocalClear, 7, [&] { world.Scenario.LocalVariables[7].Value = true; }},
		{0x3A, &T::StartMeteorShower, 1, none},
		// MapClass::ReduceTiberiumAround is converted: ore at the waypoint.
		{0x3B, &T::ReduceTiberiumAt, 3, [] {
			Stage::F().crateType.Tiberium = true;
			world.At(5, 5).OverlayTypeIndex = 0;
			world.At(5, 5).OverlayData = 200;
		}},
		{0x3C, &T::SellAttachedBuildings, 7, none},
		{0x3D, &T::SendAttachedBuildingsOffline, 7, none},
		{0x3E, &T::SendAttachedBuildingsOnline, 7, none},
		{0x3F, &T::Apply100DamageAt, 3, [&] { stage.witness.Put(CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0}); }},
		{0x40, &T::SmallLightFlashAt, 3, none},
		{0x41, &T::MediumLightFlashAt, 3, none},
		{0x42, &T::LargeLightFlashAt, 3, none},
		{0x43, &T::PlayerWin, 7, none},
		{0x44, &T::PlayerLose, 7, none},
		// ForceEnd on an undecided house is WinnerIs's win with the grace
		// period; on a house that lost it only stamps the timer.
		{0x45, &T::EndScenario, 7, [&] { houses.HouseA.IsLoser = true; }},
		{0x46, &T::DeleteTag, 7, none},
		{0x47, &T::SetAmbientChangeStep, 0x40490FDB, none},
		{0x48, &T::SetAmbientChangeRate, 0x40490FDB, none},
		{0x49, &T::SetAmbientLevel, 7, none},
		{0x4A, &T::EnableAITriggers, 7, none},
		{0x4B, &T::DisableAITriggers, 7, [&] { houses.HouseB.AITriggersActive = true; }},
		{0x4C, &T::SetRatioAITeam, 7, none},
		{0x4D, &T::SetRatioAITeamAircraft, 7, none},
		{0x4E, &T::SetRatioAITeamInfantry, 7, none},
		{0x4F, &T::SetRatioAITeamUnits, 7, none},
		{0x50, &T::SpawnTeamAtWP, 7, none},
		{0x51, &T::WakeupAttachedObjects, 7, none},
		{0x52, &T::WakeupAllIdle, 7, none},
		{0x53, &T::WakeupAllHarmless, 7, none},
		{0x54, &T::WakeupGroup, 7, none},
		{0x55, &T::SetVeinGrowth, 7, none},
		{0x56, &T::SetTiberiumGrowth, 7, none},
		{0x57, &T::SetIceGrowth, 7, none},
		{0x59, &T::RemoveParticleSystemsAt, 7, none},
		{0x5A, &T::LightningStrikeAt, 7, none},
		{0x5B, &T::BerserkAttachedInfantry, 7, none},
		{0x5E, &T::IonBlastAtWP, 7, none},
		{0x5F, &T::NukeAtWP, 7, none},
		{0x60, &T::ChemLauncherAtWP, 7, none},
		{0x61, &T::ToggleTrainCrate, 7, none},
		{0x62, &T::PlayAudioAtRandomWP, 7, none},
		{0x63, &T::PlayAudioAtSpecificWP, 7, [&] { Game::IsActive = true; world.At(5, 5).FirstObject = &stage.ownA; }},
		// MapClass::ReshroudArea is converted: mapped cells around the
		// waypoint.
		{0x65, &T::ReshroudMapAroundWaypoint, 3, [] {
			for (int y = 3; y <= 7; ++y) {
				for (int x = 3; x <= 7; ++x) {
					world.At(x, y).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
				}
			}
		}},
		{0x66, &T::LightningStormAtWP, 7, none},
		{0x67, &T::MissionTimerSetText, 7, none},
		{0x68, &T::FlashTeamFor, 7, [&] { stage.team->FirstUnit = &stage.sleeper; }},
		{0x69, &T::TalkBubble, 7, [&] { stage.team->FirstUnit = &stage.sleeper; }},
		{0x6A, &T::SetTechLevelOfTechnoType, 7, none},
		{0x6B, &T::ChronoInTeam, 7, none},
		{0x6C, &T::CrateAtWP, 3, none},
		{0x6D, &T::IronCurtainAtWP, 7, none},
		{0x6E, &T::PauseScenarioFor, 7, none},
		{0x6F, &T::EjectOccupantsOfFirstAttachedBuilding, 7, none},
		{0x71, &T::Cheer, 7, none},
		{0x72, &T::SwitchToTab, 2, none},
		{0x73, &T::FlashCameo, 7, none},
		{0x74, &T::StopAudioAtSpecificWP, 7, [&] {
			Game::IsActive = true;
			world.At(5, 5).FirstObject = &stage.ownA;
			stage.ownA.CustomSound = 4;
		}},
		{0x76, &T::ClearSmudges, 7, none},
		{0x77, &T::DestroyAllObjectsOf, 7, none},
		{0x78, &T::DestroyAllBuildingsOf, 7, none},
		{0x79, &T::DestroyAllNonNavalUnitsOf, 7, none},
		{0x7A, &T::DestroyAllNavalUnitsOf, 7, none},
		{0x7B, &T::MindControlBuildingsOfHouse, 7, none},
		{0x7C, &T::RelinquishMindControlOfBuildingsOfHouse, 7, [&] {
			stage.ownA.OriginallyOwnedByHouse = &houses.HouseB;
			stage.ownA.MindControlledByHouse = &houses.HouseA;
		}},
		{0x7D, &T::SpawnBuilding, 7, none},
		{0x7E, &T::RestoreStartingUnitsOf, 7, none},
		{0x7F, &T::SetChronoScreenEffectState, 7, none},
		{0x80, &T::TeleportAllHouseObjectTo, 7, none},
		{0x81, &T::SetSWChargeLevel, 1, none},
		{0x82, &T::RestoreStartingBuildingsOf, 7, [&] {
			Game::IsActive = true;
			world.At(8, 8).FirstObject = &stage.attachedOn;
		}},
		{0x83, &T::FlashBuildingsOfType, 7, none},
		{0x84, &T::SetSWRechargeTime, 1, none},
		{0x85, &T::ResetSWRechargeTime, 1, [&] { f.superB.CustomChargeTime = 77; }},
		{0x86, &T::ResetSW, 1, none},
		{0x87, &T::SetPreferredTargetCell, 7, none},
		{0x88, &T::ResetTargetCell, 7, none},
		{0x89, &T::SetBaseCenter, 7, none},
		{0x8A, &T::ResetBaseCenter, 7, none},
		{0x8B, &T::RadarBlackout, 7, none},
		{0x8C, &T::SetDefenseCell, 7, none},
		{0x8D, &T::ResetDefenseCell, 7, none},
		{0x8E, &T::SetTintRed, 7, none},
		{0x8F, &T::SetTintGreen, 7, none},
		{0x90, &T::SetTintBlue, 7, none},
		{0x91, &T::JumpCameraHome, 7, none},
	};
	// Two kinds run only with the fixes. DeleteTag deletes the stage's one
	// tag of the type, the last in the list: the executable walks up to
	// the count read before the deletion and so reaches the deleted tag
	// again in the list's stale last slot (freed memory, a fault;
	// DeleteTagLiveCount). ChronoInTeam's vehicle is never put down: the
	// executable detaches the head of the empty chain of arrivals (through
	// null, a fault; ChronoInNoneArrived).
	if constexpr (!Fixes::Enabled) {
		std::erase_if(rows, [](Row const & row) { return row.Kind == 0x46 || row.Kind == 0x6B; });
	}

	// What each handler leaves when called by name, and the stage's print
	// when nothing is done.
	bool const savedScores = ThemeClass::ScoresPresent;
	bool const savedOff = ThemeClass::MusicOff;
	AudioDeviceTag * const savedDevice = Audio::Device;
	static int device = 0;
	auto setUp = [&](Row const & row) {
		stage.Reset();
		// A whole-screen redraw stays asked for, as before any handler: the
		// screen drawn by ZoomIn and ZoomOut (GScreenClass::Render,
		// converted in wave 14a) clears it, and the cells registered with
		// the tactical view while it is clear stay registered for the frame.
		MapClass::Instance.RedrawBitfield = 2;
		Game::IsActive = false;
		f.teamType.Owner = nullptr;
		world.At(5, 5).FirstObject = nullptr;
		// Only the theme handler may see a sound device (a stand-in).
		ThemeClass::ScoresPresent = row.Kind == 0x14;
		ThemeClass::MusicOff = false;
		ThemeClass::Instance.Stream = nullptr;
		Audio::Device = row.Kind == 0x14 ? reinterpret_cast<AudioDeviceTag *>(&device) : savedDevice;
		Arm(action, row);
		if (row.Prepare) {
			row.Prepare();
		}
		calls.clear();
	};
	stage.Reset();
	Print const untouched = stage.Take(true);

	// For each kind: the stage as prepared, and as the handler called by
	// name leaves it.
	struct Trace { Print Before; Print After; };
	std::map<int, Trace> byName;
	for (Row const & row : rows) {
		setUp(row);
		Print const before = stage.Take(true);
		bool const answer = (action.*row.Run)(a, nullptr, &houses.Trigger, NoCell);
		byName[row.Kind] = Trace{before, stage.Take(answer)};
	}
	for (Row const & row : rows) {
		setUp(row);
		Print const before = stage.Take(true);
		bool const answer = action.Execute(a, nullptr, &houses.Trigger, NoCell);
		Print const after = stage.Take(answer);
		Trace const & named = byName[row.Kind];
		char what[96];
		std::snprintf(what, sizeof what, "kind 0x%02X runs its handler", row.Kind);
		Check(what, before == named.Before && after == named.After);
		// The comparison means something only when the handler leaves a
		// trace of its own, one no other handler leaves. (Without the fix
		// HouseRespawnNoTechno no starting unit is lent, so the two
		// RestoreStarting kinds have nothing to respawn: no trace.)
		if (!Fixes::Enabled && (row.Kind == 0x7E || row.Kind == 0x82)) {
			continue;
		}
		std::snprintf(what, sizeof what, "kind 0x%02X: the handler leaves a trace", row.Kind);
		Check(what, named.Before != named.After);
		for (Row const & other : rows) {
			Trace const & theirs = byName[other.Kind];
			if (other.Kind != row.Kind && other.Run != row.Run && theirs.Before == named.Before && theirs.After == named.After) {
				std::snprintf(what, sizeof what, "kind 0x%02X is told apart from kind 0x%02X", row.Kind, other.Kind);
				Check(what, false);
			}
		}
	}

	// The kinds whose handlers leave no trace here. The two sidebar movie
	// kinds run Game::PlayMovieInSidebar (0x5BF390, converted in wave 15b,
	// no longer a recorded seam), which finds no movie file in the test
	// world and lists nothing.
	std::vector<Row> const silent = {
		{0x13, &T::PlayAudio, 7, none},
		{0x15, &T::PlayEVA, 7, none},
		{0x64, &T::PlayMovieInSidebar, 7, none},
		{0x75, &T::PlayMovieInSidebarPauseGame, 7, none},
	};
	for (Row const & row : silent) {
		setUp(row);
		bool const byHandler = (action.*row.Run)(a, nullptr, &houses.Trigger, NoCell);
		Print const first = stage.Take(byHandler);
		setUp(row);
		bool const answer = action.Execute(a, nullptr, &houses.Trigger, NoCell);
		char what[96];
		std::snprintf(what, sizeof what, "kind 0x%02X: true, and what its handler leaves", row.Kind);
		Check(what, answer && stage.Take(answer) == first);
		if (first == untouched) {
			std::printf("note: kind 0x%02X leaves no trace in the test world; its dispatch is not told apart from doing nothing\n",
				row.Kind);
		}
	}

	// The kinds that do nothing: 0, AllowWin (0x0F), 0x27, 0x5C, 0x5D and
	// everything past the table.
	for (int kind : {0, 0x0F, 0x27, 0x5C, 0x5D, 0x92, 0x93, 1000, -1}) {
		Row const row{kind, nullptr, 7, none};
		setUp(row);
		bool const answer = action.Execute(a, nullptr, &houses.Trigger, NoCell);
		char what[96];
		std::snprintf(what, sizeof what, "kind %d does nothing and answers true", kind);
		Check(what, answer && stage.Take(answer) == untouched);
	}

	// --- The cases without a handler of their own ---------------------------
	std::intptr_t const mapWord = P(&MapClass::Instance);

	// 0x06: the house Value names goes all to hunt; false without one.
	// HouseClass::All_To_Hunt is converted: the house's AllToHunt flag
	// shows it ran.
	setUp(Row{0x06, nullptr, 7, none});
	Check("kind 6 answers true", action.Execute(a, nullptr, &houses.Trigger, NoCell));
	Check("kind 6: the named house is told to hunt", b->AllToHunt && !a->AllToHunt);
	setUp(Row{0x06, nullptr, 44, none});
	Check("kind 6: false without such a house", !action.Execute(a, nullptr, &houses.Trigger, NoCell) && !b->AllToHunt);
	setUp(Row{0x06, nullptr, 7, none});
	Check("kind 6: false without a trigger", !action.Execute(a, nullptr, nullptr, NoCell) && !b->AllToHunt);

	// 0x10: the map is revealed to the player once: every cell the map's
	// walk hands out goes to RadarClass::MapCell (converted; it hands the
	// cell on to DisplayClass's MapCell, 0x4A9890, converted too) with the
	// player, so each ends up uncovered and mapped; the sidebar is
	// redrawn, and the player is Visionary from then on.
	setUp(Row{0x10, nullptr, 7, none});
	int cells = 0;
	MapClass::Instance.CellIteratorReset();
	CellClass * const firstCell = MapClass::Instance.CellIteratorNext();
	for (CellClass * each = firstCell; each != nullptr; each = MapClass::Instance.CellIteratorNext()) {
		++cells;
	}
	Check("kind 0x10 answers true", action.Execute(nullptr, nullptr, nullptr, NoCell));
	Check("kind 0x10: the map's walk hands out cells", cells > 0 && firstCell != nullptr);
	bool allMapped = true;
	MapClass::Instance.CellIteratorReset();
	for (CellClass * each = MapClass::Instance.CellIteratorNext(); each != nullptr; each = MapClass::Instance.CellIteratorNext()) {
		allMapped = allMapped && (each->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) != 0
			&& (each->Flags & static_cast<unsigned>(CellFlag::EdgeRevealed)) != 0;
	}
	Check("kind 0x10: every cell goes to MapCell with the player: mapped", allMapped);
	Check("kind 0x10: the player is visionary, the sidebar redrawn", a->Visionary == 1 && MapClass::Instance.Redraws == 1);
	calls.clear();
	Check("kind 0x10: nothing the second time", action.Execute(nullptr, nullptr, nullptr, NoCell) && calls.empty()
		&& MapClass::Instance.Redraws == 1);

	// 0x1E: automatic base building. On (Value's low byte): a house with
	// an empty base plan gets HouseClass::RestartBaseAtConYard
	// (converted): with a construction yard (a BuildConst type) the base
	// is centred on the yard's cell and a plan is made (GenerateBaseNodes,
	// 0x5054B0, converted in wave 12b: with a power plant any house can
	// build and no candidate types, a plan of that one node, moved to the
	// yard); one with a plan does not. Off: nothing more.
	{
		BuildingTypeClass * buildConst[1] = {&f.garage};
		LentArray<BuildingTypeClass *> lentConst(world.Rules.BuildConst, buildConst, 1);
		static BuildingTypeClass power;
		power.OwnerFlags = 0xFFFFFFFFu;
		power.RequiredHouses = 0xFFFFFFFFu;
		power.ForbiddenHouses = 0xFFFFFFFFu;
		power.AIBasePlanningSide = -1;
		power.ArrayIndex = 21;
		BuildingTypeClass * buildPower[1] = {&power};
		LentArray<BuildingTypeClass *> lentPower(world.Rules.BuildPower, buildPower, 1);
		f.garage.Strength = 500;
		CoordStruct const savedLocation = stage.ownA.Location;
		stage.ownA.Location = CoordStruct{3 * 256 + 128, 4 * 256 + 128, 0};
		// The plan's order here is the power plant alone: the executable
		// copies three of its words, reading past it (FIX
		// HouseBaseOrderFirstThree), so the plan is made only with the fix.
		if constexpr (Fixes::Enabled) {
			setUp(Row{0x1E, nullptr, 1, none});
			stage.ownA.Location = CoordStruct{3 * 256 + 128, 4 * 256 + 128, 0};
			Check("kind 0x1E answers true (fix)", action.Execute(a, nullptr, nullptr, NoCell));
			Check("kind 0x1E: an empty base plan is made at the yard (fix)", a->Base.BaseNodes.Count == 1
				&& a->Base.BaseNodes.Items[0].BuildingTypeIndex == 21 && a->Base.BaseNodes.Items[0].MapCoords.X == 3
				&& a->Base.BaseNodes.Items[0].MapCoords.Y == 4 && a->Base.Center.X == 3 && a->Base.Center.Y == 4);
		}
		setUp(Row{0x1E, nullptr, 1, none});
		if (a->Base.BaseNodes.Items == nullptr) {
			a->Base.BaseNodes.AddItem(BaseNodeClass{21, CellStruct{3, 4}, false, 0});
		}
		a->Base.BaseNodes.Count = 1;
		Check("kind 0x1E: a house with a plan keeps it", action.Execute(a, nullptr, nullptr, NoCell) && calls.empty()
			&& a->Base.Center.X == 9);
		a->Base.BaseNodes.Count = 0;
		setUp(Row{0x1E, nullptr, 0x100, none});
		Check("kind 0x1E: off by Value's low byte", action.Execute(a, nullptr, nullptr, NoCell) && calls.empty()
			&& a->Base.Center.X == 9);
		// LIBRARY Delta6 [AI] AIBiasSpawnCell=yes (Phobos 0.5): a computer
		// house in a network game with two yards centres on the one nearest
		// its start position (start 0, waypoint 0 at (1, 1)): ownA at
		// (2, 2), not gamemd's first yard at (8, 8).
		{
			setUp(Row{0x1E, nullptr, 1, none});
			CoordStruct const attachedAt = stage.attachedOn.Location;
			stage.attachedOn.Location = CoordStruct{8 * 256 + 128, 8 * 256 + 128, 0};
			stage.ownA.Location = CoordStruct{2 * 256 + 128, 2 * 256 + 128, 0};
			BuildingClass * yards[2] = {&stage.attachedOn, &stage.ownA};
			LentArray<BuildingClass *> lentYards(a->ConYards, yards, 2);
			if (a->Base.BaseNodes.Items == nullptr) {
				a->Base.BaseNodes.AddItem(BaseNodeClass{21, CellStruct{3, 4}, false, 0});
			}
			a->Base.BaseNodes.Count = 1;
			ScenarioClass & scenario = *ScenarioClass::Instance;
			int indices[16];
			for (int k = 0; k < 16; ++k) {
				indices[k] = scenario.HouseIndices[k];
				scenario.HouseIndices[k] = -1;
			}
			scenario.HouseIndices[0] = a->ArrayIndex;
			CellStruct const waypoint = scenario.Waypoints[0];
			scenario.Waypoints[0] = CellStruct{1, 1};
			int const mode = SessionClass::Instance.GameMode;
			SessionClass::Instance.GameMode = 3;
			bool const human = a->IsHumanPlayer;
			a->IsHumanPlayer = false;
			Check("kind 0x1E with two yards: gamemd's first", action.Execute(a, nullptr, nullptr, NoCell)
				&& a->Base.Center.X == 8 && a->Base.Center.Y == 8 && a->BaseSpawnCell.X == 8);
			CCINIClass ini;
			ini.WriteString("AI", "AIBiasSpawnCell", "yes");
			Library::Clear();
			Library::Select(Library::Id::Delta6);
			Library::Read_General(&ini);
			Check("kind 0x1E, delta6 AIBiasSpawnCell=yes: the yard nearest the start", action.Execute(a, nullptr, nullptr, NoCell)
				&& a->Base.Center.X == 2 && a->Base.Center.Y == 2 && a->BaseSpawnCell.X == 2);
			Library::Clear();
			a->IsHumanPlayer = human;
			SessionClass::Instance.GameMode = mode;
			scenario.Waypoints[0] = waypoint;
			for (int k = 0; k < 16; ++k) {
				scenario.HouseIndices[k] = indices[k];
			}
			a->Base.BaseNodes.Count = 0;
			stage.attachedOn.Location = attachedAt;
		}
		stage.ownA.Location = savedLocation;
	}
	if (!HasAutoBase(a)) {
		std::printf("note: HouseClass::AutoBaseBuilding / ConYards are not declared; kind 0x1E's flag and base centre are not checked\n");
	}

	// 0x2E: nothing is being placed any more, the cursor modes are off,
	// input is locked. 0x2F unlocks it.
	setUp(Row{0x2E, nullptr, 7, none});
	DisplayClass & display = DisplayClass::Instance;
	Check("kind 0x2E answers true", action.Execute(a, nullptr, nullptr, NoCell));
	Check("kind 0x2E: nothing is being placed", display.CurrentBuilding == nullptr && display.CurrentBuildingType == nullptr);
	Check("kind 0x2E: the cursor modes are off", !display.RepairMode && !display.SellMode && !display.PowerToggleMode
		&& !display.PlanningMode && !display.PlaceBeaconMode);
	Check("kind 0x2E: input is locked", world.Scenario.UserInputLocked && Unsorted::UserInputLocked);
	calls.clear();
	action.ActionKind = 0x2F;
	Check("kind 0x2F answers true", action.Execute(a, nullptr, nullptr, NoCell));
	Check("kind 0x2F: input is unlocked", !world.Scenario.UserInputLocked && !Unsorted::UserInputLocked);

	// 0x30: the view starts moving to the waypoint's middle on the ground
	// (a bridge higher on a bridge cell) at speed Value: what
	// TacticalClass::FocusOn does with that position.
	for (unsigned flags : {0u, 0x100u, 0x400u}) {
		setUp(Row{0x30, nullptr, 2, none});
		CoordStruct coords{5 * 256 + 128, 5 * 256 + 128, flags != 0 ? InitialValues::g_b0e6d4 : 0};
		world.Tactical.FocusOn(&coords, 2);
		Point2D const target = world.Tactical.Point_D0;
		float const fraction = world.Tactical.field_D8;
		setUp(Row{0x30, nullptr, 2, none});
		world.At(5, 5).Flags |= flags;
		Check("kind 0x30 answers true", action.Execute(a, nullptr, nullptr, NoCell));
		Check("kind 0x30: the view moves to the waypoint at speed Value", world.Tactical.Point_D0.X == target.X
			&& world.Tactical.Point_D0.Y == target.Y && world.Tactical.field_D8 == fraction && fraction != -1.0f);
	}
	{
		setUp(Row{0x30, nullptr, 2, none});
		CoordStruct flat{5 * 256 + 128, 5 * 256 + 128, 0};
		world.Tactical.FocusOn(&flat, 2);
		Point2D const flatTarget = world.Tactical.Point_D0;
		CoordStruct raised{5 * 256 + 128, 5 * 256 + 128, InitialValues::g_b0e6d4};
		world.Tactical.FocusOn(&raised, 2);
		Check("the bridge height shows in the view's target", world.Tactical.Point_D0.Y != flatTarget.Y);
	}

	// 0x33: MapClass::ReshroudMap (converted) with the acting house: the
	// player's map is covered again (every cell's mapped and revealed bits
	// cleared; the shroud counter is counted up but held at the cell's gap
	// count, 0 here, as CellClass::IncreaseShroudCounter does), the player
	// is no longer visionary, the sidebar redrawn (mode 2).
	setUp(Row{0x33, nullptr, 7, none});
	a->Visionary = 1;
	a->MapIsClear = true;
	world.At(5, 5).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
	world.At(5, 5).Flags |= static_cast<unsigned>(CellFlag::CenterRevealed) | static_cast<unsigned>(CellFlag::EdgeRevealed);
	MapClass::Instance.RedrawBitfield = 0;
	Check("kind 0x33 answers true", action.Execute(a, nullptr, nullptr, NoCell));
	Check("kind 0x33: the player is no longer visionary, the map not clear", a->Visionary == 0 && !a->MapIsClear);
	Check("kind 0x33: the cell is unmapped and unrevealed again", world.At(5, 5).AltFlags == 0
		&& (world.At(5, 5).Flags & 3u) == 0 && world.At(5, 5).ShroudCounter == 0);
	CheckIs("kind 0x33: the sidebar redrawn", MapClass::Instance.RedrawBitfield, 2);
	(void)mapWord;

	// 0x58: a particle system of type Value (0 here) at the waypoint's
	// middle on the ground, for nobody, aimed nowhere; true. The stage
	// lends the systems' Array full and not allocated, where the
	// constructor's AddItem lists nothing: here it is lent with room for
	// one more.
	{
		setUp(Row{0x58, nullptr, 0, none});
		ParticleSystemTypeClass * sprays[1] = {W27c2::SystemType()};
		LentArray<ParticleSystemTypeClass *> lentTypes(ParticleSystemTypeClass::Array, sprays, 1);
		int const systems = ParticleSystemClass::Array.Count;
		ParticleSystemClass * room[2] = {ParticleSystemClass::Array.Items[0], nullptr};
		LentArray<ParticleSystemClass *> lentRoom(ParticleSystemClass::Array, room, systems);
		ParticleSystemClass::Array.Capacity = 2;
		Check("kind 0x58 answers true", action.Execute(a, nullptr, nullptr, NoCell));
		Check("kind 0x58: a system of type 0, for nobody, aimed nowhere",
			W27c2::MadeSystems(systems, 1, sprays[0], nullptr, nullptr, nullptr)
			&& ParticleSystemClass::Array.Items[systems]->TargetCoords == CoordStruct{0, 0, 0});
		W27c2::DropSystems(systems);
		Check("kind 0x58: nothing else changes", stage.Take(true) == untouched);
	}

	// 0x70: the view jumps to the waypoint's middle on the ground, a
	// bridge higher on a bridge cell (either flag).
	// TacticalClass::SetTacticalPosition is converted: the view's
	// position is what it gives for the waypoint's middle (worked out by
	// calling it by hand first).
	auto viewAt = [&](int z) {
		CoordStruct where{5 * 256 + 128, 5 * 256 + 128, z};
		world.Tactical.SetTacticalPosition(&where);
		Point2D const expected = world.Tactical.TacticalCoord1;
		world.Tactical.TacticalCoord1 = Point2D{-7, -7};
		return expected;
	};
	setUp(Row{0x70, nullptr, 7, none});
	Point2D const flatView = viewAt(0);
	Check("kind 0x70 answers true", action.Execute(a, nullptr, nullptr, NoCell));
	Check("kind 0x70: the view is set to the waypoint", world.Tactical.TacticalCoord1.X == flatView.X
		&& world.Tactical.TacticalCoord1.Y == flatView.Y);
	for (unsigned flags : {0x100u, 0x400u}) {
		setUp(Row{0x70, nullptr, 7, none});
		world.At(5, 5).Flags |= flags;
		Point2D const raisedView = viewAt(InitialValues::g_b0e6d4);
		action.Execute(a, nullptr, nullptr, NoCell);
		Check("kind 0x70: a bridge higher on a bridge cell", world.Tactical.TacticalCoord1.X == raisedView.X
			&& world.Tactical.TacticalCoord1.Y == raisedView.Y && raisedView.Y != flatView.Y);
	}

	Game::IsActive = false;
	world.At(5, 5).FirstObject = nullptr;
	world.At(8, 8).FirstObject = nullptr;
	Audio::Device = savedDevice;
	ThemeClass::ScoresPresent = savedScores;
	ThemeClass::MusicOff = savedOff;
	GameOptionsClass::Instance.ScreenWidth = savedSizes[0];
	GameOptionsClass::Instance.ScreenHeight = savedSizes[1];
	GameOptionsClass::Instance.ShellWidth = savedSizes[2];
	GameOptionsClass::Instance.ShellHeight = savedSizes[3];
	stage.Reset();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	static World theWorld;
	worldPointer = &theWorld;
	static Houses theHouses;
	housesPointer = &theHouses;
	Seams seams;
	// ChronoScreenEffect::Start's snapshot (the DSurface constructor,
	// 0x4BA5A0) asks DirectDraw for a surface unchecked (a null DirectDraw
	// object faults in the executable): one that makes none is lent, so
	// the snapshot has no pixels.
	static FakeDirectDraw directDraw;
	Platform::IDirectDraw * const savedDirectDraw = Platform::DirectDraw;
	Platform::DirectDraw = &directDraw;
	// The screen drawn by ZoomIn and ZoomOut draws the radar's picture,
	// which asks the radar's surface unchecked (a fault without one in the
	// executable, see RadarPictureNoSurface): an empty one is lent.
	BSurface radarPicture(0, 0);
	Surface * const savedRadarPicture = RadarClass::Instance.unknown_121C;
	RadarClass::Instance.unknown_121C = &radarPicture;
	{
		Stage theStage;
		stagePointer = &theStage;
		TestTable();
		stagePointer = nullptr;
	}
	RadarClass::Instance.unknown_121C = savedRadarPicture;
	Platform::DirectDraw = savedDirectDraw;

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
