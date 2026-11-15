// The map file's preview (PreviewClass::ReadPreview), the INI reading from
// a straw it uses, and the two file destructors it ends with (wave 18a).
// Expected values by hand from the disassembly. The [Digest] lines are
// those of w17l_ccinifile_test (Python's base64 of hashlib.sha1 of
// "[A]\r\nK=V\r\n", and of the bytes 1 to 20 for a digest that does not
// match). The PreviewPack blocks are LZO literal runs written by hand as
// in w17s_preview_test (17 + n, the bytes, the end marker), the pixels
// packed 5:6:5 by hand.
// VERIFIES 0x641EE0
// VERIFIES 0x474320
// VERIFIES 0x535A60
// VERIFIES 0x535A70
#include "scenario/previewclass.h"

#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "runtime/bufferstraw.h"
#include "scenario/scenarioclass.h"
#include "w13s_ddraw.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// ---- 0x474320 -------------------------------------------------------------------

int ReadFrom(CCINIClass & ini, std::string text, bool digest, bool comments = false)
{
	BufferStraw straw(&text[0], static_cast<int>(text.size()));
	return ini.ReadCCData(straw, digest, comments);
}

void TestReadCCData()
{
	std::string const body = "[A]\r\nK=V\r\n";
	std::string const digestLine = "[Digest]\r\n1=eacPCxSZJnLVV6gtogfRfUPfnGQ=\r\n";
	std::string const otherLine = "[Digest]\r\n1=AQIDBAUGBwgJCgsMDQ4PEBESExQ=\r\n";
	{
		CCINIClass ini;
		ini.Digested = true;
		Check("straw plain: 1", ReadFrom(ini, body + digestLine, false) == 1);
		Check("straw plain: Digested cleared, the section kept", !ini.Digested && ini.GetSection("Digest") != nullptr);
	}
	{
		CCINIClass ini;
		Check("straw match: 1", ReadFrom(ini, body + digestLine, true) == 1);
		Check("straw match: digested, the section dropped", ini.Digested && ini.Digest[0] == 0x79
			&& ini.Digest[7] == 0x72 && ini.Digest[19] == 0x64 && ini.GetSection("Digest") == nullptr
			&& ini.GetSection("A") != nullptr);
	}
	{
		CCINIClass ini;
		Check("straw mismatch: 2", ReadFrom(ini, body + otherLine, true) == 2);
		Check("straw mismatch: digested with the computed one", ini.Digested && ini.Digest[0] == 0x79);
	}
	{
		CCINIClass ini;
		Check("straw missing: 2, not digested", ReadFrom(ini, body, true) == 2 && !ini.Digested);
	}
	{
		CCINIClass ini;
		Check("straw empty: 0", ReadFrom(ini, "no sections\r\n", true) == 0 && !ini.Digested);
	}
}

// ---- 0x535A60, 0x535A70 -----------------------------------------------------------

void TestDestructors()
{
	{
		alignas(CDFileClass) unsigned char storage[sizeof(CDFileClass)];
		CDFileClass * const file = new (storage) CDFileClass("W18ACD.TXT");
		file->IsDisabled = true;
		file->UseBuffer = true;
		file->IsCached = true;
		file->~CDFileClass();
		Check("cd: BufferIOFileClass's destructor followed", !file->UseBuffer && !file->IsCached);
		Check("cd: its own field left", file->IsDisabled);
	}
	{
		alignas(CCFileClass) unsigned char storage[sizeof(CCFileClass)];
		CCFileClass * const file = new (storage) CCFileClass("W18ACC.TXT");
		file->Buffer.~Buffer();
		new (&file->Buffer) ::Buffer(16); // a block of its own
		file->Position = 5;
		file->Availablility = 2;
		file->UseBuffer = true;
		file->~CCFileClass();
		Check("cc: Position cleared", file->Position == 0);
		Check("cc: Availablility left", file->Availablility == 2);
		Check("cc: the block freed and forgotten", file->Buffer.Block == nullptr && file->Buffer.Size == 0);
		Check("cc: the bases' destructors followed", !file->UseBuffer);
	}
	{
		// Deleted through FileClass: the file written is closed and on disk.
		char const * const name = "W18ADEL.TXT";
		FileClass * const file = new CCFileClass(name);
		file->Open(FileAccessMode::Write);
		file->WriteBytes("abc", 3);
		delete file;
		RawFileClass check(name);
		Check("delete: the file closed with its bytes", check.Exists(false) && check.GetFileSize() == 3);
		check.DeleteFile();
	}
}

