#include "text/stricmp.h"

namespace {

int Fold(unsigned char c)
{
	return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

} // namespace

int Game_stricmp(char const * left, char const * right)
{
	unsigned char const * l = reinterpret_cast<unsigned char const *>(left);
	unsigned char const * r = reinterpret_cast<unsigned char const *>(right);
	for (;; ++l, ++r) {
		int difference = Fold(*l) - Fold(*r);
		if (difference != 0 || *l == 0) {
			return difference;
		}
	}
}

int Game_strnicmp(char const * left, char const * right, std::size_t count)
{
	unsigned char const * l = reinterpret_cast<unsigned char const *>(left);
	unsigned char const * r = reinterpret_cast<unsigned char const *>(right);
	for (; count != 0; --count, ++l, ++r) {
		int difference = Fold(*l) - Fold(*r);
		if (difference != 0 || *l == 0) {
			return difference;
		}
	}
	return 0;
}
