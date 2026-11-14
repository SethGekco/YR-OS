#pragma once

class BSurface;

// The bars of the multiplayer loading screen (its dialog code around
// 0x5C9D40 draws them, not converted). Named by behavior.
namespace LoadScreen {

// (?) The loaded picture of bar `bar` (0 .. 9) for the player's side
// (ScenarioClass::Instance's PlayerSideIndex: 0 "mpascrnlbarNN.pcx", 1
// "mpsscrnlbarNN.pcx", 2 "mpyscrnlbarNN.pcx", NN being bar + 1 in two
// digits), looked up in PCX::Instance without its palette; null for
// another side or bar, or a picture not loaded. A __fastcall (`bar` in
// ECX). The loading screen asks for bars 0 and 1, then 2 on for each
// player.
BSurface * Bar_Picture(int bar);

} // namespace LoadScreen
