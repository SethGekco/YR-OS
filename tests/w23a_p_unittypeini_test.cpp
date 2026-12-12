// VERIFIES 0x747620
//
// Wave 23a (foundation, fork P2): UnitTypeClass::LoadFromINI. Expected
// values by hand from the disassembly of 0x747620: which keys come from
// the type's section and which from the art INI's image section, the
// defaults worked out for unset start frames, SpeedType from Crusher,
// HasTurret = !Turret, the harvester/weeder value 10 (else 15), the
// AltImage shape fetched as "<name>.SHP" even for no name, and the FV
// turret pairs in their order (the last -1 weapon decides IsChargeTurret
// through TurretWeapon[-1]).
#include "library/alpha2.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"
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

void Name(UnitTypeClass & type, char const * id)
{
	std::strcpy(type.ID, id);
	std::strcpy(type.ImageFile, id);
}

int ShapeId(char const * name)
{
	CRCEngine crc;
	return static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));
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
	// The alternative shape, cached under "W23PALT.SHP"'s id.
	static int altShape = 0;
	MixFileClass::CacheNode alt{nullptr, nullptr, ShapeId("W23PALT.SHP"), &altShape};
	MixFileClass::CacheRoot = &alt;

	CCINIClass ini;
	CCINIClass & art = CCINIClass::INI_Art;

	// A: most keys given.
	char const * const aKeys[][2] = {
		{"CrateGoodie", "yes"}, {"DeployToFire", "yes"}, {"IsSimpleDeployer", "yes"}, {"Harvester", "yes"},
		{"IsTilter", "no"}, {"CarriesCrate", "yes"}, {"TooBigToFitUnderBridge", "yes"},
		{"HalfDamageSmokeLocation", "1,2,3"}, {"Passive", "yes"}, {"MovementRestrictedTo", "Water"},
		{"CanBeach", "yes"}, {"SmallVisceroid", "yes"}, {"LargeVisceroid", "yes"}, {"NonVehicle", "yes"},
		{"Crusher", "yes"}, {"BurstDelay1", "9"}, {"FiringSyncFrame1", "7"}, {"NormalTurretWeapon", "1"},
		{"AltImage", "W23PALT"}, {"WalkFrames", "40"},
	};
	for (auto const & key : aKeys) {
		ini.WriteString("W23PA", key[0], key[1]);
	}
	char const * const aArt[][2] = {
		{"UseTurretShadow", "yes"}, {"WalkFrames", "6"}, {"FiringFrames", "2"}, {"DeathFrames", "5"},
		{"DeathFrameRate", "0"}, {"Facings", "8"}, {"StartWalkFrame", "3"}, {"FiringSyncFrame0", "4"},
		{"BurstDelay2", "11"},
	};
	for (auto const & key : aArt) {
		art.WriteString("W23PA", key[0], key[1]);
	}
	{
		UnitTypeClass a;
		Name(a, "W23PA");
		a.SpeedType = -1;
		a.IsTilter = true;
		a.FiringSyncFrame[0] = a.FiringSyncFrame[1] = -1;
		for (int & delay : a.BurstDelay) {
			delay = -1;
		}
		a.TurretWeapon[1] = 9;
		Check("A: true", a.LoadFromINI(&ini));
		Check("A: section flags", a.CrateGoodie && a.DeployToFire && a.IsSimpleDeployer && a.Harvester && !a.Weeder
			&& !a.IsTilter && a.CarriesCrate && a.TooBigToFitUnderBridge && a.Passive && a.CanBeach
			&& a.SmallVisceroid && a.LargeVisceroid && a.NonVehicle);
		Check("A: a crusher tracks", a.SpeedType == 1);
		Check("A: no turret, HasTurret set", a.HasTurret);
		Check("A: smoke", a.HalfDamageSmokeLocation.X == 1 && a.HalfDamageSmokeLocation.Y == 2
			&& a.HalfDamageSmokeLocation.Z == 3);
		Check("A: a harvester's 10", a.unknown_int_398 == 10);
		Check("A: water", static_cast<int>(a.MovementRestrictedTo) == 2);
		Check("A: the art's counts, not the section's", a.UseTurretShadow && a.WalkFrames == 6 && a.FiringFrames == 2);
		Check("A: standing 1 for a firer", a.StandingFrames == 1);
		Check("A: death", a.DeathFrames == 5 && a.DeathFrameRate == 1 && a.Facings == 8);
		// Walk -1 -> 0, then the art's 3; stand 6 * 8; firing (6 + 1) * 8;
		// death (2 + 1 + 6) * 8; the counter 72 + 5.
		Check("A: start frames", a.StartWalkFrame == 3 && a.StartStandFrame == 48 && a.StartFiringFrame == 56
			&& a.StartDeathFrame == 72 && a.MaxDeathCounter == 77);
		Check("A: sync frames from the art only", a.FiringSyncFrame[0] == 4 && a.FiringSyncFrame[1] == -1);
		Check("A: burst delays from the section only", a.BurstDelay[0] == -1 && a.BurstDelay[1] == 9
			&& a.BurstDelay[2] == -1 && a.BurstDelay[3] == -1);
		Check("A: the alternative image", std::strcmp(a.AltImageFile, "W23PALT") == 0 && a.AltImage == reinterpret_cast<SHPStruct *>(&altShape));
		Check("A: not FV, no turret pairs", a.TurretWeapon[1] == 9);
		a.AltImage = nullptr;
	}

	// B: a weeder with no art section; its frames come from the start
	// values.
	ini.WriteString("W23PB", "Weeder", "yes");
	{
		static int stale = 0;
		UnitTypeClass b;
		Name(b, "W23PB");
		b.SpeedType = -1;
		b.WalkFrames = 12;
		b.Facings = 8;
		b.StartWalkFrame = 5;
		b.MaxDeathCounter = 7;
		b.AltImage = reinterpret_cast<SHPStruct *>(&stale);
		Check("B: true", b.LoadFromINI(&ini));
		Check("B: a weeder's 10", b.unknown_int_398 == 10);
		Check("B: wheels", b.SpeedType == 2);
		Check("B: no firing, no turret: one facing", b.Facings == 1 && b.StandingFrames == 0);
		Check("B: start frames", b.StartWalkFrame == 5 && b.StartStandFrame == 5 && b.StartFiringFrame == 5
			&& b.StartDeathFrame == -1 && b.MaxDeathCounter == -1);
		Check("B: rate at least 1", b.DeathFrameRate == 1);
		Check("B: \".SHP\" asked for, nothing", b.AltImage == nullptr && b.AltImageFile[0] == '\0');
	}

	// C: a turret, a speed type given, the death frames already set.
	ini.WriteString("W23PC", "Turret", "yes");
	ini.WriteString("W23PC", "SpeedType", "Hover");
	{
		UnitTypeClass c;
		Name(c, "W23PC");
		c.SpeedType = -1;
		c.Facings = 8;
		c.DeathFrames = 4;
		c.StartDeathFrame = 10;
		c.MaxDeathCounter = 3;
		c.HasTurret = true;
		Check("C: true", c.LoadFromINI(&ini));
		Check("C: hover", c.SpeedType == 3);
		Check("C: a turret, HasTurret cleared", c.Turret && !c.HasTurret);
		Check("C: 15", c.unknown_int_398 == 15);
		Check("C: a turret keeps the facings", c.Facings == 8);
		Check("C: death frames kept", c.StartDeathFrame == 10 && c.MaxDeathCounter == 3);
		Check("C: stand at walk", c.StartWalkFrame == 0 && c.StartStandFrame == 0 && c.StartFiringFrame == 0);
	}

	// FV: the turret pairs.
	char const * const fvKeys[][2] = {
		{"NormalTurretWeapon", "1"}, {"RepairTurretWeapon", "2"}, {"FlakTurretIndex", "7"},
		{"FlakTurretWeapon", "3"}, {"GuardianTurretIndex", "5"},
	};
	for (auto const & key : fvKeys) {
		ini.WriteString("FV", key[0], key[1]);
	}
	{
		UnitTypeClass fv;
		Name(fv, "FV");
		for (int & turret : fv.TurretWeapon) {
			turret = 9;
		}
		fv.IsChargeTurret = false;
		Check("FV: true", fv.LoadFromINI(&ini));
		// Normal (0, 1), Repair (1, 2), Flak (7, 3); MachineGun's default
		// index 2 with weapon -1 sets IsChargeTurret, the Pistol to
		// Initiate pairs (0, -1) clear it, Guardian (5, -1) sets it last.
		Check("FV: pairs", fv.TurretWeapon[0] == 9 && fv.TurretWeapon[1] == 0 && fv.TurretWeapon[2] == 1
			&& fv.TurretWeapon[3] == 7 && fv.TurretWeapon[4] == 9);
		Check("FV: the last -1 weapon", fv.IsChargeTurret);
	}

	// Library Alpha 2 (RockPatch 1.05): IsIFV= reads another type's turret
	// keys as the IFV's; without the series they are not read.
	ini.WriteString("W23PIFV", "IsIFV", "yes");
	ini.WriteString("W23PIFV", "NormalTurretWeapon", "1");
	for (int series = 0; series < 2; ++series) {
		UnitTypeClass ifv;
		Name(ifv, "W23PIFV");
		for (int & turret : ifv.TurretWeapon) {
			turret = 9;
		}
		if (series == 1) {
			Library::Select(Library::Id::Alpha2);
		}
		Check("IsIFV: true", ifv.LoadFromINI(&ini));
		Check(series == 1 ? "alpha2 IsIFV: Normal (0, 1) read" : "no library: the turret keys not read",
			ifv.TurretWeapon[1] == (series == 1 ? 0 : 9) && Library::Alpha2::Is_IFV(&ifv) == (series == 1)
			&& Library::Alpha2::IFV_Repair_Voice(&ifv, 5) == 5);
		Library::Clear();
	}

	// No section: TechnoTypeClass's false, nothing of the vehicle's read.
	{
		UnitTypeClass none;
		Name(none, "W23PNONE");
		none.SpeedType = -1;
		Check("none: false", !none.LoadFromINI(&ini));
		Check("none: untouched", none.SpeedType == -1 && none.unknown_int_398 == 0 && !none.HasTurret);
	}

	MixFileClass::CacheRoot = savedRoot;
	ScenarioClass::Instance = savedScenario;
	if (failures == 0) {
		std::printf("w23a_p_unittypeini: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
