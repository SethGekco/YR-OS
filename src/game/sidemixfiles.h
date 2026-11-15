#pragma once

// The archives of the player's side (wave 17b, middle range). A __fastcall
// free function (`side` in ECX), named after its log line "Preparing
// Mixfiles for Side %02d"; Game::Load_All (0x67E730) calls it with the
// loaded scenario's PlayerSideIndex and fails the load on false.

namespace Game {

// (?) The speech side becomes `side` (VoxClass::SetEVAIndex), then side 2
// counts as 1; side -1 asks the disc in the drive in use (GetCDNumber with
// a timeout of 0x3C) and takes its number when it is 0 or 1 (false
// otherwise). The four side archives are closed (MixFileClass::SideUnused,
// SideC, SideCMD, SideNC, each deleted and nulled), then opened again for
// the side when the file exists (CCFileClass::Exists), with the public
// key: SIDEC%02dMD.MIX, SIDEC%02d.MIX and SIDENC%02d.MIX (the side plus
// one). Without SIDEC%02d.MIX (or when its allocation fails) the answer is
// false and SIDENC%02d.MIX is not opened. Then the owner-drawn side art is
// loaded again and its colour set for the side (Seam::OwnerDraw_Load_Side_Art,
// Seam::OwnerDraw_Set_Side_Color), UIMD.INI read into CCINIClass::INI_UIMD
// (no digest, no comments; false when that fails), the command bar read
// from it (Seam::RulesClass_Read_AdvancedCommandBar, the multiplayer
// section in any game but a campaign or skirmish, GameMode 0 or 5) and its
// art loaded (Seam::TabClass_Load_Command_Bar). True.
bool Prepare_Side_Mixfiles(int side);

} // namespace Game
