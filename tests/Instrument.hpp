// An instrument that only exists in this program, with keys to press and a memory of what it is made to play. CoreMIDI and
// the ALSA sequencer can make one; `available` tells whether this system does.
#pragma once

#include <cstdint>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#if defined(__APPLE__)
#include <CoreMIDI/CoreMIDI.h>
#elif defined(__linux__)
#include <alsa/asoundlib.h>
#endif

class Instrument {
public:
    /// The messages that the application sent: status and key.
    [[nodiscard]] std::vector<std::pair<int, int>> played() {
        receive();
        const std::scoped_lock lock(mutex_);
        return played_;
    }

#if defined(__APPLE__)
    static bool available() { return true; }

    explicit Instrument(const std::string& name) {
        const auto text = CFStringCreateWithCString(nullptr, name.c_str(), kCFStringEncodingUTF8);
        MIDIClientCreate(CFSTR("Partition tests"), nullptr, nullptr, &client_);
        MIDISourceCreateWithProtocol(client_, text, kMIDIProtocol_1_0, &keys_);
        MIDIDestinationCreateWithProtocol(client_, text, kMIDIProtocol_1_0, &sounds_, ^(const MIDIEventList* events, void*) {
            const std::scoped_lock lock(mutex_);
            const auto*            packet = &events->packet[0];
            for (UInt32 p = 0; p < events->numPackets; ++p, packet = MIDIEventPacketNext(packet))
                for (UInt32 w = 0; w < packet->wordCount; ++w) played_.emplace_back(packet->words[w] >> 16 & 0xF0, packet->words[w] >> 8 & 0x7F);
        });
        CFRelease(text);
    }
    ~Instrument() { MIDIClientDispose(client_); }

    void press(int pitch, int velocity) const {
        MIDIEventList list;
        auto*         packet = MIDIEventListInit(&list, kMIDIProtocol_1_0);
        const UInt32  word   = 0x20000000U | (velocity > 0 ? 0x900000U : 0x800000U) | static_cast<UInt32>(pitch) << 8 | static_cast<UInt32>(velocity);
        MIDIEventListAdd(&list, sizeof list, packet, 0, 1, &word);
        MIDIReceivedEventList(keys_, &list);
    }

private:
    void            receive() const {}
    MIDIClientRef   client_{};
    MIDIEndpointRef keys_{}, sounds_{};

#elif defined(__linux__)
    static bool available() {
        snd_seq_t* sequencer = nullptr;
        if (snd_seq_open(&sequencer, "default", SND_SEQ_OPEN_DUPLEX, 0) < 0) return false;
        snd_seq_close(sequencer);
        return true;
    }

    explicit Instrument(const std::string& name) {
        if (snd_seq_open(&sequencer_, "default", SND_SEQ_OPEN_DUPLEX, SND_SEQ_NONBLOCK) < 0) throw std::runtime_error("no ALSA sequencer");
        snd_seq_set_client_name(sequencer_, name.c_str());
        port_ = snd_seq_create_simple_port(sequencer_, name.c_str(), SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ | SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE,
                                           SND_SEQ_PORT_TYPE_MIDI_GENERIC);
    }
    ~Instrument() { snd_seq_close(sequencer_); }

    void press(int pitch, int velocity) const {
        snd_seq_event_t event;
        snd_seq_ev_clear(&event);
        snd_seq_ev_set_source(&event, static_cast<unsigned char>(port_));
        snd_seq_ev_set_subs(&event);
        snd_seq_ev_set_direct(&event);
        if (velocity > 0) snd_seq_ev_set_noteon(&event, 0, static_cast<unsigned char>(pitch), static_cast<unsigned char>(velocity));
        else snd_seq_ev_set_noteoff(&event, 0, static_cast<unsigned char>(pitch), 64);
        snd_seq_event_output_direct(sequencer_, &event);
    }

private:
    void receive() {
        const std::scoped_lock lock(mutex_);
        for (snd_seq_event_t* event = nullptr; snd_seq_event_input(sequencer_, &event) >= 0 && event != nullptr;) {
            if (event->type == SND_SEQ_EVENT_NOTEON) played_.emplace_back(0x90, event->data.note.note);
            if (event->type == SND_SEQ_EVENT_NOTEOFF) played_.emplace_back(0x80, event->data.note.note);
        }
    }
    snd_seq_t* sequencer_{};
    int        port_{};

#else
    static bool available() { return false; }
    explicit Instrument(const std::string&) { throw std::runtime_error("this system has no instruments made by a program"); }
    void press(int, int) const {}

private:
    void receive() const {}
#endif

    std::mutex                       mutex_;
    std::vector<std::pair<int, int>> played_;
};
