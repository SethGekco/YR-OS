// yros-setup: gives YR OS's openyr.exe the game's resources (its dialogs,
// menus, strings, icons, cursors and version) from the player's own copy
// of the game. The game asks for them as gamemd does (Game::hInstance).
// The build copies them from re/gamemd-spawn.exe (app/CMakeLists.txt); the
// downloads carry none of the game's files, so this copies them from the
// gamemd.exe in the player's game folder instead, once.
//
//   yros-setup                      the folder this program is in, or else
//                                   the current one
//   yros-setup <game folder>
//   yros-setup <gamemd.exe> <openyr.exe>
//
// openyr.exe gets one more section, .rsrc: gamemd.exe's resource tree as
// it is, each data entry's address moved to the new place. An openyr.exe
// that has resources already is left as it is. Builds for Windows
// (tools/release.sh, mingw-w64) and Linux from this one file; the C++
// standard library only.

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace {

using Bytes = std::vector<unsigned char>;

struct Bad
{
	std::string what;
};

std::uint32_t U32(Bytes const & bytes, std::size_t at)
{
	if (at > bytes.size() || bytes.size() - at < 4) {
		throw Bad{"the file ends early"};
	}
	return static_cast<std::uint32_t>(bytes[at]) | static_cast<std::uint32_t>(bytes[at + 1]) << 8
		| static_cast<std::uint32_t>(bytes[at + 2]) << 16 | static_cast<std::uint32_t>(bytes[at + 3]) << 24;
}

std::uint16_t U16(Bytes const & bytes, std::size_t at)
{
	if (at > bytes.size() || bytes.size() - at < 2) {
		throw Bad{"the file ends early"};
	}
	return static_cast<std::uint16_t>(bytes[at] | bytes[at + 1] << 8);
}

void Put32(Bytes & bytes, std::size_t at, std::uint32_t value)
{
	for (int index = 0; index < 4; ++index) {
		bytes[at + index] = static_cast<unsigned char>(value >> (8 * index));
	}
}

void Put16(Bytes & bytes, std::size_t at, std::uint16_t value)
{
	bytes[at] = static_cast<unsigned char>(value);
	bytes[at + 1] = static_cast<unsigned char>(value >> 8);
}

std::uint32_t Align(std::uint32_t value, std::uint32_t to)
{
	return to == 0 ? value : (value + to - 1) / to * to;
}

struct Section
{
	std::uint32_t VirtualSize;
	std::uint32_t Address;
	std::uint32_t RawSize;
	std::uint32_t RawAt;
};

// A 32-bit Windows executable's headers.
struct Image
{
	Bytes Data;
	std::size_t Optional = 0; // the optional header
	std::size_t Table = 0;    // the section table
	std::uint16_t Count = 0;  // sections
	std::uint32_t SectionAlignment = 0;
	std::uint32_t FileAlignment = 0;
	std::vector<Section> Sections;

	static constexpr std::size_t ResourceEntry = 96 + 2 * 8; // DataDirectory[2], in the optional header

	std::uint32_t Resource_Address() const { return U32(Data, Optional + ResourceEntry); }
	std::uint32_t Resource_Size() const { return U32(Data, Optional + ResourceEntry + 4); }
};

Image Parse(Bytes data, std::string const & name)
{
	Image image;
	image.Data = std::move(data);
	Bytes const & bytes = image.Data;
	if (bytes.size() < 0x40 || bytes[0] != 'M' || bytes[1] != 'Z') {
		throw Bad{name + " is not a Windows program"};
	}
	std::size_t const pe = U32(bytes, 0x3C);
	if (U32(bytes, pe) != 0x00004550) {
		throw Bad{name + " is not a Windows program"};
	}
	std::size_t const coff = pe + 4;
	image.Count = U16(bytes, coff + 2);
	std::uint16_t const optionalSize = U16(bytes, coff + 16);
	image.Optional = coff + 20;
	if (U16(bytes, image.Optional) != 0x10B) {
		throw Bad{name + " is not a 32-bit Windows program"};
	}
	if (optionalSize < Image::ResourceEntry + 8) {
		throw Bad{name + " has no resource entry in its headers"};
	}
	image.SectionAlignment = U32(bytes, image.Optional + 32);
	image.FileAlignment = U32(bytes, image.Optional + 36);
	image.Table = image.Optional + optionalSize;
	for (std::uint16_t index = 0; index < image.Count; ++index) {
		std::size_t const header = image.Table + 40 * index;
		image.Sections.push_back(
			Section{U32(bytes, header + 8), U32(bytes, header + 12), U32(bytes, header + 16), U32(bytes, header + 20)});
	}
	return image;
}

// The bytes at `address` for `length` as the program is loaded: from its
// file, zeros past a section's file data.
Bytes Loaded(Image const & image, std::uint32_t address, std::uint32_t length)
{
	for (Section const & section : image.Sections) {
		std::uint32_t const extent = std::max(section.VirtualSize, section.RawSize);
		if (address < section.Address || address - section.Address >= extent || length > extent - (address - section.Address)) {
			continue;
		}
		Bytes out(length, 0);
		std::uint32_t const from = address - section.Address;
		for (std::uint32_t index = 0; index < length; ++index) {
			std::size_t const at = static_cast<std::size_t>(section.RawAt) + from + index;
			if (from + index < section.RawSize && at < image.Data.size()) {
				out[index] = image.Data[at];
			}
		}
		return out;
	}
	throw Bad{"the game's resources are not where its headers say"};
}

// The game's resource tree: every directory from `at` down, each data
// entry's offset in `entries` (all offsets from the tree's start); `end`
// the end of the furthest data.
void Walk(Bytes const & tree, std::uint32_t base, std::uint32_t at, int depth, std::set<std::uint32_t> & seen,
	std::vector<std::uint32_t> & entries, std::uint32_t & end)
{
	if (depth > 8 || !seen.insert(at).second) {
		throw Bad{"the game's resource tree is damaged"};
	}
	unsigned const count = U16(tree, at + 12) + U16(tree, at + 14);
	for (unsigned index = 0; index < count; ++index) {
		std::size_t const entry = at + 16 + 8 * index;
		std::uint32_t const name = U32(tree, entry);
		std::uint32_t const target = U32(tree, entry + 4);
		if ((name & 0x80000000u) != 0) { // a name: a counted wide string in the tree
			std::uint32_t const text = name & 0x7FFFFFFFu;
			end = std::max<std::uint32_t>(end, text + 2 + 2 * U16(tree, text));
		}
		if ((target & 0x80000000u) != 0) {
			Walk(tree, base, target & 0x7FFFFFFFu, depth + 1, seen, entries, end);
			continue;
		}
		std::uint32_t const address = U32(tree, target);
		std::uint32_t const size = U32(tree, target + 4);
		if (address < base) {
			throw Bad{"the game's resource data lies before its tree"};
		}
		entries.push_back(target);
		end = std::max<std::uint32_t>(end, std::max(target + 16, address - base + size));
	}
	end = std::max<std::uint32_t>(end, at + 16 + 8 * count);
}

// The resource tree of `game`, ready to be placed at `address`.
Bytes Resources(Image const & game, std::uint32_t address)
{
	std::uint32_t const base = game.Resource_Address();
	std::uint32_t const size = game.Resource_Size();
	if (base == 0 || size == 0) {
		throw Bad{"the game's program has no resources"};
	}
	// The rest of the section the tree starts in, cut to as far as the
	// tree reaches (at least the span the headers give).
	std::uint32_t span = size;
	for (Section const & section : game.Sections) {
		std::uint32_t const extent = std::max(section.VirtualSize, section.RawSize);
		if (base >= section.Address && base - section.Address < extent) {
			span = std::max(span, extent - (base - section.Address));
		}
	}
	Bytes tree = Loaded(game, base, span);
	std::set<std::uint32_t> seen;
	std::vector<std::uint32_t> entries;
	std::uint32_t end = size;
	Walk(tree, base, 0, 0, seen, entries, end);
	if (end > tree.size()) {
		throw Bad{"the game's resource data lies past its section"};
	}
	tree.resize(end);
	for (std::uint32_t const entry : entries) {
		Put32(tree, entry, U32(tree, entry) - base + address);
	}
	return tree;
}

// The PE checksum (as imagehlp's CheckSumMappedFile).
std::uint32_t Checksum(Bytes const & bytes, std::size_t skip)
{
	std::uint64_t sum = 0;
	for (std::size_t at = 0; at < bytes.size(); at += 2) {
		if (at == skip || at == skip + 2) {
			continue;
		}
		std::uint32_t word = bytes[at];
		if (at + 1 < bytes.size()) {
			word |= static_cast<std::uint32_t>(bytes[at + 1]) << 8;
		}
		sum += word;
		sum = (sum & 0xFFFF) + (sum >> 16);
	}
	sum = (sum & 0xFFFF) + (sum >> 16);
	return static_cast<std::uint32_t>(sum) + static_cast<std::uint32_t>(bytes.size());
}

// openyr.exe with the game's resources added as a last section.
Bytes With_Resources(Image const & program, Image const & game)
{
	Bytes out = program.Data;
	std::size_t const headersEnd = U32(out, program.Optional + 60); // SizeOfHeaders
	std::size_t firstData = headersEnd;
	std::uint32_t imageEnd = 0;
	for (Section const & section : program.Sections) {
		if (section.RawSize != 0) {
			firstData = std::min<std::size_t>(firstData, section.RawAt);
		}
		imageEnd = std::max(imageEnd, section.Address + std::max(section.VirtualSize, section.RawSize));
	}
	std::size_t const header = program.Table + 40 * program.Count;
	if (header + 40 > headersEnd || header + 40 > firstData) {
		throw Bad{"openyr.exe has no room for another section"};
	}
	std::uint32_t const address = Align(imageEnd, program.SectionAlignment);
	Bytes const tree = Resources(game, address);
	std::uint32_t const rawAt = Align(static_cast<std::uint32_t>(out.size()), program.FileAlignment);
	std::uint32_t const rawSize = Align(static_cast<std::uint32_t>(tree.size()), program.FileAlignment);
	out.resize(rawAt, 0);
	out.insert(out.end(), tree.begin(), tree.end());
	out.resize(static_cast<std::size_t>(rawAt) + rawSize, 0);

	std::memset(&out[header], 0, 40);
	std::memcpy(&out[header], ".rsrc", 5);
	Put32(out, header + 8, static_cast<std::uint32_t>(tree.size()));
	Put32(out, header + 12, address);
	Put32(out, header + 16, rawSize);
	Put32(out, header + 20, rawAt);
	Put32(out, header + 36, 0x40000040u); // initialized data, read
	std::size_t const coff = program.Optional - 20;
	Put16(out, coff + 2, static_cast<std::uint16_t>(program.Count + 1));
	Put32(out, program.Optional + 8, U32(out, program.Optional + 8) + rawSize); // SizeOfInitializedData
	Put32(out, program.Optional + 56, Align(address + static_cast<std::uint32_t>(tree.size()), program.SectionAlignment));
	Put32(out, program.Optional + Image::ResourceEntry, address);
	Put32(out, program.Optional + Image::ResourceEntry + 4, static_cast<std::uint32_t>(tree.size()));
	Put32(out, program.Optional + 64, Checksum(out, program.Optional + 64));
	return out;
}

Bytes Read_File(fs::path const & path)
{
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		throw Bad{"cannot read " + path.string()};
	}
	return Bytes(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void Write_File(fs::path const & path, Bytes const & bytes)
{
	fs::path const next = path.string() + ".new";
	{
		std::ofstream out(next, std::ios::binary | std::ios::trunc);
		out.write(reinterpret_cast<char const *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
		if (!out) {
			throw Bad{"cannot write " + next.string()};
		}
	}
	std::error_code error;
	fs::remove(path, error);
	fs::rename(next, path, error);
	if (error) {
		throw Bad{"cannot replace " + path.string() + ": " + error.message()};
	}
}

// A file of `folder` by its name in any letter case.
fs::path Find(fs::path const & folder, char const * name)
{
	std::error_code error;
	for (fs::directory_entry const & entry : fs::directory_iterator(folder, error)) {
		std::string file = entry.path().filename().string();
		std::transform(file.begin(), file.end(), file.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		if (file == name) {
			return entry.path();
		}
	}
	return {};
}

int Run(int argc, char ** argv)
{
	fs::path game;
	fs::path program;
	if (argc >= 3) {
		game = argv[1];
		program = argv[2];
	} else {
		fs::path folder;
		if (argc == 2) {
			folder = argv[1];
		} else {
			std::error_code error;
			folder = fs::absolute(fs::path(argv[0]), error).parent_path();
			if (error || Find(folder, "openyr.exe").empty()) {
				folder = fs::current_path();
			}
		}
		program = Find(folder, "openyr.exe");
		game = Find(folder, "gamemd.exe");
		if (game.empty()) {
			game = Find(folder, "gamemd-spawn.exe");
		}
		if (program.empty()) {
			throw Bad{"no openyr.exe in " + folder.string()};
		}
		if (game.empty()) {
			throw Bad{"no gamemd.exe in " + folder.string()
				+ ": put openyr.exe and this program in your Yuri's Revenge folder"};
		}
	}
	Image const target = Parse(Read_File(program), program.filename().string());
	if (target.Resource_Address() != 0) {
		std::printf("%s has the game's resources already: nothing to do.\n", program.string().c_str());
		return 0;
	}
	Image const source = Parse(Read_File(game), game.filename().string());
	Write_File(program, With_Resources(target, source));
	std::printf("Copied the resources of %s into %s.\n", game.string().c_str(), program.string().c_str());
	return 0;
}

} // namespace

int main(int argc, char ** argv)
{
	int result = 1;
	try {
		result = Run(argc, argv);
	} catch (Bad const & bad) {
		std::fprintf(stderr, "yros-setup: %s\n", bad.what.c_str());
	} catch (std::exception const & failure) {
		std::fprintf(stderr, "yros-setup: %s\n", failure.what());
	}
#ifdef _WIN32
	if (argc < 2) { // started from Explorer: keep the window open
		std::printf("Press Enter to close this window.\n");
		std::getchar();
	}
#endif
	return result;
}
