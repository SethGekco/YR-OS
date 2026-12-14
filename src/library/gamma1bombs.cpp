#include "library/gamma1.h"

#include "audio/vocclass.h"
#include "bomb/bombclass.h"
#include "file/filesystem.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <new>
#include <string>
#include <unordered_map>

// Not game functions: library Gamma 1's "Customizable Ivan Bombs" (the
// manual's IvanBomb.* weapon keys) and the whole bomb shape for the fuse
// (IvanBomb.FlickerRate=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

struct BombKeys
{
	WarheadTypeClass * Warhead = nullptr; // IvanBomb.Warhead= (none: [CombatDamage] IvanWarhead)
	bool Damaged = false;
	int Damage = 0;                       // IvanBomb.Damage=
	bool Detachable = true;               // IvanBomb.Detachable=
	bool DestroysBridges = true;          // IvanBomb.DestroysBridges=
	int Delay = -1;                       // IvanBomb.Delay= (-1 none)
	int AttachSound = -2;                 // IvanBomb.AttachSound= (-2 none; -1 a name that is no sound)
	int TickingSound = -2;                // IvanBomb.TickingSound=
	std::string Image;                    // IvanBomb.Image=, upper case ("" none)
	int FlickerRate = -1;                 // IvanBomb.FlickerRate= (-1 none)
	int CanDetonate = -1;                 // IvanBomb.CanDetonateTimeBomb= (Gamma 4; -1 not given)
	bool DeathBomb = false;               // IvanBomb.DeathBomb= (Gamma 9)
	bool DeathBombOnAllies = false;       // IvanBomb.DeathBombOnAllies=
	int CanDetonateDeath = -1;            // IvanBomb.CanDetonateDeathBomb= (-1 not given)
	bool DetonateOnSell = true;           // IvanBomb.DetonateOnSell=
};
std::unordered_map<std::string, BombKeys> Weapons; // by the weapon's ID, upper case

// Each planted bomb's keys while it lasts.
std::unordered_map<BombClass const *, BombKeys const *> Bombs;
BombKeys const * Planting = nullptr; // the keys of the weapon planting now

// The shapes named, loaded once each (null: not found).
struct Shape
{
	SHPStruct * Data = nullptr;
	bool Allocated = false;
};
std::unordered_map<std::string, Shape> Shapes;

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

BombKeys const * Keys_Of(BombClass const * bomb)
{
	if (bomb == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = Bombs.find(bomb);
	return found != Bombs.end() ? found->second : nullptr;
}

int Sound(INIClass * ini, char const * section, char const * key, int sound)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) == 0) {
		return sound;
	}
	return VocClass::FindIndex(value);
}

SHPStruct * Load_Shape(std::string const & name)
{
	auto const found = Shapes.find(name);
	if (found != Shapes.end()) {
		return found->second.Data;
	}
	Shape & shape = Shapes[name];
	shape.Data = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name.c_str(), shape.Allocated));
	return shape.Data;
}

} // namespace

void Read_Bomb_Keys(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	BombKeys & keys = Weapons[Upper(section)];
	char value[0x40];
	if (ini->ReadString(section, "IvanBomb.Warhead", "", value, sizeof(value)) != 0) {
		keys.Warhead = WarheadTypeClass::FindOrAllocate(value);
	}
	if (ini->ReadString(section, "IvanBomb.Damage", "", value, sizeof(value)) != 0) {
		keys.Damaged = true;
		keys.Damage = ini->ReadInteger(section, "IvanBomb.Damage", keys.Damage);
	}
	keys.Detachable = ini->ReadBool(section, "IvanBomb.Detachable", keys.Detachable);
	keys.DestroysBridges = ini->ReadBool(section, "IvanBomb.DestroysBridges", keys.DestroysBridges);
	keys.Delay = ini->ReadInteger(section, "IvanBomb.Delay", keys.Delay);
	keys.AttachSound = Sound(ini, section, "IvanBomb.AttachSound", keys.AttachSound);
	keys.TickingSound = Sound(ini, section, "IvanBomb.TickingSound", keys.TickingSound);
	if (ini->ReadString(section, "IvanBomb.Image", "", value, sizeof(value)) != 0) {
		keys.Image = Upper(value);
		// Gamma 2 (0.2): given without the extension, .shp added.
		if (Gamma_Series() >= 2) {
			keys.Image += ".SHP";
		}
	}
	keys.FlickerRate = ini->ReadInteger(section, "IvanBomb.FlickerRate", keys.FlickerRate);
	if (ini->ReadString(section, "IvanBomb.CanDetonateTimeBomb", "", value, sizeof(value)) != 0) {
		keys.CanDetonate = ini->ReadBool(section, "IvanBomb.CanDetonateTimeBomb", keys.CanDetonate == 1) ? 1 : 0;
	}
	// Gamma 9 (0.D): death bombs.
	if (Gamma9::In_Series()) {
		keys.DeathBomb = ini->ReadBool(section, "IvanBomb.DeathBomb", keys.DeathBomb);
		keys.DeathBombOnAllies = ini->ReadBool(section, "IvanBomb.DeathBombOnAllies", keys.DeathBombOnAllies);
		if (ini->ReadString(section, "IvanBomb.CanDetonateDeathBomb", "", value, sizeof(value)) != 0) {
			keys.CanDetonateDeath = ini->ReadBool(section, "IvanBomb.CanDetonateDeathBomb", keys.CanDetonateDeath == 1) ? 1 : 0;
		}
		keys.DetonateOnSell = ini->ReadBool(section, "IvanBomb.DetonateOnSell", keys.DetonateOnSell);
	}
}

