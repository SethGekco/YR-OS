// The shims that tell about the computer, their Windows paths (wave 28a):
// GetVersionExA (platform/osversion.h), the processor's flags test, CPUID
// and RDTSC (platform/cpu.h), the module's version resource
// (platform/versionresource.h; this test's own, w28a_system_test.rc) and
// GetComputerNameA (wol/wolplatformshims.h). On Windows each default (no
// handler) is checked against what the API (or the compiler's own CPUID
// helpers) answers directly; on the host the host's stand-ins. Expected
// values by hand (the resource's from the .rc).
#include "game/versionclass.h"
#include "platform/cpu.h"
#include "platform/osversion.h"
#include "platform/versionresource.h"
#include "wol/wolplatformshims.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>

#if defined(__i386__) || defined(__x86_64__)
#include <cpuid.h>
#include <x86intrin.h>
#endif

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Version_98(Platform::OSVersionInfo * info)
{
	*info = Platform::OSVersionInfo();
	info->Major = 4;
	info->Minor = 10;
	info->PlatformId = 1;
}

void TestHandlersFirst()
{
	Platform::GetOSVersionHandler = Version_98;
	OSVersionClass const version;
	Check("osversion: the handler first", version.Major == 4 && version.Minor == 10 && version.IsWin9x);
	Platform::GetOSVersionHandler = nullptr;
}

#if defined(__i386__) || defined(__x86_64__)
void TestCpuid()
{
	unsigned a = 0;
	unsigned b = 0;
	unsigned c = 0;
	unsigned d = 0;
	__cpuid(0, a, b, c, d);
	Platform::CpuidRegisters regs{};
	Platform::Processor.Cpuid(0, &regs);
	Check("cpu: CPUID's own answer", regs.eax == a && regs.ebx == b && regs.ecx == c && regs.edx == d);
	CPU::DetectMMX();
	char vendor[13] = {};
	std::memcpy(vendor + 0, &b, 4);
	std::memcpy(vendor + 4, &d, 4);
	std::memcpy(vendor + 8, &c, 4);
	Check("cpu: the vendor and a space", std::strncmp(CPU::Vendor, vendor, 12) == 0 && CPU::Vendor[12] == ' ');
	unsigned high = 0;
	unsigned const low = CPU::ReadTimeStamp(&high);
	unsigned long long const after = __rdtsc();
	unsigned long long const read = static_cast<unsigned long long>(high) << 32 | low;
	Check("cpu: the time stamp counter", read != 0 && read <= after);
}
#endif

#ifdef _WIN32

void TestVersion()
{
	OSVERSIONINFOA direct;
	std::memset(&direct, 0, sizeof direct);
	direct.dwOSVersionInfoSize = sizeof direct;
	Check("osversion: the structure is 0x94 bytes", sizeof direct == 0x94);
	Check("osversion: GetVersionExA answers", ::GetVersionExA(&direct) != 0);
	Platform::OSVersionInfo info;
	Platform::Get_OS_Version(&info);
	Check("osversion: GetVersionExA's numbers", info.Major == direct.dwMajorVersion
		&& info.Minor == direct.dwMinorVersion && info.Build == direct.dwBuildNumber
		&& info.PlatformId == direct.dwPlatformId);
	Check("osversion: its service pack", std::strcmp(info.ServicePack, direct.szCSDVersion) == 0);
	Check("osversion: the startup object", OSVersionClass::Instance.Major == direct.dwMajorVersion
		&& OSVersionClass::Instance.Build == direct.dwBuildNumber
		&& OSVersionClass::Instance.IsWinNT == (direct.dwPlatformId == 2));
}

void TestFlags()
{
	// The compiler's own test of the ID flag (cpuid.h, 32-bit): CPUID is
	// there when it can be flipped.
	bool const hasCpuid = __get_cpuid_max(0, nullptr) != 0;
	Check("cpu: the ID flag as the compiler finds it",
		(Platform::Processor.FlippableFlags(0x200000) == 0x200000) == hasCpuid);
	// Every processor that runs 32-bit Windows is a 486 or later.
	Check("cpu: the AC flag", Platform::Processor.FlippableFlags(0x40000) == 0x40000);
	// Bit 1 of EFLAGS is reserved, always 1: it cannot be flipped.
	Check("cpu: a bit that cannot be flipped", Platform::Processor.FlippableFlags(0x2) == 0);
	Check("cpu: the carry can", Platform::Processor.FlippableFlags(0x1) == 0x1);
	Check("cpu: both, the flags put back", Platform::Processor.FlippableFlags(0x240000) == 0x240000
		&& Platform::Processor.FlippableFlags(0x240000) == 0x240000);
}

