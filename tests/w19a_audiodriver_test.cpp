// The mixer's device drivers and the sample reader of the audio index
// (wave 19a, foundation): a driver opened into a node and closed again,
// a device closed (out of its ring) or discarded, the mixer stopped with
// its devices and drivers; a sample started from the bag or from a .wav
// file of its own, and read.
//
// Expected values by hand from the disassembly. The drivers are tables of
// the test's functions that count what they are asked; the devices'
// channels are made by AudioDeviceTag::AddNewChannels with a channel
// driver of the test's. The bag is a RawFileClass whose Seek and
// ReadBytes the test scripts; the sample's own .wav files are real files
// written into the working directory and removed again.
// VERIFIES 0x402AF0
// VERIFIES 0x402B80
// VERIFIES 0x4033C0
// VERIFIES 0x402EF0
// VERIFIES 0x402990
// VERIFIES 0x4016F0
// VERIFIES 0x4018C0
#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "file/rawfileclass.h"

#include <cstdio>
#include <cstring>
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

// The device driver's functions.
int openAnswer = 0;
std::vector<AudioDriverNodeTag *> openedNodes;
std::vector<AudioDriverNodeTag *> closedNodes;
std::vector<AudioDeviceTag *> stoppedDevices;

AudioDeviceDriverTag MakeDeviceDriver(unsigned flags)
{
	AudioDeviceDriverTag driver;
	driver.Flags = flags;
	driver.Open = [](AudioDriverNodeTag * node) {
		openedNodes.push_back(node);
		return openAnswer;
	};
	driver.Close = [](AudioDriverNodeTag * node) { closedNodes.push_back(node); };
	driver.StopDevice = [](AudioDeviceTag * device) { stoppedDevices.push_back(device); };
	return driver;
}

// The channel driver: channels open and are counted when closed.
int channelsClosed = 0;

AudioDriverTag MakeChannelDriver()
{
	AudioDriverTag driver;
	driver.Open = [](AudioChannelTag *) { return 0; };
	driver.Close = [](AudioChannelTag *) {
		++channelsClosed;
		return 0;
	};
	driver.Lock = [](AudioChannelTag *) {};
	driver.Unlock = [](AudioChannelTag *) {};
	driver.Stop = [](AudioChannelTag *) {};
	return driver;
}

AudioDriverTag channelDriver = MakeChannelDriver();

// A device on `node` in slot `index` with `channels` channels.
AudioDeviceTag * MakeDevice(AudioDriverNodeTag * node, int index, int channels)
{
	AudioDeviceTag * const device = new AudioDeviceTag;
	device->InitNode();
	device->Channels.InitHead();
	device->ChannelDriver = &channelDriver;
	device->unknown_F4 = 10;
	device->AddNewChannels(channels);
	device->Node = node;
	device->NodeIndex = index;
	node->Devices[index] = device;
	++node->DeviceCount;
	return device;
}

