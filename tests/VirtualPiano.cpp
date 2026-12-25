// A MIDI instrument that plays what it reads: "on <pitch> [velocity]", "off <pitch>", "wait <milliseconds>", one a line.
// It lets a person or a script play the application without a piano. It makes no sound by itself.
#include <CoreMIDI/CoreMIDI.h>

#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

int main() {
    MIDIClientRef   client{};
    MIDIEndpointRef source{};
    if (MIDIClientCreate(CFSTR("Partition tests"), nullptr, nullptr, &client) != noErr) return 1;
    if (MIDISourceCreateWithProtocol(client, CFSTR("Piano virtuel"), kMIDIProtocol_1_0, &source) != noErr) return 1;
    std::cout << "ready" << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(700));   // the applications find it
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string        verb;
        int                value = 0, velocity = 80;
        words >> verb >> value >> velocity;
        if (verb == "wait") std::this_thread::sleep_for(std::chrono::milliseconds(value));
        else if (verb == "on" || verb == "off") {
            MIDIEventList list;
            auto*         packet = MIDIEventListInit(&list, kMIDIProtocol_1_0);
            const UInt32  word   = 0x20000000U | (verb == "on" ? 0x900000U : 0x800000U) | static_cast<UInt32>(value & 0x7F) << 8 | static_cast<UInt32>(velocity & 0x7F);
            MIDIEventListAdd(&list, sizeof list, packet, 0, 1, &word);
            MIDIReceivedEventList(source, &list);
        }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    MIDIClientDispose(client);
}