void Note_Bomb_Weapon(WeaponTypeClass const * weapon)
{
	Planting = nullptr;
	if (weapon == nullptr || !In_Series()) {
		return;
	}
	auto const found = Weapons.find(Upper(weapon->ID));
	if (found != Weapons.end()) {
		Planting = &found->second;
	}
}

void Arm_Bomb(BombClass * bomb)
{
	if (bomb == nullptr || !In_Series()) {
		return;
	}
	// A bomb made where an older one was takes none of its keys.
	Bombs.erase(bomb);
	// Not given: [CombatDamage] IvanTimedDelay, rulesmd.ini's in series 1
	// to 4 (Gamma 5); else gamemd's Plant set the live one.
	int const delay = Planting != nullptr && Planting->Delay >= 0 ? Planting->Delay : Gamma5::Ivan_Delay();
	if (delay >= 0) {
		bomb->DetonationFrame = bomb->PlantingFrame + delay;
	}
	if (Planting == nullptr) {
		return;
	}
	Bombs[bomb] = Planting;
	// Gamma 9 (0.D): a death bomb on an enemy's or an ally's object.
	if (Gamma9::In_Series() && bomb->OwnerHouse != nullptr && bomb->Target != nullptr) {
		bool const allied = bomb->OwnerHouse->IsAlliedWith(bomb->Target);
		if (allied ? Planting->DeathBombOnAllies : Planting->DeathBomb) {
			bomb->DeathBomb = 1;
		}
	}
	if (Planting->TickingSound != -2) {
		bomb->TickSound = Planting->TickingSound;
	} else {
		// Not given: the global, rulesmd.ini's in series 1 to 3 (Gamma 4).
		bomb->TickSound = Gamma4::Bomb_Sound_Default(false, bomb->TickSound);
	}
}

int Bomb_Attach_Sound(BombClass const * bomb, int sound)
{
	BombKeys const * const keys = Keys_Of(bomb);
	if (keys == nullptr) {
		return sound;
	}
	// Not given: the global, rulesmd.ini's in series 1 to 3 (Gamma 4).
	return keys->AttachSound != -2 ? keys->AttachSound : Gamma4::Bomb_Sound_Default(true, sound);
}

bool Bomb_Can_Detonate(BombClass const * bomb, bool rule)
{
	BombKeys const * const keys = Keys_Of(bomb);
	// Gamma 4 (0.4): per weapon; 0.3 had the global only.
	if (keys == nullptr || keys->CanDetonate == -1 || Gamma_Series() < 4) {
		return rule;
	}
	return keys->CanDetonate == 1;
}

bool Bomb_Can_Detonate_Death(BombClass const * bomb, bool rule)
{
	BombKeys const * const keys = Keys_Of(bomb);
	if (keys == nullptr || keys->CanDetonateDeath == -1 || !Gamma9::In_Series()) {
		return rule;
	}
	return keys->CanDetonateDeath == 1;
}

bool Bomb_Detonates_On_Sell(BombClass const * bomb)
{
	BombKeys const * const keys = Keys_Of(bomb);
	return keys == nullptr || !Gamma9::In_Series() || keys->DetonateOnSell;
}

WarheadTypeClass * Bomb_Warhead(BombClass const * bomb, WarheadTypeClass * warhead)
{
	BombKeys const * const keys = Keys_Of(bomb);
	// Not given: rulesmd.ini's in series 1 to 4 (Gamma 5).
	return keys != nullptr && keys->Warhead != nullptr ? keys->Warhead : Gamma5::Ivan_Warhead(warhead);
}

int Bomb_Damage(BombClass const * bomb, int damage)
{
	BombKeys const * const keys = Keys_Of(bomb);
	return keys != nullptr && keys->Damaged ? keys->Damage : Gamma5::Ivan_Damage(damage); // as Bomb_Warhead
}

