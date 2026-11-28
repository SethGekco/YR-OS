// The saved game's object writer (wave 16a): Game::Save_All (0x67D300), the
// globals writer (0x67F7E0), the 35 vector writers (0x67FDF0 .. 0x680EF0)
// and the _com_ptr_t helpers ScenarioClass::SaveGame calls.

#include "saveload/gamesave.h"

#include "abstract/abstractclass.h"
#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "airstrike/airstrikeclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "alphashape/alphashapeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "bomb/bombclass.h"
#include "bomb/bomblistclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "capture/capturemanagerclass.h"
#include "display/displayclass.h"
#include "disklaser/disklaserclass.h"
#include "empulse/empulseclass.h"
#include "evade/evadeclass.h"
#include "factory/factoryclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/globals.h"
#include "game/sidemixfiles.h"
#include "game/videomode.h"
#include "graphics/surface.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "kamikaze/kamikaze.h"
#include "layer/logicclass.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "map/mouseclass.h"
#include "map/waypointpathclass.h"
#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "parasite/parasiteclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "radar/radareventclass.h"
#include "radsite/radsiteclass.h"
#include "rules/powerups.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "saveload/ilinkstream.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "smudge/smudgetypeclass.h"
#include "spawn/slavemanagerclass.h"
#include "spawn/spawnmanagerclass.h"
#include "super/lightningstorm.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "temporal/temporalclass.h"
#include "terrain/terrainclass.h"
#include "terrain/veinholemonsterclass.h"
#include "terraintype/terraintypeclass.h"
#include "theater/theater.h"
#include "theme/themeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggerimage.h"
#include "trigger/triggertypeclass.h"
#include "tube/tubeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "wave/waveclass.h"

#include <cstring>

