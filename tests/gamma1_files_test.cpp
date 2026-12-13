// Library Gamma 1 (Ares 0.1), part o: [#include], NOSTR:, list lengths,
// loose WAV files, a compressed mouse.sha, InfantryElectrocuted and
// snowmd.ini's Medians (the release manual's "Convenience" features).
#include "w10a_world.h"
#include "animtype/animtypeclass.h"
#include "audio/audioidxdata.h"
#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "platform/findfile.h"
#include "runtime/vectorclass.h"
#include "text/stringtable.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <new>
#include <string>
#include <vector>

using namespace W10a;

namespace {

void Write(char const * name, std::string const & text)
{
	std::FILE * const out = std::fopen(name, "wb");
	std::fwrite(text.data(), 1, text.size(), out);
	std::fclose(out);
}

void TestNoString()
{
	Library::Clear();
	WideChar const * const plain = StringTable::LoadString("NOSTR:Sonar Pulse", nullptr, nullptr, 0);
	Check("gamemd: no prefix", plain == nullptr || std::u16string(plain) != u"Sonar Pulse");
	Library::Select(Library::Id::Gamma1);
	char * extra = reinterpret_cast<char *>(1);
	WideChar const * const text = StringTable::LoadString("NOSTR:Sonar Pulse", &extra, nullptr, 0);
	Check("the text after NOSTR:", text != nullptr && std::u16string(text) == u"Sonar Pulse" && extra == nullptr);
	Check("the same text again", StringTable::LoadString("NOSTR:Sonar Pulse", nullptr, nullptr, 0) == text);
	Check("another label is looked up", Library::Gamma1::No_String("TXT_SONAR") == nullptr);
	Library::Clear();
}

void TestIncludes()
{
	Write("g1main.ini", "[#include]\n1=g1a.ini\n2=g1b.ini\n3=g1none.ini\n[E1]\nStrength=200\nCost=5\n");
	Write("g1a.ini", "[#include]\n1=g1c.ini\n[E1]\nStrength=300\nCost=10\n");
	Write("g1c.ini", "[E1]\nCost=20\nSpeed=4\n[#include]\n1=g1main.ini\n1=g1a.ini\n");
	Write("g1b.ini", "[E1]\nCost=30\n[E2]\nStrength=50\n");
	{
		Library::Clear();
		CCINIClass ini;
		CCFileClass file("g1main.ini");
		ini.ReadCCFile(&file, false, false);
		Library::Gamma1::Read_Includes(&ini);
		Check("gamemd: no includes", ini.ReadInteger("E1", "Strength", 0) == 200 && !ini.Exists("E2", nullptr));
	}
	Library::Select(Library::Id::Gamma1);
	CCINIClass ini;
	CCFileClass file("g1main.ini");
	ini.ReadCCFile(&file, false, false);
	Library::Gamma1::Read_Includes(&ini);
	// main, then a, then a's c (depth first), then b; c's cycle back to
	// main and a is not followed; a missing file is passed over.
	Check("a later file wins", ini.ReadInteger("E1", "Strength", 0) == 300);
	Check("depth first", ini.ReadInteger("E1", "Cost", 0) == 30 && ini.ReadInteger("E1", "Speed", 0) == 4);
	Check("new sections", ini.ReadInteger("E2", "Strength", 0) == 50);
	Library::Clear();
}

void TestLists()
{
	std::string longValue;
	for (int i = 1; i <= 300; ++i) {
		longValue += (i > 1 ? "," : "") + std::to_string(i);
	}
	Write("g1long.ini", "[L]\nNums=" + longValue + "\nShort=1,2,3\n");
	auto count = [&]() {
		CCINIClass ini;
		CCFileClass file("g1long.ini");
		ini.ReadCCFile(&file, false, false);
		char text[0x1000] = {};
		int const length = ini.ReadString("L", "Nums", "", text, sizeof text);
		TypeList<int> list;
		TypeList<int> none;
		ini.ReadIntegerList(&list, "L", "Nums", none);
		TypeList<int> brief;
		ini.ReadIntegerList(&brief, "L", "Short", none);
		return std::vector<int>{length, list.Count, list.Count > 0 ? list.Items[list.Count - 1] : 0, brief.Count};
	};
	Library::Clear();
	std::vector<int> const before = count();
	Check("gamemd: 511 characters a line", before[0] < 511 && before[1] < 300 && before[3] == 3);
	Library::Select(Library::Id::Gamma1);
	std::vector<int> const after = count();
	Check("the whole line", after[0] == static_cast<int>(longValue.size()));
	Check("the whole list", after[1] == 300 && after[2] == 300 && after[3] == 3);
	Library::Clear();
}

// The fake directory listing for "*.wav".
std::vector<std::string> wavs;
std::size_t nextWav = 0;

void * Find_Wav(char const * pattern, Platform::FindData * data)
{
	nextWav = 0;
	if (std::string(pattern) != "*.wav" || wavs.empty()) {
		return Platform::Find_Invalid();
	}
	std::strcpy(data->FileName, wavs[nextWav++].c_str());
	data->Attributes = Platform::FILE_ATTRIBUTE_NORMAL;
	return &nextWav;
}

int Next_Wav(void *, Platform::FindData * data)
{
	if (nextWav >= wavs.size()) {
		return 0;
	}
	std::strcpy(data->FileName, wavs[nextWav++].c_str());
	data->Attributes = Platform::FILE_ATTRIBUTE_NORMAL;
	return 1;
}

int Close_Wav(void *)
{
	return 1;
}

std::string Wav(int channels, int rate, int bits, int bytes)
{
	std::string text;
	auto put = [&](unsigned value, int size) {
		for (int i = 0; i < size; ++i) {
			text.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
		}
	};
	text += "RIFF";
	put(static_cast<unsigned>(36 + bytes), 4);
	text += "WAVEfmt ";
	put(16, 4);
	put(1, 2);
	put(static_cast<unsigned>(channels), 2);
	put(static_cast<unsigned>(rate), 4);
	put(static_cast<unsigned>(rate * channels * bits / 8), 4);
	put(static_cast<unsigned>(channels * bits / 8), 2);
	put(static_cast<unsigned>(bits), 2);
	text += "data";
	put(static_cast<unsigned>(bytes), 4);
	text.append(static_cast<std::size_t>(bytes), '\0');
	return text;
}

void TestLooseSamples()
{
	Write("g1boom.wav", Wav(1, 22050, 16, 400));
	Write("g1two.wav", Wav(2, 11025, 8, 100));
	Write("g1bagged.wav", Wav(1, 22050, 16, 64));
	Write("g1audio.bag", std::string(64, '\0'));
	wavs = {"g1boom.wav", "g1bagged.wav", "g1two.wav", "g1waytoolongname.wav", "notes.txt"};
	Platform::FindFirstHandler = Find_Wav;
	Platform::FindNextHandler = Next_Wav;
	Platform::FindCloseHandler = Close_Wav;
	auto make = []() {
		AudioIDXData * const data = new AudioIDXData();
		data->Samples = static_cast<AudioIDXEntry *>(::operator new(sizeof(AudioIDXEntry) * 2));
		std::memset(data->Samples, 0, sizeof(AudioIDXEntry) * 2);
		std::strcpy(data->Samples[0].Name, "AAA");
		data->Samples[0].Size = 10;
		std::strcpy(data->Samples[1].Name, "G1BAGGED");
		data->Samples[1].Size = 20;
		data->SampleCount = 2;
		// The bag the game always has (StartSample seeks it first).
		data->BagFile = new RawFileClass("g1audio.bag");
		data->BagFile->Open(FileAccessMode::Read);
		return data;
	};
	Library::Clear();
	AudioIDXData * const plain = make();
	Library::Gamma1::Add_Loose_Samples(plain);
	Check("gamemd: the bag only", plain->SampleCount == 2 && plain->PathFound == 0 && plain->FindSampleIndex("G1BOOM") == -1);
	delete plain;
	Library::Select(Library::Id::Gamma1);
	AudioIDXData * const data = make();
	Library::Gamma1::Add_Loose_Samples(data);
	int const boom = data->FindSampleIndex("g1boom");
	int const two = data->FindSampleIndex("G1TWO");
	Check("two loose samples added", data->SampleCount == 4 && boom >= 0 && two >= 0);
	Check("the bag's still found", data->FindSampleIndex("AAA") >= 0 && data->Samples[data->FindSampleIndex("G1BAGGED")].Size == 20);
	Check("a loose sample's format", boom >= 0 && data->Samples[boom].Flags == 6 && data->Samples[boom].SampleRate == 22050
		&& data->Samples[boom].Size == 400);
	Check("stereo 8 bits", two >= 0 && data->Samples[two].Flags == 3 && data->Samples[two].SampleRate == 11025);
	Check("played from the game directory", data->PathFound == 1 && data->Path[0] == '\0');
	Check("from its own file", boom >= 0 && data->StartSample(boom) && data->CurrentSampleSize == 400);
	data->ClearCurrentSample();
	delete data;
	Platform::FindFirstHandler = nullptr;
	Platform::FindNextHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
	Library::Clear();
}

void TestMouse()
{
	// Two frames of 4 x 2: the first run-length (a pixel 5, two clear, a
	// pixel 6; then four clear), the second plain.
	std::vector<unsigned char> file(8 + 2 * 0x18);
	auto word = [&](std::size_t at, int value) {
		file[at] = static_cast<unsigned char>(value & 0xFF);
		file[at + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
	};
	word(2, 4);
	word(4, 2);
	word(6, 2);
	std::size_t const packed = file.size();
	unsigned char const lines[] = {6, 0, 5, 0, 2, 6, 4, 0, 0, 4};
	file.insert(file.end(), lines, lines + sizeof lines);
	std::size_t const plainAt = file.size();
	for (int i = 1; i <= 8; ++i) {
		file.push_back(static_cast<unsigned char>(i));
	}
	for (int frame = 0; frame < 2; ++frame) {
		std::size_t const header = 8 + static_cast<std::size_t>(frame) * 0x18;
		word(header + 4, 4);
		word(header + 6, 2);
		file[header + 8] = frame == 0 ? 3 : 1;
		int const offset = static_cast<int>(frame == 0 ? packed : plainAt);
		std::memcpy(&file[header + 0x14], &offset, 4);
	}
	auto load = [&]() {
		void * const block = ::operator new(file.size());
		std::memcpy(block, file.data(), file.size());
		return static_cast<SHPStruct *>(block);
	};
	Library::Clear();
	SHPStruct * const kept = load();
	bool allocated = false;
	Check("gamemd: as loaded", Library::Gamma1::Unpack_Mouse_Shape(kept, allocated) == kept && !allocated);
	::operator delete(kept);
	Library::Select(Library::Id::Gamma1);
	SHPStruct * const loaded = load();
	allocated = true;
	SHPStruct * const shape = Library::Gamma1::Unpack_Mouse_Shape(loaded, allocated);
	Check("a new block", shape != nullptr && allocated && !shape->HasCompression(0) && !shape->HasCompression(1));
	unsigned char const * const first = shape->GetPixels(0);
	unsigned char const want[8] = {5, 0, 0, 6, 0, 0, 0, 0};
	Check("the runs opened out", first != nullptr && std::memcmp(first, want, 8) == 0);
	unsigned char const * const second = shape->GetPixels(1);
	unsigned char const plain[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	Check("a plain frame copied", second != nullptr && std::memcmp(second, plain, 8) == 0);
	Check("the transparency bit kept", shape->HasTransparency(0) && shape->HasTransparency(1));
	SHPStruct * const again = Library::Gamma1::Unpack_Mouse_Shape(shape, allocated);
	Check("an unpacked shape stays", again == shape);
	::operator delete(shape);
	Library::Clear();
}

void TestElectrocuted()
{
	AnimTypeClass * const zap = new AnimTypeClass("G1ZAP"); // kept: registered
	CCINIClass rules;
	rules.WriteString("AudioVisual", "InfantryElectrocuted", "G1ZAP");
	CCINIClass map;
	CCINIClass * const before = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	Library::Clear();
	Library::Gamma1::Read_Electrocuted(&rules);
	Check("gamemd: the second animation", Library::Gamma1::Infantry_Electrocuted() == nullptr);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Read_Electrocuted(&rules);
	Library::Gamma1::Read_Electrocuted(&map);
	Check("the rules' animation", Library::Gamma1::Infantry_Electrocuted() == zap);
	CCINIClass bare;
	CCINIClass::INI_Rules = &bare;
	Library::Gamma1::Read_Electrocuted(&bare);
	Check("no ELECTRO: gamemd's", Library::Gamma1::Infantry_Electrocuted() == nullptr);
	AnimTypeClass * const electro = new AnimTypeClass("ELECTRO");
	Library::Gamma1::Read_Electrocuted(&bare);
	Check("ELECTRO", Library::Gamma1::Infantry_Electrocuted() == electro);
	CCINIClass::INI_Rules = before;
	Library::Clear();
}

void TestMedians()
{
	INIClass plain;
	INIClass given;
	given.WriteString("General", "Medians", "5");
	Library::Clear();
	Check("gamemd: -1", Library::Gamma1::Theater_Medians(1, plain, -1) == -1);
	Library::Select(Library::Id::Gamma1);
	Check("snow: 71", Library::Gamma1::Theater_Medians(1, plain, -1) == 71);
	Check("snow, given", Library::Gamma1::Theater_Medians(1, given, 5) == 5);
	Check("temperate", Library::Gamma1::Theater_Medians(0, plain, -1) == -1);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	std::filesystem::path const before = std::filesystem::current_path();
	std::filesystem::path const dir = std::filesystem::temp_directory_path() / "openyr_gamma1_files_test";
	std::filesystem::remove_all(dir);
	std::filesystem::create_directories(dir);
	std::filesystem::current_path(dir);
	TestNoString();
	TestIncludes();
	TestLists();
	TestLooseSamples();
	TestMouse();
	TestElectrocuted();
	TestMedians();
	std::filesystem::current_path(before);
	std::filesystem::remove_all(dir);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
