#pragma once

// The two helpers the type classes' image loaders run over an art file
// name before they open it (free functions in the executable, the name in
// ECX). Both names are chosen by behavior (?).

// Gives an art file name its theater's letter: when `theater` is not -1
// and the name begins (in either case) with G, N, C or Y followed by A or
// T ("GAPOWR", "NTWEAP", "CAOUTP", "YAGRND"), the second character becomes
// the theater's letter (Theater::Letter, +0x56 of the 0x70-byte theater
// record: T, A, U, D, N, L). Any other name is left alone. A theater
// outside the table of six changes nothing here (the executable reads
// whatever follows the table).
void ImageName_SetTheaterLetter(char * name, int theater);

// Makes an art file name the generic one: the second character becomes
// 'G' ("GAPOWR" to "GGPOWR"), whatever it was.
void ImageName_SetGenericLetter(char * name);
