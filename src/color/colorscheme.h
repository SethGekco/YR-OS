#pragma once

// Maps a multiplayer player-color slot (0-8) to its index in the color
// scheme array; -2 ("random") maps to the ninth entry. Values outside 0-8
// pass through unchanged. Table name from YRpp's ColorScheme.h
// (PlayerColorToColorSchemeLUT at 0x83ED14); the function is named by
// behavior. Converted from gamemd 0x69A310.
int PlayerColorToColorScheme(int playerColor);

extern unsigned char const PlayerColorToColorSchemeLUT[9];
