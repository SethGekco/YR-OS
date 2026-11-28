#pragma once

// The World Domination Tour's screens (wave 24w): WOL::Main's game kind 3
// runs WDT_Screen, which asks the tour's state of the ladder server
// (Request_WDT_Cycle), has the player choose a faction and a territory and
// then plays the quick match.

namespace WOL {

// (?) The faction the player chose for the tour (0xB77F94: 2 the Allies,
// 3 the Soviets; the faction dialog's answer). Named by behavior.
extern int TourFaction; // 0xB77F94

// (?) The theater the player chose (0xB77F98; Theater_Choice's answer,
// the entry the tour's screens take). Named by behavior.
extern int TourTheater; // 0xB77F98

// (?) The tour's current state asked of the ladder server (0x797800).
// The events reset; the net-util object asked for the WDT state of type 3
// of WDTHost and WDTPort (both logged, then "Requesting current WDT
// cycle"); a refused request: TXT_WDT_NET_ERR in NetShare's box, false.
// TXT_FETCHING_WDT shown in the waiting dialog (bit 0x10). Then the
// events waited for (100 ms at a time, the pump between, 30 seconds in
// all from each answer): the time up or an answer of 18 TXT_WDT_NET_ERR
// and false; EventAbort false; EventError TXT_WDT_NET_ERR and false;
// event 11 (the state came) the previous cycle asked (type 5, "Requesting
// Previous Cycle"): refused, false; else waited for without a time limit
// (EventAbort false, EventError TXT_WDT_NET_ERR and false, event 11
// true). Every way out after the wait message closes the waiting dialog
// (AwaitedAnswers 0) and focuses the top dialog's field 0x540. Other
// answers are waited past. Named after the executable's log text.
bool Request_WDT_Cycle();

// (?) The theater menu of `faction` (0x7AFAD0, a __fastcall: `faction` in
// ECX): the graphic menu of section "TheaterChoice<code>Menu" (the
// faction's WDT_Side_Code) of WDTChoiceMD.ini run (GraphicMenu::Load and
// Run, then deleted): its answer when 1, 2 or 3, else 0; 0 when the menu
// cannot be loaded. Named by behavior.
int Theater_Choice(int faction);

// (?) The tour's screens (0x7AFB90, a __fastcall: `resumed` in CL, true
// when WOL::Main comes back from a tour game): true when a match game
// starts. A display wider than 640: WOL:WDTResolutionQuery asked (NetShare's
// box, kind 4, the online pump as its service); anything but yes, or a
// 640 x 480 mode the player does not keep (Game::Test_Display_Mode),
// false; else the options' screen size 640 x 480 and the settings saved.
// WDT.MIX, WDTVOX.MIX and Local.MIX opened when they exist (each a
// MixFileClass with the game's key); without WDT.MIX or Local.MIX the
// others are deleted and false. Then steps from 4 (resumed) or 1:
// 1 the faction dialog (0x125, Faction_Select_Proc) over the dialog
// frame; its faction kept in TourFaction; none: the end, else step 4.
// 2 (not reached) the theater movie (the file "WDTTheaterVQA": the
// format "WDTTheater%02.VQA" has no conversion the C runtime takes)
// played when it exists, then step 3. 3 (not reached) the theater menu
// (Theater_Choice of TourFaction) into TourTheater: none step 1, else 4.
// 4 the tour's state (Request_WDT_Cycle): not had, the end; then the
// current campaign: none, false at once (the archives are left open);
// the player's faction set on it; when it is out of date and the
// previous campaign is not, the previous one's history reviewed
// (Selection::Review of TourTheater); the session's idxSide 1 for the
// Soviets, else 0; a territory chosen (Selection::Choose of TourTheater):
// GameMaxPlayers 0, the ladder rules applied to the random map
// (MapSeedClass::Apply_Ladder_Rules) and step 5, else step 1. 5 the
// quick match screen: 1 the end with true (step 6), else step 4. At the
// end the archives are deleted (WDT.MIX, Local.MIX, then WDTVOX.MIX when
// open). Named by behavior.
bool WDT_Screen(bool resumed);

} // namespace WOL
