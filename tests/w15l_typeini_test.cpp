// The INI readers of the aircraft and infantry types and the infantry art's
// sequences (wave 15b, lower range), on top of TechnoTypeClass's part
// (0x712170, converted by the upper range). Expected values by hand from
// the disassembly of 0x41CC20, 0x5240A0 and 0x523D00.
// VERIFIES 0x41CC20
// VERIFIES 0x5240A0
// VERIFIES 0x523D00
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "types/weapontypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Named(AbstractTypeClass const * type, char const * id)
{
	return type != nullptr && std::strcmp(type->ID, id) == 0;
}

void TestAircraft()
{
	CCINIClass ini;
	CCINIClass & art = CCINIClass::INI_Art;
	ini.WriteString("W15LPLANE", "Landable", "yes");
	ini.WriteString("W15LPLANE", "AirportBound", "yes");
	ini.WriteString("W15LPLANE", "Carryall", "yes");
	ini.WriteString("W15LPLANE", "FlyBack", "yes");
	ini.WriteString("W15LPLANE", "Rotors", "yes"); // an art key: not read here
	art.WriteString("W15LPLANEART", "Rotors", "yes");
	art.WriteString("W15LPLANEART", "Trailer", "W15LTRAIL");
	art.WriteString("W15LPLANEART", "SpawnDelay", "9");
	art.WriteString("W15LPLANE", "CustomRotor", "yes"); // the type's own section of the art: not read

	AircraftTypeClass plane;
	std::strcpy(plane.ID, "W15LPLANE");
	std::strcpy(plane.ImageFile, "W15LPLANEART");
	plane.Fighter = true; // no key: kept
	Check("aircraft: true", plane.LoadFromINI(&ini));
	Check("aircraft: the type's flags", plane.Landable && plane.AirportBound && plane.Carryall && plane.FlyBack
		&& !plane.FlyBy && plane.Fighter);
	Check("aircraft: the art's flags", plane.Rotors && !plane.CustomRotor);
	Check("aircraft: the trailer by name", Named(plane.Trailer, "W15LTRAIL"));
	Check("aircraft: the spawn delay", plane.SpawnDelay == 9);

	// Without a Trailer value the trailer is kept.
	AnimTypeClass * const trailer = plane.Trailer;
	art.Clear("W15LPLANEART", "Trailer");
	plane.SpawnDelay = 4;
	art.Clear("W15LPLANEART", "SpawnDelay");
	Check("aircraft: again true", plane.LoadFromINI(&ini));
	Check("aircraft: trailer and delay kept", plane.Trailer == trailer && plane.SpawnDelay == 4);
}

