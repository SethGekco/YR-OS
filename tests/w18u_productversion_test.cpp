// Product_Version_Text (wave 18b): the ProductVersion string of the game's
// version resource, read once. The resource comes from the platform
// shim's handler. The sub-block names the translation in decimal: for
// English (0x0409) and Unicode (0x04B0) it is "\StringFileInfo\10331200\
// ProductVersion", not the usual "040904b0". The other paths ("zzz") are
// in w18u_productversionnone_test (the text is read once per process).
// VERIFIES 0x74FDC0
#include "game/versionclass.h"
#include "platform/versionresource.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;
int asked = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Resource(Platform::VersionResource * resource)
{
	++asked;
	*resource = Platform::VersionResource();
	resource->Found = true;
	resource->HasTranslation = true;
	resource->Language = 0x0409;
	resource->CodePage = 0x04B0;
	resource->Strings.push_back({"\\StringFileInfo\\040904b0\\ProductVersion", "hex"});
	resource->Strings.push_back({"\\StringFileInfo\\10331200\\ProductVersion", "1.001"});
}

void Other(Platform::VersionResource * resource)
{
	++asked;
	Resource(resource);
	resource->Strings[1].second = "2.000";
}

} // namespace

int main()
{
	Platform::GetVersionResourceHandler = Resource;
	char const * const text = Product_Version_Text();
	Check("the decimal sub-block's value", std::strcmp(text, "1.001") == 0 && asked == 1);
	Platform::GetVersionResourceHandler = Other;
	Check("read once: the same buffer, not asked again", Product_Version_Text() == text && std::strcmp(text, "1.001") == 0
		&& asked == 1);
	Platform::GetVersionResourceHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
