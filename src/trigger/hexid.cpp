#include "trigger/hexid.h"

#include <cctype>

// gamemd 0x412610 HexIDValue(char const *) (?)
int HexIDValue(char const * text)
{
	// The value grows as an unsigned (the original's multiply wraps). A
	// byte above 0x7F is no digit here (the C runtime indexes its table
	// with the sign-extended value).
	unsigned value = 0;
	while (text != nullptr) { // the null test sits in the loop
		unsigned char const c = static_cast<unsigned char>(*text);
		if (c >= 0x80 || std::isxdigit(c) == 0) {
			break;
		}
		++text;
		if (c < '0' || c > '9') {
			value = value * 16 - 0x37 + static_cast<unsigned>(std::toupper(c));
		} else {
			value = value * 16 - 0x30 + c;
		}
	}
	return static_cast<int>(value);
}