namespace Game {

long Save_Object(IStream * stream, AbstractClass * object)
{
	void * persist = nullptr;
	long result = object->QueryInterface(Platform::PersistStreamId, &persist); // slot 0; the id at 0x7F7C80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	AbstractClass * const saved = static_cast<AbstractClass *>(persist);
	result = Platform_OleSaveToStream(saved, stream); // ole32 0x7E15F4
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The reference count Release answers is tested as an HRESULT.
	return static_cast<long>(static_cast<int>(saved->Release())); // slot 2
}

long Save_Pointer(IStream * stream, void const * pointer)
{
	unsigned char bytes[4];
	TriggerImage::Put32(bytes, 0, TriggerImage::IdOf(pointer));
	return stream->Write(bytes, 4, nullptr); // slot +0x10
}

// The vector writers, one instantiation each (__fastcall: the stream in
// ECX, the vector in EDX); Save_All passes the vector named after each.
// gamemd 0x67FDF0 Game::Save_Vector<FactoryClass>(IStream *, DynamicVectorClass<FactoryClass *> *) (?)
template long Save_Vector<FactoryClass>(IStream *, DynamicVectorClass<FactoryClass *> const &);
// gamemd 0x67FE70 Game::Save_Vector<VoxelAnimTypeClass>(IStream *, DynamicVectorClass<VoxelAnimTypeClass *> *) (?)
template long Save_Vector<VoxelAnimTypeClass>(IStream *, DynamicVectorClass<VoxelAnimTypeClass *> const &);
// gamemd 0x67FEF0 Game::Save_Vector<VoxelAnimClass>(IStream *, DynamicVectorClass<VoxelAnimClass *> *) (?)
template long Save_Vector<VoxelAnimClass>(IStream *, DynamicVectorClass<VoxelAnimClass *> const &);
// gamemd 0x67FF70 Game::Save_Vector<WarheadTypeClass>(IStream *, DynamicVectorClass<WarheadTypeClass *> *) (?)
template long Save_Vector<WarheadTypeClass>(IStream *, DynamicVectorClass<WarheadTypeClass *> const &);
// gamemd 0x67FFF0 Game::Save_Vector<WeaponTypeClass>(IStream *, DynamicVectorClass<WeaponTypeClass *> *) (?)
template long Save_Vector<WeaponTypeClass>(IStream *, DynamicVectorClass<WeaponTypeClass *> const &);
// gamemd 0x680070 Game::Save_Vector<ParticleTypeClass>(IStream *, DynamicVectorClass<ParticleTypeClass *> *) (?)
template long Save_Vector<ParticleTypeClass>(IStream *, DynamicVectorClass<ParticleTypeClass *> const &);
// gamemd 0x6800F0 Game::Save_Vector<ParticleClass>(IStream *, DynamicVectorClass<ParticleClass *> *) (?)
template long Save_Vector<ParticleClass>(IStream *, DynamicVectorClass<ParticleClass *> const &);
// gamemd 0x680170 Game::Save_Vector<ParticleSystemTypeClass>(IStream *, DynamicVectorClass<ParticleSystemTypeClass *> *) (?)
template long Save_Vector<ParticleSystemTypeClass>(IStream *, DynamicVectorClass<ParticleSystemTypeClass *> const &);
// gamemd 0x6801F0 Game::Save_Vector<ParticleSystemClass>(IStream *, DynamicVectorClass<ParticleSystemClass *> *) (?)
template long Save_Vector<ParticleSystemClass>(IStream *, DynamicVectorClass<ParticleSystemClass *> const &);
// gamemd 0x680270 Game::Save_Vector<BulletTypeClass>(IStream *, DynamicVectorClass<BulletTypeClass *> *) (?)
template long Save_Vector<BulletTypeClass>(IStream *, DynamicVectorClass<BulletTypeClass *> const &);
// gamemd 0x6802F0 Game::Save_Vector<BulletClass>(IStream *, DynamicVectorClass<BulletClass *> *) (?)
template long Save_Vector<BulletClass>(IStream *, DynamicVectorClass<BulletClass *> const &);
// gamemd 0x680370 Game::Save_Vector<WaypointPathClass>(IStream *, DynamicVectorClass<WaypointPathClass *> *) (?)
template long Save_Vector<WaypointPathClass>(IStream *, DynamicVectorClass<WaypointPathClass *> const &);
// gamemd 0x6803F0 Game::Save_Vector<SmudgeTypeClass>(IStream *, DynamicVectorClass<SmudgeTypeClass *> *) (?)
template long Save_Vector<SmudgeTypeClass>(IStream *, DynamicVectorClass<SmudgeTypeClass *> const &);
// gamemd 0x680470 Game::Save_Vector<OverlayTypeClass>(IStream *, DynamicVectorClass<OverlayTypeClass *> *) (?)
template long Save_Vector<OverlayTypeClass>(IStream *, DynamicVectorClass<OverlayTypeClass *> const &);
// gamemd 0x6804F0 Game::Save_Vector<LightSourceClass>(IStream *, DynamicVectorClass<LightSourceClass *> *) (?)
template long Save_Vector<LightSourceClass>(IStream *, DynamicVectorClass<LightSourceClass *> const &);
// gamemd 0x680570 Game::Save_Vector<BuildingLightClass>(IStream *, DynamicVectorClass<BuildingLightClass *> *) (?)
template long Save_Vector<BuildingLightClass>(IStream *, DynamicVectorClass<BuildingLightClass *> const &);
// gamemd 0x6805F0 Game::Save_Sides(IStream *, DynamicVectorClass<SideClass *> *)
template long Save_Vector<SideClass>(IStream *, DynamicVectorClass<SideClass *> const &);
// gamemd 0x680670 Game::Save_Vector<TiberiumClass>(IStream *, DynamicVectorClass<TiberiumClass *> *) (?)
template long Save_Vector<TiberiumClass>(IStream *, DynamicVectorClass<TiberiumClass *> const &);
// gamemd 0x6806F0 Game::Save_Vector<EMPulseClass>(IStream *, DynamicVectorClass<EMPulseClass *> *) (?)
template long Save_Vector<EMPulseClass>(IStream *, DynamicVectorClass<EMPulseClass *> const &);
// gamemd 0x680770 Game::Save_Vector<SuperWeaponTypeClass>(IStream *, DynamicVectorClass<SuperWeaponTypeClass *> *) (?)
template long Save_Vector<SuperWeaponTypeClass>(IStream *, DynamicVectorClass<SuperWeaponTypeClass *> const &);
// gamemd 0x6807F0 Game::Save_Vector<SuperClass>(IStream *, DynamicVectorClass<SuperClass *> *) (?)
template long Save_Vector<SuperClass>(IStream *, DynamicVectorClass<SuperClass *> const &);
// gamemd 0x680870 Game::Save_Vector<TerrainTypeClass>(IStream *, DynamicVectorClass<TerrainTypeClass *> *) (?)
template long Save_Vector<TerrainTypeClass>(IStream *, DynamicVectorClass<TerrainTypeClass *> const &);
// gamemd 0x6808F0 Game::Save_Vector<TerrainClass>(IStream *, DynamicVectorClass<TerrainClass *> *) (?)
template long Save_Vector<TerrainClass>(IStream *, DynamicVectorClass<TerrainClass *> const &);
// gamemd 0x680970 Game::Save_Vector<FoggedObjectClass>(IStream *, DynamicVectorClass<FoggedObjectClass *> *) (?)
template long Save_Vector<FoggedObjectClass>(IStream *, DynamicVectorClass<FoggedObjectClass *> const &);
// gamemd 0x6809F0 Game::Save_Vector<AlphaShapeClass>(IStream *, DynamicVectorClass<AlphaShapeClass *> *) (?)
template long Save_Vector<AlphaShapeClass>(IStream *, DynamicVectorClass<AlphaShapeClass *> const &);
// gamemd 0x680A70 Game::Save_Vector<WaveClass>(IStream *, DynamicVectorClass<WaveClass *> *) (?)
template long Save_Vector<WaveClass>(IStream *, DynamicVectorClass<WaveClass *> const &);
// gamemd 0x680AF0 Game::Save_Vector<CaptureManagerClass>(IStream *, DynamicVectorClass<CaptureManagerClass *> *) (?)
template long Save_Vector<CaptureManagerClass>(IStream *, DynamicVectorClass<CaptureManagerClass *> const &);
// gamemd 0x680B70 Game::Save_Vector<DiskLaserClass>(IStream *, DynamicVectorClass<DiskLaserClass *> *) (?)
template long Save_Vector<DiskLaserClass>(IStream *, DynamicVectorClass<DiskLaserClass *> const &);
// gamemd 0x680BF0 Game::Save_Vector<ParasiteClass>(IStream *, DynamicVectorClass<ParasiteClass *> *) (?)
template long Save_Vector<ParasiteClass>(IStream *, DynamicVectorClass<ParasiteClass *> const &);
// gamemd 0x680C70 Game::Save_Vector<TemporalClass>(IStream *, DynamicVectorClass<TemporalClass *> *) (?)
template long Save_Vector<TemporalClass>(IStream *, DynamicVectorClass<TemporalClass *> const &);
// gamemd 0x680CF0 Game::Save_Vector<AirstrikeClass>(IStream *, DynamicVectorClass<AirstrikeClass *> *) (?)
template long Save_Vector<AirstrikeClass>(IStream *, DynamicVectorClass<AirstrikeClass *> const &);
// gamemd 0x680D70 Game::Save_Vector<SpawnManagerClass>(IStream *, DynamicVectorClass<SpawnManagerClass *> *) (?)
template long Save_Vector<SpawnManagerClass>(IStream *, DynamicVectorClass<SpawnManagerClass *> const &);
// gamemd 0x680DF0 Game::Save_Vector<SlaveManagerClass>(IStream *, DynamicVectorClass<SlaveManagerClass *> *) (?)
template long Save_Vector<SlaveManagerClass>(IStream *, DynamicVectorClass<SlaveManagerClass *> const &);
// gamemd 0x680E70 Game::Save_Vector<BombClass>(IStream *, DynamicVectorClass<BombClass *> *) (?)
template long Save_Vector<BombClass>(IStream *, DynamicVectorClass<BombClass *> const &);
// gamemd 0x680EF0 Game::Save_Vector<RadSiteClass>(IStream *, DynamicVectorClass<RadSiteClass *> *) (?)
template long Save_Vector<RadSiteClass>(IStream *, DynamicVectorClass<RadSiteClass *> const &);

namespace {

// Save_Globals's fixed-size writes: `size` bytes of `data`, the answer.
long Write_Bytes(IStream * stream, void const * data, unsigned long size)
{
	return stream->Write(data, size, nullptr); // slot +0x10
}

bool Failed(long result)
{
	return static_cast<int>(result) < 0;
}

// The ground types as the executable writes them (12 records of 0x24
// bytes: the eight speed multipliers, then Buildable and three padding
// bytes, zero here).
void Pack_Ground_Types(unsigned char (&image)[0x1B0])
{
	std::memset(image, 0, sizeof image);
	for (int i = 0; i < 12; ++i) {
		GroundType::Data const & ground = GroundType::Array[i];
		std::memcpy(image + 0x24 * i, ground.Cost, 0x20);
		image[0x24 * i + 0x20] = ground.Buildable ? 1 : 0;
	}
}

// The mission controls likewise (32 records of 0x20 bytes: ArrayIndex, the
// six flags, six padding bytes, zero here, and the two rates).
void Pack_Mission_Controls(unsigned char (&image)[0x400])
{
	std::memset(image, 0, sizeof image);
	for (int i = 0; i < MissionControlClass::Count; ++i) {
		MissionControlClass const & control = MissionControlClass::Array[i];
		unsigned char * const at = image + 0x20 * i;
		TriggerImage::Put32(at, 0x00, static_cast<unsigned>(control.ArrayIndex));
		at[0x04] = control.NoThreat ? 1 : 0;
		at[0x05] = control.Zombie ? 1 : 0;
		at[0x06] = control.Recruitable ? 1 : 0;
		at[0x07] = control.Paralyzed ? 1 : 0;
		at[0x08] = control.Retaliate ? 1 : 0;
		at[0x09] = control.Scatter ? 1 : 0;
		std::memcpy(at + 0x10, &control.Rate, 8);
		std::memcpy(at + 0x18, &control.AARate, 8);
	}
}

static_assert(sizeof(double) == 8 && sizeof(float) == 4 && sizeof(int) == 4 && sizeof(bool) == 1);

} // namespace

// gamemd 0x67F7E0 Game::Save_Globals(IStream *) (?)
long Save_Globals(IStream * stream)
{
	long result = Save_Pointer(stream, ScenarioParticleSystem); // 0xA8ED78
	if (Failed(result)) {
		return result;
	}
	result = Save_Pointer(stream, HouseClass::CurrentPlayer); // 0xA83D4C
	if (Failed(result)) {
		return result;
	}
	result = Write_Bytes(stream, &Unsorted::CurrentFrame, 4); // 0xA8ED84
	if (Failed(result)) {
		return result;
	}
	result = Save_Pointers(stream, ObjectClass::CurrentObjects); // 0xA8ECB8
	if (Failed(result)) {
		return result;
	}
	unsigned char grounds[0x1B0];
	Pack_Ground_Types(grounds);
	result = Write_Bytes(stream, grounds, sizeof grounds); // 0x89EA40
	if (Failed(result)) {
		return result;
	}
	LightningStorm::Save(stream); // 0x539890, nothing answered
	result = Save_Pointers(stream, LogicClass::LogicTags); // 0x8B40C8
	if (Failed(result)) {
		return result;
	}
	result = Save_Pointers(stream, MapClass::MapTags); // 0x8B41A8
	if (Failed(result)) {
		return result;
	}
	result = Write_Bytes(stream, Powerups::Weights, sizeof Powerups::Weights); // 0x81DA8C, 0x4C bytes
	if (Failed(result)) {
		return result;
	}
	result = Write_Bytes(stream, Powerups::Anims, sizeof Powerups::Anims); // 0x81DAD8, 0x4C bytes
	if (Failed(result)) {
		return result;
	}
	result = Write_Bytes(stream, Powerups::Arguments, sizeof Powerups::Arguments); // 0x89EC28, 0x98 bytes
	if (Failed(result)) {
		return result;
	}
	result = Write_Bytes(stream, Powerups::Naval, sizeof Powerups::Naval); // 0x89ECC0, 0x13 bytes
	if (Failed(result)) {
		return result;
	}
	unsigned char controls[0x400];
	Pack_Mission_Controls(controls);
	result = Write_Bytes(stream, controls, sizeof controls); // 0xA8E3A8
	if (Failed(result)) {
		return result;
	}
	result = Write_Bytes(stream, &ScenarioClass::InputUnlockFrame, 4); // 0xB07784
	return Failed(result) ? result : 0;
}

// gamemd 0x67D300 Game::Save_All(IStream *) (?)
bool Save_All(IStream * stream)
{
	// The first four answers are dropped.
	ScenarioClass::Instance->Save(stream); // 0x689310
	EvadeClass::Instance.Save(stream);     // 0x4C6340
	RulesClass::Instance->Save(stream);    // 0x674730
	if (Failed(Save_Vector(stream, AnimTypeClass::Array))) { // 0x8B4150, inline
		return false;
	}
	MouseClass::Instance.Save(stream); // 0x5BE6D0 on 0x87F7E8, its answer dropped
	if (Failed(Save_Vector(stream, TubeClass::Array))) { // 0x8B4138, inline
		return false;
	}
	if (Failed(Save_Globals(stream))) { // 0x67F7E0
		return false;
	}
	LogicClass::Instance.Save(stream); // 0x551B20 on 0x87F778, its answer dropped
	if (Failed(Platform_OleSaveToStream(TacticalClass::Instance, stream))) { // 0x887324
		return false;
	}
	// The class vectors written inline, in this order.
	if (Failed(Save_Vector(stream, HouseTypeClass::Array))                                  // 0xA83C98
		|| Failed(Save_Objects(stream, HouseClass::ArrayItems, HouseClass::ArrayCount))   // 0xA80228
		|| Failed(Save_Vector(stream, UnitClass::Array))                                  // 0x8B4108
		|| Failed(Save_Vector(stream, UnitTypeClass::Array))                              // 0xA83CE0
		|| Failed(Save_Vector(stream, InfantryTypeClass::Array))                          // 0xA8E348
		|| Failed(Save_Vector(stream, InfantryClass::Array))                              // 0xA83DE8
		|| Failed(Save_Vector(stream, BuildingTypeClass::Array))                          // 0xA83C68
		|| Failed(Save_Vector(stream, BuildingClass::Array))                              // 0xA8EB40
		|| Failed(Save_Vector(stream, AircraftTypeClass::Array))                          // 0xA8B218
		|| Failed(Save_Vector(stream, AircraftClass::Array))                              // 0xA8E390
		|| Failed(Save_Vector(stream, AnimClass::Array))                                  // 0xA8E9A8
		|| Failed(Save_Vector(stream, TaskForceClass::Array))                             // 0xA8E8D0
		|| Failed(Save_Vector(stream, TeamTypeClass::Array))                              // 0xA8ECA0
		|| Failed(Save_Vector(stream, TeamClass::Array))                                  // 0x8B40E8
		|| Failed(Save_Vector(stream, ScriptTypeClass::Array))                            // 0x8B41C8
		|| Failed(Save_Vector(stream, ScriptClass::Array))                                // 0x8872B0
		|| Failed(Save_Vector(stream, TagTypeClass::Array))                               // 0xB0E780
		|| Failed(Save_Vector(stream, TagClass::Array))                                   // 0xB0E720
		|| Failed(Save_Vector(stream, TriggerTypeClass::Array))                           // 0x8B4178
		|| Failed(Save_Vector(stream, TriggerClass::Array))                               // 0xA8EAE8
		|| Failed(Save_Vector(stream, AITriggerTypeClass::Array))                         // 0xA8B200
		|| Failed(Save_Vector(stream, TActionClass::Array))                               // 0xB0E658
		|| Failed(Save_Vector(stream, TEventClass::Array))) {                             // 0xB0F1A0
		return false;
	}
	// The vector writers (each its own function), the two pointer lists
	// written inline after SuperClass's, the veinhole monsters and the
	// radar events (whose writers answer a bool).
	if (Failed(Save_Vector(stream, FactoryClass::Array))                 // 0x67FDF0
		|| Failed(Save_Vector(stream, VoxelAnimTypeClass::Array))        // 0x67FE70
		|| Failed(Save_Vector(stream, VoxelAnimClass::Array))            // 0x67FEF0
		|| Failed(Save_Vector(stream, WarheadTypeClass::Array))          // 0x67FF70
		|| Failed(Save_Vector(stream, WeaponTypeClass::Array))           // 0x67FFF0
		|| Failed(Save_Vector(stream, ParticleTypeClass::Array))         // 0x680070
		|| Failed(Save_Vector(stream, ParticleClass::Array))             // 0x6800F0
		|| Failed(Save_Vector(stream, ParticleSystemTypeClass::Array))   // 0x680170
		|| Failed(Save_Vector(stream, ParticleSystemClass::Array))       // 0x6801F0
		|| Failed(Save_Vector(stream, BulletTypeClass::Array))           // 0x680270
		|| Failed(Save_Vector(stream, BulletClass::Array))               // 0x6802F0
		|| Failed(Save_Vector(stream, WaypointPathClass::Array))         // 0x680370
		|| Failed(Save_Vector(stream, SmudgeTypeClass::Array))           // 0x6803F0
		|| Failed(Save_Vector(stream, OverlayTypeClass::Array))          // 0x680470
		|| Failed(Save_Vector(stream, LightSourceClass::Array))          // 0x6804F0
		|| Failed(Save_Vector(stream, BuildingLightClass::Array))        // 0x680570
		|| Failed(Save_Vector(stream, SideClass::Array))                 // 0x6805F0
		|| Failed(Save_Vector(stream, TiberiumClass::Array))             // 0x680670
		|| Failed(Save_Vector(stream, EMPulseClass::Array))              // 0x6806F0
		|| Failed(Save_Vector(stream, SuperWeaponTypeClass::Array))      // 0x680770
		|| Failed(Save_Vector(stream, SuperClass::Array))                // 0x6807F0
		|| Failed(Save_Pointers(stream, SuperClass::ShowTimers))         // 0xA83D50, inline
		|| Failed(Save_Pointers(stream, BuildingClass::SecretLabs))      // 0x8B41E0, inline
		|| Failed(Save_Vector(stream, TerrainTypeClass::Array))          // 0x680870
		|| Failed(Save_Vector(stream, TerrainClass::Array))              // 0x6808F0
		|| Failed(Save_Vector(stream, FoggedObjectClass::Array))         // 0x680970
		|| Failed(Save_Vector(stream, AlphaShapeClass::Array))           // 0x6809F0
		|| Failed(Save_Vector(stream, WaveClass::Array))) {              // 0x680A70
		return false;
	}
	if (!VeinholeMonsterClass::SaveVector(stream) // 0x74ED60
		|| !RadarEventClass::SaveVector(stream)) { // 0x6607D0
		return false;
	}
	if (Failed(Save_Vector(stream, CaptureManagerClass::Array))       // 0x680AF0
		|| Failed(Save_Vector(stream, DiskLaserClass::Array))         // 0x680B70
		|| Failed(Save_Vector(stream, ParasiteClass::Array))          // 0x680BF0
		|| Failed(Save_Vector(stream, TemporalClass::Array))          // 0x680C70
		|| Failed(Save_Vector(stream, AirstrikeClass::Array))         // 0x680CF0
		|| Failed(Save_Vector(stream, SpawnManagerClass::Array))      // 0x680D70
		|| Failed(Save_Vector(stream, SlaveManagerClass::Array))      // 0x680DF0
		|| Failed(AircraftTrackerClass::Instance.Save(stream))       // 0x413850
		|| Failed(Kamikaze::Instance.Save(stream))                   // 0x54E750
		|| Failed(BombListClass::Instance.Save(stream))              // 0x4391C0
		|| Failed(Save_Vector(stream, BombClass::Array))              // 0x680E70
		|| Failed(Save_Vector(stream, RadSiteClass::Array))) {        // 0x680EF0
		return false;
	}
	// In skirmish the game options too (their log lines, 0x4068E0, are
	// compiled out and dropped).
	if (SessionClass::Instance.GameMode == 5 // 0xA8B238
		&& !SessionClass::Instance.Config.Save(stream)) { // 0x69B560 on 0xA8B250
		return false;
	}
	if (Failed(VocClass::SaveTracked(stream)) // 0x751620
		|| Failed(VoxClass::Save(stream))) {  // 0x7533B0
		return false;
	}
	return !Failed(ThemeClass::Instance.Save(stream)); // 0x721010 on 0xA83D10
}

// gamemd 0x67C690 Game::Load_Objects(IStream *) (?)
long Load_Objects(IStream * stream)
{
	unsigned char count[4] = {};
	long result = stream->Read(count, 4, nullptr); // slot +0x0C
	if (Failed(result)) {
		return result;
	}
	int const total = static_cast<int>(TriggerImage::Get32(count, 0));
	for (int i = 0; i < total; ++i) {
		void * object = nullptr;
		result = Platform_OleLoadObjectFromStream(stream, Platform::UnknownId, &object); // 0x7E15F8, the id at 0x7F7C90
		if (Failed(result)) {
			return result;
		}
	}
	return 0;
}

namespace {

// Load_Globals's fixed-size reads: `size` bytes over `data`; the answer.
long Read_Bytes(IStream * stream, void * data, unsigned long size)
{
	return stream->Read(data, size, nullptr); // slot +0x0C
}

// A pointer read as its 32-bit id into a word holding the old one (a
// failed read keeps it), then handed to the swizzle manager when the read
// worked.
template<class T>
long Read_Pointer(IStream * stream, T *& pointer)
{
	unsigned char bytes[4];
	TriggerImage::Put32(bytes, 0, TriggerImage::IdOf(pointer));
	long const result = Read_Bytes(stream, bytes, 4);
	pointer = TriggerImage::FromId<T>(TriggerImage::Get32(bytes, 0));
	if (!Failed(result)) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&pointer)); // 0x6CF240 on 0xB0C110
	}
	return result;
}