void TestDrivers()
{
	Audio::StartMixer();
	Audio::unknown_87DE28 = 0;

	// Opened: a node on the driver, at the end of the ring, State bit 0;
	// flag 2 sets the word at 0x87DE28.
	AudioDeviceDriverTag plain = MakeDeviceDriver(0);
	plain.State = 0x10;
	AudioDriverNodeTag * const first = Audio::OpenDriver(&plain);
	Check("open: a node", first != nullptr && first->Driver == &plain && first->DeviceCount == 0
		&& first->Opened == 0 && first->Devices[0] == nullptr);
	Check("open: Open asked with the node", openedNodes == std::vector<AudioDriverNodeTag *>{first});
	Check("open: State bit 0", plain.State == 0x11);
	Check("open: in the ring", Audio::Drivers.Count() == 1 && AudioListNode::First(&Audio::Drivers) == first);
	Check("open: no flag 2, the word untouched", Audio::unknown_87DE28 == 0);
	AudioDeviceDriverTag flagged = MakeDeviceDriver(2);
	AudioDriverNodeTag * const second = Audio::OpenDriver(&flagged);
	Check("open: flag 2 sets the word", second != nullptr && Audio::unknown_87DE28 == 1 && Audio::Drivers.Count() == 2
		&& AudioListNode::Next_(first) == second);

	// Failed: Close asked with the node, State bit 0 taken off, nothing
	// kept.
	AudioDeviceDriverTag failing = MakeDeviceDriver(2);
	failing.State = 0x21;
	openAnswer = 3;
	openedNodes.clear();
	closedNodes.clear();
	Audio::unknown_87DE28 = 0;
	Check("open failed: null", Audio::OpenDriver(&failing) == nullptr);
	Check("open failed: closed with the node it opened", openedNodes.size() == 1 && closedNodes == openedNodes);
	Check("open failed: State bit 0 off, the ring and word as they were", failing.State == 0x20
		&& Audio::Drivers.Count() == 2 && Audio::unknown_87DE28 == 0);
	openAnswer = 0;

	// CloseDriver: out of the ring, closed, State bit 0 off, the word 0.
	Audio::unknown_87DE28 = 1;
	closedNodes.clear();
	Audio::CloseDriver(second);
	Check("close driver: closed, out", closedNodes == std::vector<AudioDriverNodeTag *>{second}
		&& Audio::Drivers.Count() == 1 && flagged.State == 0 && Audio::unknown_87DE28 == 0);

	// A device closed: out of the devices' ring, its channels freed, its
	// driver told, its slot cleared, the count one less.
	AudioDeviceTag * const device = MakeDevice(first, 3, 2);
	Audio::Devices.AddTail(device);
	first->DeviceCount = 2;
	channelsClosed = 0;
	stoppedDevices.clear();
	device->Close();
	Check("device close: out of the ring, not busy", Audio::Devices.Count() == 0 && Audio::MixerBusy == 0);
	Check("device close: two channels freed", channelsClosed == 2);
	Check("device close: the driver told", stoppedDevices == std::vector<AudioDeviceTag *>{device});
	Check("device close: slot cleared, count 1", first->Devices[3] == nullptr && first->DeviceCount == 1);

	// Discarded: the same without the ring; the count stays at 0.
	AudioDeviceTag * const lone = MakeDevice(first, 0, 1);
	first->DeviceCount = 0;
	channelsClosed = 0;
	stoppedDevices.clear();
	lone->Discard();
	Check("device discard: freed, told, cleared, count held at 0", channelsClosed == 1
		&& stoppedDevices == std::vector<AudioDeviceTag *>{lone} && first->Devices[0] == nullptr && first->DeviceCount == 0);

	// StopMixer: nothing while the mixer is not started.
	AudioDeviceTag * const a = MakeDevice(first, 1, 1);
	Audio::Devices.AddTail(a);
	Audio::MixerStarted = 0;
	stoppedDevices.clear();
	Audio::StopMixer();
	Check("stop mixer, not started: nothing", Audio::Devices.Count() == 1 && stoppedDevices.empty()
		&& Audio::Drivers.Count() == 1);

	// Started: every device and every driver node goes.
	Audio::MixerStarted = 1;
	AudioDeviceDriverTag other = MakeDeviceDriver(2);
	AudioDriverNodeTag * const third = Audio::OpenDriver(&other);
	AudioDeviceTag * const b = MakeDevice(third, 2, 3);
	Audio::Devices.AddTail(b);
	channelsClosed = 0;
	closedNodes.clear();
	Audio::StopMixer();
	Check("stop mixer: devices told in order", stoppedDevices == std::vector<AudioDeviceTag *>{a, b});
	Check("stop mixer: four channels freed", channelsClosed == 4);
	Check("stop mixer: drivers closed in order", closedNodes == std::vector<AudioDriverNodeTag *>{first, third});
	Check("stop mixer: rings empty, stopped", Audio::Devices.Count() == 0 && Audio::Drivers.Count() == 0
		&& Audio::MixerStarted == 0 && Audio::MixerBusy == 0 && Audio::unknown_87DE28 == 0);
	Check("stop mixer: State bit 0 off", (plain.State & 1u) == 0 && (other.State & 1u) == 0);
}

