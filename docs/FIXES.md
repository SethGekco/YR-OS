# Fixes that differ from gamemd

OpenYR is a carbon copy of `gamemd-spawn.exe`: the default build does what
the executable does, quirks included, so mods of every generation behave as
they do in the game. A fix that makes the game do something else is kept
behind `Fixes::Enabled` (`src/runtime/fixes.h`, configured with
`-DOPENYR_FIXES=ON`), off by default, so each project can pick the ones it
wants.

Each entry: the function (address and name), the file, what the executable
does, and what the fix does instead.

Not listed here: modelling that no mod can see (structured exception
handling, the platform shims, which file class writes a file). Those are
commented at the function as "Modelling:".

| Address | Function | File | The executable | The fix |
|---|---|---|---|---|
| 0x7B05C0 | Write_PCX_File (PcxNullLine) | src/graphics/readpcx.cpp | reads an 8-bit line it could not lock (null) unchecked: a fault | skips the line (still unlocked) |
| 0x7B05C0 | Write_PCX_File (PcxNullPalette) | src/graphics/readpcx.cpp | copies the 768 colours of a null palette for an 8-bit surface: a fault | writes no colours |
| 0x4A3270 | D3DTextureClass::D3DTextureClass (D3DTextureKindBound) | src/drawing/direct3d.cpp | reads the texture caps of the kind given with no bound on the table | refuses a kind past the table |
| 0x4C16A0 | Direct3D::Create_Device (D3DNoCompositeSurface) | src/drawing/direct3d.cpp | reads the composite surface's DirectDraw surface with no null check | fails the device creation when there is no composite surface |
| 0x4B6AB0 | DropshipStruct::Remove_Type (DropshipRemoveBound) | src/house/dropshipstruct.cpp | indexes past the fifth slot with no bound | answers false past the fifth slot |
| 0x75F650 | WaveClass::Load (WaveLoadCellBound) | src/wave/waveclass.cpp | swizzles as many cell slots as the saved count says, past the cells added | bounds the loop to the cells actually added |
| 0x6907E0, 0x690850, 0x690910 | ScoreFontClass glyph measure (score-font-no-shape) | src/score/scorefontclass.cpp | reads the frame through a null Shape of a default-constructed font: a fault | answers a frame of no size for a null shape |
| 0x68F060 | LegacyScoreClass::Draw_Bar_Graph (score-sound-no-name) | src/score/legacyscore.cpp | compares "BarGraph" with the name of a sound made without a device (null): a fault | skips a sound with no name |
| 0x6CF350 | SwizzleManagerClass::ResolvePointers (SwizzleUnannounced) | src/swizzle/swizzlemanagerclass.cpp | for a requested id no object announced, divides 1 by zero (an integer divide fault), reading past the announced list unbounded | leaves that pointer null (as Swizzle cleared it) and goes on, bounded by the announced count |
| 0x7775C0 | MainWindow::Main_Window_Procedure, WM_IME_CHAR (IMEResultBound) | src/shell/mainwindow.cpp | appends to IMEResultString (0xB730EC, 0x116 units) with no bound, running on into IMECompositionString (0xB73318) | drops a character that would not fit with its terminator |
| 0x4C3E30 | Show_Who_Was_Responsible (CreditsLineBound) | src/ego/credits.cpp | writes a phrase of any length into the line buffer at 0x8A0F5C, running past it into EgoClass::Array | cuts the line at the buffer's end |
| - | (no ledger marker) (lan-host-null-game) | src/lobby/lobbymain.cpp | the executable narrows a null entry's name and _stricmp reads address 0 (a fault) | this passes the entry over. |
| - | (no ledger marker) (lan-host-row0-null) | src/lobby/lobbymain.cpp | the executable writes through row 0's node when there is none (a fault) | this leaves the row alone. |
| - | (no ledger marker) (lan-start-null-mode) | src/lobby/lobbymain.cpp | the executable calls slot 26 through a null mode (a fault; the checks before it already did) | this skips the call. |
| - | (no ledger marker) (lan-go-answers) | src/lobby/lobbymain.cpp | the executable keeps the answer of a node past the eight in the stack words after its eight (over other locals) and reads them back when it sends the scenario | this leaves such a node unmarked. |
| 0x5DF410 | NetShare::Send_Join_Request (lan-join-past-last) | src/lobby/lobbymain.cpp | the executable lets `game` equal to the count through and reads the word past the last entry as a game (a stale pointer or garbage) | this refuses it too. |
| 0x5DF410 | NetShare::Send_Join_Request (lan-join-null-placeholder) | src/lobby/lobbymain.cpp | the executable narrows a name not looked up yet (null) and strcmp reads address 0 (a fault) | this passes it over. |
| 0x5DC350 | NetShare::LAN_Lobby (lan-handle-bound) | src/lobby/lobbymain.cpp | the executable copies the narrowed name into the Handle unbounded (strcpy in line) | this copies at most 19 bytes and the terminator. |
| 0x5DC350 | NetShare::LAN_Lobby (lan-game-index) | src/lobby/lobbymain.cpp | the executable reads the list at the selected index unchecked | this copies only for an index the list has. |
| 0x626DA0 | ColorScheme::CountPaletteSchemes (scheme-entry-compare) | src/convert/schemetable.cpp | the executable's entry comparison (0x4F4D80) is `jmp $` and hangs the game | this compares the keys (HashObject's ==, what the comparisons stand for). |
| - | (no ledger marker) (phone-name-bound) | src/session/phonebookdialog.cpp | the executable's wcscmp reads two names that agree for all their 21 units on past them (into the numbers and beyond the entries) | this stops there, the names the same. |
| 0x630EA0 | PhoneBookDialogClass::Choose_Number (phone-book-noname-bound) | src/session/phonebookdialog.cpp | the executable copies the text unbounded (wcscpy 0x7CA489) into the 21 units of the name | this copies at most 20 and the terminator. |
| 0x5FB2E0 | GameOptionsClass::GetAnimSpeed (anim-speed-index) | src/game/gameoptionsclass.cpp | the executable reads the word at 0x832CEC + (rate * 8 + GameSpeed) * 4 unchecked, so a negative rate or a game speed outside 0 to 7 takes the data around the table (pointers, text) as the speed | this answers 0 for them. |
| 0x623730 | OwnerDrawDialogElement::Assign_Unchecked (self-assign-unchecked) | src/ui/ownerdrawhelpers.cpp | the executable copies an element given itself, freeing its text before copying from it | this does nothing for it, as operator= (0x623610) does. |
| 0x6319C0 | PhoneEntryDialog::Read_Controls (phone-entry-noname-bound) | src/ui/phoneentrydialog.cpp | the executable copies the text unbounded (wcscpy 0x7CA489) into the 21 units of the name | this copies at most 20 and the terminator. |
| - | (no ledger marker) (serial-text-bound) | src/ui/serialsettingsdialog.cpp | the executable's wcscpy (0x7CA489) and swprintf (0x7CA564) into the port combo's two 0x80-unit buffers are unbounded (a long TXT_CUSTOM or modem name runs past them on the stack) | this cuts the text at the buffer's end. |
| 0x695BC0 | SerialSettingsDialog::Read_Controls (serial-baud-index) | src/ui/serialsettingsdialog.cpp | the executable reads its pointer past the six texts for any other data outside 0 to 5 (a fault) | this leaves the rate as it is. |
| 0x7864C0 | WOL::Connect_Server (ConnectNullProfile) | src/wol/login.cpp | with bit 1 of the online options set and no profile held the executable reads and writes the profile through null (a fault) | this takes an empty profile instead. |
| 0x7864C0 | WOL::Connect_Server (LoginFieldsNullProfile) | src/wol/login.cpp | with no profile held the executable reads its country and colour through null (a fault) once the combo boxes have rows | this matches an empty profile's instead. |
| 0x7864C0 | WOL::Connect_Server (LoginNickUnchecked) | src/wol/login.cpp | a failed GetNick leaves the password empty here instead of reading the combo box's handle as text. | (see the comment at the function) |
| 0x787010 | WOL::Log_In (LoginNullProfile) | src/wol/login.cpp | with bit 1 of the online options set and no profile held the executable reads the profile's server and locale through null (a fault) | this takes an empty profile instead. |
| - | (no ledger marker) (NewNickFieldOverrun) | src/wol/newnick.cpp | the executable copies the field's text without a bound, and the e-mail fields have no length limit (a longer text overruns the 128-byte stack buffer) | this cuts it to the buffer. |
| 0x7A3D90 | CNetUtilEventSink::OnNewNick (NewNickMessageBound) | src/wol/sinknetutil.cpp | the server's message is widened without a limit there (0x735060 with -1); a longer one ran past the 5,120 characters of the buffer. | (see the comment at the function) |
| 0x7A41C0 | CChatEventSink::OnServerList (ManglerListBound) | src/wol/sinkservers.cpp | the executable writes a 65th and later mangler past ManglerHosts and ManglerPorts (into the globals behind them) | this drops them. |
| 0x795650 | WOL::Find_Local_Address (ConnTableRowBound) | src/wol/sinkservers.cpp | the executable writes the row's connection without a look at the count, past the vector's end when a later column lists more rows than the first | this drops the value. |
| 0x7AB8E0 | CChatEventSink::OnUserLocale (UserLocaleNullProfile) | src/wol/sinkusers.cpp | with bit 1 of the online options set and no profile held the executable writes the locale through null (a fault) | this takes an empty profile instead. |
| - | (no ledger marker) (UserSortKeyBound) | src/wol/usersort.cpp | the executable strcpy's the name or clan (TUser's 10-byte fields, from the server) into the 10 bytes unbounded; an unterminated field runs on into the next fields and past the copy. This copies at most 9 characters and ends the copy. | (see the comment at the function) |
| 0x76FF40 | WorldDominationTour::Territory::Find (WDTFindEmptyTerritory) | src/wol/wdtmap.cpp | the executable reads an empty item's Index through null | this skips the item. |
| 0x7665D0 | WorldDominationTour::Conflict::Options_Text const (WDTEmptyOption) | src/wol/wdtoptions.cpp | the executable reads an empty option's Mask through null | this skips the option. |
| 0x76DAD0 | WorldDominationTour::Selection::Show_Territory (WDTSelectEmptyConflict) | src/wol/wdtselection.cpp | the executable reads an empty conflict's key through null | this skips the conflict. |
| - | (no ledger marker) (WDTShortTerritoryRecord) | src/wol/wdtstate.cpp | the executable reads a short last record's bytes past the MPVC block | this reads them as 0. |
| 0x7714B0 | WorldDominationTour::Voices::Say (WDTVoicesList) | src/wol/wdtvoices.cpp | the executable reads a `list` other than 0 and 1 past the two lists | this takes TerritorySelect. |
