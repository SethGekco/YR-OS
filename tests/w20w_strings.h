#pragma once

// A string table of the given labels and texts for the online code's
// tests (wave 20a, WOL pass; w19n_wolcommands_test's loader): installed for
// the scope's life, labels not given read "MISSING:'label'".
#include "text/stringtable.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace W20wStrings {

struct Scope
{
	explicit Scope(std::vector<std::pair<char const *, char16_t const *>> entries)
	{
		std::sort(entries.begin(), entries.end(), [](auto const & a, auto const & b) {
			std::string x = a.first;
			std::string y = b.first;
			for (char & c : x) {
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
			for (char & c : y) {
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
			return x < y;
		});
		int const count = static_cast<int>(entries.size());
		Labels.resize(static_cast<std::size_t>(count) + 1);
		Values.resize(static_cast<std::size_t>(count) + 1, nullptr);
		Extra.resize(static_cast<std::size_t>(count) + 1, nullptr);
		for (int i = 0; i < count; ++i) {
			std::size_t const at = static_cast<std::size_t>(i);
			std::memset(&Labels[at], 0, sizeof(CSFLabel));
			std::strcpy(Labels[at].Name, entries[at].first);
			Labels[at].NumValues = 1;
			Labels[at].FirstValueIndex = i;
			Texts.emplace_back(entries[at].second);
		}
		for (int i = 0; i < count; ++i) {
			Values[static_cast<std::size_t>(i)] = reinterpret_cast<WideChar *>(Texts[static_cast<std::size_t>(i)].data());
		}
		StringTable::Labels = Labels.data();
		StringTable::Values = Values.data();
		StringTable::ExtraValues = Extra.data();
		StringTable::LabelCount = count;
		StringTable::ValueCount = count;
		StringTable::IsLoaded = true;
	}

	~Scope()
	{
		StringTable::Labels = nullptr;
		StringTable::Values = nullptr;
		StringTable::ExtraValues = nullptr;
		StringTable::LabelCount = 0;
		StringTable::ValueCount = 0;
		StringTable::IsLoaded = false;
	}

	Scope(Scope const &) = delete;
	Scope & operator=(Scope const &) = delete;

	std::vector<CSFLabel> Labels;
	std::vector<WideChar *> Values;
	std::vector<char *> Extra;
	std::vector<std::u16string> Texts;
};

} // namespace W20wStrings
