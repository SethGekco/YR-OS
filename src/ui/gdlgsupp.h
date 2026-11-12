#pragma once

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

} // namespace GDlgSupp
