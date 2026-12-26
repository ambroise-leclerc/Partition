// partition.midi: CoreMIDI.
module;

#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/CoreMIDI.h>

#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

module partition.midi;

namespace partition {
namespace {

std::string nameOf(MIDIObjectRef object) {
    CFStringRef name = nullptr;
    if (MIDIObjectGetStringProperty(object, kMIDIPropertyDisplayName, &name) != noErr || name == nullptr) return "Instrument MIDI";
    char text[256] = "";
    CFStringGetCString(name, text, sizeof text, kCFStringEncodingUTF8);
    CFRelease(name);
    return text;
}

int idOf(MIDIObjectRef object) {
    SInt32 id = 0;
    MIDIObjectGetIntegerProperty(object, kMIDIPropertyUniqueID, &id);
    return id;
}

}   // namespace

struct MidiSystem::Impl {
    std::function<void(MidiMessage)> onMessage;
    std::function<void()>            onChange;
    MIDIClientRef                    client{};
    MIDIPortRef                      input{};
    MIDIPortRef                      output{};
    std::mutex                       mutex;
    std::set<MIDIEndpointRef>        connected;
    std::string                      only;
    std::thread                      loop;
    CFRunLoopRef                     running{};
    std::promise<void>               started;

    [[nodiscard]] bool usable(MIDIObjectRef object) const {
        SInt32 offline = 0;
        if (MIDIObjectGetIntegerProperty(object, kMIDIPropertyOffline, &offline) == noErr && offline != 0) return false;
        return only.empty() || nameOf(object) == only;
    }

    void connectAll() {
        const std::scoped_lock    lock(mutex);
        std::set<MIDIEndpointRef> present;
        for (ItemCount i = 0; i < MIDIGetNumberOfSources(); ++i)
            if (const auto source = MIDIGetSource(i); usable(source)) {
                present.insert(source);
                if (!connected.contains(source)) MIDIPortConnectSource(input, source, nullptr);
            }
        connected = std::move(present);
    }

    void receive(const MIDIEventList* events) const {
        const auto* packet = &events->packet[0];
        for (UInt32 p = 0; p < events->numPackets; ++p, packet = MIDIEventPacketNext(packet))
            for (UInt32 w = 0; w < packet->wordCount;) {
                const auto word = packet->words[w];
                const auto type = word >> 28;
                if (type == 2) onMessage({static_cast<std::uint8_t>(word >> 16), static_cast<std::uint8_t>(word >> 8 & 0x7F), static_cast<std::uint8_t>(word & 0x7F)});
                constexpr UInt32 sizes[] = {1, 1, 1, 2, 2, 4, 1, 1, 2, 2, 2, 3, 3, 4, 4, 4};   // words of each message type
                w += sizes[type];
            }
    }
};

MidiSystem::MidiSystem(std::function<void(MidiMessage)> onMessage, std::function<void()> onChange, std::string only) : impl_(std::make_unique<Impl>()) {
    auto* impl      = impl_.get();
    impl->onMessage = std::move(onMessage);
    impl->onChange  = std::move(onChange);
    impl->only      = std::move(only);
    // CoreMIDI announces the instruments that come and go in the run loop of the thread that made the client: one of its own, since the
    // main thread has none when the page is in a browser.
    std::promise<OSStatus> made;
    impl->loop = std::thread([impl, &made] {
        impl->running     = CFRunLoopGetCurrent();
        const auto status = MIDIClientCreateWithBlock(CFSTR("Partition"), &impl->client, ^(const MIDINotification* notification) {
            if (notification->messageID != kMIDIMsgSetupChanged) return;
            impl->connectAll();
            impl->onChange();
        });
        CFRunLoopSourceContext nothing{};
        const auto             source = CFRunLoopSourceCreate(nullptr, 0, &nothing);      // a loop without a source ends at once
        CFRunLoopAddSource(impl->running, source, kCFRunLoopDefaultMode);
        CFRunLoopPerformBlock(impl->running, kCFRunLoopDefaultMode, ^{ impl->started.set_value(); });
        made.set_value(status);
        if (status == noErr) CFRunLoopRun();
        CFRelease(source);
    });
    const auto client = made.get_future().get();
    if (client != noErr) impl->loop.join();
    if (client != noErr) throw std::runtime_error("CoreMIDI ne répond pas (code " + std::to_string(client) + ")");
    MIDIInputPortCreateWithProtocol(impl->client, CFSTR("Entrée"), kMIDIProtocol_1_0, &impl->input, ^(const MIDIEventList* events, void*) { impl->receive(events); });
    MIDIOutputPortCreate(impl->client, CFSTR("Sortie"), &impl->output);
    impl->connectAll();
}

MidiSystem::~MidiSystem() {
    impl_->started.get_future().wait();   // a loop that does not run yet cannot be stopped
    CFRunLoopStop(impl_->running);
    impl_->loop.join();
    MIDIClientDispose(impl_->client);     // its ports go with it
}

std::vector<MidiPort> MidiSystem::inputs() const {
    std::vector<MidiPort> ports;
    for (ItemCount i = 0; i < MIDIGetNumberOfSources(); ++i)
        if (const auto source = MIDIGetSource(i); impl_->usable(source)) ports.push_back({idOf(source), nameOf(source)});
    return ports;
}

std::vector<MidiPort> MidiSystem::outputs() const {
    std::vector<MidiPort> ports;
    for (ItemCount i = 0; i < MIDIGetNumberOfDestinations(); ++i)
        if (const auto destination = MIDIGetDestination(i); impl_->usable(destination)) ports.push_back({idOf(destination), nameOf(destination)});
    return ports;
}

void MidiSystem::send(int output, MidiMessage message) {
    for (ItemCount i = 0; i < MIDIGetNumberOfDestinations(); ++i) {
        const auto destination = MIDIGetDestination(i);
        if (idOf(destination) != output) continue;
        MIDIEventList list;
        auto*         packet = MIDIEventListInit(&list, kMIDIProtocol_1_0);
        const UInt32  word   = 0x20000000U | static_cast<UInt32>(message.status) << 16 | static_cast<UInt32>(message.data1) << 8 | message.data2;
        packet               = MIDIEventListAdd(&list, sizeof list, packet, 0, 1, &word);
        if (packet != nullptr) MIDISendEventList(impl_->output, destination, &list);
        return;
    }
}

}   // namespace partition