// Load_Globals's pointer lists: the count, each entry appended (AddItem,
// inline; the list is not emptied first), every read checked; then every
// entry the list holds (the count reread each time) swizzled.
template<class T>
long Read_Pointers(IStream * stream, DynamicVectorClass<T *> & list)
{
	unsigned char count[4] = {};
	long result = Read_Bytes(stream, count, 4);
	if (Failed(result)) {
		return result;
	}
	int const total = static_cast<int>(TriggerImage::Get32(count, 0));
	for (int i = 0; i < total; ++i) {
		unsigned char entry[4] = {};
		result = Read_Bytes(stream, entry, 4);
		if (Failed(result)) {
			return result;
		}
		list.AddItem(TriggerImage::FromId<T>(TriggerImage::Get32(entry, 0)));
	}
	for (int i = 0; i < list.Count; ++i) { // +0x10
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&list.Items[i]));
	}
	return result;
}

// Pack_Ground_Types's inverse (the padding ignored).
void Unpack_Ground_Types(unsigned char const (&image)[0x1B0])
{
	for (int i = 0; i < 12; ++i) {
		GroundType::Data & ground = GroundType::Array[i];
		std::memcpy(ground.Cost, image + 0x24 * i, 0x20);
		ground.Buildable = image[0x24 * i + 0x20] != 0;
	}
}

