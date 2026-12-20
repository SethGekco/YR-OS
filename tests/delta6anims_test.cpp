// Library Delta 6 (Phobos 0.5): delta6anims.cpp. The promotion
// animation lists ([AudioVisual] and a type's own) and
// Spawner.UseTurretFacing= (the hooks in Delta 4's Promote_Anim and the
// spawn manager's launch are checked by the code review).

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W12n;

namespace {

void Read(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestPromotion()
{
	AnimTypeClass * const star = AnimTypeClass::FindOrAllocate("D6ASTAR");
	AnimTypeClass * const crown = AnimTypeClass::FindOrAllocate("D6ACROWN");
	AnimTypeClass * const badge = AnimTypeClass::FindOrAllocate("D6ABADGE");
	AnimTypeClass * const medal = AnimTypeClass::FindOrAllocate("D6AMEDAL");
	UnitTypeClass & plain = *new UnitTypeClass("D6APLAIN"); // kept
	UnitTypeClass & proud = *new UnitTypeClass("D6APROUD"); // kept
	UnitTypeClass & meek = *new UnitTypeClass("D6AMEEK");   // kept
	CCINIClass ini;
	ini.WriteString("AudioVisual", "Promote.VeteranAnimation", "D6ASTAR");
	ini.WriteString("D6APROUD", "Promote.VeteranAnimation", "D6ABADGE");
	ini.WriteString("D6APROUD", "Promote.EliteAnimation", "D6AMEDAL");
	ini.WriteString("D6AMEEK", "Promote.EliteAnimation", "none");
	auto const types = {static_cast<TechnoTypeClass *>(&plain), static_cast<TechnoTypeClass *>(&proud),
		static_cast<TechnoTypeClass *>(&meek)};

	Read(Library::Id::Delta6, ini, types);
	Check("[AudioVisual]'s veteran", Library::Delta6::Promote_Anim_Type(&plain, false) == star);
	Check("no elite list anywhere: the veteran one's", Library::Delta6::Promote_Anim_Type(&plain, true) == star);
	Check("the type's own veteran", Library::Delta6::Promote_Anim_Type(&proud, false) == badge);
	Check("the type's own elite", Library::Delta6::Promote_Anim_Type(&proud, true) == medal);
	Check("the type's elite none: no animation", Library::Delta6::Promote_Anim_Type(&meek, true) == nullptr);
	Check("... its veteran [AudioVisual]'s", Library::Delta6::Promote_Anim_Type(&meek, false) == star);

	ini.WriteString("AudioVisual", "Promote.EliteAnimation", "D6ACROWN, D6ABADGE");
	Read(Library::Id::Delta6, ini, types);
	bool crowned = false;
	bool badged = false;
	for (int i = 0; i < 64; ++i) {
		AnimTypeClass * const picked = Library::Delta6::Promote_Anim_Type(&plain, true);
		crowned = crowned || picked == crown;
		badged = badged || picked == badge;
		Check("a list: one of it", picked == crown || picked == badge);
	}
	Check("a list of two: both come up", crowned && badged);
	Read(Library::Id::Delta5, ini, types);
	Check("Delta 5: Delta 4's own", !Library::Delta6::Promote_Anim(nullptr, false));
	Library::Clear();
}

void TestSpawnFacing()
{
	UnitTypeClass & carrier = *new UnitTypeClass("D6ACARRIER"); // kept
	carrier.Turret = true;
	UnitTypeClass & hull = *new UnitTypeClass("D6AHULL"); // kept
	hull.Turret = false;
	FakeUnit ship;
	ship.Type = &carrier;
	FakeUnit barge;
	barge.Type = &hull;
	DirStruct body;
	body.Raw = 0x4000;
	DirStruct gun;
	gun.Raw = 0xC000;
	for (FakeUnit * unit : {&ship, &barge}) {
		unit->PrimaryFacing.SetCurrent(body);
		unit->SecondaryFacing.SetCurrent(gun);
	}
	CCINIClass ini;
	ini.WriteString("General", "Spawner.UseTurretFacing", "yes");
	auto const types = {static_cast<TechnoTypeClass *>(&carrier), static_cast<TechnoTypeClass *>(&hull)};
	Read(Library::Id::Delta5, ini, types);
	CheckIs("Delta5: the body's", static_cast<int>(Library::Delta6::Spawn_Facing(&ship, 0x4000)), 0x4000);
	Read(Library::Id::Delta6, ini, types);
	CheckIs("[General] yes: the turret's", static_cast<int>(Library::Delta6::Spawn_Facing(&ship, 0x4000)), 0xC000);
	CheckIs("no turret: the body's", static_cast<int>(Library::Delta6::Spawn_Facing(&barge, 0x4000)), 0x4000);
	ini.WriteString("D6ACARRIER", "Spawner.UseTurretFacing", "no");
	Read(Library::Id::Delta6, ini, types);
	CheckIs("the type's own no", static_cast<int>(Library::Delta6::Spawn_Facing(&ship, 0x4000)), 0x4000);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestPromotion();
	TestSpawnFacing();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
