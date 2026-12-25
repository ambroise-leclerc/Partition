// Partition: the application.
#include "Host.hpp"

#include "../../generated/PartitionUI.hpp"

#include <webfront/frontend/NativeWebView.hpp>

#include <exception>
#include <iostream>

namespace {
using App = webfront::BasicWF<webfront::NetProvider, webfront::fs::DefaultFSWith<webfront::fs::PartitionUI>, webfront::http::DefaultBuffersPolicy,
                              webfront::frontend::NativeWebViewFrontend>;
}

int main() {
    try {
        App        app{{.window = {.title = "Partition", .width = 1440, .height = 900}}};
        const auto studio = partition::app::connect(app);
        app.show("index.html");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
