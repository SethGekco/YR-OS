// VERIFIES 0x4068E0
// The compiled-out debug print (a lone ret): it takes any format and
// arguments and changes nothing the caller can see.
#include "runtime/debuglog.h"

#include <cstdio>
#include <cstring>

int main()
{
	char buffer[16] = "untouched";
	int number = 7;
	Debug::Log("%s %d\n", buffer, number);
	Debug::Log(nullptr);
	bool const ok = std::strcmp(buffer, "untouched") == 0 && number == 7;
	if (!ok) {
		std::printf("FAIL the arguments changed\n");
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
