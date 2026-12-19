YR OS
=====

YR OS is an attempt at a carbon copy of the program of Command & Conquer:
Red Alert 2 - Yuri's Revenge (gamemd.exe, version 1.001), rebuilt as
open source C++. It has no fixes and no optimizations: it is meant to play
exactly like the original, its bugs included. It plays, but not every part
has been checked against the original yet. If something plays differently
from the original, that is a bug in YR OS: please report it.

Source code, plugin guide and bug reports:
https://github.com/SethGekco/YR-OS

You need your own copy of Yuri's Revenge. None of the game's files are in
this download. YR OS uses your copy's archives, maps, sounds and art, and
copies the original program's dialogs, icons and text from your gamemd.exe
when you set it up.


Windows
-------

This build has not been tried on Windows itself yet, only under Wine on
Linux. Reports from Windows are very welcome.

1. Copy openyr.exe and yros-setup.exe into your Yuri's Revenge folder,
   the one with gamemd.exe and ra2md.mix in it. YR1-stand-in-disc.iso
   can stay anywhere.
2. Run yros-setup.exe once. It copies the dialogs, icons and text from
   your gamemd.exe into openyr.exe.
3. The game asks for its disc, as the original does. Put the Yuri's
   Revenge disc in, or mount a disc image: right-click the image, then
   Mount. If you have no disc (EA's digital releases come without one),
   mount YR1-stand-in-disc.iso from this download. It is only a stand-in:
   an empty disc labelled YR1, holding none of the disc's contents.
   Windows forgets a mounted image when it restarts: mount it again then.
4. Start openyr.exe.

If the picture is wrong or slow, the same DirectDraw fixes people use for
the original game apply to YR OS too.


Linux
-----

You need Wine (version 9 or newer).

1. Unpack this folder anywhere.
2. Run:  ./play-yros.sh "/path/to/your/Yuri's Revenge folder"
   That folder is the one with gamemd.exe and ra2md.mix in it. Next time,
   ./play-yros.sh is enough: the folder is remembered.

play-yros.sh copies openyr.exe into your game folder and sets it up, makes
a Wine prefix of its own (~/.local/share/yr-os/wine) with a stand-in for
the game's disc, and starts the game in a Wine window the size of your
screen. YROS_DESKTOP=1280x1024 ./play-yros.sh picks another size.


Plugins
-------

YR OS has plugins that reproduce the INI tags of RockPatch, NPatch, Ares
and Phobos. They are off unless a game folder turns them on, with a file
named openyr-libraries.ini:

    [Libraries]
    1=Gamma12
    2=Delta4

The plugin guide (docs/PLUGINS.md in the source) lists the names and
explains how to make your own.


What does not work
------------------

- Online play through CnCNet: its client adds DLLs to the game, and YR OS
  cannot load DLLs (Ares, Phobos and other Syringe extensions included;
  use the plugins above instead).
- Saved games made with plugins in use lose the plugins' own state when
  loaded.


License
-------

YR OS is free software under the GNU General Public License, version 3 or
later (LICENSE). You may use, change and share it; if you share a changed
version, you must share its source under the same license.

YR OS is not made, endorsed or supported by Electronic Arts. Command &
Conquer, Red Alert 2 and Yuri's Revenge are trademarks of Electronic Arts,
which owns the game and its files.
