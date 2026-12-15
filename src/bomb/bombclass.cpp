#include "bomb/bombclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "object/objectclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "saveload/classids.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x4389F0 BombClass::IsDeathBomb() const
bool BombClass::IsDeathBomb() const
{
	// The executable returns the BOOL itself; a caller tests it for zero.
	return DeathBomb != 0;
}

// gamemd 0x438A70 BombClass::TimeToExplode() const
bool BombClass::TimeToExplode() const
{
	// The detonation frame must lie strictly before the current one.
	if (DeathBomb == 0 && DetonationFrame < Unsorted::CurrentFrame) {
		return !Harmless;
	}
	return false;
}

// gamemd 0x438A00 BombClass::GetCurrentFlickerFrame() const
int BombClass::GetCurrentFlickerFrame() const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 IvanBomb.Image=, IvanBomb.FlickerRate= (Ares
		// 0.1): the fuse over the bomb's whole shape.
		int frame = 0;
		if (Library::Gamma1::Bomb_Frame(this, &frame)) {
			return frame;
		}
	}
	// Only the value 1 counts as a death bomb here (IsDeathBomb tests for
	// non-zero).
	if (DeathBomb == 1) {
		return 12;
	}
	RulesClass const & rules = *RulesClass::Instance;
	// Integer divisions as in the original: an IvanTimedDelay below 6 or an
	// IvanIconFlickerRate of 0 divides by zero there as well.
	int frame = ((Unsorted::CurrentFrame - PlantingFrame) / (rules.IvanTimedDelay / 6)) * 2;
	if (rules.IvanIconFlickerRate <= Unsorted::CurrentFrame % (rules.IvanIconFlickerRate * 2)) {
		frame += 1;
	}
	if (frame > 11) {
		frame = 11;
	}
	return frame;
}

// gamemd 0x438B00 BombClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL BombClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0679E983, 0x11D3AD9D, 0x100016BE, 0x6CA1624B.
	*id = ClassIds::Bomb;
	return 0;
}

// gamemd 0x438A90 BombClass::ComputeCRC(CRCEngine &) const
void BombClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	// The house (+0x28) goes in before the planter (+0x24).
	if (OwnerHouse != nullptr) {
		crc(OwnerHouse->Fetch_ID());
	}
	if (Owner != nullptr) {
		crc(Owner->Fetch_ID());
	}
	if (Target != nullptr) {
		crc(Target->Fetch_ID());
	}
	crc(Harmless);
}

// gamemd 0x4389B0 BombClass::Disarm()
void BombClass::Disarm()
{
	if (Target != nullptr) {
		Target->AttachedBomb = nullptr;
		Target->BombVisible = false;
	}
	Harmless = true;
	Owner = nullptr;
	Target = nullptr;
	OwnerHouse = nullptr;
	Audio.End();
	ShouldPlayTickingSound = 0;
}

#include "anim/animclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "map/mapclass.h"


