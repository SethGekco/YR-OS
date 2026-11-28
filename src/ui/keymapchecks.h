#pragma once

// (?) The keyboard options dialog's two checks before it binds a key
// (wave 22b, lower range): the dialog's procedure (Options.CPP,
// GameOptionsClass::Keyboard_Dialog_Procedure at 0x5FB320, wave 24d) shows
// "Error:CannotMap" when the first fails and "Error:CannotRemap" when the
// second does. Keys are
// Game::KeyboardProcess's: a virtual key with the modifiers 0x100 (shift),
// 0x200 (control), 0x400 (alt) and 0x1000, and 0x800 for a release. Both
// __fastcall; names by behavior.

class CommandClass;

namespace KeyMapChecks {

// (?) Whether `command` may take `key` (command in ECX, key in EDX): true
// for a key without modifiers; otherwise whether the command does not
// PreventCombinationOverride (slot 5) the key without its release bit.
// The command is not checked for null.
bool Can_Map(CommandClass const * command, unsigned key);

// (?) Whether `key` (in ECX) may be bound with its modifiers: true when no
// command is bound to the key without them (CommandClass::Hotkeys, the
// lookup in line); otherwise whether that command does not
// PreventCombinationOverride the key without its release bit.
bool Can_Remap(unsigned key);

} // namespace KeyMapChecks
