// An animation's end (wave 12a).
// VERIFIES 0x4228E0 (AnimClass::~AnimClass)
// VERIFIES 0x426590 (AnimClass::~AnimClass, deleting)
// VERIFIES 0x428DE0 (AnimTypeClass::FreeLoadedImage)
//
// Expected values by hand from the disassembly.
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "display/displayclass.h"
#include "game/initialvalues.h"
#include "object/pointerexpirednotification.h"

#include <new>

using namespace W10a;

namespace {

// An owner that counts being put out (slot 95).
class Owner : public FakeObject
{
public:
	void Extinguish() override { ++Extinguished; }
	int Extinguished = 0;
};

// Hears of every animation that goes.
class Listener : public AbstractClass
{
public:
	Listener() { PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(this); }
	~Listener() override
	{
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidAnim.Array;
		int const index = list.FindItemIndex(this);
		if (index != -1) {
			list.RemoveItem(index);
		}
	}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Heard;
		Last = object;
		LastRemoved = removed;
	}
	int Heard = 0;
	AbstractClass * Last = nullptr;
	bool LastRemoved = false;
};

bool Listed(AnimClass * anim)
{
	return AnimClass::Array.FindItemIndex(anim) != -1;
}

bool InAnyLayer(ObjectClass * object)
{
	for (LayerClass & layer : LayerArray) {
		int const index = layer.FindItemIndex(object);
		if (index != -1 && index < layer.Count) {
			return true;
		}
	}
	return false;
}

bool ListedAsType(AbstractClass * object)
{
	return PointerExpiredNotification::NotifyInvalidType.Array.FindItemIndex(object) != -1;
}

AnimClass * Made()
{
	AnimClass * const anim = new FakeAnim;
	AnimClass::Array.AddItem(anim);
	return anim;
}

void Test_FreeLoadedImage()
{
	AnimTypeClass type;
	void * const block = ::operator new(16);
	auto reset = [&](bool demand, bool free) {
		type.DemandLoad = demand;
		type.FreeLoad = free;
		type.Image = static_cast<SHPStruct *>(block);
		type.ImageAllocated = true;
	};
	reset(true, false);
	type.FreeLoadedImage();
	Check("free: DemandLoad alone keeps the picture", type.Image == block && type.ImageAllocated);
	reset(false, true);
	type.FreeLoadedImage();
	Check("free: FreeLoad alone keeps the picture", type.Image == block && type.ImageAllocated);
	reset(true, true);
	type.ImageAllocated = false; // not asked
	type.FreeLoadedImage();
	Check("free: both: freed and cleared", type.Image == nullptr && !type.ImageAllocated);
	type.FreeLoadedImage();
	Check("free: no picture, nothing", type.Image == nullptr);
}

void Test_OutsideAGame()
{
	Game::IsActive = false;
	static AnimTypeClass type;
	type.DemandLoad = true;
	type.FreeLoad = true;
	type.Image = static_cast<SHPStruct *>(::operator new(16));
	static Owner owner;
	owner.HasParachute = true;
	Listener listener;
	int const before = AnimClass::Array.Count;

	AnimClass * const anim = Made();
	anim->Type = &type;
	anim->OwnerObject = &owner;
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(anim);
	delete anim; // slot 8, flag 1
	Check("outside: announced once, as removed", listener.Heard == 1 && listener.Last == anim && listener.LastRemoved);
	Check("outside: off the list", AnimClass::Array.Count == before && !Listed(anim));
	Check("outside: off the type listeners", !ListedAsType(anim));
	Check("outside: the type's loaded picture freed", type.Image == nullptr);
	Check("outside: the owner is not put out", owner.Extinguished == 0 && owner.HasParachute);

	// Unique id -2: the other list is searched, Array is not.
	AnimClass * const special = Made();
	special->UniqueID = -2;
	DynamicVectorClass<AnimClass *> & other = InitialValues::g_a83e00;
	int const otherBefore = other.Count;
	other.AddItem(special);
	delete special;
	Check("id -2: off the other list", other.Count == otherBefore && other.FindItemIndex(special) == -1);
	Check("id -2: still on Array (left)", AnimClass::Array.Count == before + 1 && Listed(special));
	AnimClass::Array.RemoveItem(AnimClass::Array.FindItemIndex(special));
	owner.HasParachute = false;
}

void Test_InAGame(World & world)
{
	world.Reset();
	Game::IsActive = true;
	static Owner owner;
	owner.HasParachute = true;
	int const before = AnimClass::Array.Count;

	// Two animations follow the owner: the first to go leaves it burning,
	// the last puts it out.
	AnimClass * const first = Made();
	AnimClass * const second = Made();
	first->OwnerObject = &owner;
	second->OwnerObject = &owner;
	delete first;
	Check("game: another follower, the owner burns on", owner.Extinguished == 0 && owner.HasParachute);
	delete second;
	Check("game: the last follower puts it out", owner.Extinguished == 1 && !owner.HasParachute);
	Check("game: both off the list", AnimClass::Array.Count == before);

	// A follower listed only after the end of Array does not count; one
	// outside Array is not found either.
	owner.HasParachute = true;
	AnimClass * const listed = Made();
	listed->OwnerObject = &owner;
	AnimClass * const loose = new FakeAnim;
	loose->OwnerObject = &owner;
	delete loose;
	Check("game: a follower on the list keeps the owner burning", owner.Extinguished == 1 && owner.HasParachute);
	delete listed;
	Check("game: then it goes and puts it out", owner.Extinguished == 2 && !owner.HasParachute);

	// A veins animation clears AnimAttached on its cell; another type does
	// not.
	static AnimTypeClass veins;
	veins.IsVeins = true;
	static AnimTypeClass plain;
	unsigned const attached = static_cast<unsigned>(CellFlag::AnimAttached);
	world.At(5, 5).Flags = attached | 0x40u;
	world.At(6, 5).Flags = attached;
	AnimClass * const vein = Made();
	vein->Type = &veins;
	vein->Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	delete vein;
	Check("game: veins clear AnimAttached", world.At(5, 5).Flags == 0x40u);
	AnimClass * const other = Made();
	other->Type = &plain;
	other->Location = CoordStruct{6 * 256 + 128, 5 * 256 + 128, 0};
	delete other;
	Check("game: another type leaves it", world.At(6, 5).Flags == attached);
	// Outside a game the cell keeps it.
	Game::IsActive = false;
	AnimClass * const quiet = Made();
	quiet->Type = &veins;
	quiet->Location = CoordStruct{6 * 256 + 128, 5 * 256 + 128, 0};
	delete quiet;
	Check("outside: veins leave the cell alone", world.At(6, 5).Flags == attached);
	world.At(5, 5).Flags = 0;
	world.At(6, 5).Flags = 0;

	// On the map in a game: ObjectClass's Limbo runs and the map forgets
	// the animation. In limbo already, nothing is asked of the map.
	Game::IsActive = true;
	AnimClass * const shown = Made();
	shown->Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	shown->InLimbo = false;
	shown->IsOnMap = true;
	DisplayClass::Instance.Submit(shown);
	bool const wasShown = InAnyLayer(shown);
	delete shown;
	Check("game: on the map, it leaves its layer", wasShown && !InAnyLayer(shown));
	Game::IsActive = false;
	Check("game: the list as it was", AnimClass::Array.Count == before);
}

} // namespace

int main()
{
	static World world;
	Test_FreeLoadedImage();
	Test_OutsideAGame();
	Test_InAGame(world);
	Game::IsActive = false;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
