// VocClass's reading of sound(md).ini (wave 18, lower range).

#include "audio/vocclass.h"

#include "audio/audioidxdata.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fpu.h"

#include <cstdlib>
#include <cstring>

int VocClass::DefaultPriority = 2;         // 0x8464B0
float VocClass::DefaultVolume = 80.0f;     // 0x8464B4
float VocClass::DefaultMinVolume = 20.0f;  // 0x8464B8
unsigned VocClass::DefaultType = 0x20;     // 0x8464BC
int VocClass::DefaultRange = 10;           // 0x8464C0
int VocClass::DefaultLimit = 5;            // 0x8464C4
unsigned VocClass::DefaultControl = 0;     // 0xB1D3B0

namespace {

char const Separators[] = " \t\n"; // 0x846570
char const Empty[] = "";           // 0x889F64
double const Percent = static_cast<double>(0.01f); // the float at 0x7EAAE0

// The keywords of `buffer` (split on Separators) or-ed into `*value` by
// `parse`: `*value` is `start` once there is a first keyword and stays
// as it was when there is none.
template<class Parse>
void ParseWords(char * buffer, unsigned * value, unsigned start, Parse parse)
{
	char * word = std::strtok(buffer, Separators); // 0x7C9CC2
	if (word == nullptr) {
		return;
	}
	*value = start;
	for (; word != nullptr; word = std::strtok(nullptr, Separators)) {
		parse(value, word);
	}
}

// One or two numbers (atoi, 0x7C9BFD) of `buffer`: the second is the
// first when there is no second, both 0 when there is none.
void ReadPair(char * buffer, int * first, int * second)
{
	char * word = std::strtok(buffer, Separators);
	*first = 0;
	if (word != nullptr) {
		*first = std::atoi(word);
		word = std::strtok(nullptr, Separators);
	}
	*second = word != nullptr ? std::atoi(word) : *first;
}

} // namespace

// gamemd 0x750440 VocClass::ReadINI(INIClass &) (?)
bool VocClass::ReadINI(INIClass & ini)
{
	ini.Reset(); // 0x526B00
	if (EventClass == nullptr || ini.GetSection(EventClass->GetName()) == nullptr) { // +0x00; 0x405170; 0x526810
		return false;
	}
	// The section name, asked for again before every read (the
	// description is never null here).
	auto section = [this] { return EventClass != nullptr ? EventClass->GetName() : "Invalid Voc"; }; // 0x846574
	char buffer[0x800];

	ini.ReadString(section(), "Sounds", Empty, buffer, sizeof(buffer)); // 0x528A10
	for (char * name = std::strtok(buffer, Separators); name != nullptr; name = std::strtok(nullptr, Separators)) {
		EventClass->AddSample(name); // 0x4064A0
	}

	// Volume: the percentage times the float 0.01, above 1 cut to 1, at 0
	// or below (or not a number) 0, times 0x4000 (the float at 0x7EF38C)
	// and truncated.
	double volume = FPU::Chop_Multiply(ini.ReadDouble(section(), "Volume", static_cast<double>(DefaultVolume)), Percent); // 0x5283D0
	if (volume > 1.0) { // 0x7E1718
		volume = 1.0;
	} else if (!(volume > 0.0)) {
		volume = 0.0;
	}
	EventClass->SetVolume(FPU::Ftol(FPU::Chop_Multiply(volume, 16384.0))); // 0x406550

	EventClass->SetVShift(ini.ReadInteger(section(), "VShift", 0)); // 0x5276D0; 0x406620

	// MinVolume: as a float (fsts); the test against 1 is the double's, the
	// one against 0 the float's.
	double const minimum = FPU::Chop_Multiply(ini.ReadDouble(section(), "MinVolume", static_cast<double>(DefaultMinVolume)),
		Percent);
	float minimumFloat = FPU::Chop_To_Float(minimum);
	if (minimum > 1.0) {
		minimumFloat = 1.0f;
	} else if (!(minimumFloat > 0.0f)) {
		minimumFloat = 0.0f;
	}
	EventClass->SetMinVolume(minimumFloat); // 0x4065F0

	ini.ReadString(section(), "Priority", "NORMAL", buffer, sizeof(buffer));
	int priority = DefaultPriority;
	AudioEventClassTag::ParsePriority(buffer, &priority); // 0x4067D0
	EventClass->SetPriority(priority); // 0x406540

	EventClass->SetAttack(ini.ReadInteger(section(), "Attack", 0)); // 0x406520
	EventClass->SetDecay(ini.ReadInteger(section(), "Decay", 0));   // 0x406530

	ini.ReadString(section(), "Control", Empty, buffer, sizeof(buffer));
	unsigned control = DefaultControl;
	ParseWords(buffer, &control, 0, AudioEventClassTag::ParseControl); // 0x406820
	EventClass->SetControl(control); // 0x406570

	ini.ReadString(section(), "Type", Empty, buffer, sizeof(buffer));
	unsigned type = DefaultType;
	ParseWords(buffer, &type, 0x20, AudioEventClassTag::ParseType); // 0x406870
	EventClass->SetType(type); // 0x4065C0

	EventClass->SetLimit(ini.ReadInteger(section(), "Limit", DefaultLimit)); // 0x4065D0
	EventClass->SetLoop(ini.ReadInteger(section(), "Loop", 0));             // 0x406640
	EventClass->SetRange(ini.ReadInteger(section(), "Range", DefaultRange)); // 0x4065E0

	int first = 0;
	int second = 0;
	ini.ReadString(section(), "Delay", Empty, buffer, sizeof(buffer));
	ReadPair(buffer, &first, &second);
	EventClass->SetDelay(first, second); // 0x406600
	ini.ReadString(section(), "FShift", Empty, buffer, sizeof(buffer));
	ReadPair(buffer, &first, &second);
	EventClass->SetFDelta(first, second); // 0x406610
	return true;
}

