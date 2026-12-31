#pragma once

#include <juce_core/juce_core.h>
#include <cstdint>
#include <optional>
#include <vector>

// The eight variations over the direct link, between this editor and AG1TEK, the plugin that hosts
// the same canvas and keeps variations too. The G1 has nowhere to put them, so they never go to a
// synth: only to an instance that greets as AG1TEK, which takes them off the stream itself.
//
// One message, F0 7D 'A' 'G' '1' kind sequence(14 bits) text F7 (7D: non-commercial use). The text is
// the .var file's (PatchVariations.h), gzipped and packed in 7 bits.
//
// The sequence settles a crossing. The editor numbers each text it sends, and AG1TEK repeats the last
// number it has seen: an answer to an older one is ignored, so both end up with the editor's.
namespace VariationsLink
{
    enum Kind : uint8_t { Ask = 0, Text = 1 };

    struct Message
    {
        Kind kind = Ask;
        int sequence = 0;
        juce::String text;   // empty: no variations
    };

    inline bool isMessage (const uint8_t* m, size_t size)
    {
        return size >= 9 && m[0] == 0xf0 && m[1] == 0x7d && m[2] == 'A' && m[3] == 'G' && m[4] == '1' && m[size - 1] == 0xf7;
    }

    inline bool isHost (const juce::String& greetingName) { return greetingName.startsWith ("AG1TEK"); }

    inline std::vector<uint8_t> encode (const Message& message)
    {
        std::vector<uint8_t> out { 0xf0, 0x7d, 'A', 'G', '1', static_cast<uint8_t> (message.kind),
                                   static_cast<uint8_t> (message.sequence & 0x7f), static_cast<uint8_t> ((message.sequence >> 7) & 0x7f) };
        if (message.text.isNotEmpty())
        {
            juce::MemoryOutputStream zipped;
            {
                juce::GZIPCompressorOutputStream gz (zipped);
                gz.write (message.text.toRawUTF8(), message.text.getNumBytesAsUTF8());
            }
            const auto* raw = static_cast<const uint8_t*> (zipped.getData());
            uint32_t buffer = 0;
            int held = 0;
            for (size_t i = 0; i < zipped.getDataSize(); ++i)
            {
                buffer = (buffer << 8) | raw[i];
                held += 8;
                while (held >= 7)
                {
                    held -= 7;
                    out.push_back (static_cast<uint8_t> ((buffer >> held) & 0x7f));
                }
            }
            if (held > 0)
                out.push_back (static_cast<uint8_t> ((buffer << (7 - held)) & 0x7f));
        }
        out.push_back (0xf7);
        return out;
    }

    inline std::optional<Message> decode (const std::vector<uint8_t>& m)
    {
        if (! isMessage (m.data(), m.size()) || m[5] > Text)
            return {};
        Message out;
        out.kind = static_cast<Kind> (m[5]);
        out.sequence = m[6] | (m[7] << 7);
        juce::MemoryBlock raw;
        uint32_t buffer = 0;
        int held = 0;
        for (size_t i = 8; i + 1 < m.size(); ++i)
        {
            buffer = (buffer << 7) | (m[i] & 0x7f);
            held += 7;
            if (held >= 8)
            {
                held -= 8;
                const auto b = static_cast<uint8_t> ((buffer >> held) & 0xff);
                raw.append (&b, 1);
            }
        }
        if (raw.getSize() > 0)
        {
            juce::MemoryInputStream in (raw, false);
            juce::GZIPDecompressorInputStream gz (in);
            juce::MemoryOutputStream text;
            text.writeFromInputStream (gz, 4 * 1024 * 1024);
            out.text = text.toUTF8();
            if (! out.text.startsWith ("[VarFile]") || ! out.text.contains ("[End]"))
                return {};   // cut short: better none than half
        }
        return out;
    }
}
