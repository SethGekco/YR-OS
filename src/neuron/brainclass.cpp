// BrainClass's list handling and its part of a save (wave 18, lower
// range).

#include "neuron/neuronclass.h"

#include "platform/com.h"
#include "runtime/fixes.h"

// gamemd 0x43A670 BrainClass::Clear() (?)
void BrainClass::Clear()
{
	int const count = Neurons.Count; // +0x14, read once
	for (int i = 0; i < count; ++i) {
		NeuronClass * const neuron = Neurons.Items[i]; // +0x08
		if (neuron != nullptr) {
			delete neuron; // slot 8 with 1, the deleting destructor
		}
		Neurons.Items[i] = nullptr;
	}
	Neurons.Clear(); // slot 3
}

// gamemd 0x43A6B0 BrainClass::Reset(int, int) (?)
void BrainClass::Reset(int first, int limit)
{
	Clear(); // the same loop and slot 3, in line
	unknown_1C = first; // +0x1C
	MaxNeurons = limit; // +0x20
}

// gamemd 0x43A700 BrainClass::AddNeuron(NeuronClass *) (?)
bool BrainClass::AddNeuron(NeuronClass * neuron)
{
	if (MaxNeurons <= Neurons.Count) { // +0x20, +0x14
		return false;
	}
	Neurons.AddItem(neuron); // in line; its answer not asked
	neuron->unknown_ptr_2C = this; // +0x2C
	return true;
}

// gamemd 0x43A7E0 BrainClass::Load(IStream *) (?)
long BrainClass::Load(IStream * stream)
{
	if (stream == nullptr) {
		return static_cast<long>(static_cast<int>(0x80004003u)); // E_POINTER
	}
	int count = 0;
	long result = stream->Read(&count, 4, nullptr); // slot 3
	if (result < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		// operator new (0x7C8E17) of 0x38 bytes, then the constructor in
		// line (0x410170 and the neuron's own part); E_OUTOFMEMORY
		// (0x8007000E) for a null block, which C++'s new does not answer.
		NeuronClass * const neuron = new NeuronClass();
		result = neuron->Load(stream); // slot 5
		if (result < 0) {
			return result;
		}
		AddNeuron(neuron); // in line
	}
	return 0;
}

// gamemd 0x43A770 BrainClass::Save(IStream *, int) (?)
long BrainClass::Save(IStream * stream, int clearDirty)
{
	if (stream == nullptr) {
		return static_cast<long>(static_cast<int>(0x80004003u)); // E_POINTER
	}
	int const count = Neurons.Count; // +0x14
	long result = stream->Write(&count, 4, nullptr); // IStream slot 4
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		NeuronClass * const neuron = Neurons.Items[i]; // +0x08, read each time
		if constexpr (Fixes::Enabled) {
			// FIX BrainSaveNullNeuron: the executable calls a null entry's Save (slot 6) through null and faults; this skips the entry.
			if (neuron == nullptr) {
				continue;
			}
		}
		result = neuron->Save(stream, clearDirty); // slot 6
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return 0;
}
