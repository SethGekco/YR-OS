// TerrainClass's destructor, damage, frame, scenario section and saved
// game (gamemd 0x71B7B0 - 0x71CF30).

#include "terrain/terrainclass.h"

#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma12.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "target/targetindex.h"
#include "trigger/triggerimage.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstdlib>

// gamemd 0x71B7B0 TerrainClass::~TerrainClass()
// gamemd 0x71D350 TerrainClass::~TerrainClass() (deleting)
TerrainClass::~TerrainClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	{
		TerrainClass * const self = this;
		int const index = Array.FindItemIndex(self); // 0xA8E988, slot 4
		if (index != -1 && index < Array.Count) {
			Array.RemoveItem(index); // inlined
		}
	}
	if (Game::IsActive && Type != nullptr) { // 0xA8E9A0; +0xC8
		// Quirk kept: the object is flagged alive before it leaves the map.
		IsAlive = true; // +0x90
		TerrainClass::Limbo(); // 0x71C930, called directly
	}
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840) under the
	// unique id (0x410220, through the interface at +0x04).
	TargetIndex.Remove_Index(Fetch_ID());
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x71B920 TerrainClass::ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *)
DamageState TerrainClass::ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
{
	if (warhead == nullptr) {
		return DamageState::Unaffected;
	}
	// Only a warhead that hurts wood, and only a type that is not Immune.
	if (!warhead->Wood || Type->Immune) { // +0x147; +0xC8, +0x233
		return DamageState::Unaffected;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 RelativeDamage.Terrain= (Ares 3.0): a share of
		// the tree's strength or health; a share of 0 leaves it alone.
		if (Library::Gamma12::Relative_Terrain(this, warhead, damage)) {
			return DamageState::Unaffected;
		}
	}
	DamageState const result = ObjectClass::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses, // 0x5F5390
		preventPassengerEscape, attackingHouse);
	if (result == DamageState::PostMortem) {
		return result;
	}
	if (result != DamageState::NowDead) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 forest fires (Ares 0.8): a Sparky= and Wood=
			// warhead sets an IsFlammable= tree alight.
			Library::Gamma6::Sparked(this, warhead, *damage);
		}
		return result;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 HasCrumblingFrames= (Phobos 0.4): it stays to
		// crumble; DestroyAnim= and the rest when that ends.
		if (Library::Delta4::Terrain_Crumbles(this)) {
			return result;
		}
		// LIBRARY Delta3 DestroyAnim=, DestroySound= (Phobos 0.3).
		Library::Delta3::Terrain_Destroyed(this);
	}
	if (Type->SpawnsTiberium) { // +0x2B1
		// An ore tree bursts: the explosion C4Warhead would make for 100
		// points on this ground, at the tree, drawn as an explosion is;
		// then 100 points of C4Warhead around it.
		CoordStruct const here = Location; // +0x9C
		LandType const land = MapClass::Instance.GetTargetCell(Point2D{here.X, here.Y})->Land; // 0x565730; +0xEC
		int const zAdjust = Game::GetExplosionZAdjust(here); // 0x48ACE0
		AnimTypeClass * const blast = MapClass::SelectDamageAnimation(100, RulesClass::Instance->C4Warhead, land, here); // 0x48A4F0; +0xFA8
		GameNew<AnimClass>(blast, here, 0, 1, 0x2600u, zAdjust, false); // 0x1C8 bytes; 0x421EA0
		CoordStruct const at = Location;
		MapClass::DamageArea(at, 100, nullptr, RulesClass::Instance->C4Warhead, true, nullptr); // 0x489280
		// CellClass::ChainReaction (0x489270) with the cell under the tree
		// (slot 110): an empty function (library.tsv: dropped).
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 ChainReaction= (Ares 0.5): Tiberian Sun's
			// reaction there.
			CellStruct under;
			Library::Gamma5::Chain_Reaction(MapClass::Instance.GetCellAt(*GetMapCoords(&under)));
		}
	} else if (IsBurning) { // +0xCC
		AnimClass::EndAnimsFollowing(this); // 0x422B80
	} else if (!IsCrumbling) { // +0xCD
		// The tree starts to fall: its stage from 0, a step every 2
		// frames. (The timer's Clock word gets an uninitialized stack
		// word in the executable; it is left alone here.)
		IsCrumbling = true;
		Animation.Rate = 2;                                 // +0xC0
		Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0xB4; 0xA8ED84
		Animation.Timer.TimeLeft = 2;                       // +0xBC
		Animation.Value = 0;                                // +0xAC
	}
	RectangleStruct rect;
	TacticalClass::Instance->RegisterDirtyArea(*GetRenderDimensions(&rect), false); // slot 75; 0x887324; 0x6D2790
	Disappear(true); // slot 55
	UnInit();        // slot 62
	return result;
}

