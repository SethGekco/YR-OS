#pragma once

#include "core/basicstructures.h"  // WideChar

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

} // namespace GDlgSupp