// The bag: Seek answers SeekAnswer (the offset asked when -1); ReadBytes
// fills with 'b' and answers ReadAnswer (the count asked when -2).
class Bag : public RawFileClass
{
public:
	Bag() : RawFileClass(nullptr) {}
	int Seek(int offset, FileSeekMode mode) override
	{
		Seeks.push_back(offset);
		Modes.push_back(static_cast<int>(mode));
		return SeekAnswer == -1 ? offset : SeekAnswer;
	}
	int ReadBytes(void * buffer, int count) override
	{
		Reads.push_back(count);
		int const answer = ReadAnswer == -2 ? count : ReadAnswer;
		if (answer > 0) {
			std::memset(buffer, 'b', static_cast<std::size_t>(answer));
		}
		return answer;
	}
	std::vector<int> Seeks;
	std::vector<int> Modes;
	std::vector<int> Reads;
	int SeekAnswer = -1;
	int ReadAnswer = -2;
};

int destroyed = 0;

class Counted : public RawFileClass
{
public:
	Counted() : RawFileClass(nullptr) {}
	~Counted() override { ++destroyed; }
};

void Put16(std::vector<unsigned char> & bytes, unsigned value)
{
	bytes.push_back(static_cast<unsigned char>(value));
	bytes.push_back(static_cast<unsigned char>(value >> 8));
}

void Put32(std::vector<unsigned char> & bytes, unsigned value)
{
	Put16(bytes, value & 0xFFFF);
	Put16(bytes, value >> 16);
}

// A PCM .wav file: `channels`, `bits`, `rate`, the data bytes 1, 2, 3 ...
void WriteWav(char const * name, unsigned channels, unsigned bits, unsigned rate, unsigned dataBytes)
{
	std::vector<unsigned char> bytes;
	bytes.insert(bytes.end(), {'R', 'I', 'F', 'F'});
	Put32(bytes, 36 + dataBytes);
	bytes.insert(bytes.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
	Put32(bytes, 16);
	Put16(bytes, 1);
	Put16(bytes, channels);
	Put32(bytes, rate);
	Put32(bytes, rate * channels * bits / 8);
	Put16(bytes, channels * bits / 8);
	Put16(bytes, bits);
	bytes.insert(bytes.end(), {'d', 'a', 't', 'a'});
	Put32(bytes, dataBytes);
	for (unsigned i = 0; i < dataBytes; ++i) {
		bytes.push_back(static_cast<unsigned char>(i + 1));
	}
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fwrite(bytes.data(), 1, bytes.size(), file);
		std::fclose(file);
	}
}

