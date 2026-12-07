#!/usr/bin/env python3
"""The window OpenYR's nested display shows in (tools/launch.sh, OPENYR_NESTED).

    tools/nestframe.py [--minimized] DISPLAY WxH [TITLE]

Starts Xephyr on DISPLAY (":17") embedded in a window of its own on the
real display, with a screen of WxH (the Wine desktop's size), and keeps
that window the size of the game's window on the nested display: the
window shows the screen's top-left corner, where the game draws, and
crops the rest.

The screen itself never shrinks. Wine's virtual desktop offers only the
modes that fit the host's screen, so a screen shrunk to a mission's
640x480 would refuse the menus' 800x600 afterwards (DISP_CHANGE_BADMODE).
An embedded Xephyr keeps the screen size it started with when its parent
window changes size, so the screen stays WxH while the window follows
the game.

--minimized starts the window minimized (test runs: the game keeps
running and xwd reads the nested display's own screen, while a pointer
passing over the window cannot scroll the game's view).

Ends Xephyr when the window closes or on SIGTERM/SIGINT.
"""
import re
import signal
import subprocess
import sys
import tkinter as tk

GAME = re.compile(r'^\s*(0x[0-9a-f]+) .*\("(?:openyr|gamemd-spawn)\.exe" "[^"]*"\)\s+(\d+)x(\d+)\+')


def game_size(display):
    """The largest window of the game's on DISPLAY, or None."""
    try:
        tree = subprocess.run(["xwininfo", "-display", display, "-root", "-tree"],
                              capture_output=True, text=True, timeout=2).stdout
    except (OSError, subprocess.SubprocessError):
        return None
    best = None
    for line in tree.splitlines():
        m = GAME.match(line)
        if m:
            w, h = int(m.group(2)), int(m.group(3))
            if best is None or w * h > best[0] * best[1]:
                best = (w, h)
    return best


def main():
    args = sys.argv[1:]
    minimized = "--minimized" in args
    args = [a for a in args if a != "--minimized"]
    if len(args) < 2:
        sys.exit(__doc__)
    display, size = args[0], args[1]
    title = args[2] if len(args) > 2 else "OpenYR"
    width, height = (int(v) for v in size.split("x"))

    root = tk.Tk(className="OpenYR")
    root.title(title)
    root.geometry(f"{width}x{height}")
    root.resizable(False, False)
    frame = tk.Frame(root, width=width, height=height, bg="black")
    frame.pack(fill="both", expand=True)
    if minimized:
        root.iconify()
    root.update()
    # Xephyr takes its parent's size when it starts; -screen after
    # -parent embeds the screen in that window.
    xephyr = subprocess.Popen(["Xephyr", display, "-parent", str(frame.winfo_id()),
                               "-screen", size, "-ac", "-br", "-no-host-grab", "-nolisten", "tcp"],
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def end(*_):
        if xephyr.poll() is None:
            xephyr.terminate()
            try:
                xephyr.wait(timeout=5)
            except subprocess.TimeoutExpired:
                xephyr.kill()
        root.destroy()

    signal.signal(signal.SIGTERM, lambda *_: root.after(0, end))
    signal.signal(signal.SIGINT, lambda *_: root.after(0, end))
    root.protocol("WM_DELETE_WINDOW", end)

    def child():
        """Xephyr's window inside the frame, or None."""
        out = subprocess.run(["xwininfo", "-children", "-id", str(frame.winfo_id())],
                             capture_output=True, text=True).stdout
        m = re.search(r"^\s+(0x[0-9a-f]+) ", out, re.M)
        return m.group(1) if m else None

    # Keys go to the focus window: when the window manager focuses ours,
    # hand the focus on to Xephyr's, so keys reach the game wherever the
    # pointer is.
    def focus_in(detail):
        if detail in ("NotifyAncestor", "NotifyNonlinear", "NotifyNonlinearVirtual", "NotifyVirtual"):
            win = child()
            if win:
                subprocess.run(["xdotool", "windowfocus", win], stderr=subprocess.DEVNULL)

    root.bind("<FocusIn>", root.register(focus_in) + " %d")

    shown = [None]

    def follow():
        if xephyr.poll() is not None:
            root.destroy()
            return
        want = game_size(display)
        if want and want != shown[0]:
            w, h = min(want[0], width), min(want[1], height)
            root.geometry(f"{w}x{h}")
            shown[0] = want
        root.after(200, follow)

    root.after(200, follow)
    root.mainloop()
    if xephyr.poll() is None:
        xephyr.terminate()


if __name__ == "__main__":
    main()