// Pack_Mission_Controls's inverse (the padding ignored).
void Unpack_Mission_Controls(unsigned char const (&image)[0x400])
{
	for (int i = 0; i < MissionControlClass::Count; ++i) {
		MissionControlClass & control = MissionControlClass::Array[i];
		unsigned char const * const at = image + 0x20 * i;
		control.ArrayIndex = static_cast<decltype(control.ArrayIndex)>(TriggerImage::Get32(at, 0x00));
		control.NoThreat = at[0x04] != 0;
		control.Zombie = at[0x05] != 0;
		control.Recruitable = at[0x06] != 0;
		control.Paralyzed = at[0x07] != 0;
		control.Retaliate = at[0x08] != 0;
		control.Scatter = at[0x09] != 0;
		std::memcpy(&control.Rate, at + 0x10, 8);
		std::memcpy(&control.AARate, at + 0x18, 8);
	}
}

// Load_All's bare pointer lists (the superweapon timers, the secret labs):
// the list's count set to 0 and its storage freed (Clear), the count read
// (a failure fails the load), each entry read and appended (AddItem,
// inline); a failed entry read stops the reading. Then entries 0 to the
// count read are swizzled, also after a failed read, and a failed read
// fails the load: after a failed entry read the executable hands over the
// words past the list's count, which it never wrote (see FIX
// PointerListPastCount in Load_All).
template<class T>
bool Read_Pointer_List(IStream * stream, DynamicVectorClass<T *> & list)
{
	list.Count = 0; // +0x10
	list.Clear();   // 0x4E97B0 / 0x4E9550
	unsigned char count[4] = {};
	long result = Read_Bytes(stream, count, 4);
	if (Failed(result)) {
		return false;
	}
	int const total = static_cast<int>(TriggerImage::Get32(count, 0));
	if (total <= 0) {
		return true;
	}
	for (int i = 0; i < total; ++i) {
		unsigned char entry[4] = {};
		result = Read_Bytes(stream, entry, 4);
		if (Failed(result)) {
			break;
		}
		list.AddItem(TriggerImage::FromId<T>(TriggerImage::Get32(entry, 0)));
	}
	for (int i = 0; i < total; ++i) {
		if constexpr (Fixes::Enabled) {
			if (i >= list.Count) {
				break; // FIX PointerListPastCount
			}
		}
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&(&list.Items[0])[i]));
	}
	return !Failed(result);
}

} // namespace

