// partition.midi: the ALSA sequencer (Linux). One thread waits for the messages and for the arrival of instruments.
module;

#include <alsa/asoundlib.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <poll.h>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unistd.h>
#include <utility>
#include <vector>

module partition.midi;

namespace partition {
namespace {
constexpr unsigned readable = SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ, writable = SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE;

int              idOf(snd_seq_addr_t at) { return at.client << 8 | at.port; }
snd_seq_addr_t   addressOf(int id) { return {static_cast<unsigned char>(id >> 8), static_cast<unsigned char>(id & 0xFF)}; }
}   // namespace

struct MidiSystem::Impl {
    std::function<void(MidiMessage)> onMessage;
    std::function<void()>            onChange;
    std::string                      only;
    snd_seq_t*                       in{};    // read by the thread alone
    snd_seq_t*                       out{};   // everything else, under the lock
    int                              inPort{}, outPort{};
    std::array<int, 2>               stop{-1, -1};
    mutable std::mutex               mutex;
    std::set<int>                    connected;
    std::thread                      thread;

    /// The instruments that offer `wanted`, without the ports of the system and of this program.
    [[nodiscard]] std::vector<MidiPort> ports(unsigned wanted) const {
        std::vector<MidiPort> found;
        if (out == nullptr) return found;
        snd_seq_client_info_t* client = nullptr;
        snd_seq_port_info_t*   port   = nullptr;
        snd_seq_client_info_alloca(&client);
        snd_seq_port_info_alloca(&port);
        for (snd_seq_client_info_set_client(client, -1); snd_seq_query_next_client(out, client) >= 0;) {
            const int number = snd_seq_client_info_get_client(client);
            const std::string_view clientName = snd_seq_client_info_get_name(client);
            if (number == SND_SEQ_CLIENT_SYSTEM || number == snd_seq_client_id(in) || number == snd_seq_client_id(out) || clientName == "Midi Through") continue;
            snd_seq_port_info_set_client(port, number);
            for (snd_seq_port_info_set_port(port, -1); snd_seq_query_next_port(out, port) >= 0;) {
                const unsigned can = snd_seq_port_info_get_capability(port);
                if ((can & wanted) != wanted || (can & SND_SEQ_PORT_CAP_NO_EXPORT) != 0) continue;
                std::string name = snd_seq_port_info_get_name(port);
                if (name.empty()) name = clientName;
                if (only.empty() || name == only) found.push_back({idOf(*snd_seq_port_info_get_addr(port)), std::move(name)});
            }
        }
        return found;
    }

    /// Listens to the instruments that are new.
    void connectAll() {
        const std::scoped_lock lock(mutex);
        std::set<int>          present;
        for (const auto& port : ports(readable)) {
            present.insert(port.id);
            const auto at = addressOf(port.id);
            if (!connected.contains(port.id)) snd_seq_connect_from(in, inPort, at.client, at.port);
        }
        connected = std::move(present);
    }