void TestResource()
{
	Platform::VersionResource resource;
	Platform::Get_Version_Resource(&resource);
	Check("version: found", resource.Found);
	Check("version: the translation", resource.HasTranslation && resource.Language == 0x409
		&& resource.CodePage == 1200);
	char const * const product = resource.Find("\\StringFileInfo\\040904b0\\ProductVersion");
	Check("version: the product version", product != nullptr && std::strcmp(product, "1.001") == 0);
	char const * const description = resource.Find("\\StringFileInfo\\040904b0\\FileDescription");
	Check("version: the description", description != nullptr
		&& std::strcmp(description, "OpenYR-RE w28a version resource test") == 0);
	Check("version: an empty value is none", resource.Find("\\StringFileInfo\\040904b0\\Comments") == nullptr);
	Check("version: a value not there", resource.Find("\\StringFileInfo\\040904b0\\CompanyName") == nullptr);
	// The executable's look-up names the table in decimal: 1033, 1200.
	Check("version: the game's look-up", std::strcmp(Product_Version_Text(), "W28A 2.5") == 0);

	// Against VerQueryValueA itself.
	char file[MAX_PATH];
	::GetModuleFileNameA(nullptr, file, sizeof file);
	DWORD unused = 0;
	DWORD const size = ::GetFileVersionInfoSizeA(file, &unused);
	std::string data(size, '\0');
	::GetFileVersionInfoA(file, 0, size, data.data());
	char * value = nullptr;
	UINT length = 0;
	::VerQueryValueA(data.data(), "\\StringFileInfo\\040904b0\\FileDescription", reinterpret_cast<void **>(&value),
		&length);
	Check("version: VerQueryValueA's own text", value != nullptr && description != nullptr
		&& std::strcmp(value, description) == 0);
}

void TestComputerName()
{
	char shim[64] = {};
	unsigned shimSize = sizeof shim;
	char direct[64] = {};
	DWORD directSize = sizeof direct;
	Check("computer: answered", Platform::Get_Computer_Name(shim, &shimSize) == ::GetComputerNameA(direct, &directSize));
	Check("computer: GetComputerNameA's name", std::strcmp(shim, direct) == 0 && shimSize == directSize);
	unsigned small = 1;
	Check("computer: too small", Platform::Get_Computer_Name(shim, &small) == 0 && small == directSize + 1);
}

#else

void TestHost()
{
	Platform::OSVersionInfo info;
	Platform::Get_OS_Version(&info);
	Check("host: Windows NT 5.1, build 2600", info.Major == 5 && info.Minor == 1 && info.Build == 2600
		&& info.PlatformId == 2 && info.ServicePack[0] == 0);
	Check("host: the flags both taken as flippable", Platform::Processor.FlippableFlags(0x240000) == 0x240000);
	Platform::VersionResource resource;
	Platform::Get_Version_Resource(&resource);
	Check("host: no version resource", !resource.Found && resource.Strings.empty());
	Check("host: the product version stays", std::strcmp(Product_Version_Text(), "zzz") == 0);
	char name[64] = {};
	unsigned size = sizeof name;
	Check("host: a computer name", Platform::Get_Computer_Name(name, &size) == 1 && size <= 15
		&& size == std::strlen(name));
	bool upper = true;
	for (char const * c = name; *c != 0; ++c) {
		upper = upper && *c == std::toupper(static_cast<unsigned char>(*c));
	}
	Check("host: upper-cased", upper);
}

#endif

} // namespace

int main()
{
	TestHandlersFirst();
#if defined(__i386__) || defined(__x86_64__)
	TestCpuid();
#endif
#ifdef _WIN32
	TestVersion();
	TestFlags();
	TestResource();
	TestComputerName();
#else
	TestHost();
#endif
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
