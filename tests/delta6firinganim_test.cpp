// Library Delta 6 (Phobos 0.5): "Updateable firing anim". [AudioVisual]
// FiringAnim.Update= and [Weapon] Anim.Update=: a muzzle flash from the
// weapon's facing list follows its firer's facing (its type) and muzzle
// (its place) while it plays. The hooks (TechnoClass::Fire after the flash
// is attached, AnimClass::Update, ~AnimClass) are checked by the code
// review.

#include "w12n_common.h"
#include "fakes.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

DirStruct Dir(unsigned short raw)
{
	DirStruct dir{};
	dir.Raw = raw;
	return dir;
}

// A muzzle that moves with the facing and differs by burst.
struct Gunner : FakeUnit
{
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct) const override
	{
		*result = Location;
		result->X += CurrentBurstIndex == 0 ? 10 : 50;
		result->Y += PrimaryFacing.Current().Raw / 256 + weaponIndex;
		return result;
	}
};

void TestFiringAnim()
{
	UnitTypeClass & type = *new UnitTypeClass("D6FATANK"); // kept
	WeaponTypeClass & gun = *new WeaponTypeClass("D6FAGUN"); // kept
	WeaponTypeClass & plain = *new WeaponTypeClass("D6FAPLAIN"); // kept
	AnimTypeClass * flashes[8];
	for (AnimTypeClass * & flash : flashes) {
		flash = new AnimTypeClass; // kept
		gun.Anim.AddItem(flash);
		plain.Anim.AddItem(flash);
	}
	AnimTypeClass * const smoke = new AnimTypeClass; // kept: what a Next= would make it
	gun.Burst = 2;
	plain.Burst = 2;
	CCINIClass ini;
	ini.WriteString("D6FAGUN", "Anim.Update", "yes");
	auto read = [&](Library::Id id, bool global) {
		Library::Clear();
		Library::Select(id);
		ini.WriteString("AudioVisual", "FiringAnim.Update", global ? "yes" : "no");
		Library::Read_General(&ini);
		Library::Read_Weapon_Type(&gun, &ini);
		Library::Read_Weapon_Type(&plain, &ini);
	};
	Gunner tank;
	tank.Type = &type;
	tank.IsAlive = true;
	tank.Location = CoordStruct{1408, 1408, 0};
	tank.PrimaryFacing.SetCurrent(Dir(0)); // north: the flash of index 1
	// Fired: burst 0 went, the count now on 1.
	auto fire = [&](WeaponTypeClass & weapon) {
		tank.PrimaryFacing.SetCurrent(Dir(0));
		tank.CurrentBurstIndex = 1;
		AnimClass * const anim = new AnimClass(flashes[1], tank.Location, 0, 1, 0x600u, 0, false); // kept
		anim->OwnerObject = &tank;
		anim->Location = CoordStruct{10, 0, 0};
		Library::Delta6::Firing_Anim(&tank, &weapon, 0, anim);
		return anim;
	};

	read(Library::Id::Delta5, false);
	{
		AnimClass * const anim = fire(gun);
		tank.PrimaryFacing.SetCurrent(Dir(0x4000));
		Library::Delta6::Update_Firing_Anim(anim);
		Check("delta5: the flash stays", anim->Type == flashes[1] && anim->Location.X == 10);
	}
	read(Library::Id::Delta6, false);
	{
		AnimClass * const anim = fire(plain);
		tank.PrimaryFacing.SetCurrent(Dir(0x4000));
		Library::Delta6::Update_Firing_Anim(anim);
		Check("delta6: FiringAnim.Update=no: stays", anim->Type == flashes[1]);
	}
	{
		AnimClass * const anim = fire(gun);
		tank.PrimaryFacing.SetCurrent(Dir(0x4000)); // a quarter turn: index 3
		Library::Delta6::Update_Firing_Anim(anim);
		Check("delta6 Anim.Update=yes: the facing's flash", anim->Type == flashes[3]);
		// Burst 0's muzzle (X + 10), the facing's (Y + 0x40), less the firer.
		Check("delta6 Anim.Update=yes: at the muzzle that fired", anim->Location.X == 10 && anim->Location.Y == 0x40
			&& anim->Location.Z == 0);
		Check("delta6: the burst count put back", tank.CurrentBurstIndex == 1);
		// Next= moved it on: left alone from then on.
		anim->Type = smoke;
		tank.PrimaryFacing.SetCurrent(Dir(0x8000));
		Library::Delta6::Update_Firing_Anim(anim);
		Check("delta6: a type Next= gave it is kept", anim->Type == smoke);
	}
	{
		AnimClass * const anim = fire(gun);
		anim->OwnerObject = nullptr; // detached (its firer gone)
		tank.PrimaryFacing.SetCurrent(Dir(0x4000));
		Library::Delta6::Update_Firing_Anim(anim);
		Check("delta6: a detached flash stays", anim->Type == flashes[1]);
	}
	{
		AnimClass * const anim = fire(gun);
		Library::Delta6::Forget_Firing_Anim(anim);
		tank.PrimaryFacing.SetCurrent(Dir(0x4000));
		Library::Delta6::Update_Firing_Anim(anim);
		Check("delta6: a forgotten flash stays", anim->Type == flashes[1]);
	}
	{
		// Not the facing list's flash (an occupant's or open-topped one).
		tank.PrimaryFacing.SetCurrent(Dir(0));
		tank.CurrentBurstIndex = 1;
		AnimClass * const anim = new AnimClass(smoke, tank.Location, 0, 1, 0x600u, 0, false); // kept
		anim->OwnerObject = &tank;
		Library::Delta6::Firing_Anim(&tank, &gun, 0, anim);
		tank.PrimaryFacing.SetCurrent(Dir(0x4000));
		Library::Delta6::Update_Firing_Anim(anim);
		Check("delta6: another flash is not followed", anim->Type == smoke);
	}
	read(Library::Id::Delta6, true);
	{
		AnimClass * const anim = fire(plain);
		tank.PrimaryFacing.SetCurrent(Dir(0x4000));
		Library::Delta6::Update_Firing_Anim(anim);
		Check("delta6 FiringAnim.Update=yes: by default", anim->Type == flashes[3]);
	}
	Library::Clear();
	gun.Anim.Count = 0;
	plain.Anim.Count = 0;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestFiringAnim();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
