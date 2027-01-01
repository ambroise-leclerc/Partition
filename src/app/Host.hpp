// The bridge between the studio and the page: what crosses it, described field by field, the functions the page calls and
// the ones C++ calls. In the page a structure is the array of its fields in this order (ui/bridge.ts names them again).
#pragma once

#include <webfront/Callers.hpp>
#include <webfront/WebFront.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

import partition.library;
import partition.studio;

#define PARTITION_FIELD(member) field(#member, &T::member)

template <>
struct webfront::bridge::Struct<partition::PieceView> {
    using T                                = partition::PieceView;
    static constexpr std::string_view name = "Piece";
    static constexpr auto fields = std::tuple{PARTITION_FIELD(id), PARTITION_FIELD(title), PARTITION_FIELD(composer), PARTITION_FIELD(imported)};
};
template <>
struct webfront::bridge::Struct<partition::CatalogueEntry> {
    using T                                = partition::CatalogueEntry;
    static constexpr std::string_view name = "CatalogueEntry";
    static constexpr auto fields = std::tuple{PARTITION_FIELD(id), PARTITION_FIELD(title), PARTITION_FIELD(composer)};
};
template <>
struct webfront::bridge::Struct<partition::ScoreView> {
    using T                                = partition::ScoreView;
    static constexpr std::string_view name = "ScoreInfo";
    static constexpr auto fields =
        std::tuple{PARTITION_FIELD(id), PARTITION_FIELD(title), PARTITION_FIELD(composer), PARTITION_FIELD(source), PARTITION_FIELD(fifths), PARTITION_FIELD(noteId),
                   PARTITION_FIELD(notePitch), PARTITION_FIELD(noteStep), PARTITION_FIELD(noteOctave), PARTITION_FIELD(noteAlter), PARTITION_FIELD(noteHand),
                   PARTITION_FIELD(noteOnset), PARTITION_FIELD(noteBar), PARTITION_FIELD(noteFinger), PARTITION_FIELD(barNumber), PARTITION_FIELD(barMark),
                   PARTITION_FIELD(barStart), PARTITION_FIELD(barLength), PARTITION_FIELD(clefStaff), PARTITION_FIELD(clefAt), PARTITION_FIELD(clefSign),
                   PARTITION_FIELD(clefLine), PARTITION_FIELD(clefOctave)};
};
template <>
struct webfront::bridge::Struct<partition::TimelineView> {
    using T                                = partition::TimelineView;
    static constexpr std::string_view name = "Timeline";
    static constexpr auto fields =
        std::tuple{PARTITION_FIELD(at), PARTITION_FIELD(duration), PARTITION_FIELD(pitch), PARTITION_FIELD(hand), PARTITION_FIELD(note), PARTITION_FIELD(bar), PARTITION_FIELD(mine),
                   PARTITION_FIELD(visitBar), PARTITION_FIELD(visitAt), PARTITION_FIELD(visitLength), PARTITION_FIELD(beatAt), PARTITION_FIELD(beatStrong), PARTITION_FIELD(length),
                   PARTITION_FIELD(start), PARTITION_FIELD(tempo), PARTITION_FIELD(tempoAt), PARTITION_FIELD(tempoValue)};
};
template <>
struct webfront::bridge::Struct<partition::Request> {
    using T                                = partition::Request;
    static constexpr std::string_view name = "Request";
    static constexpr auto fields =
        std::tuple{PARTITION_FIELD(first), PARTITION_FIELD(last), field("mode", &T::mode, 0, 2), PARTITION_FIELD(right), PARTITION_FIELD(left), field("speed", &T::speed, .1, 2.),
                   PARTITION_FIELD(loop), PARTITION_FIELD(metronome), PARTITION_FIELD(accompany), PARTITION_FIELD(countIn), PARTITION_FIELD(repeats), PARTITION_FIELD(progressive),
                   PARTITION_FIELD(stage), field("onTimeWindow", &T::onTimeWindow, .02, .3), PARTITION_FIELD(autoStart)};
};
template <>
struct webfront::bridge::Struct<partition::StateView> {
    using T                                = partition::StateView;
    static constexpr std::string_view name = "State";
    static constexpr auto fields = std::tuple{PARTITION_FIELD(mode), PARTITION_FIELD(running), PARTITION_FIELD(waiting), PARTITION_FIELD(position), PARTITION_FIELD(ticksPerSecond),
                                              PARTITION_FIELD(limit), PARTITION_FIELD(speed)};
};
template <>
struct webfront::bridge::Struct<partition::JudgementsView> {
    using T                                = partition::JudgementsView;
    static constexpr std::string_view name = "Judgements";
    static constexpr auto fields =
        std::tuple{PARTITION_FIELD(verdict), PARTITION_FIELD(event), PARTITION_FIELD(pitch), PARTITION_FIELD(bar), PARTITION_FIELD(at), PARTITION_FIELD(offset)};
};
template <>
struct webfront::bridge::Struct<partition::ReportView> {
    using T                                = partition::ReportView;
    static constexpr std::string_view name = "Report";
    static constexpr auto fields =
        std::tuple{PARTITION_FIELD(mode), PARTITION_FIELD(stage), PARTITION_FIELD(expected), PARTITION_FIELD(hit), PARTITION_FIELD(wrong), PARTITION_FIELD(missed),
                   PARTITION_FIELD(onTime), PARTITION_FIELD(early), PARTITION_FIELD(late), PARTITION_FIELD(accuracy), PARTITION_FIELD(punctuality), PARTITION_FIELD(meanOffset),
                   PARTITION_FIELD(spread), PARTITION_FIELD(hesitation), PARTITION_FIELD(speed), PARTITION_FIELD(bar), PARTITION_FIELD(barExpected), PARTITION_FIELD(barHit),
                   PARTITION_FIELD(barWrong), PARTITION_FIELD(barHesitation), PARTITION_FIELD(success), PARTITION_FIELD(canReplay), PARTITION_FIELD(followUp),
                   PARTITION_FIELD(focusFirst), PARTITION_FIELD(focusLast)};
};
template <>
struct webfront::bridge::Struct<partition::ProgressView> {
    using T                                = partition::ProgressView;
    static constexpr std::string_view name = "Progress";
    static constexpr auto fields =
        std::tuple{PARTITION_FIELD(first), PARTITION_FIELD(last), PARTITION_FIELD(validated), PARTITION_FIELD(streak), PARTITION_FIELD(streakAt), PARTITION_FIELD(lastDay), PARTITION_FIELD(dueDay),
                   PARTITION_FIELD(seen), PARTITION_FIELD(best), PARTITION_FIELD(part), PARTITION_FIELD(stages), PARTITION_FIELD(adviceReason), PARTITION_FIELD(advicePassage),
                   PARTITION_FIELD(adviceStage), PARTITION_FIELD(weakBar), PARTITION_FIELD(weakRate), PARTITION_FIELD(runTime), PARTITION_FIELD(runAccuracy),
                   PARTITION_FIELD(runPunctuality), PARTITION_FIELD(runSpeed), PARTITION_FIELD(runMeanOffset), PARTITION_FIELD(runFirst), PARTITION_FIELD(runLast),
                   PARTITION_FIELD(runMode), PARTITION_FIELD(runRating)};
};
template <>
struct webfront::bridge::Struct<partition::DevicesView> {
    using T                                = partition::DevicesView;
    static constexpr std::string_view name = "Devices";
    static constexpr auto fields = std::tuple{PARTITION_FIELD(inputs), PARTITION_FIELD(outputIds), PARTITION_FIELD(outputs), PARTITION_FIELD(chosen)};
};

