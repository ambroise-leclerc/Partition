// Partition on iPhone and iPad: the page in the view of the application, without a socket.
#include "Host.hpp"

#include "../../generated/PartitionUI.hpp"

#include <webfront/frontend/UIKitHost.hpp>
#include <webfront/frontend/UIKitWKWebView.hpp>

#include <memory>

namespace {
using Frontend = webfront::frontend::UIKitWKWebViewFrontend;
using App      = webfront::BasicWF<webfront::NetProvider, webfront::fs::DefaultFSWith<webfront::fs::PartitionUI>, webfront::http::DefaultBuffersPolicy, Frontend>;
// They last as long as the process: the system ends it without warning.
std::unique_ptr<App>               application;
std::unique_ptr<partition::Studio> studio;
}   // namespace

int main(int argc, char** argv) {
    return webfront::frontend::runUIKitApplication(argc, argv, [](void* viewController) {
        auto configuration       = partition::app::configuration();
        configuration.port       = "0";
        configuration.directView = true;
        configuration.listen     = false;
        application              = std::make_unique<App>(std::move(configuration));
        studio                   = partition::app::connect(*application, partition::app::paths());
        Frontend::attachTo(viewController);
        application->show("index.html");
    });
}
