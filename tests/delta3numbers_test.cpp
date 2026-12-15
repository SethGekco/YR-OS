// Library Delta 3 (Phobos 0.3.0.1): the Phobos libraries' own decimal
// readers scan as INIClass::ReadDouble does once Delta 3 is chosen
// (library.cpp Delta_Number); Delta 2 keeps double precision.

#include "w12n_common.h"

#include "ini/cciniclass.h"
#include "library/library.h"

#include <cstdio>

using namespace W12n;

namespace {

void Choose(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

} // namespace

int main()
{
	char * end = nullptr;
	Choose(Library::Id::Delta2);
	Check("Delta2: double precision", Library::Delta_Number("0.1", &end) == 0.1 && *end == '\0');
	Check("Delta2: where it stopped", Library::Delta_Number("75%", &end) == 75.0 && *end == '%');
	Choose(Library::Id::Delta3);
	Check("Delta3: single precision", Library::Delta_Number("0.1", &end) == static_cast<double>(0.1f));
	Check("Delta3: where it stopped", Library::Delta_Number("0.3 %", &end) == static_cast<double>(0.3f) && *end == ' ');
	CCINIClass ini;
	ini.WriteString("D3N", "A", "0.7");
	Check("Delta3: as ReadDouble reads", Library::Delta_Number("0.7", nullptr) == ini.ReadDouble("D3N", "A", 0.0));
	Check("Delta3: not a number, 0", Library::Delta_Number("x", nullptr) == 0.0);
	Library::Clear();
	Check("none: double precision", Library::Delta_Number("0.1", nullptr) == 0.1);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
