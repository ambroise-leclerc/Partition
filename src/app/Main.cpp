// Partition on a computer: a window of its own, or the system browser when `--browser` asks for it.
#include "Host.hpp"

#include "../../generated/PartitionUI.hpp"

#include <webfront/frontend/NativeWebView.hpp>

#include <exception>
#include <iostream>
#include <memory>
#include <string_view>

namespace {
template <typename Frontend>
using App = webfront::BasicWF<webfront::NetProvider, webfront::fs::DefaultFSWith<webfront::fs::PartitionUI>, webfront::http::DefaultBuffersPolicy, Frontend>;
using Window  = App<webfront::frontend::NativeWebViewFrontend>;
using Browser = App<webfront::frontend::DefaultBrowserFrontend>;

template <typename Application>
int show(Application& app) {
    const auto studio = partition::app::connect(app, partition::app::paths());
    app.show("index.html");
    return 0;
}

int openBrowser() {
    auto configuration = partition::app::configuration();
    // A tab of the browser cannot prove that it is ours: whoever runs a program on this computer may use the studio meanwhile.
    configuration.trustLoopbackClients = true;
    Browser app{std::move(configuration)};
    std::cout << "Partition s'ouvre dans votre navigateur. Fermez ce programme quand vous avez fini.\n";
    return show(app);
}
}   // namespace

int main(int argc, char** argv) {
    try {
        for (int i = 1; i < argc; ++i) {
            const std::string_view option = argv[i];
            if (option == "--browser") return openBrowser();
            if (option.starts_with("-psn")) continue;   // the Finder of the older systems
            std::cerr << "Usage : Partition [--browser]\n  --browser   ouvre l'application dans le navigateur plutôt que dans sa fenêtre\n";
            return 2;
        }
        std::unique_ptr<Window> app;
        try {
            app = std::make_unique<Window>(partition::app::configuration());
        } catch (const std::exception& error) {
            std::cerr << "La fenêtre de l'application n'est pas disponible : " << error.what() << '\n';
            return openBrowser();
        }
        return show(*app);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

#if defined(_WIN32) && !defined(PARTITION_CONSOLE)
#define NOMINMAX
#include <windows.h>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) { return main(__argc, __argv); }
#endif
