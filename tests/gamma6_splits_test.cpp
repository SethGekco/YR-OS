// Library Gamma 6 (Ares 0.7): [Projectile] Splits= (Cluster= projectiles
// of the AirburstWeapon, each at the original target by RetargetAccuracy=,
// else an enemy within two cells, else a cell of the 7 by 7),
// AirburstSpread= (the cells in range of the burst, 1.5: gamemd's 3 by 3)
// and AroundTarget= (the target's area, else the burst's; Splits= when not
// given). The projectiles are counted as the class factory is asked for
// them. The hook (BulletClass::Detonate's airburst) is checked by the code
// review.

#include "w10a_world.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "platform/com.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

ClassID const BulletClassId{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

int asked = 0;

long Count(ClassID const &, void ** out)
{
	++asked;
	*out = nullptr;
	return static_cast<long>(0x80004005u); // E_FAIL: none made
}

BulletTypeClass & Projectile(char const * id)
{
	BulletTypeClass & type = *new BulletTypeClass; // kept
	std::strcpy(type.ID, id);
	return type;
}

} // namespace

int main()
{
	static World world;
	BulletTypeClass & bomblet = Projectile("G6BOMBLET");
	WeaponTypeClass & payload = *new WeaponTypeClass; // kept
	std::strcpy(payload.ID, "G6PAYLOAD");
	payload.Projectile = &bomblet;
	payload.Damage = 10;
	payload.Speed = 40;
	BulletTypeClass & wide = Projectile("G6WIDEBURST");
	BulletTypeClass & usual = Projectile("G6USUALBURST");
	BulletTypeClass & splitter = Projectile("G6SPLITTER");
	BulletTypeClass & empty = Projectile("G6EMPTYSPLIT");
	for (BulletTypeClass * type : {&wide, &usual, &splitter}) {
		type->AirburstWeapon = &payload;
	}
	wide.Airburst = true;
	usual.Airburst = true;
	splitter.Cluster = 4;
	empty.Cluster = 4;
	CCINIClass rules;
	rules.WriteString("G6WIDEBURST", "AirburstSpread", "2.5");
	rules.WriteString("G6USUALBURST", "AirburstSpread", "1.5");
	rules.WriteString("G6SPLITTER", "Splits", "yes");
	rules.WriteString("G6SPLITTER", "RetargetAccuracy", "0.5");
	rules.WriteString("G6EMPTYSPLIT", "Splits", "yes");
	auto const read = [&]() {
		for (BulletTypeClass * type : {&wide, &usual, &splitter, &empty}) {
			Library::Read_Bullet_Type(type, &rules);
		}
	};
	Platform_RegisterComClass(BulletClassId, Count);
	FakeBullet bullet;
	bullet.Location = CoordStruct{8 * 256 + 128, 8 * 256 + 128, 0x400};
	bullet.TargetCoords = CoordStruct{9 * 256 + 128, 9 * 256 + 128, 0};
	auto const burst = [&](BulletTypeClass & type) {
		bullet.Type = &type;
		asked = 0;
		return Library::Gamma6::Burst(&bullet);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	read();
	Check("gamma5: gamemd's", !burst(wide) && asked == 0 && !Library::Gamma6::Splits(&splitter));
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: the cells within 2.5", burst(wide) && asked == 21);
	Check("gamma6: 1.5 around the burst, gamemd's", !burst(usual) && asked == 0);
	Check("gamma6: Splits=", Library::Gamma6::Splits(&splitter) && !Library::Gamma6::Splits(&wide));
	Check("gamma6: a split, Cluster= projectiles", burst(splitter) && asked == 4);
	Check("gamma6: a split without a weapon, none", burst(empty) && asked == 0);
	rules.WriteString("G6USUALBURST", "AroundTarget", "yes");
	read();
	Check("gamma6: AroundTarget=, not gamemd's", burst(usual) && asked == 9);
	Library::Clear();
	Check("cleared", !burst(wide) && asked == 0);
	Platform_ClearComClasses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
