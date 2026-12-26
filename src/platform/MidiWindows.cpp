// partition.midi: WinMM (Windows). Its callback must not call the system back, so it only leaves the messages for a thread of
// ours, which also looks for new instruments: WinMM does not tell.
module;

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

module partition.midi;

namespace partition {
namespace {
constexpr auto look = std::chrono::seconds(1);

std::string narrow(const wchar_t* text) {
    const int   size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(std::max(size, 1)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), size, nullptr, nullptr);
    out.pop_back();
    return out;
}

/// An id that follows the name: the numbers of WinMM change when an instrument leaves. Two instruments of the same name differ
/// by their rank.
int idOf(const std::string& name, int rank) { return static_cast<int>((std::hash<std::string>{}(name) + static_cast<std::size_t>(rank)) & 0x3FFFFFFF) | 0x40000000; }

struct Device {
    UINT        number{};
    int         id{};
    std::string name;
};
}   // namespace

struct MidiSystem::Impl {
    std::function<void(MidiMessage)> onMessage;
    std::function<void()>            onChange;
    std::string                      only;
    mutable std::mutex               mutex;    // the handles
    std::map<int, HMIDIIN>           sources;
    std::map<int, HMIDIOUT>          destinations;
    std::mutex                       arrival;   // the messages
    std::condition_variable          wake;
    std::deque<MidiMessage>          waiting;
    bool                             stopping{};
    std::thread                      thread;

    template <typename Caps, typename Count, typename Get>
    [[nodiscard]] std::vector<Device> list(Count count, Get get) const {
        std::vector<Device>        devices;
        std::map<std::string, int> ranks;
        for (UINT i = 0; i < count(); ++i) {
            Caps caps{};
            if (get(i, &caps, sizeof caps) != MMSYSERR_NOERROR) continue;
            if constexpr (requires { caps.wTechnology; })
                if (caps.wTechnology == MOD_SWSYNTH || caps.wTechnology == MOD_MAPPER) continue;   // the synthesiser of Windows is not an instrument
            auto name = narrow(caps.szPname);
            if (only.empty() || name == only) devices.push_back({i, idOf(name, ranks[name]++), name});
        }
        return devices;
    }
    [[nodiscard]] std::vector<Device> inputs() const { return list<MIDIINCAPSW>(midiInGetNumDevs, midiInGetDevCapsW); }
    [[nodiscard]] std::vector<Device> outputs() const { return list<MIDIOUTCAPSW>(midiOutGetNumDevs, midiOutGetDevCapsW); }

    static void CALLBACK received(HMIDIIN, UINT what, DWORD_PTR self, DWORD_PTR message, DWORD_PTR) {
        if (what != MIM_DATA) return;
        auto& impl = *reinterpret_cast<Impl*>(self);
        {
            const std::scoped_lock lock(impl.arrival);
            impl.waiting.push_back({static_cast<std::uint8_t>(message), static_cast<std::uint8_t>(message >> 8 & 0x7F), static_cast<std::uint8_t>(message >> 16 & 0x7F)});
        }
        impl.wake.notify_one();
    }

    /// Opens what is new and closes what left. True when something changed.
    bool connectAll() {
        const std::scoped_lock lock(mutex);
        const auto             in = inputs(), out = outputs();
        bool                   changed = false;
        const auto             leave   = [&](auto& open, const std::vector<Device>& present, auto close) {
            for (auto it = open.begin(); it != open.end();)
                if (std::ranges::none_of(present, [&](const Device& d) { return d.id == it->first; })) {
                    close(it->second);
                    it      = open.erase(it);
                    changed = true;
                }
                else ++it;
        };
        leave(sources, in, [](HMIDIIN handle) { midiInReset(handle); midiInClose(handle); });
        leave(destinations, out, [](HMIDIOUT handle) { midiOutReset(handle); midiOutClose(handle); });
        for (const auto& d : in) {
            HMIDIIN handle{};
            if (sources.contains(d.id) || midiInOpen(&handle, d.number, reinterpret_cast<DWORD_PTR>(&received), reinterpret_cast<DWORD_PTR>(this), CALLBACK_FUNCTION) != MMSYSERR_NOERROR) continue;
            midiInStart(handle);
            sources[d.id] = handle;
            changed       = true;
        }
        for (const auto& d : out) {
            HMIDIOUT handle{};
            if (destinations.contains(d.id) || midiOutOpen(&handle, d.number, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) continue;
            destinations[d.id] = handle;
            changed            = true;
        }
        return changed;
    }

    void run() {
        auto             next = std::chrono::steady_clock::now() + look;
        std::unique_lock lock(arrival);
        while (!stopping) {
            wake.wait_until(lock, next, [this] { return stopping || !waiting.empty(); });
            while (!waiting.empty() && !stopping) {
                const auto message = waiting.front();
                waiting.pop_front();
                lock.unlock();
                onMessage(message);
                lock.lock();
            }
            if (stopping || std::chrono::steady_clock::now() < next) continue;
            lock.unlock();
            if (connectAll()) onChange();
            next = std::chrono::steady_clock::now() + look;
            lock.lock();
        }
    }
};

MidiSystem::MidiSystem(std::function<void(MidiMessage)> onMessage, std::function<void()> onChange, std::string only) : impl_(std::make_unique<Impl>()) {
    impl_->onMessage = std::move(onMessage);
    impl_->onChange  = std::move(onChange);
    impl_->only      = std::move(only);
    impl_->connectAll();
    impl_->thread = std::thread([impl = impl_.get()] { impl->run(); });
}

MidiSystem::~MidiSystem() {
    {
        const std::scoped_lock lock(impl_->arrival);
        impl_->stopping = true;
    }
    impl_->wake.notify_one();
    impl_->thread.join();
    for (const auto& [id, handle] : impl_->sources) midiInReset(handle), midiInClose(handle);
    for (const auto& [id, handle] : impl_->destinations) midiOutReset(handle), midiOutClose(handle);
}

std::vector<MidiPort> MidiSystem::inputs() const {
    std::vector<MidiPort>  ports;
    const std::scoped_lock lock(impl_->mutex);
    for (auto& d : impl_->inputs())
        if (impl_->sources.contains(d.id)) ports.push_back({d.id, std::move(d.name)});
    return ports;
}

std::vector<MidiPort> MidiSystem::outputs() const {
    std::vector<MidiPort>  ports;
    const std::scoped_lock lock(impl_->mutex);
    for (auto& d : impl_->outputs())
        if (impl_->destinations.contains(d.id)) ports.push_back({d.id, std::move(d.name)});
    return ports;
}

void MidiSystem::send(int output, MidiMessage message) {
    const std::scoped_lock lock(impl_->mutex);
    if (const auto found = impl_->destinations.find(output); found != impl_->destinations.end())
        midiOutShortMsg(found->second, static_cast<DWORD>(message.status | message.data1 << 8 | message.data2 << 16));
}

}   // namespace partition