// gamemd 0x67F9C0 Game::Load_Globals(IStream *) (?)
long Load_Globals(IStream * stream)
{
	long result = Read_Pointer(stream, ScenarioParticleSystem); // 0xA8ED78
	if (Failed(result)) {
		return result;
	}
	result = Read_Pointer(stream, HouseClass::CurrentPlayer); // 0xA83D4C
	if (Failed(result)) {
		return result;
	}
	result = Read_Bytes(stream, &Unsorted::CurrentFrame, 4); // 0xA8ED84
	if (Failed(result)) {
		return result;
	}
	result = Read_Pointers(stream, ObjectClass::CurrentObjects); // 0xA8ECB8
	if (Failed(result)) {
		return result;
	}
	// Read over the table itself, so a short read keeps the rest.
	unsigned char grounds[0x1B0];
	Pack_Ground_Types(grounds);
	result = Read_Bytes(stream, grounds, sizeof grounds); // 0x89EA40
	Unpack_Ground_Types(grounds);
	if (Failed(result)) {
		return result;
	}
	LightningStorm::Load(stream); // 0x539AE0, its answer dropped
	result = Read_Pointers(stream, LogicClass::LogicTags); // 0x8B40C8
	if (Failed(result)) {
		return result;
	}
	result = Read_Pointers(stream, MapClass::MapTags); // 0x8B41A8
	if (Failed(result)) {
		return result;
	}
	result = Read_Bytes(stream, Powerups::Weights, sizeof Powerups::Weights); // 0x81DA8C, 0x4C bytes
	if (Failed(result)) {
		return result;
	}
	result = Read_Bytes(stream, Powerups::Anims, sizeof Powerups::Anims); // 0x81DAD8, 0x4C bytes
	if (Failed(result)) {
		return result;
	}
	result = Read_Bytes(stream, Powerups::Arguments, sizeof Powerups::Arguments); // 0x89EC28, 0x98 bytes
	if (Failed(result)) {
		return result;
	}
	result = Read_Bytes(stream, Powerups::Naval, sizeof Powerups::Naval); // 0x89ECC0, 0x13 bytes
	if (Failed(result)) {
		return result;
	}
	unsigned char controls[0x400];
	Pack_Mission_Controls(controls);
	result = Read_Bytes(stream, controls, sizeof controls); // 0xA8E3A8
	Unpack_Mission_Controls(controls);
	if (Failed(result)) {
		return result;
	}
	result = Read_Bytes(stream, &ScenarioClass::InputUnlockFrame, 4); // 0xB07784
	return Failed(result) ? result : 0;
}