void TestInfantry()
{
	// The sounds get event classes, and their names are read, only while
	// the audio system is started (restored at the end).
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass * const splash = new VocClass("W15LSPLASH");
	VocClass * const step = new VocClass("W15LSTEP");
	VocClass * const zed = new VocClass("W15LZ");
	int const splashIndex = VocClass::FindIndex("W15LSPLASH");
	int const stepIndex = VocClass::FindIndex("W15LSTEP");
	Check("infantry: the sounds are known", splashIndex >= 0 && stepIndex >= 0 && splashIndex != stepIndex);

	CCINIClass ini;
	CCINIClass & art = CCINIClass::INI_Art;
	char const * const keys[][2] = {
		{"Pip", "red"}, {"OccupyPip", "personblue"}, {"OccupyWeapon", "W15LOCC"}, {"VoiceComment", "W15LSTEP"},
		{"DeadBodies", "W15LBODY1,W15LBODY2"}, {"DeathAnims", "W15LDEATH"}, {"Cyborg", "yes"},
		{"EnterWaterSound", "W15LSPLASH"}, {"LeaveWaterSound", "W15LNOSUCH"}, {"Fraidycat", "yes"},
		{"Engineer", "yes"}, {"Occupier", "yes"}, {"DetectionDistance", "6"}, {"HarvestRate", "3"},
		{"Civilian", "yes"}, {"JumpJetTurn", "yes"}, {"FireUp", "99"},
	};
	for (auto const & key : keys) {
		ini.WriteString("W15LINF", key[0], key[1]);
	}
	art.WriteString("W15LINFART", "Crawls", "yes");
	art.WriteString("W15LINFART", "FireUp", "4");
	art.WriteString("W15LINFART", "SecondaryProne", "7");
	art.WriteString("W15LINFART", "Sequence", "W15LSEQ");
	art.WriteString("W15LSEQ", "Ready", "0,1,1,E");
	art.WriteString("W15LSEQ", "Walk", "8,6,6,NW");
	art.WriteString("W15LSEQ", "Prone", "86,1,6,UP"); // not a facing: the facing kept
	art.WriteString("W15LSEQ", "Die1", "134");         // the start alone
	// The values are read into 0x20 bytes: 31 characters at most.
	art.WriteString("W15LSEQ", "WalkSounds", "2 W15LSTEP,5,W15LX,7,W15LSPLASH");
	art.WriteString("W15LSEQ", "GuardSounds", "1,W15LZ,2,W15LZ,3,W15LZ");
	art.WriteString("W15LSEQ", "Idle1Sounds", "12345678901234567890123,W15LSTEP"); // cut to "...,W15LSTE"
	art.WriteString("W15LSEQ", "ReadySounds", "3,W15LSTEP,4"); // a frame without a sound ends it

	InfantryTypeClass soldier;
	std::strcpy(soldier.ID, "W15LINF");
	std::strcpy(soldier.ImageFile, "W15LINFART");
	soldier.Sequence = new SequenceStruct{};
	for (SubSequenceStruct & entry : soldier.Sequence->Sequences) {
		entry.Facing = -1;
	}
	soldier.Sequence->Sequences[2].Facing = 5;
	soldier.LeaveWaterSound = 77;
	soldier.HarvestRate = 1;
	soldier.DamageSparks = true;
	WeaponTypeClass * const elite = WeaponTypeClass::FindOrAllocate("W15LELITE");
	soldier.EliteOccupyWeapon.WeaponType = elite;
	Check("infantry: true", soldier.LoadFromINI(&ini));
	// The pip table (0x81B958): red is 4, personblue 11.
	Check("infantry: pips", soldier.Pip == 4 && soldier.OccupyPip == 11);
	Check("infantry: the occupy weapon by name, the elite kept", Named(soldier.OccupyWeapon.WeaponType, "W15LOCC")
		&& soldier.EliteOccupyWeapon.WeaponType == elite);
	Check("infantry: VoiceComment", soldier.VoiceComment.Count == 1 && soldier.VoiceComment.Items[0] == stepIndex);
	Check("infantry: dead bodies in order", soldier.DeadBodies.Count == 2
		&& Named(soldier.DeadBodies.Items[0], "W15LBODY1") && Named(soldier.DeadBodies.Items[1], "W15LBODY2"));
	Check("infantry: death anims", soldier.DeathAnims.Count == 1 && Named(soldier.DeathAnims.Items[0], "W15LDEATH"));
	Check("infantry: a cyborg sparks", soldier.Cyborg && soldier.DamageSparks);
	Check("infantry: water sounds, an unknown one kept", soldier.EnterWaterSound == splashIndex
		&& soldier.LeaveWaterSound == 77);
	Check("infantry: the flags", soldier.Fraidycat && soldier.Occupier && soldier.Civilian && soldier.JumpJetTurn
		&& !soldier.Fearless && !soldier.Agent);
	Check("infantry: an engineer infiltrates", soldier.Engineer && soldier.Infiltrate);
	Check("infantry: numbers", soldier.DirectionDistance == 6 && soldier.HarvestRate == 3);
	Check("infantry: the art's keys, not the type's", soldier.Crawls && soldier.FireUp == 4 && soldier.FireProne == 0
		&& soldier.SecondaryProne == 7);

	SubSequenceStruct const * const seq = soldier.Sequence->Sequences;
	Check("sequences: Ready", seq[0].StartFrame == 0 && seq[0].CountFrames == 1 && seq[0].FacingMultiplier == 1
		&& seq[0].Facing == 2);
	Check("sequences: Walk", seq[3].StartFrame == 8 && seq[3].CountFrames == 6 && seq[3].FacingMultiplier == 6
		&& seq[3].Facing == 7);
	Check("sequences: Prone, an unknown facing kept", seq[2].StartFrame == 86 && seq[2].Facing == 5);
	Check("sequences: Die1, the start alone", seq[11].StartFrame == 134 && seq[11].CountFrames == 0
		&& seq[11].Facing == -1);
	Check("sequences: Guard untouched", seq[1].StartFrame == 0 && seq[1].Facing == -1);
	// "2 W15LSTEP" (space is a delimiter), "5,W15LX" dropped, "7,W15LSPLASH".
	Check("sequences: Walk's sounds", seq[3].SoundCount == 2 && seq[3].Sound1StartFrame == 2
		&& seq[3].Sound1Index == stepIndex && seq[3].Sound2StartFrame == 7 && seq[3].Sound2Index == splashIndex);
	// A third known sound is past the two.
	int const zedIndex = VocClass::FindIndex("W15LZ");
	Check("sequences: Guard's two sounds of three", seq[1].SoundCount == 2 && seq[1].Sound1StartFrame == 1
		&& seq[1].Sound1Index == zedIndex && seq[1].Sound2StartFrame == 2 && seq[1].Sound2Index == zedIndex);
	Check("sequences: a value cut at 31 characters", seq[9].SoundCount == 0);
	Check("sequences: Ready's sound", seq[0].SoundCount == 1 && seq[0].Sound1StartFrame == 3
		&& seq[0].Sound1Index == stepIndex);

	// Sounds add to what the sequence has, up to two.
	soldier.Sequence->Sequences[0].SoundCount = 1;
	art.WriteString("W15LSEQ", "ReadySounds", "6,W15LSPLASH,8,W15LSPLASH");
	soldier.ReadSequences();
	Check("sequences: the second sound slot", seq[0].SoundCount == 2 && seq[0].Sound2StartFrame == 6
		&& seq[0].Sound2Index == splashIndex);

	// No Sequence key: nothing read. No SequenceStruct: nothing either.
	InfantryTypeClass bare;
	std::strcpy(bare.ImageFile, "W15LNOART");
	bare.Sequence = new SequenceStruct{};
	bare.ReadSequences();
	Check("sequences: no key, nothing", bare.Sequence->Sequences[0].CountFrames == 0);
	delete bare.Sequence;
	bare.Sequence = nullptr;
	// Without one the executable writes the keys it finds through null.
	if constexpr (Fixes::Enabled) {
		std::strcpy(bare.ImageFile, "W15LINFART");
		bare.ReadSequences();
		Check("sequences: no struct, nothing (fix)", bare.Sequence == nullptr);
	}

	// A spy without Engineer infiltrates too; DamageSparks is cleared for
	// a type that is not a cyborg.
	CCINIClass spyIni;
	spyIni.WriteString("W15LSPY", "Agent", "yes");
	InfantryTypeClass spy;
	std::strcpy(spy.ID, "W15LSPY");
	std::strcpy(spy.ImageFile, "W15LSPYART");
	spy.DamageSparks = true;
	// Without a key ReadPip takes the field's value as an index into the
	// name table (kept quirk): Pip 0 is "green", 1; OccupyPip 7 (the INI
	// constructor's) is "personwhite", 9.
	spy.OccupyPip = 7;
	Check("spy: true", spy.LoadFromINI(&spyIni));
	Check("spy: infiltrates, no sparks", spy.Agent && spy.Infiltrate && !spy.DamageSparks);
	Check("spy: pips by index", spy.Pip == 1 && spy.OccupyPip == 9);

	delete soldier.Sequence;
	soldier.Sequence = nullptr;
	soldier.VoiceComment.Clear();
	(void)splash;
	(void)step;
	(void)zed;
	AudioController::SystemStarted = savedStarted;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	scenario.Theater = 0;
	ScenarioClass::Instance = &scenario;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;

	TestAircraft();
	TestInfantry();

	MixFileClass::CacheRoot = savedRoot;
	ScenarioClass::Instance = savedScenario;
	if (failures == 0) {
		std::printf("w15l_typeini: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
