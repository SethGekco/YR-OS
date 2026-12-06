// The territories' targets measured from a click map (wave 26 c16):
// WorldDominationTour::Write_Map_Targets on a small PCX picture written
// here, in the test's own directory. Expected values by hand: each
// territory's mean pixel (the sums divided toward zero by the count, 0,0
// without pixels) under "Target_" + the render width, in 30 sections of
// the prefix and two digits, the INI's other entries kept. The bounding
// rectangles the function gathers are never written; only their number
// (30: Territory_Or_None never answers past 0x1D, so the vectors never
// grow) is seen.
// VERIFIES 0x769550
// VERIFIES 0x7697BF
// VERIFIES 0x7697C0
#include "file/rawfileclass.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "wol/wdt.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void WriteFile(char const * name, void const * bytes, std::size_t size)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, static_cast<int>(size));
	file.Close();
}

std::string ReadFile(char const * name)
{
	std::string text;
	FILE * const file = std::fopen(name, "rb");
	if (file == nullptr) {
		return "(missing)";
	}
	char block[512];
	std::size_t got;
	while ((got = std::fread(block, 1, sizeof(block), file)) > 0) {
		text.append(block, got);
	}
	std::fclose(file);
	return text;
}

int const W = 8;
int const H = 6;

// The click map: 0x30 is no territory, as are 0x1E and 0xBF (past 0x1D).
// Territory 0 at (1, 0), (2, 0), (0, 1); 5 at (5, 1), (6, 1), (5, 2),
// (0, 5); 0x1D at (7, 2), (7, 3).
std::vector<unsigned char> Pixels()
{
	std::vector<unsigned char> pixels(W * H, 0x30);
	auto set = [&pixels](int x, int y, unsigned char value) { pixels[static_cast<std::size_t>(y * W + x)] = value; };
	set(1, 0, 0);
	set(2, 0, 0);
	set(0, 1, 0);
	set(5, 1, 5);
	set(6, 1, 5);
	set(5, 2, 5);
	set(0, 5, 5);
	set(7, 2, 0x1D);
	set(7, 3, 0x1D);
	set(3, 2, 0x1E);
	set(4, 3, 0xBF);
	return pixels;
}

// A one-plane 8 x 6 PCX, every pixel a literal (all below 0xC0), the
// palette block at its end.
void WritePicture(char const * name)
{
	std::vector<unsigned char> bytes(128, 0);
	bytes[0] = 10;
	bytes[1] = 5;
	bytes[2] = 1;
	bytes[3] = 8;
	bytes[8] = W - 1;
	bytes[10] = H - 1;
	bytes[0x41] = 1;
	bytes[0x42] = W;
	std::vector<unsigned char> const pixels = Pixels();
	bytes.insert(bytes.end(), pixels.begin(), pixels.end());
	bytes.push_back(12);
	bytes.insert(bytes.end(), 0x300, 0);
	WriteFile(name, bytes.data(), bytes.size());
}

char const * const Before = "[Keep]\nValue=7\n\n[Terr05]\nTarget_1024=99,99\nTarget_800=1,2\nOrigin_1024=5,6\n";

std::string Value(INIClass & ini, char const * section, char const * key)
{
	char buffer[64];
	ini.ReadString(section, key, "(none)", buffer, sizeof(buffer));
	return buffer;
}

