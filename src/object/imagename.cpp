#include "object/imagename.h"

namespace {

// Theater::Array[n].Letter[0], the bytes at 0x7E1BCE + 0x70 * n in the
// executable ("T", "A", "U", "D", "N", "L"). theater/theater.cpp (the
// lower range's) fills only the IDs of that table so far, so the letters
// are repeated here. MERGE: read Theater::Array once it carries them.
char const TheaterLetters[6] = {'T', 'A', 'U', 'D', 'N', 'L'};

} // namespace

// gamemd 0x5F96B0 ImageName_SetTheaterLetter(char *, int) (?)
void ImageName_SetTheaterLetter(char * name, int theater)
{
	if (theater == -1) {
		return;
	}
	// Both characters are read before either test, and folded to lower
	// case by the range test 'A'..'Z' only.
	char first = name[0];
	char second = name[1];
	if (first > '@' && first < '[') {
		first = static_cast<char>(first + ' ');
	}
	if (second > '@' && second < '[') {
		second = static_cast<char>(second + ' ');
	}
	if ((first == 'g' || first == 'n' || first == 'c' || first == 'y') && (second == 'a' || second == 't')) {
		// The original indexes the theater table with whatever index it
		// was given (0x7E1BCE + theater * 0x70); an index outside the six
		// theaters reads foreign bytes there and leaves the name alone
		// here.
		if (theater >= 0 && theater < 6) {
			name[1] = TheaterLetters[theater];
		}
	}
}

// gamemd 0x5F9710 ImageName_SetGenericLetter(char *) (?)
void ImageName_SetGenericLetter(char * name)
{
	name[1] = 'G';
}
