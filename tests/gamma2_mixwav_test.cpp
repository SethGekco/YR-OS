// Library Gamma 2 (Ares 0.2): WAV files in the MIX files, as soundmd.ini's
// sounds name them.

#include "w12n_common.h"

#include "audio/audioidxdata.h"
#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "runtime/crc.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W12n;

namespace {

void Put(std::string & text, unsigned value, int size)
{
	for (int i = 0; i < size; ++i) {
		text.push_back(static_cast<char>((value >> (8 * i)) & 0xFF));
	}
}

std::string Wav(int channels, int rate, int bits, int bytes)
{
	std::string text = "RIFF";
	Put(text, static_cast<unsigned>(36 + bytes), 4);
	text += "WAVEfmt ";
	Put(text, 16, 4);
	Put(text, 1, 2);
	Put(text, static_cast<unsigned>(channels), 2);
	Put(text, static_cast<unsigned>(rate), 4);
	Put(text, static_cast<unsigned>(rate * channels * bits / 8), 4);
	Put(text, static_cast<unsigned>(channels * bits / 8), 2);
	Put(text, static_cast<unsigned>(bits), 2);
	text += "data";
	Put(text, static_cast<unsigned>(bytes), 4);
	text.append(static_cast<std::size_t>(bytes), '\0');
	return text;
}

void Write(char const * name, std::string const & text)
{
	std::FILE * const out = std::fopen(name, "wb");
	std::fwrite(text.data(), 1, text.size(), out);
	std::fclose(out);
}

// An archive of the old format holding one file.
void Write_Mix(char const * mix, char const * name, std::string const & body)
{
	std::string upper(name);
	for (char & c : upper) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	CRCEngine crc;
	unsigned const id = crc(upper.data(), static_cast<int>(upper.size()));
	std::string text;
	Put(text, 1, 2);
	Put(text, static_cast<unsigned>(body.size()), 4);
	Put(text, id, 4);
	Put(text, 0, 4);
	Put(text, static_cast<unsigned>(body.size()), 4);
	text += body;
	Write(mix, text);
}

AudioIDXData * Make_Index()
{
	AudioIDXData * const data = new AudioIDXData();
	data->Samples = static_cast<AudioIDXEntry *>(::operator new(sizeof(AudioIDXEntry)));
	std::memset(data->Samples, 0, sizeof(AudioIDXEntry));
	std::strcpy(data->Samples[0].Name, "G2BAGGED");
	data->Samples[0].Size = 20;
	data->SampleCount = 1;
	data->BagFile = new RawFileClass("g2audio.bag");
	data->BagFile->Open(FileAccessMode::Read);
	return data;
}

void TestMixSamples()
{
	std::remove("g2mixed.wav");
	Write("g2audio.bag", std::string(64, '\0'));
	Write_Mix("g2sounds.mix", "g2mixed.wav", Wav(2, 22050, 16, 300));
	Game::RequiredCD = -2; // the archives' CD check asks for no disc
	MixFileClass * const mix = new MixFileClass("g2sounds.mix", nullptr);
	CCFileClass probe("g2mixed.wav");
	Check("the archive holds it", probe.Exists(false));

	CCINIClass sounds;
	sounds.WriteString("SoundList", "0", "G2Sound");
	sounds.WriteString("SoundList", "1", "G2Other");
	sounds.WriteString("G2Sound", "Sounds", "$g2mixed  g2bagged\tg2nothere #G2MIXED");
	sounds.WriteString("G2Other", "Sounds", "g2waytoolongsamplename");

	Library::Clear();
	AudioIDXData * const plain = Make_Index();
	Library::Gamma1::Add_Mix_Samples(plain, &sounds);
	Check("gamemd: the bag only", plain->SampleCount == 1 && plain->PathFound == 0);
	delete plain;

	Library::Select(Library::Id::Gamma1);
	AudioIDXData * const first = Make_Index();
	Library::Gamma1::Add_Mix_Samples(first, &sounds);
	Check("gamma1: the bag only", first->SampleCount == 1 && first->PathFound == 0);
	delete first;

	Library::Select(Library::Id::Gamma2);
	AudioIDXData * const data = Make_Index();
	Library::Gamma1::Add_Mix_Samples(data, &sounds);
	int const mixed = data->FindSampleIndex("G2MIXED");
	Check("gamma2: the MIX's sample added once", data->SampleCount == 2 && mixed >= 0
		&& data->FindSampleIndex("G2BAGGED") >= 0 && data->FindSampleIndex("G2NOTHERE") == -1);
	Check("its format", mixed >= 0 && data->Samples[mixed].Flags == 7 && data->Samples[mixed].SampleRate == 22050
		&& data->Samples[mixed].Size == 300);
	Check("played as a loose file", data->PathFound == 1 && data->Path[0] == '\0');
	Check("asked for through the MIX files", Library::Gamma1::Mix_Sample("g2mixed")
		&& !Library::Gamma1::Mix_Sample("G2BAGGED") && !Library::Gamma1::Mix_Sample(nullptr));
	Check("started from the archive", mixed >= 0 && data->StartSample(mixed) && data->CurrentSampleSize == 300);
	data->ClearCurrentSample();
	delete data;

	Library::Clear();
	Check("cleared: not asked", !Library::Gamma1::Mix_Sample("g2mixed"));
	delete mix;
	std::remove("g2sounds.mix");
	std::remove("g2audio.bag");
}

} // namespace

int main()
{
	TestMixSamples();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
