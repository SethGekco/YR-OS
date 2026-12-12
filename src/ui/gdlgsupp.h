#pragma once

#include "core/basicstructures.h"  // WideChar

class BSurface;

// The lookups of GDlgSupp.cpp (the executable's name for its dialog support
// code, read from the file name its asserts give): the dialog control ids
// of the eight player rows of the multiplayer setup dialogs, five columns
// (A to E; which control each column is is not known, so the names say
// only that), and back from an id to its row. Each is a __fastcall with
// the argument in ECX, an if-chain in the executable; -1 for anything
// else. Named by behavior. (Column C skips 0x6A9: row 6 is 0x6AA.)
namespace GDlgSupp {

// (?) The control id of column E in player row `row` (0..7), -1 otherwise.
int ControlEId(int row);
// (?) The player row whose column E control has `id`, -1 for none.
int RowOfControlE(int id);

// (?) The ping picture control of player row `row`: 0x754 + row for
// 0..7, -1 otherwise (in line in ShowPing).
int PingId(int row);

// (?) The control id of column A in player row `row` (0..7), -1 otherwise.
int ControlAId(int row);
// (?) The player row whose column A control has `id`, -1 for none.
int RowOfControlA(int id);

// (?) The control id of column B in player row `row` (0..7), -1 otherwise.
int ControlBId(int row);
// (?) The player row whose column B control has `id`, -1 for none.
int RowOfControlB(int id);

// (?) The control id of column C in player row `row` (0..7), -1 otherwise.
int ControlCId(int row);
// (?) The player row whose column C control has `id`, -1 for none.
int RowOfControlC(int id);

// (?) The control id of column D in player row `row` (0..7), -1 otherwise.
int ControlDId(int row);
// (?) The player row whose column D control has `id`, -1 for none.
int RowOfControlD(int id);

// The choice lists the combo boxes of columns B, C and D are filled from
// (0xC bytes each in the executable): the text shown, a value (a colour's
// COLORREF; unused for start positions and teams) and which player row
// holds the choice (-1 free, -2 closed: a start position beyond the
// map's count).
struct Choice
{
	WideChar const * Name = nullptr; // +0x0
	int Value = 0;                   // +0x4
	int Owner = 0;                   // +0x8
};
// (?) The start positions "1" to "8" and a ninth "0" (0x8B3F30).
extern Choice StartChoices[9];
// (?) The teams A to D and a fifth "0" (0x8B3FC0).
extern Choice TeamChoices[5];
// (?) The nine colours, gold to gray (0x8B4038).
extern Choice ColorChoices[9];

// The colours' COLORREFs (0x8316A8): gold, red, blue, green, orange, sky
// blue, purple, pink, gray. Data the executable can write (the section of
// its string constants), read by every player list and colour box;
// library Alpha 1's [MenuColors] rewrites the first eight.
extern int ColorValues[9];

// The dialog functions take the dialog window (ECX) and a control id
// (EDX); the combo fillers empty the control first (CB_RESETCONTENT),
// hide it meanwhile and show it again when it was visible. The
// messages 0x4DD, 0x4DE, 0x498, 0x4C2 and 0x4F1 are the game's own
// combo box's (0x4C2 adds a wide string and answers its item index;
// 0x498 sets an item's colour).

// (?) The STT:PlayerSide text of side `side` (-2 random, -3 observer, 0
// to 9 the countries America .. YuriCountry), null for anything else.
WideChar const * SideName(int side);

// (?) Fills the side combo: GUI:RandomEx (data -2), then the UIName of
// every Multiplay country whose ArrayIndex lies in -2..9 and whose UIName
// is not empty (data: that index); the first item is selected.
void FillSideCombo(void * dialog, int id);

// (?) Fills a side combo with GUI:Observer alone (data -3), selected.
void FillObserverCombo(void * dialog, int id);

// (?) The side chosen in the combo: the data of item `index` (the
// selection when -1); outside -3..9 the game mode's slot 10 answer, -2
// without a mode.
int SelectedSide(void * dialog, int id, int index);

// (?) The STT:PlayerColor text of colour `color` (-2 random, 0 to 7 gold
// .. pink, 8 observer), null for anything else.
WideChar const * ColorName(int color);

// (?) Fills ColorChoices: the GUI:...Abbrev texts, the COLORREFs of the
// table at 0x8316A8, every colour free.
void InitColorChoices();

// (?) Whether colour choice `index` is held by a player row.
bool ColorTaken(int index);

// (?) The colour choice held by the row the column B control `id`
// belongs to (RowOfControlB in line): the first whose Owner is that row,
// -1 for none. Quirk kept: a control of no row (-1) finds the first free
// colour (a free choice's Owner is -1).
int RowColorChoice(int id);

// (?) The STT: tooltip text of colour `color`: -2 STT:PlayerColorRandom,
// 0 Gold, 1 Red, 2 Blue, 3 Green, 4 STT:PlayerColorObserver; null for any
// other.
WideChar const * ColorTip(int color);

// (?) Fills the colour combo of the row the control belongs to (column
// B): GUI:RandomAsSymbols (data -2, colour -1), then each of the first
// eight colours that is free or the row's own, as the text "ab" (0x822B78,
// a swatch) in its colour (data: the choice's index); the row's own
// colour is selected (else the first item).
void FillColorCombo(void * dialog, int id);

// (?) Fills a colour combo with GUI:RandomAsSymbols alone (data -2,
// colour -1), selected.
void FillRandomColorCombo(void * dialog, int id);

// (?) The colour chosen: the data of item `index` (the selection when
// -1), unchecked.
int SelectedColor(void * dialog, int id, int index);

// (?) The STT:HostComboStart text.
WideChar const * HostStartText();

// (?) Fills StartChoices: the texts "1" to "8" and "0", every position
// free.
void InitStartChoices();

// (?) The first `open` start positions free, the rest (up to the ninth)
// closed.
void ResetStartChoices(int open);

// (?) Whether start position choice `index` is held by a player row.
bool StartTaken(int index);

// (?) The start position choice held by the row the column C control
// `id` belongs to (RowOfControlC in line), as RowColorChoice.
int RowStartChoice(int id);

// (?) Whether team choice `index` is held by a player row (unchecked
// index).
bool TeamTaken(int index);

// (?) Fills the start position combo of the row the control belongs to
// (column C): GUI:RandomAsSymbols (data -2), then each of the first eight
// positions that is free or the row's own (data: the choice's index); the
// row's own is selected (else the first item).
void FillStartCombo(void * dialog, int id);

// (?) Fills a start position combo with GUI:RandomAsSymbols alone (data
// -2, colour -1), selected.
void FillRandomStartCombo(void * dialog, int id);

// (?) The start position chosen: the data of item `index` (the selection
// when -1), unchecked.
int SelectedStart(void * dialog, int id, int index);

// (?) Fills TeamChoices' texts: LETTER_A to LETTER_D and "0".
void InitTeamChoices();

// (?) Fills a team combo with GUI:NoneAsSymbols alone (data -2, colour
// -1), selected.
void FillNoTeamCombo(void * dialog, int id);

// (?) The team chosen: the data of item `index` (the selection when -1),
// unchecked.
int SelectedTeam(void * dialog, int id, int index);

// ---- Wave 14a (dialog pass): the per-row functions. A row is an observer's
// in a LAN or internet game (SessionClass GameMode 3 or 4) when its node
// (SessionClass::PlayerRowNodes[row], read unchecked) is the open
// observer placeholder (NodeNameType::OpenObserverSlot) or an observer
// (SpectatorFlag 0xFFFFFFFF); the "select the player's" functions ask for
// both at once instead (quirk kept: `&&` there, `||` in the fillers).

// (?) The ping picture of player row `row` (the static control 0x754 +
// row; -1 for a row outside 0..7): pingg.pcx for `ping` 0, pingy.pcx for
// 1, pingr.pcx for 2 (PCX::GetSurface), none otherwise; shown through
// OwnerDraw::SetStaticPCX unless GetDlgItem answered -1 (a null window is
// passed on). A __fastcall with `ping` on the stack.
void ShowPing(void * dialog, int row, int ping);

// (?) The ping picture for `ping` (in line in ShowPing): pingg.pcx for 0,
// pingy.pcx for 1, pingr.pcx for 2 (the names through the pointers at
// 0x844B18, PCX::GetSurface), null otherwise.
BSurface * PingPicture(int ping);

// (?) The flag picture of side `side` (PCX::GetSurface): rani.pcx for -2
// (random), obsi.pcx for -3 (observer), usai, japi, frai, geri, gbri,
// djbi, arbi, lati, rusi and yrii.pcx for 0 to 9; null otherwise (a
// __fastcall, `side` in ECX).
BSurface * SideIcon(int side);

// (?) Shows the flag of the side chosen in row `row`'s side combo (column
// A; through SelectedSide's rule, inline) on the row's column E control.
void UpdateSideIcon(void * dialog, int row);

// (?) Fills the eight side combos: a row whose name combo's item data (it
// asks control id `row`, 0 to 7, not the row's name control: quirk kept)
// is the open observer placeholder gets the observer combo (inline
// FillObserverCombo), the others FillSideCombo.
void FillSideCombos(void * dialog);

// (?) Selects in row `row`'s side combo the side the session chose
// (SessionClass Side, or Side2 when that is -2 random or -3 observer),
// then UpdateSideIcon for the row of that combo (inline).
void SelectPlayerSide(void * dialog, int row);

// (?) Selects the item whose data is `side` in combo `id` (a column A
// combo), then UpdateSideIcon for its row (inline; RowOfControlA, -1 for
// another id). A __fastcall with `side` on the stack.
void SelectSide(void * dialog, int id, int side);

// (?) Fills the eight colour combos (column B): FillRandomColorCombo for
// an observer's row, FillColorCombo for the others.
void FillColorCombos(void * dialog);

// (?) Selects in row `row`'s colour combo the session's colour
// (SessionClass Color, -2 when Color2 is -2), or 8 when the row is an
// observer's (both tests, see above): SelectColor.
void SelectPlayerColor(void * dialog, int row);

// (?) Selects the item whose data is `color` in colour combo `id`: the
// row's old colour choice is freed first, the new one is held by the row
// (unless it is -2, random); then FillColorCombos. The combo is hidden
// meanwhile. A __fastcall with `color` on the stack.
void SelectColor(void * dialog, int id, int color);

// (?) The row of colour combo `id` takes the colour now selected in it
// (unless -2): its old choice freed first; then FillColorCombos.
void TakeSelectedColor(void * dialog, int id);

// (?) Fills the eight start position combos (column C):
// FillRandomStartCombo for an observer's row, FillStartCombo otherwise.
void FillStartCombos(void * dialog);

// (?) Selects -2 (random) in row `row`'s start combo, or 8 when the row
// is an observer's (both tests): SelectStart.
void SelectPlayerStart(void * dialog, int row);

// (?) SelectColor's twin for start positions (StartChoices, column C),
// then FillStartCombos.
void SelectStart(void * dialog, int id, int start);

// (?) TakeSelectedColor's twin for start positions.
void TakeSelectedStart(void * dialog, int id);

// (?) Fills team combo `id`: GUI:NoneAsSymbols (data -2) first when the
// mode lets players stay without a team (the session's mode in a LAN or
// internet game, else NetShare::ChosenMode; its slot 11 below 0), then
// the first four TeamChoices (A to D; data 0 to 3), the first selected.
// In a team-locked internet game (WOL::IsTeamLockedGame) the combo and
// control 0x794 end up hidden; otherwise the combo is shown again if it
// was visible.
void FillTeamCombo(void * dialog, int id);

// (?) Fills the eight team combos (column D): FillNoTeamCombo for an
// observer's row, FillTeamCombo otherwise.
void FillTeamCombos(void * dialog);

// (?) Selects -1 in row `row`'s team combo, or 4 when the row is an
// observer's (both tests): SelectTeam.
void SelectPlayerTeam(void * dialog, int row);

// (?) Selects the item whose data is `team` in team combo `id`; unless it
// is -2 the team choice is marked as the row's (the old one is not
// freed). Hidden meanwhile; in a team-locked internet game the combo and
// control 0x794 stay hidden.
void SelectTeam(void * dialog, int id, int team);

} // namespace GDlgSupp