#undef PARTITION_FIELD

namespace partition::app {

/// Where the scores, the catalogue and Verovio's data are: beside the installed program, or in the sources when it runs from its
/// build directory. PARTITION_DATA, PARTITION_SILENT and PARTITION_INSTRUMENT are for tests: another user folder, no sound at all, and a single instrument (the virtual piano, not the one somebody is playing).
[[nodiscard]] Paths paths();

/// What every version of the application shares: the window, and where the page may go. It reads the scores of the catalogue
/// from these two addresses (ui/catalogue.ts), and nothing else outside the application.
[[nodiscard]] inline webfront::WebFrontConfig configuration() {
    webfront::WebFrontConfig config{.window = {.title = "Partition", .width = 1440, .height = 900, .minimumWidth = 360, .minimumHeight = 480, .rememberAs = "partition"}};
    config.contentPolicy.contentSecurityPolicy =
        "default-src 'self'; connect-src 'self' ws://127.0.0.1:* ws://localhost:* https://raw.githubusercontent.com https://cdn.jsdelivr.net; "
        "script-src 'self' 'unsafe-inline' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; font-src 'self' data:; object-src 'none'; base-uri 'self'";
    return config;
}

/// Opens a studio whose page is shown by `app`, any WebFront application. The studio must be destroyed before `app`.
/// `callers`: who may use it; by default the page of the application's own window, nobody else.
template <typename App>
std::unique_ptr<Studio> connect(App& app, const Paths& files, const webfront::callers::Requirement& mine = webfront::callers::localClient) {
    // Positions replace one another; everything else is an event that the page must see.
    auto studio = std::make_unique<Studio>(files, Listeners{
        .state      = [&app](const StateView& state) { app.broadcast("partition.onState", {.maxPendingWrites = 2})(state); },
        .judgements = [&app](const JudgementsView& judgements) { app.broadcast("partition.onJudgements")(judgements); },
        .key        = [&app](int pitch, int velocity, int who) { app.broadcast("partition.onKey")(pitch, velocity, who); },
        .pedal      = [&app](bool down) { app.broadcast("partition.onPedal")(down); },
        .beat       = [&app](bool strong) { app.broadcast("partition.onBeat")(strong); },
        .report     = [&app](const ReportView& report) { app.broadcast("partition.onReport")(report); },
        .devices    = [&app](const DevicesView& devices) { app.broadcast("partition.onDevices")(devices); }});
    auto& s = *studio;
    app.cppFunction("studio.pieces", [&s] { return s.pieces(); }, mine);
    app.cppFunction("studio.open", [&s](std::string id) { return s.open(id); }, mine);
    app.cppFunction("studio.openLast", [&s] { return s.openLast(); }, mine);
    app.cppFunction("studio.openReading", [&s](int clefs, int level, std::uint32_t seed) { return s.openReading(clefs, level, seed); }, mine);
    app.cppFunction("studio.openScale", [&s](std::string key) { return s.openScale(key); }, mine);
    app.cppFunction("studio.openBrokenChords", [&s] { return s.openBrokenChords(); }, mine);
    app.cppFunction("studio.import", [&s](std::string name, std::vector<std::uint8_t> bytes) { return s.import(name, bytes); }, mine);
    app.cppFunction("studio.catalogue", [&s] { return s.catalogue(); }, mine);
    app.cppFunction("studio.add", [&s](partition::CatalogueEntry entry, std::vector<std::uint8_t> bytes) { return s.add(entry, bytes); }, mine);
    app.cppFunction("studio.remove", [&s](std::string id) { s.remove(id); }, mine);
    app.cppFunction("studio.engrave", [&s](double width, double zoom, bool continuous) { return s.engrave(width, zoom, continuous); }, mine);
    app.cppFunction("studio.prepare", [&s](Request request) { return s.prepare(request); }, mine);
    app.cppFunction("studio.play", [&s] { s.play(); }, mine);
    app.cppFunction("studio.pause", [&s] { s.pause(); }, mine);
    app.cppFunction("studio.seek", [&s](int at) { s.seek(at); }, mine);
    app.cppFunction("studio.setSpeed", [&s](double speed) { s.setSpeed(speed); }, mine);
    app.cppFunction("studio.setOptions", [&s](bool loop, bool metronome, bool progressive, double window, bool autoStart) { s.setOptions(loop, metronome, progressive, window, autoStart); }, mine);
    app.cppFunction("studio.replay", [&s] { s.replay(); }, mine);
    app.cppFunction("studio.rate", [&s](int rating) { s.rate(rating); }, mine);
    app.cppFunction("studio.key", [&s](int pitch, int velocity) { s.key(pitch, velocity); }, mine);
    app.cppFunction("studio.progress", [&s] { return s.progress(); }, mine);
    app.cppFunction("studio.requestFor", [&s](int passage, int stage) { return s.requestFor(passage, stage); }, mine);
    app.cppFunction("studio.aidFor", [&s](int stage) { return s.aidFor(stage); }, mine);
    app.cppFunction("studio.devices", [&s] { return s.devices(); }, mine);
    app.cppFunction("studio.chooseOutput", [&s](int id) { s.chooseOutput(id); }, mine);
    return studio;
}

}   // namespace partition::app