// gamemd 0x438720 BombClass::Detonate()
void BombClass::Detonate()
{
	if (Target == nullptr || Harmless) { // +0x2C, +0x58
		return;
	}
	Target->AttachedBomb = nullptr; // +0x38
	if (Target->InLimbo) { // +0x81
		Target->BombVisible = false; // +0x68
		Harmless = true;
	} else {
		Target->BombVisible = false;
		Harmless = true;
		// LIBRARY Delta4 IvanBombAttachToCenter= (Phobos 0.4): a building's
		// centre.
		CoordStruct const where = Library::Points ? Library::Delta4::Bomb_Coords(Target) : Target->Location; // +0x9C
		RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 IvanBomb.Damage=, IvanBomb.Warhead= (Ares
			// 0.1): the bomb's own blast and its animation.
			int const damage = Library::Gamma1::Bomb_Damage(this, rules->IvanDamage);
			WarheadTypeClass * const warhead = Library::Gamma1::Bomb_Warhead(this, rules->IvanWarhead);
			MapClass::DamageArea(where, damage, Owner, warhead, true, nullptr);
			CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
			LandType const land = MapClass::Instance.GetCellAt(cell)->Land;
			int const zAdjust = Game::GetExplosionZAdjust(where);
			AnimTypeClass * const type = MapClass::SelectDamageAnimation(damage, warhead, land, where);
			if constexpr (Library::Points) {
				// LIBRARY Delta3 (Phobos 0.3): the bomb's house owns it
				// (MakeInfantry's).
				Library::Delta3::Own_Anim(new AnimClass(type, where, 0, 1, 0x2600, zAdjust, false), OwnerHouse);
			} else {
				new AnimClass(type, where, 0, 1, 0x2600, zAdjust, false);
			}
		} else {
			MapClass::DamageArea(where, rules->IvanDamage, Owner, rules->IvanWarhead, true, nullptr); // 0x489280; +0xFCC, +0x24, +0xFC8

			CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
			LandType const land = MapClass::Instance.GetCellAt(cell)->Land; // 0x5657A0; +0xEC
			int const zAdjust = Game::GetExplosionZAdjust(where); // 0x48ACE0
			AnimTypeClass * const type = MapClass::SelectDamageAnimation(rules->IvanDamage, rules->IvanWarhead, land, where); // 0x48A4F0
			if constexpr (Library::Points) {
				// LIBRARY Delta3 (Phobos 0.3): the bomb's house owns it.
				Library::Delta3::Own_Anim(new AnimClass(type, where, 0, 1, 0x2600, zAdjust, false), OwnerHouse);
			} else {
				new AnimClass(type, where, 0, 1, 0x2600, zAdjust, false); // operator new(0x1C8), 0x421EA0
			}
		}

		if (Target != nullptr && Target->WhatAmI() == AbstractType::Building // slot 11
			&& static_cast<BuildingClass *>(Target)->Type->BridgeRepairHut) { // +0x520, +0x16B6
			// The bridge is wooden when any cell from two west and north to
			// two east and south of the hut shows a wooden bridge.
			bool wooden = false;
			for (int dy = -2; dy < 3; ++dy) {
				for (int dx = -2; dx < 3; ++dx) {
					CellStruct here;
					Target->GetMapCoords(&here); // slot 110
					CellStruct const at{static_cast<short>(here.X + dx), static_cast<short>(here.Y + dy)};
					int const tile = MapClass::Instance.GetCellAt(at)->IsoTileTypeIndex; // +0x38
					int const overlay = MapClass::Instance.GetCellAt(at)->OverlayTypeIndex; // +0x44
					if ((tile >= IsometricTileTypeClass::WoodBridgeSet && tile < IsometricTileTypeClass::WoodBridgeSet + 16) // 0xABAD1C
						|| (overlay >= 0x4A && overlay <= 0x65)) {
						wooden = true;
					}
				}
			}
			CellStruct hut;
			Target->GetMapCoords(&hut); // slot 110
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge near
				// (and no concrete one) goes as a concrete one.
				Library::Alpha2::Push_Rail_Work(!wooden && Library::Alpha2::Rail_Bridge_Near(hut));
				// LIBRARY Gamma1 IvanBomb.DestroysBridges= (Ares 0.1): the
				// bridge stands for a bomb that may not bring it down.
				if (Library::Gamma1::Bomb_Destroys_Bridges(this)) {
					if (wooden) {
						MapClass::Instance.DestroyWoodBridgeAt(hut);
					} else {
						MapClass::Instance.DestroyConcreteBridgeAt(hut);
					}
				}
				Library::Alpha2::Pop_Rail_Work();
			} else {
				if (wooden) {
					MapClass::Instance.DestroyWoodBridgeAt(hut); // 0x574C20
				} else {
					MapClass::Instance.DestroyConcreteBridgeAt(hut); // 0x574000
				}
			}
		}
	}
	Owner = nullptr;      // +0x24
	Target = nullptr;     // +0x2C
	OwnerHouse = nullptr; // +0x28
	Audio.End();          // +0x3C, 0x405FD0
	ShouldPlayTickingSound = 0; // +0x54
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BombClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40BBC0 VectorClass<BombClass *>::~VectorClass() (deleting)
// gamemd 0x40BC10 DynamicVectorClass<BombClass *>::~DynamicVectorClass() (deleting)
template VectorClass<BombClass *>::~VectorClass();
// gamemd 0x40B700 VectorClass<BombClass *>::operator==(VectorClass<BombClass *> const &) const
template bool VectorClass<BombClass *>::operator==(VectorClass<BombClass *> const &) const;
// gamemd 0x40B740 VectorClass<BombClass *>::SetCapacity(int, BombClass * *)
template bool VectorClass<BombClass *>::SetCapacity(int, BombClass * *);
// gamemd 0x40B880 DynamicVectorClass<BombClass *>::SetCapacity(int, BombClass * *)
template bool DynamicVectorClass<BombClass *>::SetCapacity(int, BombClass * *);
// gamemd 0x40B7F0 VectorClass<BombClass *>::Clear()
template void VectorClass<BombClass *>::Clear();
// gamemd 0x40B820 VectorClass<BombClass *>::FindItemIndex(BombClass * const &) const
template int VectorClass<BombClass *>::FindItemIndex(BombClass * const &) const;
// gamemd 0x40B930 DynamicVectorClass<BombClass *>::FindItemIndex(BombClass * const &) const
template int DynamicVectorClass<BombClass *>::FindItemIndex(BombClass * const &) const;
// gamemd 0x40B860 VectorClass<BombClass *>::GetItemIndex(BombClass * const *) const
// gamemd 0x40B670 VectorClass<BombClass *>::GetItemIndex(BombClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BombClass *>::GetItemIndex(BombClass * const *) const;
// gamemd 0x40B690 VectorClass<BombClass *>::GetItem(int) const
template BombClass * VectorClass<BombClass *>::GetItem(int) const;

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <new>

void BombClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Owner));
	Put32(image, 0x28, IdOf(OwnerHouse));
	Put32(image, 0x2C, IdOf(Target));
	Put32(image, 0x30, static_cast<unsigned>(DeathBomb));
	Put32(image, 0x34, static_cast<unsigned>(PlantingFrame));
	Put32(image, 0x38, static_cast<unsigned>(DetonationFrame));
	Put32(image, 0x50, static_cast<unsigned>(TickSound));
	Put32(image, 0x54, static_cast<unsigned>(ShouldPlayTickingSound));
	image[0x58] = Harmless ? 1 : 0;
}

void BombClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	Owner = FromId<TechnoClass>(Get32(image, 0x24));
	OwnerHouse = FromId<HouseClass>(Get32(image, 0x28));
	Target = FromId<ObjectClass>(Get32(image, 0x2C));
	DeathBomb = static_cast<int>(Get32(image, 0x30));
	PlantingFrame = static_cast<int>(Get32(image, 0x34));
	DetonationFrame = static_cast<int>(Get32(image, 0x38));
	TickSound = static_cast<int>(Get32(image, 0x50));
	ShouldPlayTickingSound = static_cast<int>(Get32(image, 0x54));
	Harmless = image[0x58] != 0;
}

// gamemd 0x438B40 BombClass::Load(IStream *)
long OPENYR_SYSTEM_CALL BombClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x4101C0) and the vtables again: the
	// language's part. The controller is constructed over what was read
	// (0x405BE0, no destructor first).
	::new (static_cast<void *>(&Audio)) AudioController(); // +0x3C
	ShouldPlayTickingSound = 0; // +0x54
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&OwnerHouse)); // +0x28
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));      // +0x24
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Target));     // +0x2C
	return result;
}

// gamemd 0x438BD0 BombClass::Save(IStream *, int)
long OPENYR_SYSTEM_CALL BombClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

#include "game/initialvalues.h"

// The global list of bombs at 0x89C668 (its initializer 0x438550 is in
// game/initialvalues.cpp).
DynamicVectorClass<BombClass *> & BombClass::Array = InitialValues::g_89c668; // 0x89C668

// gamemd 0x4385D0 BombClass::BombClass()
BombClass::BombClass()
{
	// AbstractClass() (0x410170) and the ticking-sound controller
	// (AudioController(), 0x405BE0) are the bases' and members' parts. The
	// planter, DeathBomb and both frames are left as they are in the
	// executable (their declared values here).
	ShouldPlayTickingSound = 0; // +0x54
	OwnerHouse = nullptr;       // +0x28
	Target = nullptr;           // +0x2C
	Harmless = false;           // +0x58
	TickSound = RulesClass::Instance->BombTickingSound; // 0x8871E0; +0x20C
	Array.AddItem(this); // inlined
}

// The executable's plain destructor (0x438670) has the same body.
// gamemd 0x4386F0 BombClass::BombClass(noinit_t) (?)
void BombClass::ConstructNoInit()
{
	// AbstractClass's no-init constructor (0x4101C0) and the four vtable
	// words (0x7E3D10 ..): nothing a field holds changes.
}

// gamemd 0x438670 BombClass::~BombClass()
// gamemd 0x4393F0 BombClass::~BombClass() (deleting)
BombClass::~BombClass()
{
	// The controller's destructor (0x405C00) runs first in the executable;
	// here it follows this body. Then the bomb leaves the list (FindItemIndex
	// through the vtable, the gap closed) and AbstractClass's destructor
	// (0x4101F0) follows.
	BombClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
}
