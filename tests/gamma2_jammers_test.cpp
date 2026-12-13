// Library Gamma 2 (Ares 0.2): "Radar Jammers", [TechnoType]
// RadarJamRadius=.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W10a;

namespace {

void TestJammers()
{
	HouseTypeClass country;
	auto player = std::make_unique<HouseClass>();
	player->Type = &country;
	player->ArrayIndex = 0;
	player->Allies = 0;
	auto enemy = std::make_unique<HouseClass>();
	enemy->Type = &country;
	enemy->ArrayIndex = 1;
	enemy->Allies = 0;

	BuildingTypeClass & radarType = *new BuildingTypeClass; // kept, as the other tests' types
	std::strcpy(radarType.ID, "G2RADAR");
	radarType.Radar = true;
	BuildingTypeClass & barracksType = *new BuildingTypeClass;
	std::strcpy(barracksType.ID, "G2BARRACKS");
	FakeBuilding radar;
	radar.Type = &radarType;
	radar.Owner = player.get();
	radar.IsOnMap = true;
	radar.InLimbo = false;
	radar.Location = CoordStruct{20 * 256 + 128, 20 * 256 + 128, 0};
	FakeBuilding barracks;
	barracks.Type = &barracksType;
	barracks.Owner = player.get();
	barracks.IsOnMap = true;
	barracks.InLimbo = false;
	barracks.Location = radar.Location;
	player->Buildings.AddItem(&radar);
	player->Buildings.AddItem(&barracks);

	UnitTypeClass & jamType = *new UnitTypeClass;
	std::strcpy(jamType.ID, "G2JAMMER");
	CCINIClass ini;
	ini.WriteString("G2JAMMER", "RadarJamRadius", "5");
	FakeUnit jammer;
	jammer.Type = &jamType;
	jammer.Owner = enemy.get();
	jammer.IsAlive = true;
	jammer.IsOnMap = true;
	jammer.InLimbo = false;
	jammer.Location = CoordStruct{radar.Location.X + 4 * 256, radar.Location.Y, 0};

	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 100;
	Library::Clear();
	Library::Read_Techno_Type(&jamType, &ini);
	Check("gamemd: no radius", Library::Gamma2::Jam_Radius(&jamType) == 0);
	Check("gamemd: nothing jammed", !Library::Gamma2::Jam_Changed(player.get()) && !Library::Gamma2::Jammed(&radar));

	Library::Select(Library::Id::Gamma2);
	Library::Read_Techno_Type(&jamType, &ini);
	Check("RadarJamRadius=5", Library::Gamma2::Jam_Radius(&jamType) == 5);
	Check("in range: jammed, a recount", Library::Gamma2::Jam_Changed(player.get()) && Library::Gamma2::Jammed(&radar));
	Check("not a radar: not jammed", !Library::Gamma2::Jammed(&barracks));
	Check("no change: no recount", !Library::Gamma2::Jam_Changed(player.get()) && Library::Gamma2::Jammed(&radar));
	Check("the jammer's own house: nothing", !Library::Gamma2::Jam_Changed(enemy.get()));

	Unsorted::CurrentFrame = 101;
	jammer.Location.X = radar.Location.X + 6 * 256;
	Check("out of range: a recount", Library::Gamma2::Jam_Changed(player.get()) && !Library::Gamma2::Jammed(&radar));

	Unsorted::CurrentFrame = 102;
	jammer.Location.X = radar.Location.X + 5 * 256;
	Check("at the radius: jammed", Library::Gamma2::Jam_Changed(player.get()) && Library::Gamma2::Jammed(&radar));

	Unsorted::CurrentFrame = 103;
	jammer.Owner = player.get();
	Check("an own jammer: no jamming", Library::Gamma2::Jam_Changed(player.get()) && !Library::Gamma2::Jammed(&radar));

	Unsorted::CurrentFrame = 104;
	jammer.Owner = enemy.get();
	jammer.InLimbo = true;
	Check("in limbo: no jamming", !Library::Gamma2::Jam_Changed(player.get()) && !Library::Gamma2::Jammed(&radar));

	Unsorted::CurrentFrame = 105;
	jammer.InLimbo = false;
	radarType.Radar = false;
	radarType.SpySat = true;
	Check("a spy satellite is jammed too", Library::Gamma2::Jam_Changed(player.get()) && Library::Gamma2::Jammed(&radar));

	Library::Clear();
	Check("cleared: nothing jammed", !Library::Gamma2::Jammed(&radar) && Library::Gamma2::Jam_Radius(&jamType) == 0);
	Check("no building: not jammed", !Library::Gamma2::Jammed(nullptr) && !Library::Gamma2::Jam_Changed(nullptr));
	Unsorted::CurrentFrame = frame;
	player->Buildings.Clear();
	// Off the map again before they go (their destructors lift what is on
	// it).
	for (TechnoClass * techno : {static_cast<TechnoClass *>(&radar), static_cast<TechnoClass *>(&barracks),
			static_cast<TechnoClass *>(&jammer)}) {
		techno->InLimbo = true;
		techno->IsOnMap = false;
	}
}

} // namespace

int main()
{
	static World world;
	TestJammers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
