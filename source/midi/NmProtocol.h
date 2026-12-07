#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include "SysExCodec.h"
#include "NmMessages.h"
#include <vector>
#include <deque>
#include <functional>

class NmProtocol : public juce::Timer
{
public:
    NmProtocol();
    ~NmProtocol() override;

    class Listener
    {
    public:
        virtual ~Listener() = default;
        virtual void onIAmReceived(const IAmMessage&) {}
        virtual void onParameterChanged(const ParameterChangeMessage&) {}
        virtual void onAckReceived(const AckMessage&) {}
        virtual void onPatchListReceived(const AckMessage&) {}  // ACK with type=0x13/0x15
        virtual void onPatchReceived(const PatchMessage&) {}
        virtual void onNMInfoReceived(const NMInfoMessage&) {}
        virtual void onPatchPacketReceived(const PatchPacketMessage&) {}
        virtual void onError(const ErrorMessage&) {}
        virtual void onConnectionChanged(bool /*connected*/) {}
        // Every message the synth sends, by cc, before the typed callbacks
        // above. For anything that only needs to know the synth is there and
        // talking, whatever it is saying.
        virtual void onSynthMessage(int /*cc*/) {}
    };

    void addListener(Listener* listener);
    void removeListener(Listener* listener);

    // Enqueue a message for sending. A non-zero tag lets discardQueued() take
    // it back out while it is still waiting its turn.
    void sendMessage(int cc, int slot, const std::vector<uint8_t>& payload,
                     bool expectsReply = false, bool addChecksum = true, int tag = 0);

    // Drop every queued, not yet sent message carrying this tag. The one
    // already on the wire (if any) still gets its reply.
    int discardQueued(int tag);

    // Every frame that comes in, whole (F0 ... F7), before it is decoded: for the
    // OS update, whose answers are not editor messages.
    std::function<void(const uint8_t*, size_t)> onRawIncoming;

    // Feed incoming SysEx data (called from MIDI input handler)
    void processIncoming(const uint8_t* data, size_t length);

    // Replacing/detaching the transport discards its queue and outstanding reply.
    void setSendFunction(std::function<void(const std::vector<uint8_t>&)> fn);

    // Send an already-framed message immediately, bypassing the reply queue.
    void sendRawSysEx(const std::vector<uint8_t>& data);

    bool isWaitingForReply() const { return waitingForReply; }

    // While this answers true, queued messages wait their turn and nothing from
    // the queue goes out (the heartbeat sends them once it answers false). A
    // patch upload holds the queue: its packets go out raw, and a queued message
    // released by a packet's ACK would land between two packets, which the OS
    // rejects with code 6 (G1-Emu #81).
    std::function<bool()> holdQueue;
    // Incoming frames whose checksum byte did not match (logged, not dropped)
    int getBadChecksumCount() const { return badChecksumCount; }

    static constexpr int timeoutMs = 3000;
    static constexpr int heartbeatIntervalMs = 50;

private:
    void timerCallback() override;
    void flushSendQueue();
    void dispatchMessage(const SysEx::DecodedMessage& msg);

    struct PendingMessage
    {
        std::vector<uint8_t> encoded;
        bool expectsReply = false;
        int tag = 0;
    };

    std::deque<PendingMessage> sendQueue;
    bool waitingForReply = false;
    int badChecksumCount = 0;
    juce::int64 lastSendTime = 0;

    std::function<void(const std::vector<uint8_t>&)> sendFn;
    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NmProtocol)
};
