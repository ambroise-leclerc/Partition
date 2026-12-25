// Partition on Android: the native library that org.partition.app.PartitionActivity loads. The page is in the system's WebView,
// without a socket.
#include "Host.hpp"

#include "../../generated/PartitionUI.hpp"

#include <webfront/frontend/AndroidWebView.hpp>

#include <filesystem>
#include <memory>
#include <string>

#include <jni.h>

namespace {
using Frontend = webfront::frontend::AndroidWebViewFrontend;
using App      = webfront::BasicWF<webfront::NetProvider, webfront::fs::DefaultFSWith<webfront::fs::PartitionUI>, webfront::http::DefaultBuffersPolicy, Frontend>;
// Made once: a rotation makes another activity and another page, and the application goes on.
std::unique_ptr<App>               application;
std::unique_ptr<partition::Studio> studio;

std::string textOf(JNIEnv* env, jstring text) {
    const char* const chars = env->GetStringUTFChars(text, nullptr);
    std::string       copy  = chars;
    env->ReleaseStringUTFChars(text, chars);
    return copy;
}
}   // namespace

extern "C" {

JNIEXPORT jstring JNICALL Java_org_partition_app_PartitionActivity_headersVersion(JNIEnv* env, jclass) {
    return env->NewStringUTF(std::string(webfront::version).c_str());
}

/// `resources`: the assets of the application, copied to files. `data`: the user's folder.
JNIEXPORT void JNICALL Java_org_partition_app_PartitionActivity_start(JNIEnv* env, jclass, jobject view, jstring resources, jstring data) {
    if (!application) {
        const std::filesystem::path files = textOf(env, resources);
        auto                        configuration = partition::app::configuration();
        configuration.port       = "0";
        configuration.directView = true;
        configuration.listen     = false;
        application              = std::make_unique<App>(std::move(configuration));
        studio                   = partition::app::connect(*application, {.scores = files / "scores", .engraving = files / "engraving", .catalogue = files / "catalogue.json", .data = textOf(env, data)});
    }
    Frontend::attachTo(env, view);
    application->show("index.html");
}

}   // extern "C"
