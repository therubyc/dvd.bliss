#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <vector>

namespace bliss
{
// The patch rom: 10 banks of 100 patches, like a 90s rack module.
// Banks 0-8 ship in the plugin (Resources/rom.dat), bank 9 is the user's and lives in a file.
// A patch stores only the parameters that differ from the defaults, as normalised values.
constexpr int romBanks = 10, romPatches = 100, userBank = 9, combiParts = 4, seqSteps = 16;
constexpr std::array<const char*, romBanks> romBankNames {
    "KEYS", "ROM", "PADS", "COMBI", "STRINGS", "TRANCE", "BELLS", "BASS", "STABS", "USER"};

struct RomPatch
{
    juce::String name;
    int era = 0;
    std::vector<std::pair<juce::String, float>> values;
    bool empty() const { return name.isEmpty(); }
};

struct RomBank
{
    std::array<RomPatch, romPatches> patches {};
};

class Rom
{
public:
    std::array<RomBank, romBanks> banks {};

    const RomPatch& at(int bank, int number) const
    {
        return banks[static_cast<std::size_t>(juce::jlimit(0, romBanks - 1, bank))]
            .patches[static_cast<std::size_t>(juce::jlimit(0, romPatches - 1, number))];
    }

    // One line per patch: "bank<TAB>number<TAB>era<TAB>name<TAB>id=value;id=value"
    static juce::String encode(int bank, int number, const RomPatch& patch)
    {
        juce::String values;
        for (const auto& [id, value] : patch.values)
            values << id << '=' << juce::String(value, 4) << ';';
        return juce::String(bank) + '\t' + juce::String(number) + '\t' + juce::String(patch.era) + '\t'
            + patch.name.removeCharacters("\t\r\n") + '\t' + values;
    }

    void decode(const juce::String& text, bool onlyUser)
    {
        juce::StringArray lines;
        lines.addLines(text);
        for (const auto& line : lines)
        {
            juce::StringArray fields;
            fields.addTokens(line, "\t", "");
            if (fields.size() < 5)
                continue;
            const int bank = fields[0].getIntValue(), number = fields[1].getIntValue();
            if (bank < 0 || bank >= romBanks || number < 0 || number >= romPatches || (onlyUser && bank != userBank))
                continue;
            RomPatch patch;
            patch.era = juce::jlimit(0, 2, fields[2].getIntValue());
            patch.name = fields[3].substring(0, 24);
            juce::StringArray pairs;
            pairs.addTokens(fields[4], ";", "");
            for (const auto& pair : pairs)
                if (pair.containsChar('='))
                    patch.values.emplace_back(pair.upToFirstOccurrenceOf("=", false, false),
                                              juce::jlimit(0.0f, 1.0f, pair.fromFirstOccurrenceOf("=", false, false).getFloatValue()));
            banks[static_cast<std::size_t>(bank)].patches[static_cast<std::size_t>(number)] = std::move(patch);
        }
    }

    static juce::String compressedToText(const void* data, std::size_t bytes)
    {
        juce::MemoryInputStream raw(data, bytes, false);
        juce::GZIPDecompressorInputStream unzip(raw);
        return unzip.readEntireStreamAsString();
    }

    static juce::MemoryBlock textToCompressed(const juce::String& text)
    {
        juce::MemoryBlock block;
        {
            juce::MemoryOutputStream out(block, false);
            juce::GZIPCompressorOutputStream zip(out, 9);
            zip.writeText(text, false, false, "\n");
        }
        return block;
    }

    static juce::File userFile()
    {
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("DVD").getChildFile("dvd.bliss").getChildFile("user-bank.txt");
    }

    bool saveUser() const
    {
        juce::String text;
        for (int n = 0; n < romPatches; ++n)
        {
            const auto& patch = at(userBank, n);
            if (!patch.empty())
                text << encode(userBank, n, patch) << '\n';
        }
        const auto file = userFile();
        return file.getParentDirectory().createDirectory() && file.replaceWithText(text);
    }
};
}