bool Bomb_Destroys_Bridges(BombClass const * bomb)
{
	BombKeys const * const keys = Keys_Of(bomb);
	return keys == nullptr || keys->DestroysBridges;
}

bool Bomb_Detachable(BombClass const * bomb)
{
	BombKeys const * const keys = Keys_Of(bomb);
	return keys == nullptr || keys->Detachable;
}

namespace {

// Gamma 12 (Ares 3.0, the "Bomb Overlay Image" section): the shape holds
// blocks of two frames for time bombs, then one frame for death bombs.
// A death bomb shows the last frame (gamemd's 12 of bombcurs.shp's 13).
// A time bomb's blocks run over its delay (the bomb's own frames), a
// block's second frame for the second half of each flicker, as gamemd's
// pairs; a rate of 0 runs every frame of every block over the delay
// instead. Whole blocks only: an odd count leaves the last frame out.
int Overlay_Frame(BombClass const * bomb)
{
	SHPStruct const * const shape = Bomb_Image(bomb, RulesClass::Instance->BOMBCURS_SHP);
	int const frames = shape != nullptr ? shape->Frames : 0;
	if (bomb->DeathBomb == 1) {
		return frames > 0 ? frames - 1 : 0;
	}
	int const blocks = frames / 2;
	if (blocks == 0) {
		return 0;
	}
	BombKeys const * const keys = Keys_Of(bomb);
	int const rate = keys != nullptr && keys->FlickerRate >= 0 ? keys->FlickerRate
		: Gamma5::Ivan_Flicker(RulesClass::Instance->IvanIconFlickerRate);
	int const delay = bomb->DetonationFrame - bomb->PlantingFrame;
	int const elapsed = Unsorted::CurrentFrame - bomb->PlantingFrame;
	int shown;
	if (rate > 0) {
		int step = delay / blocks;
		if (step < 1) {
			step = 1;
		}
		shown = elapsed / step * 2;
		if (Unsorted::CurrentFrame % (2 * rate) >= rate) {
			++shown;
		}
	} else {
		int step = delay / (blocks * 2);
		if (step < 1) {
			step = 1;
		}
		shown = elapsed / step;
	}
	if (shown < 0) {
		shown = 0;
	}
	if (shown > blocks * 2 - 1) {
		shown = blocks * 2 - 1;
	}
	return shown;
}

} // namespace

SHPStruct * Bomb_Image(BombClass const * bomb, SHPStruct * image)
{
	BombKeys const * const keys = Keys_Of(bomb);
	if (keys == nullptr || keys->Image.empty()) {
		return image;
	}
	SHPStruct * const own = Load_Shape(keys->Image);
	return own != nullptr ? own : image;
}

bool Bomb_Frame(BombClass const * bomb, int * frame)
{
	if (bomb == nullptr || frame == nullptr || !In_Series()) {
		return false;
	}
	if (Gamma_Series() >= 12) {
		*frame = Overlay_Frame(bomb);
		return true;
	}
	if (bomb->DeathBomb == 1) {
		return false;
	}
	SHPStruct const * const shape = Bomb_Image(bomb, RulesClass::Instance->BOMBCURS_SHP);
	int const frames = shape != nullptr ? shape->Frames : 0;
	if (frames <= 1) {
		*frame = 0;
		return true;
	}
	BombKeys const * const keys = Keys_Of(bomb);
	int const rate = keys != nullptr && keys->FlickerRate >= 0 ? keys->FlickerRate
		: Gamma5::Ivan_Flicker(RulesClass::Instance->IvanIconFlickerRate); // as Bomb_Warhead
	// The bomb's own delay (kept in its frames, so a loaded bomb's too).
	int step = (bomb->DetonationFrame - bomb->PlantingFrame) / (frames - 1);
	if (step < 1) {
		step = 1;
	}
	int shown = (Unsorted::CurrentFrame - bomb->PlantingFrame) / step;
	if (rate > 0 && Unsorted::CurrentFrame % (2 * rate) >= rate) {
		++shown;
	}
	if (shown < 0) {
		shown = 0;
	}
	if (shown > frames - 1) {
		shown = frames - 1;
	}
	*frame = shown;
	return true;
}

void Forget_Bomb(BombClass const * bomb)
{
	Bombs.erase(bomb);
}

void Forget_Bombs()
{
	Bombs.clear();
	Planting = nullptr;
}

void Reset_Bombs()
{
	Weapons.clear();
	Forget_Bombs();
	for (auto & entry : Shapes) {
		Shape & shape = entry.second;
		if (shape.Allocated && shape.Data != nullptr) {
			shape.Data->~SHPStruct();
			::operator delete(shape.Data);
		}
	}
	Shapes.clear();
}

} // namespace Gamma1
} // namespace Library
