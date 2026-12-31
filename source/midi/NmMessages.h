#pragma once

#include <juce_core/juce_core.h>
#include <vector>
#include <string>
#include <cstdint>

#include "../model/SynthSettings.h"

// Message command IDs (cc field in SysEx header)
namespace NmCmd
{
    constexpr uint8_t IAm             = 0x00;
    constexpr uint8_t ParameterChange = 0x13;
    constexpr uint8_t NMInfo          = 0x14;
    constexpr uint8_t ACK             = 0x16;
    constexpr uint8_t PatchHandling   = 0x17;
    // PatchPacket uses cc=0x1c-0x1f, bits encode first/last flags
    constexpr uint8_t PatchPacketBase = 0x1c;
}

// The device byte of a synth's IAm: which Nord Modular answered (docs/RESEARCH.md, "Device
// Identification"). The Micro has one slot and one DSP, no 18 knobs.
enum class SynthModel
{
    Unknown  = -1,
    Keyboard = 0,
    Rack     = 1,
    Micro    = 2,
    Ag1tek   = 3    // no device byte: AG1TEK runs the Micro's OS and is told by its link's greeting
};

struct IAmMessage
{
    int sender = 0;       // 0 = PC, 1 = Synth
    int versionHigh = 3;
    int versionLow = 3;
    int serial = -1;
    int deviceId = -1;
    // A synth in its boot ROM's update utility, waiting for an OS (OsUpdate.h)
    bool updateMode = false;

    // The model that answered; Unknown for the editor's own IAm and for a byte not listed.
    SynthModel model() const
    {
        return sender == 1 && deviceId >= 0 && deviceId <= 2 ? static_cast<SynthModel>(deviceId) : SynthModel::Unknown;
    }
    static const char* modelName(SynthModel m)
    {
        return m == SynthModel::Keyboard ? "Keyboard" : m == SynthModel::Rack ? "Rack" : m == SynthModel::Micro ? "Micro"
             : m == SynthModel::Ag1tek ? "AG1TEK" : "Unknown";
    }

    // How many knobs its panel has.
    static constexpr int knobsOf(SynthModel m)
    {
        return m == SynthModel::Micro ? 3 : m == SynthModel::Ag1tek ? 8 : 18;
    }
    // One slot and one bank, not the rack's four and nine.
    static constexpr bool hasOneSlot(SynthModel m) { return m == SynthModel::Micro || m == SynthModel::Ag1tek; }

    std::vector<uint8_t> encode() const;
    static IAmMessage decode(const uint8_t* data, size_t length);
};

struct ParameterChangeMessage
{
    int pid = 0;         // patch ID from ACK
    int section = 0;     // 0 = common voice area, 1 = poly voice area
    int module = 0;
    int parameter = 0;
    int value = 0;

    std::vector<uint8_t> encode() const;
    static ParameterChangeMessage decode(const uint8_t* data, size_t length);
};

// ParamFocus (cc=0x13, sc=0x2F): tells the synth which parameter the editor is
// working on, so its display shows it. Captured from the original editor (it
// sends one each time a different knob is grabbed, before the value changes;
// G1originaleditor/notes/12). No checksum and no reply, like the original.
// Section 2, module 1 addresses the four morph knobs, as in ParameterChange.
struct ParameterFocusMessage
{
    int pid = 0;
    int section = 0;
    int module = 0;
    int parameter = 0;

    std::vector<uint8_t> encode() const;
};

struct AckMessage
{
    int pid1 = 0;
    int type = 0;
    int pid2 = 0;
    std::vector<uint8_t> payload;  // Full payload for extended ACK types (0x13, 0x15, etc.)

    static AckMessage decode(const uint8_t* data, size_t length);
};

struct PatchMessage
{
    int slot = 0;
    std::vector<uint8_t> patchData;

    std::vector<uint8_t> encode() const;
    static PatchMessage decode(const uint8_t* data, size_t length);
};

struct ErrorMessage
{
    int errorCode = 0;

    static ErrorMessage decode(const uint8_t* data, size_t length);
};

// NMInfo (cc=0x14): status messages from synth
// PDL2: 0:1 pid:7 0:1 sc:7 [subcommand data] checksum
struct NMInfoMessage
{
    int pid = 0;
    int sc = 0;
    std::vector<uint8_t> data;  // subcommand-specific data (after pid+sc, before checksum)

    // VoiceCount (sc=0x05): 4 voice counts, one per slot
    int voiceCount[4] = {0, 0, 0, 0};
    // NewPatchInSlot (sc=0x38)
    int newPatchSlot = -1;
    int newPatchPid = -1;
    // LightMessage (sc=0x39): 20 LED values (2-bit each, 0-3), startIndex into global LED array
    int lightStartIndex = -1;
    int lightValues[20] = {};
    // MeterMessage (sc=0x3A): 5 pairs of 7-bit values, startIndex into global meter array.
    // Each meter/led-array module owns one (B, A) pair. Stereo modules: first
    // light (left) reads A, second (right) reads B. Modules with a single
    // light (sequencer led-arrays, gain-reduction meters) get their value on B.
    int meterStartIndex = -1;
    int meterValuesA[5] = {};   // second byte of each pair (odd global slot)
    int meterValuesB[5] = {};   // first byte of each pair (even global slot)

    static NMInfoMessage decode(const uint8_t* payload, size_t length);
};

// RequestPatch: sent via PatchHandling (cc=0x17)
// PDL2: pp=0x41, ssc=0x35, no additional data, with checksum
struct RequestPatchMessage
{
    int slot = 0;

    std::vector<uint8_t> encode() const;
};