// gamemd 0x71C730 TerrainClass::Update()
void TerrainClass::Update()
{
	ObjectClass::Update(); // 0x5F3E70
	// An animated type, standing still, starts its animation with the
	// chance AnimationProbability: a draw's absolute value modulo 1,000,000,
	// times 1e-06 (0x7EF918, chopped), below the probability (or the
	// probability not a number: fcompp's C0).
	if (Type->IsAnimated && Animation.Rate == 0) { // +0x2B3; +0xC0
		int const draw = ScenarioClass::Instance->Random.Random(); // 0xA8B230 +0x218; 0x65C780
		// cdq/xor/sub: INT_MIN stays negative (its remainder too).
		int const magnitude = static_cast<int>(draw < 0 ? 0u - static_cast<unsigned>(draw) : static_cast<unsigned>(draw));
		double const chance = FPU::Chop_Multiply(static_cast<double>(magnitude % 1000000), 1e-06);
		if (!(chance >= static_cast<double>(Type->AnimationProbability))) { // +0x2A4
			// The Clock word gets an uninitialized stack word; left alone.
			Animation.Value = 0;
			Animation.Rate = Type->AnimationRate; // +0x2A0
			Animation.Timer.StartTime = Unsorted::CurrentFrame;
			Animation.Timer.TimeLeft = Type->AnimationRate;
		}
	}
	// The stage counter's step (StageClass's update, inlined).
	if (Animation.Timer.GetTimeLeft() != 0 || Animation.Rate == 0) { // 0x426630
		Animation.HasChanged = false; // +0xB0
		return;
	}
	Animation.HasChanged = true;
	Animation.Value += Animation.Step; // +0xC4
	Animation.Timer.StartTime = Unsorted::CurrentFrame;
	Animation.Timer.TimeLeft = Animation.Rate;
	if (IsCrumbling) {
		if constexpr (Library::Points) {
			// LIBRARY Delta4 HasCrumblingFrames= (Phobos 0.4): its own end.
			if (Library::Delta4::Crumbled(this)) {
				return;
			}
		}
		// A fallen tree goes at its shape's last frame. The original reads
		// the shape unchecked; without one the tree stays here.
		SHPStruct const * const image = Type->GetImage(); // slot 39
		if (image != nullptr && Animation.Value == image->Frames - 1) { // +0x6
			UnInit(); // slot 62
			return;
		}
	}
	// An animated ore tree spawns ore half way through its animation and
	// stands still again.
	// LIBRARY Delta3 (Phobos 0.3): any animated terrain stands still there,
	// only an ore tree spawning.
	if ((Type->SpawnsTiberium || (Library::Points && Library::Delta3::Animated_Terrain(Type))) && Type->IsAnimated) {
		SHPStruct const * const image = Type->GetImage();
		// LIBRARY Delta4 AnimationLength= (Phobos 0.4).
		if (image != nullptr && Animation.Value == (Library::Points
				? Library::Delta4::Terrain_Anim_Length(Type, image->Frames / 2) : image->Frames / 2)) {
			Animation.Value = 0;
			Animation.Rate = 0;
			Animation.Timer.StartTime = Unsorted::CurrentFrame;
			Animation.Timer.TimeLeft = 0;
			CoordStruct const here = Location;
			// LIBRARY Delta2 SpawnsTiberium.* (Phobos 0.2): the type's spread.
			if (!(Library::Points && (!Type->SpawnsTiberium || Library::Delta2::Spawn_Tiberium(this)))) {
				MapClass::Instance.GetTargetCell(Point2D{here.X, here.Y})->SpreadTiberium(true); // 0x483780
			}
		}
	}
}

// gamemd 0x71CA70 TerrainClass::Read_INI(CCINIClass &) (?)
void TerrainClass::Read_INI(CCINIClass & ini)
{
	ini.Reset(); // 0x526B00
	// The section's name through the pointer at 0x7F51F0 ("Terrain",
	// 0x8172E0), read again at each use.
	int const count = ini.GetKeyCount("Terrain"); // 0x526960
	for (int i = 0; i < count; ++i) {
		char const * const key = ini.GetKeyName("Terrain", i); // 0x526CC0
		char name[0x80];
		TerrainTypeClass * type = nullptr;
		if (ini.ReadString("Terrain", key, "", name, sizeof(name)) != 0) { // 0x528A10; "" at 0x889F64
			type = TerrainTypeClass::FindOrAllocate(name); // 0x71E2A0
		}
		// The key is the cell's number: X + Y * 1000 from NewINIFormat 4
		// on, X + Y * 128 before (C division and remainder, 16-bit parts).
		int const number = std::atoi(key); // 0x7C9BFD
		CellStruct cell;
		if (ScenarioClass::NewINIFormat >= 4) { // 0xA8ED7C
			cell = CellStruct{static_cast<short>(number % 1000), static_cast<short>(number / 1000)};
		} else {
			cell = CellStruct{static_cast<short>(number % 128), static_cast<short>(number / 128)};
		}
		if (type != nullptr) {
			GameNew<TerrainClass>(type, cell); // 0xE0 bytes; 0x71BB90
		}
	}
}

