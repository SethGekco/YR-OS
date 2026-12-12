// WeaponTypeClass's INI reader (wave 23b, upper range): slot 25, called
// directly and through the vtable. The INI is built in memory
// (CCINIClass::WriteString); the types it names are found or made in
// their arrays (animations, particle systems, warheads, projectiles). The
// sound system is not started, so every sound is named "Invalid Voc"
// (VocClass::FindIndex) and that is the name the sound lists read.
// Expected values by hand from the disassembly: Speed as 256ths of a
// percentage held to 0 .. 100 and at most 255, ranges in cells times 256,
// the laser's duration kept as a byte, the particle system's name cut at
// 19 characters, Name and UIName not read.
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "bullettype/bullettypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/library.h"
#include "particle/particlesystemtypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/structures.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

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

bool Same(ColorStruct const & color, int r, int g, int b)
{
	return color.R == r && color.G == g && color.B == b;
}

// The fields a reader may change, set away from every value the INI
// gives (and from the INI constructor's defaults).
void Preset(WeaponTypeClass & w, AnimTypeClass * anim, WarheadTypeClass * warhead, BulletTypeClass * bullet,
	ParticleSystemTypeClass * system)
{
	w.AmbientDamage = 11;
	w.IsSonic = false;
	w.Spawner = false;
	w.LimboLaunch = false;
	w.DecloakToFire = true;
	w.CellRangefinding = false;
	w.FireOnce = false;
	w.NeverUse = false;
	w.RevealOnFire = true;
	w.TerrainFire = false;
	w.SabotageCursor = false;
	w.MigAttackCursor = false;
	w.DisguiseFireOnly = false;
	w.InfiniteMindControl = false;
	w.FireWhileMoving = true;
	w.DrainWeapon = false;
	w.FireInTransport = true;
	w.DisguiseFakeBlinkTime = 13;
	w.Suicide = false;
	w.Supress = false;
	w.Burst = 3;
	w.Damage = 17;
	w.Speed = 40;
	w.ROF = 19;
	w.Range = 512;
	w.MinimumRange = 64;
	w.Report.Clear();
	w.Report.AddItem(77);
	w.DownReport.Clear();
	w.DownReport.AddItem(78);
	w.DownReport.AddItem(79);
	w.Anim.Clear();
	w.Anim.AddItem(anim);
	w.AssaultAnim = anim;
	w.OccupantAnim = anim;
	w.OpenToppedAnim = anim;
	w.Camera = false;
	w.IsLaser = false;
	w.DiskLaser = false;
	w.IsLine = false;
	w.IsHouseColor = false;
	w.Charges = false;
	w.TurboBoost = false;
	w.UseFireParticles = false;
	w.UseSparkParticles = false;
	w.OmniFire = false;
	w.DistributedWeaponFire = false;
	w.IsRailgun = false;
	w.Lobber = false;
	w.LaserInnerColor = ColorStruct{7, 8, 9};
	w.LaserOuterColor = ColorStruct{10, 11, 12};
	w.LaserOuterSpread = ColorStruct{13, 14, 15};
	w.LaserDuration = 10;
	w.IsBigLaser = false;
	w.Bright = false;
	w.IonSensitive = false;
	w.AreaFire = false;
	w.IsElectricBolt = false;
	w.DrawBoltAsLaser = false;
	w.IsAlternateColor = false;
	w.IsRadBeam = false;
	w.IsRadEruption = false;
	w.RadLevel = 21;
	w.IsMagBeam = false;
	w.AttachedParticleSystem = system;
	w.Warhead = warhead;
	w.Projectile = bullet;
}

struct Key
{
	char const * Name;
	char const * Value;
};

