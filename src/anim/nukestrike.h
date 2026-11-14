#pragma once

#include "runtime/structures.h"

// (?) A nuke goes off over `cell` without its animation: the rules'
// AtomDamage with their NukeWarhead hits the area around the cell's centre
// (MapClass::DamageArea, no source, no house), then, in a campaign
// (SessionClass GameMode 0), the screen fades to the TEMPERAT palette over
// 30 ticks with Game::CallBack between steps. A __fastcall whose first
// argument (ECX, a house index the caller passes) is not read. Named by
// behavior; BulletClass::Detonate calls it when its NukeWarhead explosion
// cannot be allocated.
void NukeStrikeAt(int house, CellStruct const & cell);