// gamemd 0x71CB90 TerrainClass::Write_INI(CCINIClass &) (?)
void TerrainClass::Write_INI(CCINIClass & ini)
{
	ini.Clear("Terrain", nullptr); // 0x5257C0
	// The count is read again each time round.
	for (int i = 0; i < Array.Count; ++i) {
		TerrainClass * const terrain = Array.Items[i];
		if (terrain == nullptr || terrain->InLimbo || !terrain->IsAlive) { // +0x81; +0x90
			continue;
		}
		CellStruct position;
		CellStruct const cell = *terrain->GetMapCoords(&position); // slot 110
		char key[12];
		std::snprintf(key, sizeof(key), "%d", cell.X + cell.Y * 1000); // 0x7C8EF4; 0x817F6C
		ini.WriteString("Terrain", key, terrain->Type->ID); // 0x528660; +0xC8, +0x24
	}
}

// gamemd 0x71CDA0 TerrainClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TerrainClass::Load(IStream * stream)
{
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840) under the
	// id the object has before the load.
	TargetIndex.Remove_Index(Fetch_ID()); // the IRTTITypeInfo interface's slot 4
	long const result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (ObjectClass 0x5F3B50) and the four vtable
	// words: nothing to do here. IndexClass::Add_Index inlined (a table
	// that cannot grow takes nothing).
	TargetIndex.Add_Index(Fetch_ID(), this);
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type)); // 0x6CF240 on 0xB0C110; +0xC8
	return result;
}

// Not a game function: the fields at their offsets in the saved image
// (see AbstractClass::Pack_Image).
void TerrainClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	if (Size() < 0xE0) {
		return;
	}
	Put32(image, 0xAC, static_cast<unsigned>(Animation.Value));
	image[0xB0] = Animation.HasChanged ? 1 : 0;
	Put32(image, 0xB4, static_cast<unsigned>(Animation.Timer.StartTime));
	Put32(image, 0xB8, static_cast<unsigned>(Animation.Timer.Clock));
	Put32(image, 0xBC, static_cast<unsigned>(Animation.Timer.TimeLeft));
	Put32(image, 0xC0, static_cast<unsigned>(Animation.Rate));
	Put32(image, 0xC4, static_cast<unsigned>(Animation.Step));
	Put32(image, 0xC8, IdOf(Type));
	image[0xCC] = IsBurning ? 1 : 0;
	image[0xCD] = IsCrumbling ? 1 : 0;
	Put32(image, 0xD0, static_cast<unsigned>(unknown_rect_D0.X));
	Put32(image, 0xD4, static_cast<unsigned>(unknown_rect_D0.Y));
	Put32(image, 0xD8, static_cast<unsigned>(unknown_rect_D0.Width));
	Put32(image, 0xDC, static_cast<unsigned>(unknown_rect_D0.Height));
}

// Not a game function: the fields Pack_Image wrote; the type's id is the
// saved game's (Load hands it to the swizzle manager).
void TerrainClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	if (Size() < 0xE0) {
		return;
	}
	Animation.Value = static_cast<int>(Get32(image, 0xAC));
	Animation.HasChanged = image[0xB0] != 0;
	Animation.Timer.StartTime = static_cast<int>(Get32(image, 0xB4));
	Animation.Timer.Clock = static_cast<int>(Get32(image, 0xB8));
	Animation.Timer.TimeLeft = static_cast<int>(Get32(image, 0xBC));
	Animation.Rate = static_cast<int>(Get32(image, 0xC0));
	Animation.Step = static_cast<int>(Get32(image, 0xC4));
	Type = FromId<TerrainTypeClass>(Get32(image, 0xC8));
	IsBurning = image[0xCC] != 0;
	IsCrumbling = image[0xCD] != 0;
	unknown_rect_D0.X = static_cast<int>(Get32(image, 0xD0));
	unknown_rect_D0.Y = static_cast<int>(Get32(image, 0xD4));
	unknown_rect_D0.Width = static_cast<int>(Get32(image, 0xD8));
	unknown_rect_D0.Height = static_cast<int>(Get32(image, 0xDC));
}