Key const Full[] = {
	{"AmbientDamage", "7"}, {"IsSonic", "yes"}, {"Spawner", "yes"}, {"LimboLaunch", "yes"}, {"DecloakToFire", "no"},
	{"CellRangefinding", "yes"}, {"FireOnce", "yes"}, {"NeverUse", "yes"}, {"RevealOnFire", "no"},
	{"TerrainFire", "yes"}, {"SabotageCursor", "yes"}, {"MigAttackCursor", "yes"}, {"DisguiseFireOnly", "yes"},
	{"InfiniteMindControl", "yes"}, {"FireWhileMoving", "no"}, {"DrainWeapon", "yes"}, {"FireInTransport", "no"},
	{"DisguiseFakeBlinkTime", "12"}, {"Suicide", "yes"}, {"Supress", "yes"}, {"Burst", "2"}, {"Damage", "90"},
	{"Speed", "50"}, {"ROF", "60"}, {"Range", "5.5"}, {"MinimumRange", "1.25"}, {"Report", "Invalid Voc,W23UNOSOUND"},
	{"Anim", "W23UANIM1,none,W23UANIM2"}, {"AssaultAnim", "W23UANIM1"}, {"OccupantAnim", "none"},
	{"OpenToppedAnim", "W23UANIM3"}, {"Camera", "yes"}, {"IsLaser", "yes"}, {"DiskLaser", "yes"}, {"IsLine", "yes"},
	{"IsHouseColor", "yes"}, {"Charges", "yes"}, {"TurboBoost", "yes"}, {"UseFireParticles", "yes"},
	{"UseSparkParticles", "yes"}, {"OmniFire", "yes"}, {"DistributedWeaponFire", "yes"}, {"IsRailgun", "yes"},
	{"Lobber", "yes"}, {"LaserInnerColor", "255,0,10"}, {"LaserOuterColor", "1,2,3"}, {"LaserOuterSpread", "4,5,6"},
	{"LaserDuration", "300"}, {"IsBigLaser", "yes"}, {"Bright", "yes"}, {"IonSensitive", "yes"}, {"AreaFire", "yes"},
	{"IsElectricBolt", "yes"}, {"DrawBoltAsLaser", "yes"}, {"IsAlternateColor", "yes"}, {"IsRadBeam", "yes"},
	{"IsRadEruption", "yes"}, {"RadLevel", "150"}, {"IsMagBeam", "yes"},
	{"AttachedParticleSystem", "W23UPARTICLESYSTEMLONG"}, {"Warhead", "W23UWH"}, {"Projectile", "W23UBULLET"},
	// Not read by this reader (AbstractTypeClass's keys).
	{"Name", "Some Gun"}, {"UIName", "Name:W23U"}};

