#pragma once

// The scenario's object clear and the campaign list (wave 17b, middle
// range): two __fastcall free functions without arguments that
// ScenarioClass::Clear_Scenario (0x6851F0) calls. Named after its log lines
// ("Clear_All_Objects", "Init_Campaigns()").

namespace Game {

// (?) Every game object and every type deleted, list by list, with the
// "scenario is being set up" counter (Unsorted::ScenarioInit) raised
// meanwhile:
// - DestroyedObjects emptied (Count 0, VectorClass::Clear), the SHP
//   references' loaded data freed (0x69E210);
// - every object in TargetIndex: the table sorted when it is not (the
//   CRT qsort, the archive forgotten), the first entry's object deleted
//   (its deleting destructor, slot 8), again until the index is empty;
// - every bullet released (slot 2, Release) until the list is empty;
// - then each of these lists' first object deleted until the list is
//   empty, in this order: the fourth notification list (0xA8E360),
//   TagClass, TriggerClass, TubeClass, BuildingLightClass, OverlayClass,
//   ParticleSystemClass, WaveClass, FactoryClass, SideClass, TeamClass,
//   HouseClass, AnimClass, ScriptClass, RadSiteClass, LightSourceClass,
//   EMPulseClass, CaptureManagerClass, DiskLaserClass, ParasiteClass,
//   TemporalClass, AirstrikeClass, SpawnManagerClass, BombClass,
//   SpotlightClass (its plain destructor and the memory freed),
//   FoggedObjectClass, AlphaShapeClass and TerrainClass;
// - the electric bolts, line trails and laser drawings deleted
//   (EBolt::DeleteAll, LineTrail::DeleteAll, LaserDrawClass::DeleteAll);
// - every AbstractTypeClass deleted the same way;
// - the tactical view deleted (TacticalClass::Instance, then null), the
//   map's cells destructed (MapClass::DestructCells) and the beacons
//   reset (BeaconManagerClass::Reset).
// AbstractClass::RemoveAllInactive runs after each list (and twice at the
// end). A null first entry is not skipped: the loop then never ends, as in
// the executable.
void Clear_All_Objects();

// (?) The campaign list read again: every file matching "BATTLEMD*.INI"
// (FindFirstFileA / FindNextFileA; an entry with any of the attributes
// 0x116, directory, hidden, system or temporary, is skipped) is read into a
// fresh CCINIClass (CCINIClass::ReadCCFile, no digest, no comments) and
// handed to CampaignClass::CreateFromINIList, then deleted. The name used
// is the entry's short (8.3) name unless that is empty. When none of them
// was called BATTLEMD.INI (compared without case), or nothing matched,
// BATTLEMD.INI itself is read the same way.
void Init_Campaigns();

} // namespace Game