void TestSamples()
{
	AudioIDXEntry entries[2] = {};
	std::strcpy(entries[0].Name, "w19asnd");
	entries[0].Offset = 100;
	entries[0].Size = 40;
	entries[0].Flags = 9;
	entries[0].SampleRate = 11025;
	std::strcpy(entries[1].Name, "w19aempty");
	entries[1].Offset = 0;
	entries[1].Size = 0;
	AudioIDXData data;
	data.Samples = entries;
	data.SampleCount = 2;
	Bag * const bag = new Bag;
	data.BagFile = bag;

	// From the bag: the old sample file deleted, the bag seeked to the
	// entry, its size left to read.
	data.ExternalFile = new Counted;
	destroyed = 0;
	Check("start: from the bag", data.StartSample(0));
	Check("start: the old file deleted", destroyed == 1 && data.ExternalFile == nullptr);
	Check("start: the bag at the offset", bag->Seeks == std::vector<int>{100} && bag->Modes == std::vector<int>{0}
		&& data.CurrentSampleFile == bag && data.CurrentSampleSize == 40);
	bag->SeekAnswer = 99;
	Check("start: a seek that does not land: false, the bag kept", !data.StartSample(0)
		&& data.CurrentSampleFile == bag && data.CurrentSampleSize == 40);
	bag->SeekAnswer = -1;
	Check("start: an empty entry: false", !data.StartSample(1) && data.CurrentSampleFile == bag
		&& data.CurrentSampleSize == 0);

	// Reading: no more than what is left; a failed read reads nothing.
	data.StartSample(0);
	char buffer[64] = {};
	bag->Reads.clear();
	Check("read: 40 of 64", data.ReadSample(buffer, 64) == 40 && bag->Reads == std::vector<int>{40}
		&& data.CurrentSampleSize == 0 && buffer[39] == 'b' && buffer[40] == '\0');
	Check("read: nothing left, nothing asked", data.ReadSample(buffer, 64) == 0 && bag->Reads.size() == 1);
	data.CurrentSampleSize = 30;
	bag->ReadAnswer = 12;
	Check("read: a short read", data.ReadSample(buffer, 20) == 12 && bag->Reads.back() == 20 && data.CurrentSampleSize == 18);
	bag->ReadAnswer = -5;
	Check("read: a failed read", data.ReadSample(buffer, 20) == 0 && data.CurrentSampleSize == 18);
	bag->ReadAnswer = -2;
	Check("read: a size below 1", data.ReadSample(buffer, -4) == 0 && data.CurrentSampleSize == 18 && bag->Reads.size() == 3);
	data.CurrentSampleFile = nullptr;
	Check("read: no file", data.ReadSample(buffer, 8) == 0 && data.CurrentSampleSize == 18);

	// With PathFound: the sample's own file when it is there and is a
	// .wav file; the bag otherwise.
	data.PathFound = 1;
	std::remove("w19asnd.wav");
	Check("start: no file of its own, the bag", data.StartSample(0) && data.ExternalFile == nullptr
		&& data.CurrentSampleFile == bag && entries[0].Flags == 9);
	WriteWav("w19asnd.wav", 2, 16, 22050, 8);
	bag->SeekAnswer = 7; // the bag's answer does not matter now
	Check("start: its own file", data.StartSample(0));
	Check("start: read from it", data.ExternalFile != nullptr && data.CurrentSampleFile == data.ExternalFile
		&& data.CurrentSampleSize == 8);
	Check("start: stereo 16-bit: flags 7, the rate", entries[0].Flags == 7 && entries[0].SampleRate == 22050);
	std::memset(buffer, 0, sizeof(buffer));
	Check("start: the data read", data.ReadSample(buffer, 64) == 8 && buffer[0] == 1 && buffer[7] == 8
		&& data.CurrentSampleSize == 0);
	data.ClearCurrentSample();
	WriteWav("w19asnd.wav", 1, 8, 8000, 4);
	bag->SeekAnswer = -1;
	Check("start: mono 8-bit: flags 2", data.StartSample(0) && entries[0].Flags == 2 && entries[0].SampleRate == 8000
		&& data.CurrentSampleSize == 4);
	data.ClearCurrentSample();
	// Not a .wav file: deleted, the bag's answer.
	std::FILE * const junk = std::fopen("w19asnd.wav", "wb");
	if (junk != nullptr) {
		std::fputs("not a wave file at all", junk);
		std::fclose(junk);
	}
	entries[0].Flags = 9;
	bag->SeekAnswer = 3;
	Check("start: not a .wav file: the bag's false", !data.StartSample(0) && data.ExternalFile == nullptr
		&& data.CurrentSampleFile == bag && data.CurrentSampleSize == 40 && entries[0].Flags == 9);
	std::remove("w19asnd.wav");

	data.Samples = nullptr; // the test's
}

} // namespace

int main()
{
	TestDrivers();
	TestSamples();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_audiodriver: all passed\n");
	return 0;
}
