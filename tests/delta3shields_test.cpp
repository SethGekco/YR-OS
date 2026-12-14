// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch c: 0.3's shields
// (src/library/delta2shields.cpp by Delta_Series()) on the wave 10a world:
// InitialStrength=; AbsorbPercent= and PassPercent= (the warhead's own
// first); Shield.Break= before the damage; a berserk warhead passes
// unless ImmuneToBerserk=; a temporal weapon's hold keeps the shield;
// BreakWeapon= going off on the techno (MapClass::DamageArea's blow) on
// the next update; Shield.AttachTypes=, RemoveTypes=, ReplaceOnly=,
// InheritStateOnReplace=, ReplaceNonRespawning= with
// MinimumReplaceDelay=, no effect without positive Verses, through
// Delta 2's Detonated; a timed Shield.Respawn.*; a healing weapon wanting
// a shield not full (not with Shield.Penetrate=); AllowTransfer= across a
// conversion; a sinking techno's shield gone. The drawing (pip frames,
// Pips.Background=), the condition animations, the HitAnim and the reveal
// are checked by the code review.
#include "w10a_world.h"
#include "fakes.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include <cstdio>
#include <memory>

using namespace W10a;

namespace {

// A unit on the ground layer: the shield's update asks for the layer (no
// idle animation under the ground), which a foot answers through its
// locomotor (the executable's COM error without one).
struct Tank : FakeUnit {
	Layer InWhichLayer() const override { return Layer::Ground; }
};

void Place(Tank & unit, UnitTypeClass & type, HouseClass * owner, int x, int y)
{
	unit.Type = &type;
	unit.Owner = owner;
	unit.IsAlive = true;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = 100;
	unit.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

void Test(World & world)
{
	world.Reset();
	Unsorted::CurrentFrame = 1000;
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	UnitTypeClass & tank = *new UnitTypeClass("D3CTANK");   // kept
	UnitTypeClass & bare = *new UnitTypeClass("D3CBARE");   // kept
	UnitTypeClass & sturdy = *new UnitTypeClass("D3CSTURDY"); // kept
	WarheadTypeClass & gun = *new WarheadTypeClass("D3CGUN");         // kept
	WarheadTypeClass & halve = *new WarheadTypeClass("D3CHALVE");     // kept
	WarheadTypeClass & smash = *new WarheadTypeClass("D3CSMASH");     // kept
	WarheadTypeClass & mad = *new WarheadTypeClass("D3CMAD");         // kept
	WarheadTypeClass & pierce = *new WarheadTypeClass("D3CPIERCE");   // kept
	WarheadTypeClass & attach = *new WarheadTypeClass("D3CATTACH");   // kept
	WarheadTypeClass & strip = *new WarheadTypeClass("D3CSTRIP");     // kept
	WarheadTypeClass & swap = *new WarheadTypeClass("D3CSWAP");       // kept
	WarheadTypeClass & mend = *new WarheadTypeClass("D3CMEND");       // kept
	WarheadTypeClass & rush = *new WarheadTypeClass("D3CRUSH");       // kept
	WarheadTypeClass & boom = *new WarheadTypeClass("D3CBOOM");       // kept
	mad.Psychedelic = true;
	CCINIClass ini;
	ini.WriteString("ShieldTypes", "0", "D3CSHIELD");
	ini.WriteString("ShieldTypes", "1", "D3CBUBBLE");
	ini.WriteString("ShieldTypes", "2", "D3CGLASS");
	ini.WriteString("ShieldTypes", "3", "D3CWALL");
	ini.WriteString("D3CSHIELD", "Strength", "100");
	ini.WriteString("D3CSHIELD", "InitialStrength", "40");
	ini.WriteString("D3CSHIELD", "AbsorbPercent", "0.5");
	ini.WriteString("D3CSHIELD", "PassPercent", "0.25");
	ini.WriteString("D3CSHIELD", "BreakWeapon", "D3CBLAST");
	ini.WriteString("D3CSHIELD", "Respawn", "0.5");
	ini.WriteString("D3CSHIELD", "Respawn.Rate", "1.0");
	ini.WriteString("D3CBUBBLE", "Strength", "200");
	ini.WriteString("D3CGLASS", "Strength", "50");
	ini.WriteString("D3CGLASS", "ImmuneToBerserk", "yes");
	ini.WriteString("D3CWALL", "Strength", "80");
	ini.WriteString("D3CWALL", "AllowTransfer", "yes");
	ini.WriteString("D3CTANK", "ShieldType", "D3CSHIELD");
	ini.WriteString("D3CSTURDY", "ShieldType", "D3CWALL");
	ini.WriteString("D3CBLAST", "Damage", "30");
	ini.WriteString("D3CBLAST", "Warhead", "D3CBOOM");
	ini.WriteString("D3CHALVE", "Shield.AbsorbPercent", "1.0");
	ini.WriteString("D3CHALVE", "Shield.PassPercent", "0.0");
	ini.WriteString("D3CSMASH", "Shield.Break", "yes");
	ini.WriteString("D3CPIERCE", "Shield.Penetrate", "yes");
	ini.WriteString("D3CATTACH", "Shield.AttachTypes", "D3CBUBBLE,D3CGLASS");
	ini.WriteString("D3CSTRIP", "Shield.RemoveTypes", "D3CSHIELD");
	ini.WriteString("D3CSWAP", "Shield.RemoveTypes", "D3CBUBBLE,D3CSHIELD");
	ini.WriteString("D3CSWAP", "Shield.AttachTypes", "D3CGLASS,D3CWALL");
	ini.WriteString("D3CSWAP", "Shield.ReplaceOnly", "yes");
	ini.WriteString("D3CSWAP", "Shield.InheritStateOnReplace", "yes");
	ini.WriteString("D3CMEND", "Shield.Respawn.Duration", "100");
	ini.WriteString("D3CMEND", "Shield.Respawn.Rate", "0");
	ini.WriteString("D3CMEND", "Shield.Respawn.Amount", "1.0");
	ini.WriteString("D3CRUSH", "Shield.AttachTypes", "D3CBUBBLE");
	ini.WriteString("D3CRUSH", "Shield.ReplaceNonRespawning", "yes");
	ini.WriteString("D3CRUSH", "Shield.MinimumReplaceDelay", "10");
	WeaponTypeClass * const blast = WeaponTypeClass::FindOrAllocate("D3CBLAST");
	blast->Damage = 30;
	blast->Warhead = &boom;
	auto read = [&]() {
		Library::Delta2::Read_Shield_Types(&ini);
		for (UnitTypeClass * type : {&tank, &bare, &sturdy}) {
			Library::Read_Techno_Type(type, &ini);
		}
		for (WarheadTypeClass * warhead : {&gun, &halve, &smash, &mad, &pierce, &attach, &strip, &swap, &mend, &rush, &boom}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	read();

	// InitialStrength=, then AbsorbPercent= and PassPercent=.
	Tank unit;
	Place(unit, tank, house.get(), 5, 5);
	Library::Delta2::Update_Shield(&unit);
	CheckIs("InitialStrength: 40 of 100", Library::Delta2::Shield_Strength(&unit), 40);
	int const taken = MapClass::GetTotalDamage(40, &gun, 0, 0);
	int damage = 40;
	bool absorbed = Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, false);
	Check("AbsorbPercent 0.5, PassPercent 0.25: a quarter on to the techno", !absorbed && damage == 10
		&& Library::Delta2::Shield_Strength(&unit) == 40 - taken / 2);
	int const before = Library::Delta2::Shield_Strength(&unit);
	damage = 10;
	absorbed = Library::Delta2::Shield_Takes(&unit, &damage, 0, &halve, false);
	Check("the warhead's own percentages first", absorbed && damage == 0
		&& Library::Delta2::Shield_Strength(&unit) == before - MapClass::GetTotalDamage(10, &halve, 0, 0));
	// Berserk, Shield.Penetrate=, a temporal hold.
	damage = 10;
	Check("berserk passes", !Library::Delta2::Shield_Takes(&unit, &damage, 0, &mad, false) && damage == 10);
	damage = 10;
	Check("Shield.Penetrate passes", !Library::Delta2::Shield_Takes(&unit, &damage, 0, &pierce, false) && damage == 10);
	unit.TemporalTargetingMe = reinterpret_cast<TemporalClass *>(&unit);
	damage = 10;
	int const held = Library::Delta2::Shield_Strength(&unit);
	Check("a temporal hold: the shield kept", !Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, false)
		&& damage == 10 && Library::Delta2::Shield_Strength(&unit) == held);
	unit.TemporalTargetingMe = nullptr;
	// Healing targets: a shield not full wants it, not for Shield.Penetrate=.
	Check("a shield not full wants healing", Library::Delta2::Shield_Wants_Heal(&unit, &gun));
	Check("not with Shield.Penetrate", !Library::Delta2::Shield_Wants_Heal(&unit, &pierce));
	// Shield.Break=: before the damage, all of it goes on; BreakWeapon= on
	// the next update, through the blast.
	CellClass & cell = world.At(5, 5);
	Tank near;
	Place(near, bare, house.get(), 5, 5);
	near.NextObject = cell.FirstObject;
	unit.NextObject = &near;
	cell.FirstObject = &unit;
	damage = 25;
	Check("Shield.Break: broken first, the damage on", !Library::Delta2::Shield_Takes(&unit, &damage, 0, &smash, false)
		&& damage == 25 && Library::Delta2::Shield_Strength(&unit) == 0);
	Check("broken: nothing wanted", !Library::Delta2::Shield_Wants_Heal(&unit, &gun));
	int const hits = unit.DamagesReceived;
	int const nearHits = near.DamagesReceived;
	Library::Delta2::Update_Shield(&unit);
	Check("BreakWeapon: the blast at the techno, its firer, on what stands there", near.DamagesReceived == nearHits + 1
		&& near.LastDamageWarhead == &boom && near.LastDamage == 30 && near.LastDamageAttacker == &unit);
	Check("BreakWeapon: the firer spared (no DamageSelf)", unit.DamagesReceived == hits);
	Library::Delta2::Update_Shield(&unit);
	Check("BreakWeapon: once", near.DamagesReceived == nearHits + 1);
	cell.FirstObject = near.NextObject;
	unit.NextObject = nullptr;
	near.NextObject = nullptr;
	// A timed Shield.Respawn.*: rate 0 and 100% while it lasts.
	Library::Delta2::Shield_Warhead_Hit(&mend, &unit);
	Library::Delta2::Update_Shield(&unit);
	CheckIs("the timed respawn: at once, full", Library::Delta2::Shield_Strength(&unit), 100);

	// Shield.RemoveTypes=: none now, even with the type's ShieldType=.
	Library::Delta2::Shield_Warhead_Hit(&strip, &unit);
	Library::Delta2::Update_Shield(&unit);
	CheckIs("removed: none", Library::Delta2::Shield_Strength(&unit), -1);
	// Shield.AttachTypes=: the first one on a techno with none, through
	// Detonated (no CellSpread: the target).
	Tank plain;
	Place(plain, bare, house.get(), 6, 6);
	CoordStruct const at = plain.Location;
	Library::Delta2::Detonated(&attach, at, nullptr, &plain);
	CheckIs("attached through Detonated: the first type", Library::Delta2::Shield_Strength(&plain), 200);
	Library::Delta2::Update_Shield(&plain);
	CheckIs("an attached one stays on a type without", Library::Delta2::Shield_Strength(&plain), 200);
	// ReplaceOnly= with InheritStateOnReplace=: the removed one's place.
	damage = 100;
	Library::Delta2::Shield_Takes(&plain, &damage, 0, &halve, false);
	int const share = Library::Delta2::Shield_Strength(&plain);
	Library::Delta2::Shield_Warhead_Hit(&swap, &plain);
	CheckIs("ReplaceOnly: the first removed gets the first attached, its share kept",
		Library::Delta2::Shield_Strength(&plain), share * 50 / 200);
	// No positive Verses: no effect.
	Tank spared;
	Place(spared, bare, house.get(), 7, 7);
	double const verse = attach.Verses[0];
	attach.Verses[0] = 0.0;
	Library::Delta2::Shield_Warhead_Hit(&attach, &spared);
	CheckIs("Verses 0: none attached", Library::Delta2::Shield_Strength(&spared), -1);
	attach.Verses[0] = verse;
	// ReplaceNonRespawning= with MinimumReplaceDelay=: a broken shield that
	// cannot respawn replaced only after 10 frames.
	Tank glass;
	Place(glass, bare, house.get(), 7, 7);
	Library::Delta2::Shield_Warhead_Hit(&attach, &glass);
	damage = 10;
	Library::Delta2::Shield_Takes(&glass, &damage, 0, &smash, false);
	Unsorted::CurrentFrame += 5;
	Library::Delta2::Shield_Warhead_Hit(&rush, &glass);
	CheckIs("5 frames after the break: not yet", Library::Delta2::Shield_Strength(&glass), 0);
	Unsorted::CurrentFrame += 5;
	Library::Delta2::Shield_Warhead_Hit(&rush, &glass);
	CheckIs("10 frames: replaced", Library::Delta2::Shield_Strength(&glass), 200);
	// ImmuneToBerserk=: the shield turns a berserk warhead.
	Tank calm;
	Place(calm, bare, house.get(), 6, 4);
	Library::Delta2::Shield_Warhead_Hit(&swap, &calm); // ReplaceOnly: nothing removed, none
	CheckIs("ReplaceOnly without a removal: none", Library::Delta2::Shield_Strength(&calm), -1);
	ini.WriteString("D3CATTACH", "Shield.AttachTypes", "D3CGLASS");
	read();
	Library::Delta2::Shield_Warhead_Hit(&attach, &calm);
	damage = 10;
	Check("ImmuneToBerserk: turned", Library::Delta2::Shield_Takes(&calm, &damage, 0, &mad, false) && damage == 0);

	// AllowTransfer=: the shield itself goes along a conversion.
	Tank from;
	Tank to;
	Place(from, sturdy, house.get(), 4, 6);
	Place(to, bare, house.get(), 4, 6);
	Library::Delta2::Update_Shield(&from);
	Library::Delta2::Convert_Shield(&from, &to);
	Library::Delta2::Update_Shield(&to);
	CheckIs("AllowTransfer: carried to a type without", Library::Delta2::Shield_Strength(&to), 80);
	// A sinking techno's shield goes.
	to.IsSinking = true;
	Library::Delta2::Update_Shield(&to);
	CheckIs("sinking: gone", Library::Delta2::Shield_Strength(&to), -1);

	// Delta 2: the old rules (no InitialStrength=, no PassPercent=).
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	read();
	Tank old;
	Place(old, tank, house.get(), 5, 5);
	Library::Delta2::Update_Shield(&old);
	CheckIs("Delta2: full at once", Library::Delta2::Shield_Strength(&old), 100);
	damage = 10;
	Check("Delta2: absorbed whole", Library::Delta2::Shield_Takes(&old, &damage, 0, &gun, false) && damage == 0);
	for (Tank * each : {&unit, &near, &plain, &spared, &glass, &calm, &from, &to, &old}) {
		Library::Delta2::Forget_Shield(each);
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	LightSourceClass::LightingEnabled = false;
	Test(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
