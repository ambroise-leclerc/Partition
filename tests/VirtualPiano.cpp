// A MIDI instrument that plays what it reads: "on <pitch> [velocity]", "off <pitch>", "wait <milliseconds>", one a line.
// It lets a person or a script play the application without a piano. It makes no sound by itself.
#include "Instrument.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

int main() {
    if (!Instrument::available()) return 1;
    const Instrument piano("Piano virtuel");
    std::cout << "ready" << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(700));   // the applications find it
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string        verb;
        int                value = 0, velocity = 80;
        words >> verb >> value >> velocity;
        if (verb == "wait") std::this_thread::sleep_for(std::chrono::milliseconds(value));
        else if (verb == "on") piano.press(value & 0x7F, std::clamp(velocity, 1, 127));
        else if (verb == "off") piano.press(value & 0x7F, 0);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
}
