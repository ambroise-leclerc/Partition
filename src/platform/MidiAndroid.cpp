// partition.midi: the instruments of Android. The MidiManager only exists in Java: org.partition.app.Pianos opens the
// instruments and gives their bytes to the functions below, which know the only MidiSystem of the application.
module;

#include <jni.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <utility>
#include <vector>

module partition.midi;

namespace partition {
namespace {

struct Bridge {
    std::mutex            mutex;
    JavaVM*               machine{};
    jclass                pianos{};
    jmethodID             send{};
    std::vector<MidiPort> inputs, outputs;
    std::map<int, MidiBytes> streams;
    std::function<void(MidiMessage)> onMessage;
    std::function<void()>            onChange;
};
Bridge& bridge() {
    static Bridge one;
    return one;
}

/// The Java environment of this thread; the threads of the application are attached until they end.
JNIEnv* environment(JavaVM* machine) {
    if (machine == nullptr) return nullptr;
    JNIEnv* env = nullptr;
    if (machine->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_OK) return env;
    struct Attached {
        JavaVM* machine;
        ~Attached() { machine->DetachCurrentThread(); }
    };
    if (machine->AttachCurrentThread(&env, nullptr) != JNI_OK) return nullptr;
    thread_local const Attached attached{machine};
    return env;
}

std::vector<MidiPort> portsOf(JNIEnv* env, jintArray ids, jobjectArray names) {
    std::vector<MidiPort> ports;
    std::vector<jint>     numbers(static_cast<std::size_t>(env->GetArrayLength(ids)));
    env->GetIntArrayRegion(ids, 0, static_cast<jsize>(numbers.size()), numbers.data());
    for (std::size_t i = 0; i < numbers.size(); ++i) {
        const auto  name = static_cast<jstring>(env->GetObjectArrayElement(names, static_cast<jsize>(i)));
        const char* text = env->GetStringUTFChars(name, nullptr);
        ports.push_back({numbers[i], text});
        env->ReleaseStringUTFChars(name, text);
        env->DeleteLocalRef(name);
    }
    return ports;
}

}   // namespace

struct MidiSystem::Impl {
    std::string only;
    [[nodiscard]] std::vector<MidiPort> usable(std::vector<MidiPort> ports) const {
        if (!only.empty()) std::erase_if(ports, [this](const MidiPort& p) { return p.name != only; });
        return ports;
    }
};

MidiSystem::MidiSystem(std::function<void(MidiMessage)> onMessage, std::function<void()> onChange, std::string only) : impl_(std::make_unique<Impl>()) {
    impl_->only = std::move(only);
    const std::scoped_lock lock(bridge().mutex);
    bridge().onMessage = std::move(onMessage);
    bridge().onChange  = std::move(onChange);
}

MidiSystem::~MidiSystem() {
    const std::scoped_lock lock(bridge().mutex);
    bridge().onMessage = nullptr;
    bridge().onChange  = nullptr;
}

std::vector<MidiPort> MidiSystem::inputs() const {
    const std::scoped_lock lock(bridge().mutex);
    return impl_->usable(bridge().inputs);
}
std::vector<MidiPort> MidiSystem::outputs() const {
    const std::scoped_lock lock(bridge().mutex);
    return impl_->usable(bridge().outputs);
}

void MidiSystem::send(int output, MidiMessage message) {
    auto* env = environment(bridge().machine);
    if (env == nullptr || bridge().pianos == nullptr) return;
    env->CallStaticVoidMethod(bridge().pianos, bridge().send, static_cast<jint>(output), static_cast<jint>(message.status), static_cast<jint>(message.data1), static_cast<jint>(message.data2));
    if (env->ExceptionCheck()) env->ExceptionClear();   // the instrument left meanwhile
}

}   // namespace partition

extern "C" {

JNIEXPORT void JNICALL Java_org_partition_app_Pianos_begin(JNIEnv* env, jclass type) {
    auto&                  b = partition::bridge();
    const std::scoped_lock lock(b.mutex);
    if (b.pianos != nullptr) return;
    env->GetJavaVM(&b.machine);
    b.send   = env->GetStaticMethodID(type, "send", "(IIII)V");
    b.pianos = static_cast<jclass>(env->NewGlobalRef(type));
}

JNIEXPORT void JNICALL Java_org_partition_app_Pianos_changed(JNIEnv* env, jclass, jintArray inputIds, jobjectArray inputNames, jintArray outputIds, jobjectArray outputNames) {
    std::function<void()> tell;
    {
        auto&                  b = partition::bridge();
        const std::scoped_lock lock(b.mutex);
        b.inputs  = partition::portsOf(env, inputIds, inputNames);
        b.outputs = partition::portsOf(env, outputIds, outputNames);
        tell      = b.onChange;
    }
    if (tell) tell();
}

JNIEXPORT void JNICALL Java_org_partition_app_Pianos_received(JNIEnv* env, jclass, jint input, jbyteArray bytes, jint offset, jint count) {
    std::array<std::uint8_t, 1024>      data{};
    std::vector<partition::MidiMessage> messages;
    std::function<void(partition::MidiMessage)> tell;
    {
        auto&                  b = partition::bridge();
        const std::scoped_lock lock(b.mutex);
        for (jint done = 0; done < count;) {
            const jint size = std::min(count - done, static_cast<jint>(data.size()));
            env->GetByteArrayRegion(bytes, offset + done, size, reinterpret_cast<jbyte*>(data.data()));
            b.streams[input].read({data.data(), static_cast<std::size_t>(size)}, [&](partition::MidiMessage m) { messages.push_back(m); });
            done += size;
        }
        tell = b.onMessage;
    }
    if (tell)
        for (const auto message : messages) tell(message);
}

}   // extern "C"