// gamemd 0x67E730 Game::Load_All(IStream *) (?)
bool Load_All(IStream * stream)
{
	ScenarioClass::Clear_Scenario(); // 0x6851F0
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	scenario->Load(stream); // 0x689470, its answer dropped
	Unsorted::UserInputLocked = ScenarioClass::Instance->UserInputLocked; // 0xA8ED9C from +0x35A2
	if (!Game::Prepare_Side_Mixfiles(ScenarioClass::Instance->PlayerSideIndex)) { // 0x534FA0, +0x34B8
		return false;
	}

	// The surfaces for the window, as Game::ChangeVideoMode makes them.
	RectangleStruct viewBuffer;
	RectangleStruct const view = *TacticalClass::ViewBounds(&viewBuffer); // 0x72AD20
	int const windowHeight = DSurface::WindowBounds.Height; // 0x886FBC
	RectangleStruct composite{0, 0, view.Width, windowHeight};
	RectangleStruct tile{0, 0, view.Width, windowHeight};
	RectangleStruct sidebar{0, 0, 168, windowHeight}; // the sidebar's width, 0x7F5BF8
	Game::Allocate_Surfaces(&DSurface::WindowBounds, &composite, &tile, &sidebar, false); // 0x533FD0
	RectangleStruct viewCopy = view;
	DisplayClass::Instance.Set_View_Dimensions(&viewCopy); // 0x4A8960

	EvadeClass::Instance.Load(stream); // 0x4C6320 on 0x8A38E0, its answer dropped
	Theater::Init(ScenarioClass::Instance->Theater); // 0x5349C0, +0x1258
	RulesClass::Instance->Load(stream); // 0x675210
	if (Failed(Load_Objects(stream))) { // the animation types, inline
		return false;
	}
	MouseClass::Instance.Load(stream); // 0x5BDF70 on 0x87F7E8, its answer dropped
	if (Failed(Load_Objects(stream))) { // the tubes, inline
		return false;
	}
	if (Failed(Load_Globals(stream))) { // 0x67F9C0
		return false;
	}
	MapClass::Instance.RebuildAllSubzones(); // 0x581F50
	LogicClass::Instance.Load(stream); // 0x551B90 on 0x87F778, its answer dropped

	// The old view goes (its deleting destructor, slot 8 with 1); the new
	// one made from the stream is not stored here (its constructor makes
	// itself TacticalClass::Instance).
	if (TacticalClass::Instance != nullptr) { // 0x887324
		delete TacticalClass::Instance;
		TacticalClass::Instance = nullptr;
	}
	void * view_object = nullptr;
	if (Failed(Platform_OleLoadObjectFromStream(stream, Platform::UnknownId, &view_object))) { // 0x7E15F8
		return false;
	}

	// The objects of every class, in Save_All's order: the class vectors
	// (HouseType .. TEvent), then the classes Save_All writes through its
	// vector writers (Factory .. Super); all 44 loops inline here.
	for (int i = 0; i < 44; ++i) {
		if (Failed(Load_Objects(stream))) {
			return false;
		}
	}
	// FIX PointerListPastCount: after a failed entry read the executable
	// swizzles the list's words up to the count read, past those it wrote
	// (garbage, or past the block); this stops at the list's count.
	if (!Read_Pointer_List(stream, SuperClass::ShowTimers)       // 0xA83D50
		|| !Read_Pointer_List(stream, BuildingClass::SecretLabs)) { // 0x8B41E0
		return false;
	}
	// TerrainType, Terrain, FoggedObject, AlphaShape and Wave (0x67C690).
	for (int i = 0; i < 5; ++i) {
		if (Failed(Load_Objects(stream))) {
			return false;
		}
	}
	if (!VeinholeMonsterClass::LoadVector(stream) // 0x74EA70
		|| !RadarEventClass::LoadVector(stream)) { // 0x660840
		return false;
	}
	// CaptureManager, DiskLaser, Parasite, Temporal, Airstrike,
	// SpawnManager and SlaveManager (0x67C690).
	for (int i = 0; i < 7; ++i) {
		if (Failed(Load_Objects(stream))) {
			return false;
		}
	}
	AircraftTrackerClass::Instance.Clear(); // 0x413800 on 0x887888
	if (Failed(AircraftTrackerClass::Instance.Load(stream))) { // 0x4136C0
		return false;
	}
	Kamikaze::Instance.Clear(); // 0x54E6F0 on 0xABC5F8
	if (Failed(Kamikaze::Instance.Load(stream))) { // 0x54E7B0
		return false;
	}
	BombListClass::Instance.Clear(); // 0x439110 on 0x87F5D8
	if (Failed(BombListClass::Instance.Load(stream))) { // 0x439260
		return false;
	}
	// Bomb and RadSite (0x67C690).
	if (Failed(Load_Objects(stream)) || Failed(Load_Objects(stream))) {
		return false;
	}
	// In skirmish the game options too (the log lines around it, 0x4068E0,
	// are compiled out and dropped).
	if (SessionClass::Instance.GameMode == 5 // 0xA8B238
		&& !SessionClass::Instance.Config.Load(stream)) { // 0x69B5B0 on 0xA8B250
		return false;
	}
	if (Failed(VocClass::LoadTracked(stream)) // 0x751710
		|| Failed(VoxClass::Load(stream))          // 0x7533F0
		|| Failed(ThemeClass::Load(stream))) {     // 0x721040 on 0xA83D10
		return false;
	}
	MapClass::Instance.RedrawSidebar(2); // 0x4F42F0 on 0x87F7E8
	if (SessionClass::Instance.GameMode == 0) {
		ScenarioClass::WasGameSaved = true; // 0xABCE08
	}
	return true;
}

