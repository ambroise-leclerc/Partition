// The development program: the same studio, with WebFront's developer environment, whose `wf` commands are also served to
// agents through MCP (docs/DEVELOPPEMENT.md). Not part of what is distributed.
#include "Host.hpp"

#include <webfront/DeveloperApp.hpp>
#include <webfront/automation/Enable.hpp>

#include <exception>
#include <iostream>

int main(int argc, char** argv) {
    try {
        webfront::NativeApp app{argc > 1 ? argv[1] : PARTITION_ASSETS "/.."};
        const auto          studio = partition::app::connect(app, partition::app::paths(), webfront::callers::anyone);   // a preview is not the proven view of the window; the server only listens to this Mac
        app.bootstrap("developer");
        const auto automation = webfront::automation::enableAutomation(
            app, {.grants = {"create", "init", "install", "restore", "check", "build", "test", "preview", "embed", "bindings", "inspect", "interact"}});
        app.show(automation->launchPage());
        automation->close();
        app.shutdown();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
