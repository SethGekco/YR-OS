#pragma once

// The crate powerups' tables (YRpp Powerups.h): one entry per powerup in
// YRpp's Powerup order (Money 0 ... Pod 18). The rules' [Powerups] fill
// them (RulesClass::Read_Powerups); the initial values are the
// executable's.
namespace Powerups {

int const Count = 19;

// The names the [Powerups] keys are read by: "Money", "Unit", "HealBase",
// "Cloak", "Explosion", "Napalm", "Squad", "Darkness", "Reveal", "Armor",
// "Speed", "Firepower", "ICBM", "Invulnerability", "Veteran", "IonStorm",
// "Gas", "Tiberium", "Pod".
extern char const * const Effects[Count]; // 0x7E523C

// How often each comes out of a crate (initially 50, 20, 1, 3, 5, 5, 20,
// 1, 1, 10, 10, 10, 1, 3, 1, 1, 1, 1, 1).
extern int Weights[Count]; // 0x81DA8C

// The animation shown when it is picked up (an AnimTypeClass index; -1,
// none, initially).
extern int Anims[Count]; // 0x81DAD8

// Whether it may come out of a crate on water.
extern bool Naval[Count]; // 0x89ECC0

// Its argument (an amount, a factor).
extern double Arguments[Count]; // 0x89EC28

// (?) The powerup whose name (Effects) is `name`, compared without case;
// 0 (Money) for a null name or one no powerup has. A __fastcall (the name
// in ECX). Named by behavior.
int FindIndex(char const * name);

} // namespace Powerups