// gamemd 0x7510D0 VocClass::ReadSoundList(INIClass *) (?)
void VocClass::ReadSoundList(INIClass * ini)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): WAV files in the MIX files.
		Library::Gamma1::Add_Mix_Samples(AudioIDXData::Instance, ini);
	}
	TrackedList.InitHead(); // 0xB1D320; 0x4072C0
	// The pool before is not given back (as in the executable).
	TrackedPool = AudioPoolTag::Create(200, 0x3C); // 0x4074D0
	TrackedCount = 0;
	TrackedPeak = 0;

	char buffer[0x800];
	if (ini->GetSection("Defaults") != nullptr) { // 0x84658C
		// fstps: each read stored as a float.
		DefaultVolume = FPU::Chop_To_Float(ini->ReadDouble("Defaults", "Volume", static_cast<double>(DefaultVolume)));
		DefaultMinVolume = FPU::Chop_To_Float(ini->ReadDouble("Defaults", "MinVolume",
			static_cast<double>(DefaultMinVolume)));
		ini->ReadString("Defaults", "Priority", "NORMAL", buffer, sizeof(buffer));
		AudioEventClassTag::ParsePriority(buffer, &DefaultPriority);
		ini->ReadString("Defaults", "Control", Empty, buffer, sizeof(buffer));
		ParseWords(buffer, &DefaultControl, 0, AudioEventClassTag::ParseControl);
		ini->ReadString("Defaults", "Type", Empty, buffer, sizeof(buffer));
		ParseWords(buffer, &DefaultType, 0x20, AudioEventClassTag::ParseType);
		DefaultLimit = ini->ReadInteger("Defaults", "Limit", DefaultLimit);
		DefaultRange = ini->ReadInteger("Defaults", "Range", DefaultRange);
	}

	if (ini->GetSection("SoundList") == nullptr) { // 0x846580
		return;
	}
	int const count = ini->GetKeyCount("SoundList"); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		if (ini->ReadString("SoundList", ini->GetKeyName("SoundList", i), Empty, name, sizeof(name)) == 0) { // 0x526CC0
			continue;
		}
		// FindIndex (in line, _stricmp 0x7C8D20); a new sound is the
		// constructor's work in line (operator new 0x7C8E17).
		int const index = FindIndex(name);
		VocClass * const sound = index != -1 ? Array.Items[index] : new VocClass(name);
		sound->ReadINI(*ini);
	}
}