// LoadPatch: load a patch from bank to slot (cc=0x17)
// PDL2: pp=0x41, ssc=0x0a, slot:7 section:7 position:7
struct LoadPatchMessage
{
    int slot = 0;      // Target slot (0-3)
    int section = 0;   // Bank section (0-8)
    int position = 0;  // Position within bank (0-98)

    std::vector<uint8_t> encode() const;
};

// GetPatch: sent via PatchHandling (cc=0x17) using PatchModification format
// PDL2: pid:7 sc:7 [payload:7] checksum
// Requests a specific patch section from the synth after receiving ACK with patchId
struct GetPatchMessage
{
    enum Section
    {
        Header = 0,
        PolyModule, CommonModule,
        PolyCable, CommonCable,
        PolyParameter, CommonParameter,
        MorphMap, KnobMap, ControlMap,
        PolyNameDump, CommonNameDump,
        Note,
        NumSections,              // the 13 an editor asks for
        // The custom values, poly and common ($4F, which the OS answers with a CustomDump). No editor
        // asked for them: they were the editor's own. With G1-Mods' escape frames a module's custom
        // value 0 says which module it is, so a synth with G1-Mods is asked for them too.
        PolyCustom = NumSections, CommonCustom,
        MaxSections
    };

    int pid = 0;         // patch ID from ACK
    Section section = Header;

    std::vector<uint8_t> encode() const;

    // The GetPatch messages for a given pid: the 13, or with the two custom requests after them
    static std::vector<GetPatchMessage> forAllSections(int pid, int count = NumSections);
};

// PatchPacket (cc=0x1c-0x1f): patch data stream from synth
// cc bits: bit0=first, bit1=last
struct PatchPacketMessage
{
    bool isFirst = false;
    bool isLast = false;
    int command = 0;    // 0:1 command:1 pid:6
    int pid = 0;
    std::vector<uint8_t> patchData;

    static PatchPacketMessage decode(int cc, const uint8_t* payload, size_t length);
};

// GetPatchList: request patch names from synth flash memory
// PDL2: PatchHandling(cc=0x17) -> PatchCommand(pp=0x41) -> GetPatchList(ssc=0x14)
struct GetPatchListMessage
{
    int section = 0;   // Bank index (0-8)
    int position = 0;  // Position within bank (0-98)

    std::vector<uint8_t> encode() const;
};

// FlashDumpRequest: ask for the patch stored at a bank position, read straight
// from flash. No slot is loaded or touched. Same envelope as GetPatchList.
// Seen on the wire from Clavia's editor 3.03 (Bank Upload), 2026-10-18.
struct FlashDumpRequestMessage
{
    int section = 0;   // Bank index (0-8)
    int position = 0;  // Position within bank (0-98)

    std::vector<uint8_t> encode() const;
};

// The synth's answer to a FlashDumpRequest. An occupied position comes back as
// one PatchPacket whose stream opens with a 0x18 section (02, bank, position,
// name) followed by the patch's own sections. An empty one comes back as an
// ACK of type 0x18 (pid2 = 04, then bank and position).
struct FlashDumpReply
{
    int section = -1;
    int position = -1;

    // Reads the opening 0x18 section of a PatchPacket's 7-bit data. False when
    // the data is anything else.
    static bool peek(const std::vector<uint8_t>& patchData, FlashDumpReply& out);
};

// PatchListEntry: one patch name with its location
struct PatchListEntry
{
    int section = 0;   // Bank index (0-8)
    int position = 0;  // Position within bank (0-98)
    std::string name;
};

// PatchListResponse: comes inside ACK message (type=0x13 or 0x15)
// PDL2: unknown[3] + StringList chain + endmarker
struct PatchListResponseMessage
{
    std::vector<PatchListEntry> entries;
    int nextSection = -1;   // -1 = done, else section for next request
    int nextPosition = -1;  // Position for next request

    static PatchListResponseMessage decode(const uint8_t* data, size_t length,
                                            int requestSection, int requestPosition);
};

// NewModule: add a new module to the synth's current patch
// PDL2: Uses cc=0x1f (PatchPacket with both first+last bits), command=0
// Payload contains 5 PDL2 sections: SingleModule(48), CableDump(82), ParameterDump(77), CustomDump(91), NameDump(90)
struct NewModuleMessage
{
    int pid = 0;           // Patch ID from ACK
    int typeId = 0;        // Module type ID (3-113)
    int section = 0;       // 0 = common, 1 = poly
    int index = 0;         // Module index (unique within section)
    int xpos = 0;          // Grid X position
    int ypos = 0;          // Grid Y position
    std::string name;      // Module name (max 16 chars)
    std::vector<int> parameterValues;  // Parameter values (default values from descriptor)
    std::vector<int> customValues;     // Custom values (usually empty)

    std::vector<uint8_t> encode() const;
};

// RequestSynthSettings: ask synth for its global settings.
// PDL2: PatchHandling(cc=0x17) with pp=0x44 (RequestSynthSettings)
// Sent with cc=0x17, has checksum, slot=0, expects reply.
struct RequestSynthSettingsMessage
{
    std::vector<uint8_t> encode() const;
};

// SynthSettings: 17 global parameters + 4 MIDI channels + optional extended block.
// Sent and received as a PatchPacket-style envelope (cc=0x1c-0x1f) carrying a
// section with type=0x03 followed by the bit-packed SynthSettings$data.
struct SynthSettingsMessage
{
    SynthSettings settings;

    // Encode a PatchPacket payload: pid + 7-bit-encoded SynthSettings section.
    // Caller adds the SysEx envelope and checksum.
    std::vector<uint8_t> encode(int pid) const;

    // Decode the patchData carried by a PatchPacketMessage with a SynthSettings
    // section (already stripped of cc header, command/pid byte, and checksum).
    // Returns false if the payload is not a SynthSettings section.
    static bool decode(const std::vector<uint8_t>& patchData, SynthSettings& out);
};
