// Product_Version_Text (wave 18b) without an answer: "zzz" when the
// resource has no value under the decimal sub-block (the usual hex name
// only), and the resource is not read again. Without a handler the host
// has no resource at all: "zzz" too (w18u_productversion_test has the
// found value).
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

void HexOnly(Platform::VersionResource * resource)
{
	++asked;
	*resource = Platform::VersionResource();
	resource->Found = true;
	resource->HasTranslation = true;
	resource->Language = 0x0409;
	resource->CodePage = 0x04B0;
	resource->Strings.push_back({"\\StringFileInfo\\040904b0\\ProductVersion", "1.001"});
}

} // namespace

int main()
{
	Platform::VersionResource none;
	none.Found = true;
	Platform::Get_Version_Resource(&none);
	Check("the host: no resource", !none.Found && !none.HasTranslation && none.Strings.empty());

	Platform::GetVersionResourceHandler = HexOnly;
	char const * const text = Product_Version_Text();
	Check("the hex name only: zzz", std::strcmp(text, "zzz") == 0 && asked == 1);
	Check("read once", Product_Version_Text() == text && asked == 1);
	Platform::GetVersionResourceHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
