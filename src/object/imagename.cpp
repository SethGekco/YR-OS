#include "object/imagename.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "theater/theater.h"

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
	if constexpr (Library::Points) {
		// LIBRARY Alpha1 (1.04b): any first letter takes the theater's
		// letter (RACNST), not only G, N, C and Y.
		if (Library::Alpha_Series() >= 1) {
			first = 'g';
		}
		// Gamma2 (Ares 0.2): any letter.
		first = Library::Gamma2::Theater_First_Letter(first);
	}
	if ((first == 'g' || first == 'n' || first == 'c' || first == 'y') && (second == 'a' || second == 't')) {
		// The original indexes the theater table with whatever index it
		// was given (0x7E1BCE + theater * 0x70); an index outside the six
		// theaters reads foreign bytes there and leaves the name alone
		// here.
		if (theater >= 0 && theater < 6) {
			name[1] = Theater::Array[theater].Letter[0]; // 0x7E1BCE + 0x70 * n
		}
	}
}

// gamemd 0x5F9710 ImageName_SetGenericLetter(char *) (?)
void ImageName_SetGenericLetter(char * name)
{
	name[1] = 'G';
}
