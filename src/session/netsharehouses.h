#pragma once

class HouseClass;

// The house counts the network event code asks (wave 19a, network pass);
// the executable keeps them with the netshare.cpp code. Named by behavior.
namespace NetShare {

// (?) The human houses (IsHumanPlayer) still in the game (not Defeated),
// `except` not counted (a __fastcall, `except` in ECX). Named by behavior.
int Count_Human_Players(HouseClass const * except);

// (?) The sides still fighting: the houses that are not Defeated, whose
// country is not MultiplayPassive and that are not `except` (a __fastcall,
// `except` in ECX), counted once per group of allies. A house counts when
// none of the other such houses is allied with it both ways
// (HouseClass::IsAlliedWith asked of both); a house with such an ally
// counts only when its first ally comes after it (in HouseClass::Array's
// order), so a group of allies counts once. Named by behavior.
int Count_Sides(HouseClass const * except);

} // namespace NetShare
