// The whole game's checksum (wave 26, w26c15; game/gamecrc.h). No caller
// in the executable: not a pointer, not a call; converted as written.

#include "game/gamecrc.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "empulse/empulseclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "lighting/lightsourceclass.h"
#include "map/waypointpathclass.h"
#include "object/objectclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "smudge/smudgetypeclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "tube/tubeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"

// gamemd 0x67C6E0 Game::Compute_Game_CRC() (?)
CRCEngine Game::Compute_Game_CRC()
{
	// Every object of `vector` through its slot 13; the Items and the
	// Count are read again each round (the loop of each vector in line).
	auto const all = [](auto const & vector, CRCEngine & engine) {
		for (int i = 0; i < vector.Count; ++i) {
			vector.Items[i]->ComputeCRC(engine); // slot 13 (+0x34)
		}
	};

	CRCEngine crc; // the three words zeroed
	ScenarioClass::Instance->Compute_CRC(crc); // 0xA8B230; 0x68B940
	all(HouseTypeClass::Array, crc);          // 0xA83C9C, count 0xA83CA8
	all(HouseClass::Array, crc);              // 0xA8022C, 0xA80238
	all(UnitTypeClass::Array, crc);           // 0xA83CE4, 0xA83CF0
	all(UnitClass::Array, crc);               // 0x8B410C, 0x8B4118
	all(InfantryTypeClass::Array, crc);       // 0xA8E34C, 0xA8E358
	all(InfantryClass::Array, crc);           // 0xA83DEC, 0xA83DF8
	all(BuildingTypeClass::Array, crc);       // 0xA83C6C, 0xA83C78
	all(BuildingClass::Array, crc);           // 0xA8EB44, 0xA8EB50
	all(AircraftTypeClass::Array, crc);       // 0xA8B21C, 0xA8B228
	all(AircraftClass::Array, crc);           // 0xA8E394, 0xA8E3A0
	all(AITriggerTypeClass::Array, crc);      // 0xA8B204, 0xA8B210
	all(AnimClass::Array, crc);               // 0xA8E9AC, 0xA8E9B8
	all(AnimTypeClass::Array, crc);           // 0x8B4154, 0x8B4160
	all(TaskForceClass::Array, crc);          // 0xA8E8D4, 0xA8E8E0
	all(TeamTypeClass::Array, crc);           // 0xA8ECA4, 0xA8ECB0
	all(TeamClass::Array, crc);               // 0x8B40EC, 0x8B40F8
	all(ScriptTypeClass::Array, crc);         // 0x8B41CC, 0x8B41D8
	all(ScriptClass::Array, crc);             // 0x8872B4, 0x8872C0
	all(TagTypeClass::Array, crc);            // 0xB0E784, 0xB0E790
	all(TagClass::Array, crc);                // 0xB0E724, 0xB0E730
	all(TriggerTypeClass::Array, crc);        // 0x8B417C, 0x8B4188
	all(TriggerClass::Array, crc);            // 0xA8EAEC, 0xA8EAF8
	all(TActionClass::Array, crc);            // 0xB0E65C, 0xB0E668
	all(TEventClass::Array, crc);             // 0xB0F1A4, 0xB0F1B0
	all(FactoryClass::Array, crc);            // 0xA83E34, 0xA83E40
	all(VoxelAnimTypeClass::Array, crc);      // 0xA8EB2C, 0xA8EB38
	all(VoxelAnimClass::Array, crc);          // 0x88738C, 0x887398
	all(WarheadTypeClass::Array, crc);        // 0x8874C4, 0x8874D0
	all(WeaponTypeClass::Array, crc);         // 0x88756C, 0x887578
	all(ParticleTypeClass::Array, crc);       // 0xA83D9C, 0xA83DA8
	all(ParticleClass::Array, crc);           // 0xA83DCC, 0xA83DD8
	all(ParticleSystemClass::Array, crc);     // 0xA8020C, 0xA80218
	all(ParticleSystemTypeClass::Array, crc); // 0xA83D6C, 0xA83D78
	all(BulletTypeClass::Array, crc);         // 0xA83C84, 0xA83C90
	all(BulletClass::Array, crc);             // 0xA8ED44, 0xA8ED50
	all(WaypointPathClass::Array, crc);       // 0xB7260C, 0xB72618
	all(SmudgeTypeClass::Array, crc);         // 0xA8EC1C, 0xA8EC28
	all(OverlayTypeClass::Array, crc);        // 0xA83D84, 0xA83D90
	all(LightSourceClass::Array, crc);        // 0xABCA14, 0xABCA20
	all(BuildingLightClass::Array, crc);      // 0x8B4194, 0x8B41A0
	all(TubeClass::Array, crc);               // 0x8B413C, 0x8B4148
	all(SideClass::Array, crc);               // 0x8B4124, 0x8B4130
	all(TiberiumClass::Array, crc);           // 0xB0F4EC, 0xB0F4F8
	all(EMPulseClass::Array, crc);            // 0x8A3874, 0x8A3880
	all(SuperWeaponTypeClass::Array, crc);    // 0xA8E334, 0xA8E340
	all(SuperClass::Array, crc);              // 0xA83CBC, 0xA83CC8
	all(TerrainTypeClass::Array, crc);        // 0xA8E31C, 0xA8E328
	all(TerrainClass::Array, crc);            // 0xA8E98C, 0xA8E998
	if (HouseClass::CurrentPlayer != nullptr) { // 0xA83D4C
		crc(HouseClass::CurrentPlayer->ArrayIndex); // +0x30; 0x4A1D50
	}
	crc(Unsorted::CurrentFrame);               // 0xA8ED84
	crc(ObjectClass::CurrentObjects.Count);    // 0xA8ECC8
	return crc; // the three words copied to the caller's engine (ECX)
}
