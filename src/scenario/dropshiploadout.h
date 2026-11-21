#pragma once

// (?) The dropship loadout screen (a free function without arguments,
// 10,849 bytes): ScenarioClass::StartScenario calls it when the scenario's
// StartingDropships is above 0. It reads the loadout art, palettes and
// interface itself and runs its own input and drawing loop (the pseudocode
// lost most call arguments there; the disassembly is 2,963 instructions).
// Not converted (wave 20a: beyond the slice); a pending seam. Named by
// behavior.
void Dropship_Loadout();