// gamemd 0x67FDD0 _com_ptr_t<IStorage>::_Release() (?)
void Release_Storage(Platform::Storage * const & held)
{
	if (held != nullptr) {
		held->Release(); // slot 2
	}
}

// gamemd 0x67FDE0 _com_ptr_t<ILinkStream>::_Release() (?)
void Release_Link(ILinkStream * const & held)
{
	if (held != nullptr) {
		held->Release(); // slot 2
	}
}

// gamemd 0x680F70 _com_ptr_t<IStream>::_QueryInterface(ILinkStream *) (?)
long Query_Stream(Platform::StorageStream *& held, ILinkStream * const & from)
{
	if (from == nullptr) {
		Platform::StorageStream * const old = held;
		if (old != nullptr) {
			held = nullptr;
			old->Release();
		}
		return static_cast<long>(static_cast<int>(0x80004002u)); // E_NOINTERFACE
	}
	void * found = nullptr;
	long const result = from->QueryInterface(Platform::StreamId, &found); // the id at 0x81FC50
	if (static_cast<int>(result) < 0) {
		if (held != nullptr) {
			held->Release();
		}
		held = nullptr;
		return result;
	}
	if (held != nullptr) {
		held->Release();
	}
	held = static_cast<Platform::StorageStream *>(found);
	return result;
}

} // namespace Game
