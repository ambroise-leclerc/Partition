// partition.engraving: the only unit that sees Verovio.
module;

#include <algorithm>
#include <cmath>
#include <expected>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <toolkit.h>

module partition.engraving;

namespace partition {

struct Engraver::Impl {
    vrv::Toolkit toolkit{false};
    bool         loaded{};
    std::string  xml;
};

Engraver::Engraver(const std::string& resources) : impl_(std::make_unique<Impl>()) {
    vrv::EnableLog(vrv::LOG_ERROR);
    impl_->toolkit.SetResourcePath(resources);
}

Engraver::~Engraver() = default;

std::expected<void, std::string> Engraver::load(std::string_view musicXml) {
    impl_->xml    = musicXml;
    impl_->loaded = false;
    return {};
}

std::string Engraver::render(const Layout& layout) {
    // Verovio's unit: at scale 100, a page unit is a tenth of a pixel and a staff is 72 pixels high.
    const int  scale = std::clamp(static_cast<int>(std::lround(48 * layout.zoom)), 15, 200);
    const auto width = std::clamp(static_cast<int>(layout.width * 100 / scale), 400, 100000);
    impl_->toolkit.SetOptions(std::format(
        R"({{"scale":{},"pageWidth":{},"pageHeight":60000,"adjustPageHeight":true,"adjustPageWidth":{},"breaks":"{}","header":"none","footer":"none",)"
        R"("pageMarginLeft":30,"pageMarginRight":30,"pageMarginTop":60,"pageMarginBottom":60,"spacingSystem":10,"spacingStaff":10,)"
        R"("svgAdditionalAttribute":["note@dur","note@dots","note@grace","chord@dur","chord@dots","rest@dur","rest@dots","clef@shape","clef@line","clef@dis","meterSig@count","meterSig@unit","meterSig@sym","accid@accid","artic@artic","hairpin@form","pedal@dir","octave@dis","octave@dis.place","barLine@form","tuplet@num","dynam@val"],)"
        R"("spacingNonLinear":0.55,"spacingLinear":0.32,"justifyVertically":false,"minLastJustification":0.5,"svgViewBox":false,"svgRemoveXlink":true,"xmlIdSeed":7}})",
        scale, width, layout.continuous, layout.continuous ? "none" : "auto"));
    if (!impl_->loaded) {
        impl_->toolkit.SetInputFrom("xml");
        if (!impl_->toolkit.LoadData(impl_->xml)) return {};
        impl_->loaded = true;
    }
    else impl_->toolkit.RedoLayout();
    return impl_->toolkit.RenderToSVG(1);
}

}   // namespace partition