void TestTargets()
{
	WriteFile("WDTMapMD.ini", Before, std::strlen(Before));
	WritePicture("map.pcx");
	std::remove("..\\code\\wdtmapMD.ini");
	int const savedWidth = Drawing::RenderWidth;
	Drawing::RenderWidth = 1024;

	WorldDominationTour::Write_Map_Targets(Wstring("Terr"), Wstring("map.pcx"));

	RawFileClass file("WDTMapMD.ini");
	INIClass ini;
	ini.Load(file, false);
	Check("targets: territory 0, (3 / 3, 1 / 3)", Value(ini, "Terr00", "Target_1024") == "1,0");
	Check("targets: territory 5, (16 / 4, 9 / 4)", Value(ini, "Terr05", "Target_1024") == "4,2");
	Check("targets: territory 29, (14 / 2, 5 / 2)", Value(ini, "Terr29", "Target_1024") == "7,2");
	Check("targets: no pixels, 0,0", Value(ini, "Terr01", "Target_1024") == "0,0"
		&& Value(ini, "Terr28", "Target_1024") == "0,0" && Value(ini, "Terr09", "Target_1024") == "0,0");
	Check("targets: 30 sections, two digits", ini.Exists("Terr10", nullptr) && !ini.Exists("Terr30", nullptr)
		&& !ini.Exists("Terr0", nullptr) && !ini.Exists("Terr5", nullptr));
	bool every = true;
	for (int i = 0; i < 30; ++i) {
		char section[16];
		std::snprintf(section, sizeof(section), "Terr%02d", i);
		bool ok = Value(ini, section, "Target_1024") != "(none)";
		if (i != 5) {
			ok = ok && Value(ini, section, "Target_800") == "(none)";
		}
		every = every && ok;
	}
	Check("targets: one key in each, the render width's", every);
	Check("targets: the other entries kept", Value(ini, "Keep", "Value") == "7"
		&& Value(ini, "Terr05", "Target_800") == "1,2" && Value(ini, "Terr05", "Origin_1024") == "5,6");
	// The same INI saved a second time to "..\code\wdtmapMD.ini" (a name
	// with backslashes in it on this host).
	std::string const first = ReadFile("WDTMapMD.ini");
	std::string const second = ReadFile("..\\code\\wdtmapMD.ini");
	Check("targets: saved twice, the same text", first == second && first.find("Target_1024=4,2") != std::string::npos);

	// Run again on its own output: the same answers (the old values are
	// replaced, not added to).
	Drawing::RenderWidth = 1024;
	WorldDominationTour::Write_Map_Targets(Wstring("Terr"), Wstring("map.pcx"));
	Check("again: the same text", ReadFile("WDTMapMD.ini") == first);

	// Another prefix and width: new sections and keys beside the old.
	Drawing::RenderWidth = 640;
	WorldDominationTour::Write_Map_Targets(Wstring("Map1_"), Wstring("map.pcx"));
	RawFileClass again("WDTMapMD.ini");
	INIClass other;
	other.Load(again, false);
	Check("prefix: Map1_05 Target_640", Value(other, "Map1_05", "Target_640") == "4,2"
		&& Value(other, "Map1_29", "Target_640") == "7,2" && Value(other, "Terr05", "Target_1024") == "4,2");

	if constexpr (Fixes::Enabled) {
		// FIX WDTMapTargetsNoPicture: no picture, nothing written.
		std::string const kept = ReadFile("WDTMapMD.ini");
		WorldDominationTour::Write_Map_Targets(Wstring("None"), Wstring("absent.pcx"));
		Check("fix: no picture, the INI untouched", ReadFile("WDTMapMD.ini") == kept);
	}

	Drawing::RenderWidth = savedWidth;
	std::remove("WDTMapMD.ini");
	std::remove("map.pcx");
	std::remove("..\\code\\wdtmapMD.ini");
}

} // namespace

int main()
{
	mkdir("w26c16_wdtmaptargets.d", 0755);
	if (chdir("w26c16_wdtmaptargets.d") != 0) {
		std::printf("FAIL cannot enter w26c16_wdtmaptargets.d\n");
		return 1;
	}
#ifdef _WIN32
	// "..\code\wdtmapMD.ini" is a path on Windows: the test works in a
	// "run" directory with a "code" beside it, both inside its own.
	mkdir("code", 0755);
	mkdir("run", 0755);
	if (chdir("run") != 0) {
		std::printf("FAIL cannot enter run\n");
		return 1;
	}
#endif
	TestTargets();
#ifdef _WIN32
	if (chdir("..") == 0) {
		rmdir("run");
		rmdir("code");
	}
#endif
	if (chdir("..") == 0) {
		rmdir("w26c16_wdtmaptargets.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c16_wdtmaptargets: all passed\n");
	return 0;
}