// VERIFIES 0x772080
void TestLoad()
{
	AnimTypeClass * const kept = new AnimTypeClass("W23UKEPT");
	WarheadTypeClass * const keptHead = new WarheadTypeClass("W23UKEPTWH");
	BulletTypeClass * const keptBullet = new BulletTypeClass("W23UKEPTBULLET");
	ParticleSystemTypeClass * const keptSystem = new ParticleSystemTypeClass("W23UKEPTSYS");
	VocClass * const sound = new VocClass("W23USOUND");
	int const soundIndex = VocClass::FindIndex("Invalid Voc");
	Check("the sound is listed", soundIndex >= 0 && VocClass::Array.Items[soundIndex] == sound);

	WeaponTypeClass & w = *new WeaponTypeClass("W23UGUN");
	Check("the INI constructor's defaults", w.Burst == 1 && w.DecloakToFire && w.RevealOnFire && w.FireWhileMoving
		&& w.FireInTransport && w.LaserDuration == 10);

	// Library Alpha 1 (RockPatch 1.03): UseSpecialColor= read at the end,
	// a later read setting it again; not read without the library.
	{
		CCINIClass ini;
		ini.WriteString("SpecialColors", "3", "1,2,3");
		ini.WriteString("W23UGUN", "UseSpecialColor", "3");
		ColorStruct color{9, 9, 9};
		Check("no library: UseSpecialColor not read", w.LoadFromINI(&ini)
			&& !Library::Alpha1::Special_Color(&w, &color));
		Library::Select(Library::Id::Alpha1);
		Library::Read_General(&ini);
		Check("alpha1: read", w.LoadFromINI(&ini) && Library::Alpha1::Special_Color(&w, &color) && color.R == 1
			&& color.G == 2 && color.B == 3);
		CCINIClass later;
		later.WriteString("W23UGUN", "Damage", "17");
		color = ColorStruct{9, 9, 9};
		Check("alpha1: a later read without the key keeps it", w.LoadFromINI(&later)
			&& Library::Alpha1::Special_Color(&w, &color) && color.R == 1);
		ini.WriteString("W23UGUN", "UseSpecialColor", "0");
		Check("alpha1: 0 again, the executable's", w.LoadFromINI(&ini) && !Library::Alpha1::Special_Color(&w, &color));
		ini.WriteString("W23UGUN", "UseSpecialColor", "3");
		Library::Select(Library::Id::Alpha3);
		Check("alpha3: still read", w.LoadFromINI(&ini) && Library::Alpha1::Special_Color(&w, &color) && color.R == 1);
		Library::Clear();

		// Alpha 4 (1.07) removed [SpecialColors] and UseSpecialColor:
		// neither read, the executable's colour.
		Library::Select(Library::Id::Alpha4);
		Library::Read_General(&ini);
		color = ColorStruct{9, 9, 9};
		Check("alpha4: removed", w.LoadFromINI(&ini) && !Library::Alpha1::Special_Color(&w, &color) && color.R == 9);
		Library::Clear();
	}

	// No section: false, nothing read.
	{
		CCINIClass ini;
		ini.WriteString("W23UOTHER", "Damage", "5");
		Preset(w, kept, keptHead, keptBullet, keptSystem);
		Check("no section: false", !w.LoadFromINI(&ini) && w.Damage == 17 && w.Burst == 3);
	}

	// A section without the keys: true, everything kept (the sound lists
	// and Anim assigned copies of themselves); the empty particle name
	// keeps the system.
	{
		CCINIClass ini;
		ini.WriteString("W23UGUN", "Unrelated", "1");
		Preset(w, kept, keptHead, keptBullet, keptSystem);
		int const anims = AnimTypeClass::Array.Count;
		int const systems = ParticleSystemTypeClass::Array.Count;
		Check("empty: true", w.LoadFromINI(&ini));
		Check("empty: the numbers kept", w.AmbientDamage == 11 && w.DisguiseFakeBlinkTime == 13 && w.Burst == 3
			&& w.Damage == 17 && w.Speed == 40 && w.ROF == 19 && w.Range == 512 && w.MinimumRange == 64
			&& w.RadLevel == 21 && w.LaserDuration == 10);
		Check("empty: the flags kept", !w.IsSonic && w.DecloakToFire && w.RevealOnFire && w.FireWhileMoving
			&& w.FireInTransport && !w.Camera && !w.IsMagBeam && !w.Lobber && !w.Supress);
		Check("empty: the lists kept", w.Report.Count == 1 && w.Report.Items[0] == 77 && w.DownReport.Count == 2
			&& w.DownReport.Items[1] == 79 && w.Anim.Count == 1 && w.Anim.Items[0] == kept);
		Check("empty: the types kept", w.AssaultAnim == kept && w.OccupantAnim == kept && w.OpenToppedAnim == kept
			&& w.AttachedParticleSystem == keptSystem && w.Warhead == keptHead && w.Projectile == keptBullet);
		Check("empty: the colours kept", Same(w.LaserInnerColor, 7, 8, 9) && Same(w.LaserOuterColor, 10, 11, 12)
			&& Same(w.LaserOuterSpread, 13, 14, 15));
		Check("empty: nothing made", AnimTypeClass::Array.Count == anims && ParticleSystemTypeClass::Array.Count == systems);
	}

	// Every key.
	{
		CCINIClass ini;
		for (Key const & key : Full) {
			ini.WriteString("W23UGUN", key.Name, key.Value);
		}
		Preset(w, kept, keptHead, keptBullet, keptSystem);
		Check("full: true", w.LoadFromINI(&ini));
		Check("full: the numbers", w.AmbientDamage == 7 && w.DisguiseFakeBlinkTime == 12 && w.Burst == 2
			&& w.Damage == 90 && w.ROF == 60 && w.RadLevel == 150);
		Check("full: Speed 50% as 128 256ths", w.Speed == 128);
		Check("full: the ranges in leptons", w.Range == 1408 && w.MinimumRange == 320);
		Check("full: the first flags", w.IsSonic && w.Spawner && w.LimboLaunch && !w.DecloakToFire && w.CellRangefinding
			&& w.FireOnce && w.NeverUse && !w.RevealOnFire && w.TerrainFire && w.SabotageCursor && w.MigAttackCursor
			&& w.DisguiseFireOnly && w.InfiniteMindControl && !w.FireWhileMoving && w.DrainWeapon && !w.FireInTransport
			&& w.Suicide && w.Supress);
		Check("full: the later flags", w.Camera && w.IsLaser && w.DiskLaser && w.IsLine && w.IsHouseColor && w.Charges
			&& w.TurboBoost && w.UseFireParticles && w.UseSparkParticles && w.OmniFire && w.DistributedWeaponFire
			&& w.IsRailgun && w.Lobber && w.IsBigLaser && w.Bright && w.IonSensitive && w.AreaFire && w.IsElectricBolt
			&& w.DrawBoltAsLaser && w.IsAlternateColor && w.IsRadBeam && w.IsRadEruption && w.IsMagBeam);
		Check("full: Report (the unknown sound passed over), DownReport kept", w.Report.Count == 1
			&& w.Report.Items[0] == soundIndex && w.DownReport.Count == 2 && w.DownReport.Items[0] == 78);
		AnimTypeClass * const first = AnimTypeClass::FindOrAllocate("W23UANIM1");
		AnimTypeClass * const second = AnimTypeClass::FindOrAllocate("W23UANIM2");
		Check("full: Anim (none passed over)", w.Anim.Count == 2 && w.Anim.Items[0] == first && w.Anim.Items[1] == second
			&& std::strcmp(first->ID, "W23UANIM1") == 0);
		Check("full: the single animations", w.AssaultAnim == first && w.OccupantAnim == nullptr
			&& w.OpenToppedAnim != nullptr && std::strcmp(w.OpenToppedAnim->ID, "W23UANIM3") == 0);
		Check("full: the colours", Same(w.LaserInnerColor, 255, 0, 10) && Same(w.LaserOuterColor, 1, 2, 3)
			&& Same(w.LaserOuterSpread, 4, 5, 6));
		Check("full: LaserDuration 300 kept as a byte (44)", static_cast<unsigned char>(w.LaserDuration) == 44);
		Check("full: the particle system made, its name cut at 19", w.AttachedParticleSystem != nullptr
			&& std::strcmp(w.AttachedParticleSystem->ID, "W23UPARTICLESYSTEML") == 0
			&& ParticleSystemTypeClass::Array.Items[ParticleSystemTypeClass::Array.Count - 1] == w.AttachedParticleSystem);
		Check("full: the warhead and projectile made", w.Warhead != nullptr && std::strcmp(w.Warhead->ID, "W23UWH") == 0
			&& w.Warhead == WarheadTypeClass::FindOrAllocate("W23UWH") && w.Projectile != nullptr
			&& std::strcmp(w.Projectile->ID, "W23UBULLET") == 0);
		Check("full: Name and UIName not read", std::strcmp(w.Name, "W23UGUN") == 0 && w.UINameLabel[0] == '\0');

		// Read again: the types found, not made again (the particle system
		// by its cut name).
		int const anims = AnimTypeClass::Array.Count;
		int const systems = ParticleSystemTypeClass::Array.Count;
		ParticleSystemTypeClass * const system = w.AttachedParticleSystem;
		Check("again: true", w.LoadFromINI(&ini));
		Check("again: found, nothing made", AnimTypeClass::Array.Count == anims
			&& ParticleSystemTypeClass::Array.Count == systems && w.AttachedParticleSystem == system
			&& w.Anim.Count == 2 && w.Anim.Items[0] == first);
	}

	// The edges: Speed above 100% (255), negative (0) and -1 (kept); the
	// ranges -2 (-512) and -1 (kept); a negative duration; "none" emptying
	// Anim and clearing the warhead, "<none>" the projectile; "<none>"
	// and "none" as particle systems ("<none>" keeps the field, "none"
	// is a name like any other).
	{
		CCINIClass ini;
		ini.WriteString("W23UGUN", "Speed", "150");
		ini.WriteString("W23UGUN", "Range", "-2");
		ini.WriteString("W23UGUN", "MinimumRange", "-1");
		ini.WriteString("W23UGUN", "LaserDuration", "-1");
		ini.WriteString("W23UGUN", "Anim", "none");
		ini.WriteString("W23UGUN", "Warhead", "none");
		ini.WriteString("W23UGUN", "Projectile", "<none>");
		ini.WriteString("W23UGUN", "AttachedParticleSystem", "<none>");
		Preset(w, kept, keptHead, keptBullet, keptSystem);
		Check("edges: true", w.LoadFromINI(&ini));
		Check("edges: Speed 150 held to 255", w.Speed == 255);
		Check("edges: Range -2 as -512, MinimumRange -1 kept", w.Range == -512 && w.MinimumRange == 64);
		Check("edges: LaserDuration -1 as a byte", static_cast<unsigned char>(w.LaserDuration) == 0xFF);
		Check("edges: Anim emptied", w.Anim.Count == 0);
		Check("edges: none and <none>", w.Warhead == nullptr && w.Projectile == nullptr && w.AttachedParticleSystem == keptSystem);

		ini.WriteString("W23UGUN", "Speed", "-5");
		ini.WriteString("W23UGUN", "AttachedParticleSystem", "none");
		Preset(w, kept, keptHead, keptBullet, keptSystem);
		int const systems = ParticleSystemTypeClass::Array.Count;
		w.LoadFromINI(&ini);
		Check("edges: Speed -5 as 0", w.Speed == 0);
		Check("edges: a particle system named none made", ParticleSystemTypeClass::Array.Count == systems + 1
			&& w.AttachedParticleSystem != nullptr && std::strcmp(w.AttachedParticleSystem->ID, "none") == 0);

		ini.WriteString("W23UGUN", "Speed", "-1");
		Preset(w, kept, keptHead, keptBullet, keptSystem);
		w.LoadFromINI(&ini);
		Check("edges: Speed -1 kept", w.Speed == 40);
	}

	// Through the vtable (slot 25, as RulesClass::LoadTypesFromINI calls
	// it).
	{
		CCINIClass ini;
		ini.WriteString("W23UGUN", "Damage", "33");
		AbstractTypeClass & type = w;
		Check("slot 25", type.LoadFromINI(&ini) && w.Damage == 33);
	}
}

} // namespace

int main()
{
	// Type destructors announce themselves to the rules.
	static RulesClass rules;
	RulesClass::Instance = &rules;
	TestLoad();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23u_weaponini: all passed\n");
	return 0;
}