// ---- 0x641EE0 ---------------------------------------------------------------------

struct MakingDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Made.push_back(std::make_unique<FakeDDSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height)));
		*surface = Made.back().get();
		return Platform::DD_OK;
	}

	std::vector<std::unique_ptr<FakeDDSurface>> Made;
};

MakingDirectDraw directDraw;

FakeDDSurface & Fake(DSurface * surface)
{
	return *static_cast<FakeDDSurface *>(surface->VideoSurfacePtr);
}

unsigned short Pack565(unsigned red, unsigned green, unsigned blue)
{
	return static_cast<unsigned short>(((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
}

// One LZO block of literals: the straw's header (packed and unpacked
// counts), 17 + n, the bytes, the end marker.
std::vector<unsigned char> Block(std::vector<unsigned char> const & bytes)
{
	std::vector<unsigned char> out;
	unsigned const n = static_cast<unsigned>(bytes.size());
	unsigned const packed = n + 4;
	out.push_back(static_cast<unsigned char>(packed & 0xFF));
	out.push_back(static_cast<unsigned char>(packed >> 8));
	out.push_back(static_cast<unsigned char>(n & 0xFF));
	out.push_back(static_cast<unsigned char>(n >> 8));
	out.push_back(static_cast<unsigned char>(17 + n));
	out.insert(out.end(), bytes.begin(), bytes.end());
	out.push_back(0x11);
	out.push_back(0);
	out.push_back(0);
	return out;
}

std::string Base64(std::vector<unsigned char> const & bytes)
{
	static char const alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	for (std::size_t i = 0; i < bytes.size(); i += 3) {
		unsigned const a = bytes[i];
		unsigned const b = i + 1 < bytes.size() ? bytes[i + 1] : 0u;
		unsigned const c = i + 2 < bytes.size() ? bytes[i + 2] : 0u;
		unsigned const word = (a << 16) | (b << 8) | c;
		out += alphabet[(word >> 18) & 63];
		out += alphabet[(word >> 12) & 63];
		out += i + 1 < bytes.size() ? alphabet[(word >> 6) & 63] : '=';
		out += i + 2 < bytes.size() ? alphabet[word & 63] : '=';
	}
	return out;
}

// Three pixels: red, green, blue.
std::vector<unsigned char> const rgb = {0xF8, 0x00, 0x00, 0x00, 0xFC, 0x00, 0x00, 0x00, 0xF8};

std::string const pack = "[PreviewPack]\n1=" + Base64(Block(rgb)) + "\n";

void WriteFile(char const * name, std::string const & text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text.data(), static_cast<int>(text.size()));
	file.Close();
}

void RemoveFile(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

bool ThreePixels(PreviewClass const & preview)
{
	if (preview.ImageSurface == nullptr || preview.ImageSurface->Width != 3 || preview.ImageSurface->Height != 1) {
		return false;
	}
	FakeDDSurface & made = Fake(preview.ImageSurface);
	return made.Word(0, 0) == Pack565(0xF8, 0, 0) && made.Word(1, 0) == Pack565(0, 0xFC, 0)
		&& made.Word(2, 0) == Pack565(0, 0, 0xF8);
}

void TestReadPreview()
{
	BSurface alternate(64, 64, 2, nullptr);
	DSurface::Alternate = &alternate;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	char const * const name = "W18APRV.MAP";

	// No file: false; the picture and the scenario untouched.
	{
		RemoveFile(name);
		PreviewClass preview;
		preview.ImageSurface = new DSurface(2, 2, true, false);
		DSurface * const old = preview.ImageSurface;
		scenario.StartX = 1234;
		Check("missing: false", !preview.ReadPreview(name));
		Check("missing: the picture kept", preview.ImageSurface == old && Fake(old).Releases == 0);
		Check("missing: no start points read", scenario.StartX == 1234);
	}

	// The picture from the part before [Map]; the start points from the
	// whole file ([Header] after [Map]).
	std::string const header = "[Header]\nStartX=7\nStartY=8\nWidth=40\nHeight=30\nNumberStartingPoints=1\n"
		"Waypoint1=12,13\n";
	{
		WriteFile(name, "[Basic]\nName=Test\n[Preview]\nSize=0,0,3,1\n" + pack + "\n[Map]\nSize=0,0,50,50\n" + header);
		PreviewClass preview;
		preview.ImageSurface = new DSurface(2, 2, true, false);
		FakeDDSurface & old = Fake(preview.ImageSurface);
		Check("map: true", preview.ReadPreview(name));
		Check("map: the old picture gone", old.Releases == 1);
		Check("map: 3 x 1, the pixels", ThreePixels(preview));
		Check("map: the start points", scenario.StartX == 7 && scenario.StartY == 8 && scenario.Width == 40
			&& scenario.Height == 30 && scenario.NumberStartingPoints == 1 && scenario.StartingPoints[0].X == 12
			&& scenario.StartingPoints[0].Y == 13);
	}

	// [Map] in the last quarter: found by the fourth read.
	{
		std::string padding = "[Padding]\n";
		for (int i = 0; i < 40; ++i) {
			padding += "K" + std::to_string(i) + "=0123456789012345678901234567890123456789\n";
		}
		std::string const text = "[Preview]\nSize=0,0,3,1\n" + pack + padding + "[Map]\nSize=1\n";
		Check("late: [Map] past three quarters", text.find("[Map]") * 4 > text.size() * 3);
		WriteFile(name, text);
		PreviewClass preview;
		Check("late: true", preview.ReadPreview(name) && ThreePixels(preview));
	}

	// The character before [Map] is left out: with one line end in front of
	// it the last line is unterminated, which INIClass::Load drops (checked
	// by hand on the converted loader). The PreviewPack line goes: a blank
	// 3 x 1 picture, true.
	{
		WriteFile(name, "[Preview]\nSize=0,0,3,1\n" + pack + "[Map]\nSize=1\n");
		PreviewClass preview;
		Check("cut: true", preview.ReadPreview(name));
		Check("cut: 3 x 1 of 0", preview.ImageSurface != nullptr && preview.ImageSurface->Width == 3
			&& preview.ImageSurface->Height == 1 && Fake(preview.ImageSurface).Word(0, 0) == 0
			&& Fake(preview.ImageSurface).Word(2, 0) == 0);
	}

	// [Map] first: nothing before it (a length of -1), a picture of 0 by 0.
	{
		WriteFile(name, "[Map]\n[Preview]\nSize=0,0,3,1\n" + pack);
		PreviewClass preview;
		Check("first: true", preview.ReadPreview(name));
		Check("first: 0 by 0", preview.ImageSurface != nullptr && preview.ImageSurface->Width == 0
			&& preview.ImageSurface->Height == 0);
	}

	// No [Map]: false, the picture untouched; the start points still read.
	{
		WriteFile(name, "[Preview]\nSize=0,0,3,1\n" + pack + "[Header]\nStartX=21\n");
		PreviewClass preview;
		preview.ImageSurface = new DSurface(2, 2, true, false);
		DSurface * const old = preview.ImageSurface;
		Check("no map: false", !preview.ReadPreview(name));
		Check("no map: the picture kept", preview.ImageSurface == old && Fake(old).Releases == 0);
		Check("no map: the start points read", scenario.StartX == 21 && scenario.Width == -1);
	}

	RemoveFile(name);
	ScenarioClass::Instance = nullptr;
	DSurface::Alternate = nullptr;
}

} // namespace

int main()
{
	Platform::DirectDraw = &directDraw;
	DSurface::WindowedMode = true;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	TestReadCCData();
	TestDestructors();
	TestReadPreview();

	DSurface::WindowedMode = false;
	Platform::DirectDraw = nullptr;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w18a_readpreview: all passed\n");
	return 0;
}