    void listen() {
        std::vector<pollfd> wait(static_cast<std::size_t>(snd_seq_poll_descriptors_count(in, POLLIN)) + 1);
        snd_seq_poll_descriptors(in, wait.data(), static_cast<unsigned>(wait.size() - 1), POLLIN);
        wait.back() = {stop[0], POLLIN, 0};
        for (;;) {
            poll(wait.data(), wait.size(), -1);
            if ((wait.back().revents & POLLIN) != 0) return;
            bool changed = false;
            for (snd_seq_event_t* event = nullptr; snd_seq_event_input(in, &event) >= 0 && event != nullptr;) {
                const auto& note = event->data.note;
                const auto& control = event->data.control;
                switch (event->type) {
                case SND_SEQ_EVENT_NOTEON: onMessage({static_cast<std::uint8_t>(0x90 | note.channel), note.note, note.velocity}); break;
                case SND_SEQ_EVENT_NOTEOFF: onMessage({static_cast<std::uint8_t>(0x80 | note.channel), note.note, note.velocity}); break;
                case SND_SEQ_EVENT_CONTROLLER:
                    onMessage({static_cast<std::uint8_t>(0xB0 | control.channel), static_cast<std::uint8_t>(control.param), static_cast<std::uint8_t>(control.value)});
                    break;
                case SND_SEQ_EVENT_PORT_START:
                case SND_SEQ_EVENT_PORT_EXIT:
                case SND_SEQ_EVENT_PORT_CHANGE:
                case SND_SEQ_EVENT_CLIENT_EXIT: changed = true; break;
                default: break;
                }
            }
            if (changed) {
                connectAll();
                onChange();
            }
        }
    }
};

MidiSystem::MidiSystem(std::function<void(MidiMessage)> onMessage, std::function<void()> onChange, std::string only) : impl_(std::make_unique<Impl>()) {
    auto& impl     = *impl_;
    impl.onMessage = std::move(onMessage);
    impl.onChange  = std::move(onChange);
    impl.only      = std::move(only);
    // A machine without the sequencer (a container, a server) has no instruments: the screen and the computer's keys still play.
    if (snd_seq_open(&impl.in, "default", SND_SEQ_OPEN_INPUT, SND_SEQ_NONBLOCK) < 0) {
        impl.in = nullptr;
        return;
    }
    if (snd_seq_open(&impl.out, "default", SND_SEQ_OPEN_OUTPUT, SND_SEQ_NONBLOCK) < 0 || pipe(impl.stop.data()) != 0) {
        snd_seq_close(std::exchange(impl.in, nullptr));
        if (impl.out != nullptr) snd_seq_close(std::exchange(impl.out, nullptr));
        return;
    }
    snd_seq_set_client_name(impl.in, "Partition");
    snd_seq_set_client_name(impl.out, "Partition");
    impl.inPort  = snd_seq_create_simple_port(impl.in, "Entrée", SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_NO_EXPORT, SND_SEQ_PORT_TYPE_APPLICATION);
    impl.outPort = snd_seq_create_simple_port(impl.out, "Sortie", SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_NO_EXPORT, SND_SEQ_PORT_TYPE_APPLICATION);
    snd_seq_connect_from(impl.in, impl.inPort, SND_SEQ_CLIENT_SYSTEM, SND_SEQ_PORT_SYSTEM_ANNOUNCE);
    impl.connectAll();
    impl.thread = std::thread([&impl] { impl.listen(); });
}

MidiSystem::~MidiSystem() {
    if (impl_->in == nullptr) return;
    static_cast<void>(!write(impl_->stop[1], "x", 1));
    impl_->thread.join();
    for (const int end : impl_->stop) close(end);
    snd_seq_close(impl_->in);
    snd_seq_close(impl_->out);
}

std::vector<MidiPort> MidiSystem::inputs() const {
    const std::scoped_lock lock(impl_->mutex);
    return impl_->ports(readable);
}
std::vector<MidiPort> MidiSystem::outputs() const {
    const std::scoped_lock lock(impl_->mutex);
    return impl_->ports(writable);
}

void MidiSystem::send(int output, MidiMessage message) {
    const std::scoped_lock lock(impl_->mutex);
    if (impl_->out == nullptr) return;
    const auto      to = addressOf(output);
    snd_seq_event_t event;
    snd_seq_ev_clear(&event);
    snd_seq_ev_set_source(&event, static_cast<unsigned char>(impl_->outPort));
    snd_seq_ev_set_dest(&event, to.client, to.port);
    snd_seq_ev_set_direct(&event);
    const int channel = message.status & 0x0F;
    switch (message.status & 0xF0) {
    case 0x90: snd_seq_ev_set_noteon(&event, channel, message.data1, message.data2); break;
    case 0x80: snd_seq_ev_set_noteoff(&event, channel, message.data1, message.data2); break;
    case 0xB0: snd_seq_ev_set_controller(&event, channel, message.data1, message.data2); break;
    default: return;
    }
    snd_seq_event_output_direct(impl_->out, &event);
}

}   // namespace partition
