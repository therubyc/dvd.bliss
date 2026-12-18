#include "DeviceEditor.h"
#include <BinaryData.h>

namespace
{
using namespace px;
namespace C = px::col;

constexpr std::array<const char*, 11> filterNames {"CLASSIC", "LP 12", "LP 24", "BP", "HP", "NOTCH", "MORPH", "COMB +", "COMB -", "PHASE", "DUAL"};
constexpr std::array<juce::uint32, 5> engineColours {C::cyan, C::mag, C::green, C::orange, C::blue};
// The eight sources on the mod strip, as ModSource values.
constexpr std::array<int, 8> stripSources {1, 2, 3, 4, 5, 6, 7, 10};
constexpr std::array<const char*, 11> sourceShort {"OFF", "LFO 1", "LFO 2", "ENV 3", "VEL", "KEY", "MOD WH", "PRESS", "TRACK", "AMP", "CONTOUR"};
constexpr std::array<const char*, 11> sourceHelp {"", "lfo 1, restarts per note", "lfo 2, restarts per note", "envelope 3, free to route",
    "how hard you hit the key", "where you play on the keyboard", "modwheel, cc 1", "channel or poly aftertouch",
    "the drawn tracking curve", "the amp envelope", "the filter contour"};
constexpr std::array<const char*, 14> targetShort {"OFF", "CUTOFF", "RES", "PITCH", "PITCH B", "PULSE", "B MIX", "RING", "NOISE",
    "PAN", "LEVEL", "COMB PITCH", "FEEDBACK", "SCAN"};

juce::String percent(float v) { return juce::String(juce::roundToInt(v * 100.0f)); }
float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
}

DeviceEditor::DeviceEditor(BlissProcessor& p) : AudioProcessorEditor(p), processor(p)
{
    const auto load = [](const char* data, int size) { return juce::Typeface::createSystemTypefaceFor(data, static_cast<std::size_t>(size)); };
    faces = {load(BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize),
             load(BinaryData::JetBrainsMonoMedium_ttf, BinaryData::JetBrainsMonoMedium_ttfSize),
             load(BinaryData::JetBrainsMonoBold_ttf, BinaryData::JetBrainsMonoBold_ttfSize),
             load(BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize),
             load(BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize)};
    backButton.onClick = [this] { showPage(Page::voice); };
    addChildComponent(backButton);
    constrainer.setFixedAspectRatio(static_cast<double>(W) / H);
    constrainer.setSizeLimits(W, H, W * 3, H * 3);
    setConstrainer(&constrainer);
    setResizable(true, true);
    setSize(W * 2, H * 2);
    render();
    startTimerHz(30);
}

DeviceEditor::~DeviceEditor()
{
    if (dragging && dragRegion.param.isNotEmpty())
        if (auto* parameter = processor.state.getParameter(dragRegion.param))
            parameter->endChangeGesture();
}

juce::Font DeviceEditor::font(Face face, float size) const
{
    return juce::Font(juce::FontOptions(faces[static_cast<std::size_t>(face)]).withPointHeight(size));
}

void DeviceEditor::showPage(Page next)
{
    popOpen = false;
    if (next == Page::lab)
    {
        if (classic == nullptr)
        {
            classic = std::make_unique<BlissEditor>(processor);
            addChildComponent(*classic);
        }
        current = next;
        setResizable(false, false);
        setConstrainer(nullptr);
        setSize(classic->getWidth(), classic->getHeight() + 34);
        classic->setVisible(true);
        backButton.setVisible(true);
        resized();
        return;
    }
    const bool fromLab = current == Page::lab;
    current = next;
    if (fromLab)
    {
        if (classic != nullptr)
            classic->setVisible(false);
        backButton.setVisible(false);
        setConstrainer(&constrainer);
        setResizable(true, true);
        setSize(W * 2, H * 2);
    }
    render();
    repaint();
}

void DeviceEditor::resized()
{
    if (current == Page::lab && classic != nullptr)
    {
        backButton.setBounds(8, 4, 160, 26);
        classic->setBounds(0, 34, classic->getWidth(), classic->getHeight());
    }
}

void DeviceEditor::timerCallback()
{
    if (current == Page::lab)
        return;
    clock += 1.0 / 30.0;
    render();
    repaint();
}

juce::Image DeviceEditor::snapshot()
{
    render();
    return createComponentSnapshot(getLocalBounds());
}

// ---------- parameters ----------
float DeviceEditor::norm(const juce::String& id) const
{
    auto* parameter = processor.state.getParameter(id);
    return parameter != nullptr ? parameter->getValue() : 0.0f;
}

void DeviceEditor::setNorm(const juce::String& id, float value)
{
    if (auto* parameter = processor.state.getParameter(id))
        parameter->setValueNotifyingHost(clamp01(value));
}

juce::String DeviceEditor::valueText(const juce::String& id) const
{
    const float v = processor.get(id);
    if (id == "cutoff" || id == "end")
        return juce::String(juce::roundToInt(v)) + " Hz";
    if (id == "attack" || id == "release" || id == "ampDecay" || id == "envTime" || id.startsWith("modAttack")
        || id == "modDecay" || id == "modRelease")
        return v < 1.0f ? juce::String(juce::roundToInt(v * 1000.0f)) + " ms" : juce::String(v, 2) + " s";
    if (id == "tune")
        return (v > 0 ? "+" : "") + juce::String(juce::roundToInt(v)) + " st";
    if (id == "detune")
        return (v > 0 ? "+" : "") + juce::String(juce::roundToInt(v)) + " ct";
    if (id == "envAmount" || id == "filterLfo")
        return (v > 0 ? "+" : "") + juce::String(v, 1) + " oct";
    if (id == "modLfo1" || id == "modLfo2" || id == "lfoRate")
        return juce::String(v, v < 1 ? 2 : 1) + " Hz";
    if (id == "bpm")
        return juce::String(juce::roundToInt(v));
    if (id == "sparkleTime")
        return juce::String(juce::roundToInt(v)) + " ms";
    if (auto* parameter = processor.state.getParameter(id))
        if (dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr)
            return parameter->getCurrentValueAsText().toUpperCase();
    if (id == "sparkleMix")
        return percent(v / .85f);
    return percent(norm(id));
}

int DeviceEditor::freeRoute() const
{
    for (int i = 0; i < bliss::modRoutes; ++i)
        if (processor.get(BlissProcessor::modRouteId(i, 0)) < .5f || processor.get(BlissProcessor::modRouteId(i, 1)) < .5f)
            return i;
    return -1;
}

void DeviceEditor::addRoute(int source, int target, float depth)
{
    const int slot = freeRoute();
    if (slot < 0)
    {
        status = "all ten matrix routes are in use";
        return;
    }
    setPlain("modOn", 1.0f);
    setPlain(BlissProcessor::modRouteId(slot, 0), static_cast<float>(source));
    setPlain(BlissProcessor::modRouteId(slot, 1), static_cast<float>(target));
    setPlain(BlissProcessor::modRouteId(slot, 2), depth);
}

std::vector<std::pair<float, bool>> DeviceEditor::modsFor(int target) const
{
    std::vector<std::pair<float, bool>> mods;
    if (target <= 0 || processor.get("modOn") < .5f)
        return mods;
    const bool lit = (popOpen && pop.target == target);
    int hoveredSource = 0;
    for (const auto& r : regions)
        if (r.id == hoverId && r.source > 0)
            hoveredSource = r.source;
    for (int i = 0; i < bliss::modRoutes; ++i)
    {
        const int source = static_cast<int>(processor.get(BlissProcessor::modRouteId(i, 0)));
        if (source > 0 && static_cast<int>(processor.get(BlissProcessor::modRouteId(i, 1))) == target)
            mods.emplace_back(processor.get(BlissProcessor::modRouteId(i, 2)), lit || source == hoveredSource);
    }
    return mods;
}

void DeviceEditor::browse(int bank, int number)
{
    processor.loadRomPatch(bank, number);
    status = processor.romLabel() + "  " + processor.romName();
}

// ---------- regions ----------
bool DeviceEditor::reg(Region r)
{
    const bool hot = r.id == hoverId;
    regions.push_back(std::move(r));
    return hot;
}

const DeviceEditor::Region* DeviceEditor::at(float x, float y) const
{
    for (auto it = regions.rbegin(); it != regions.rend(); ++it)
        if (x >= it->x && y >= it->y && x < it->x + it->w && y < it->y + it->h)
        {
            if (popOpen && !it->inPop)
            {
                // Inside the popover only its own regions answer.
                bool insidePop = false;
                for (const auto& other : regions)
                    if (other.id == "popbg" && x >= other.x && y >= other.y && x < other.x + other.w && y < other.y + other.h)
                        insidePop = true;
                if (insidePop)
                    return nullptr;
            }
            return &*it;
        }
    return nullptr;
}

juce::Point<float> DeviceEditor::toCanvas(juce::Point<float> p) const
{
    return {p.x * W / static_cast<float>(getWidth()), p.y * H / static_cast<float>(getHeight())};
}

bool DeviceEditor::knob(float cx, float cy, const juce::String& param, const juce::String& label, const juce::String& help,
                        int target, juce::uint32 colour)
{
    Region r {cx - 13, cy - 13, 26, 40, param, param, help, label};
    r.target = target;
    const auto mods = modsFor(target);
    if (target > 0)
        r.help << (mods.empty() ? "  - click to add a mod" : "  - click: " + juce::String(mods.size()) + " mod" + (mods.size() > 1 ? "s" : ""));
    const bool hot = reg(r);
    canvas.knob(cx, cy, 10, norm(param), label, mods, hot, valueText(param), colour, popOpen && pop.target == target && target > 0);
    return hot;
}

bool DeviceEditor::fader(float x, float y, const juce::String& param, const juce::String& label, const juce::String& help, int target)
{
    Region r {x - 9, y - 8, 18, 92, param, param, help, label};
    r.target = target;
    r.vertical = true;
    if (target > 0)
        r.help << "  - click for its mods";
    const bool hot = reg(r);
    for (const auto& [depth, lit] : modsFor(target))
        canvas.rect(x + 14, std::floor(y + (1 - norm(param)) * 58), 2, std::floor(std::abs(depth) * 58), lit ? C::red : C::m5);
    canvas.fader(x, y, 58, norm(param), label, valueText(param), hot || (popOpen && pop.target == target && target > 0));
    return hot;
}

bool DeviceEditor::clickButton(float x, float y, float w, float h, const juce::String& id, const juce::String& label, bool on,
                               const juce::String& help, std::function<void()> click, float size, juce::uint32 colour)
{
    Region r {x, y, w, h, id, {}, help, label};
    r.click = std::move(click);
    const bool hot = reg(std::move(r));
    canvas.button(x, y, w, h, label, on, hot, size, colour);
    return hot;
}

// ---------- drawing ----------
void DeviceEditor::render()
{
    regions.clear();
    canvas.begin();
    canvas.chassis(4, 4, 632, 394, 7);
    header();
    bankRow();
    switch (current)
    {
        case Page::mod: modPage(); break;
        case Page::fx: fxPage(); break;
        case Page::chord: chordPage(); break;
        case Page::combi: combiPage(); break;
        case Page::seq: seqPage(); break;
        default: voicePage(); break;
    }
    popover();
    if (dragging && modDrag)
        canvas.line(downAt.x, downAt.y, mouse.x, mouse.y, C::red, 2);
    juce::String message = status;
    for (const auto& r : regions)
        if (r.id == hoverId && r.help.isNotEmpty())
            message = r.help;
    if (message.isEmpty())
        message = current == Page::voice ? "engine, mix, filter, amp. click a knob to see what moves it, drag a mod handle onto a knob"
                : current == Page::mod ? "every route of the matrix. click a source or target to change it, drag a bar for depth"
                : current == Page::fx ? "space, ensemble, delay and hall after the voices. 0 = off"
                : current == Page::seq ? "seq: three lanes with their own lengths. hold keys and the lanes play them"
                : current == Page::combi ? "combi: drag the zone boxes up or down. a zone can split the keyboard or switch by velocity"
                : "chords are optional. off = the synth plays exactly what you press";
    canvas.text("> " + message.substring(0, 130), 8, 407.5f, 10.5f, C::white);
    canvas.end();
}

void DeviceEditor::header()
{
    auto& g = canvas;
    g.text("dvd.bliss", 14, 27, 22, C::silk, Face::sansBold);
    g.text("POLY ROM SYNTH", 15, 36, 9.5f, C::m4, Face::monoMedium);
    const bool used = processor.state.state.hasProperty("romBank");
    const int bank = processor.romBank(), number = processor.romNumber();
    g.glass(90, 11, 182, 27);
    g.text(used ? juce::String(bliss::romBankNames[static_cast<std::size_t>(bank)]) : juce::String("INIT"), 95, 20, 9.5f, C::red, Face::monoBold);
    if (used)
        g.text("BANK " + juce::String(bank) + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + juce::String(number).paddedLeft('0', 3),
               132, 20, 9.5f, C::dimw);
    g.text(processor.romName().toUpperCase(), 95, 33.5f, 14, C::white, Face::sans);
    g.glare(90, 11, 182, 27);
    reg({90, 11, 150, 27, "lcd", {}, "1000 patches: 10 banks of 100. bank 9 is yours: BURN saves the current sound there"});
    clickButton(244, 13, 13, 11, "prev", juce::String("<"), false, "previous patch",
                [this, bank, number, used] { browse(used ? bank : 0, used ? (number + bliss::romPatches - 1) % bliss::romPatches : 0); }, 8);
    clickButton(258, 13, 13, 11, "next", juce::String(">"), false, "next patch",
                [this, bank, number, used] { browse(used ? bank : 0, used ? (number + 1) % bliss::romPatches : 0); }, 8);
    clickButton(244, 26, 27, 11, "burn", "BURN", false, "burn the current sound into the user bank 9 (next free slot)", [this]
    {
        int slot = processor.romBank() == bliss::userBank && processor.state.state.hasProperty("romBank") ? processor.romNumber() : -1;
        for (int n = 0; slot < 0 && n < bliss::romPatches; ++n)
            if (BlissProcessor::rom().at(bliss::userBank, n).empty())
                slot = n;
        slot = std::max(slot, 0);
        const auto previous = BlissProcessor::rom().at(bliss::userBank, slot);
        const auto name = previous.empty() ? "USER " + juce::String(slot).paddedLeft('0', 3) : previous.name;
        status = processor.burn(slot, name) ? "burned to user bank 9 / " + juce::String(slot).paddedLeft('0', 3) : "could not write the user bank";
    }, 8);

    g.text("ERA", 279, 18, 10, C::silk, Face::monoMedium);
    const int era = static_cast<int>(processor.get("era"));
    constexpr std::array<const char*, 3> eraHelp {"era 82: analog board, more tolerance and drift, soft saturation",
        "era 91: hybrid rom board, 12 bit 32 kHz converter", "era 98: workstation, clean, brighter and wider"};
    for (int k = 0; k < 3; ++k)
        clickButton(279.0f + static_cast<float>(k) * 20, 21, 19, 15, "era" + juce::String(k), juce::String(82 + (k == 1 ? 9 : k == 2 ? 16 : 0)),
                    era == k, eraHelp[static_cast<std::size_t>(k)], [this, k] { setPlain("era", static_cast<float>(k)); }, 10);
    const bool locked = processor.get("eraLock") > .5f;
    const bool lockHot = reg({306, 10, 36, 10, "lock", {}, locked ? "era locked: browsing patches keeps this era" : "lock the era while browsing patches",
                              {}, 0, -1, 0, false, false});
    regions.back().click = [this, locked] { setPlain("eraLock", locked ? 0.0f : 1.0f); };
    g.text("LOCK", 309, 18, 9, lockHot ? C::red : C::silk, Face::monoMedium);
    g.led(334, 12, locked);

    constexpr std::array<const char*, 6> pages {"VOICE", "MOD", "FX", "COMBI", "SEQ", "LAB"};
    constexpr std::array<const char*, 6> pageHelp {"the synth: engine, mix, filter, amp, voices", "the modulation matrix: ten routes, lfos, env 3",
        "space, ensemble, delay, hall, sparkle and the arp", "combi: four patches at once with key and velocity zones",
        "seq: note, velocity and mod lanes with their own lengths", "the classic editor: drawn sweeps, voicing, read, print and hit pads"};
    constexpr std::array<Page, 6> targets {Page::voice, Page::mod, Page::fx, Page::combi, Page::seq, Page::lab};
    for (int k = 0; k < static_cast<int>(pages.size()); ++k)
    {
        const float x = 345.0f + static_cast<float>(k) * 23;
        const auto target = targets[static_cast<std::size_t>(k)];
        g.led(x + 9, 13, current == target);
        clickButton(x, 20, 21, 15, juce::String("pg") + pages[static_cast<std::size_t>(k)], pages[static_cast<std::size_t>(k)], false,
                    pageHelp[static_cast<std::size_t>(k)], [this, target] { showPage(target); }, 8);
    }

    // chord mini overview
    const bool on = processor.get("mode") > .5f;
    const float cx = 484, cy = 11;
    g.glass(cx, cy, 146, 27);
    const bool chordHot = reg({cx, cy, 146, 27, "chord", {}, on ? "chords on: one key plays the voicing of the lit slot. click to open the chord page"
                                                                 : "chords off: the synth plays what you press. click to open the chord page"});
    regions.back().click = [this] { showPage(Page::chord); };
    g.text("CHORD", cx + 4, cy + 9, 9.5f, chordHot ? C::redh : C::white, Face::monoBold);
    g.text(on ? (processor.get("mode") > 1.5f ? "PER NOTE" : "CLOCK") : "OFF", cx + 4, cy + 22, 10, on ? C::white : C::grey);
    const int step = std::clamp(processor.selectedStep.load(), 0, 3);
    for (int k = 0; k < 4; ++k)
    {
        const float sx = cx + 66 + static_cast<float>(k) * 20, sy = cy + 3;
        const bool active = on && k == step;
        g.box(sx, sy, 18, 21, active ? C::red : C::m4);
        const int letter = static_cast<int>(processor.get("slot" + juce::String(k + 1)));
        for (int j = 0; j < 5; ++j)
        {
            const int v = static_cast<int>(processor.get(BlissProcessor::chordId(letter, j)));
            if (v <= -25)
                continue;
            g.rect(sx + 3 + static_cast<float>(j) * 2.6f, std::clamp(sy + 18 - static_cast<float>(v) * .6f, sy + 1, sy + 19), 2, 2,
                   on ? (active ? C::red : C::white) : C::m4);
        }
    }
    g.glare(cx, cy, 146, 27);
}

void DeviceEditor::bankRow()
{
    const bool used = processor.state.state.hasProperty("romBank");
    for (int i = 0; i < bliss::romBanks; ++i)
    {
        const float x = 10.0f + static_cast<float>(i) * 62.2f;
        const auto name = juce::String(i) + " " + bliss::romBankNames[static_cast<std::size_t>(i)];
        clickButton(x, 46, 58, 21, "bank" + juce::String(i), name, used && processor.romBank() == i,
                    "bank " + name.toLowerCase() + ": click to load its first patch, then browse with the arrows",
                    [this, i] { browse(i, 0); }, 10);
    }
}

void DeviceEditor::engineGlass(int type, float x, float y, float w, float h, const std::array<float, 4>& v, int hot)
{
    auto& g = canvas;
    const float mid = y + h / 2 - 4, amp = h / 2 - 9;
    const float t = static_cast<float>(clock);
    const auto R = [hot](int i) { return hot == i ? C::red : C::white; };
    if (type == 0 || type == 1)
    {
        const int voices = type == 1 ? 7 : 2;
        const float detune = type == 1 ? v[0] * .3f : std::abs(processor.get("detune")) / 25.0f * .12f;
        const float width = type == 1 ? 0.5f : processor.get("pulse");
        for (int u = voices - 1; u >= 0; --u)
        {
            float q = -1;
            const float off = static_cast<float>(u) * (detune + .015f);
            for (int i = 0; i < static_cast<int>(w); ++i)
            {
                const float ph = std::fmod((static_cast<float>(i) / w) * 2 + off + t * .05f, 1.0f);
                float s = 2 * ph - 1;
                if (type == 0 && u == 1)
                    s = ph < width ? 1.0f : -1.0f;
                const float Y = mid - s * amp * (type == 0 && u == 1 ? processor.get("balance") * .9f + .1f : 1.0f);
                if (q >= 0)
                    g.line(x + static_cast<float>(i) - 1, q, x + static_cast<float>(i), Y, u ? C::m4 : R(0));
                if (u == 0)
                    for (float yy = std::min(Y, mid); yy <= std::max(Y, mid); ++yy)
                        g.hatch(x + static_cast<float>(i), yy, C::m5, 3);
                q = Y;
            }
        }
        if (type == 1)
            for (int i = 0; i < 6; ++i)
                g.rect(x + 4 + static_cast<float>(i) * 2, y + h - 6 - v[2] * 14, 1, v[2] * 14, hot == 2 ? C::red : C::white);
    }
    else if (type == 2)
    {
        const int n = 8, sel = juce::roundToInt(v[0] * (n - 1));
        for (int f = n - 1; f >= 0; --f)
        {
            const float oy = y + 3 + static_cast<float>(f) * 2.8f, ox = x + 14 + static_cast<float>(f) * 9;
            float q = -1;
            const float ww = w - 90;
            for (int i = 0; i < static_cast<int>(ww); ++i)
            {
                const float ph = static_cast<float>(i) / ww, fn = static_cast<float>(f) / n;
                const float s = std::sin(ph * 6.2832f) * (1 - fn) + std::sin(ph * 6.2832f * (2.0f + static_cast<float>(f))) * fn * .6f;
                const float Y = oy + 14 - s * 7;
                if (q >= 0)
                    g.line(ox + static_cast<float>(i) - 1, q, ox + static_cast<float>(i), Y, f == sel ? C::red : (f < sel ? C::m4 : C::white));
                if (f == sel)
                    for (float yy = std::floor(Y); yy < oy + 22; ++yy)
                        g.hatch(ox + static_cast<float>(i), yy, C::m4, 2);
                q = Y;
            }
        }
        for (int i = 0; i < 6; ++i)
        {
            const float hh = (i < 3 ? (1 - static_cast<float>(i) / 3) : 0) * v[1] * 16;
            g.rect(x + 4 + static_cast<float>(i) * 2, y + h - 6 - hh, 1, hh, hot == 1 ? C::red : C::white);
        }
        if (v[2] > .02f)
            for (int i = 0; i < 8; ++i)
                g.rect(x + w - 10, y + 6 + static_cast<float>(i) * 5, 6, 3, static_cast<float>(i) < v[2] * 8 ? (hot == 2 ? C::red : C::white) : C::m5);
    }
    else
    {
        const bool reed = type == 4;
        const float env = 1 - std::fmod(t * .6f, 1.0f);
        const float amp2 = env * (.4f + v[0] * .6f) * 6;
        const float by = mid - 1, L = w - 66;
        if (!reed)
        {
            for (int i = 0; i < static_cast<int>(w - 70); ++i)
                for (int j = 0; j < 4; ++j)
                    g.hatch(x + 34 + static_cast<float>(i), y + 5 + static_cast<float>(j), C::m4, 2);
            g.line(x + 34, y + 9, x + w - 36, y + 9, C::white);
        }
        g.rect(x + 12, by - 6, 10, 14, C::m4);
        g.box(x + 12, by - 6, 10, 14, C::white);
        float q = -1;
        for (int i = 0; i <= static_cast<int>(L); ++i)
        {
            const float u = static_cast<float>(i) / L;
            const float yy = by + 1 + std::sin(t * 28) * amp2 * u * u;
            if (q >= 0)
                g.line(x + 22 + static_cast<float>(i) - 1, q, x + 22 + static_cast<float>(i), yy, hot == 2 ? C::red : C::white);
            q = yy;
        }
        const float hx = x + 24 + v[1] * (L * .5f);
        g.rect(hx - 4, by + 8, 9, 5, hot == 1 ? C::red : C::white);
        for (int j = 0; j < 8; ++j)
            g.line(hx - 4, by + 13 + static_cast<float>(j), hx + 4, by + 13 + static_cast<float>(j), (j % 2) ? C::lcd : C::m4);
        const float px0 = x + 22 + L + 5 + (1 - v[3]) * 4;
        g.rect(px0, by - 4, 7, 11, hot == 3 ? C::red : C::white);
        for (int k = 0; k < 3; ++k)
            g.line(px0 + 8, by + static_cast<float>(k) * 4 - 3, px0 + 13, by + static_cast<float>(k) * 4 - 3, C::m4);
        g.line(x + 22 + L, by + 1, px0, by + 1, C::m4, 1);
    }
    g.glare(x, y, w, h);
}

void DeviceEditor::filterGlass(float x, float y, float w, float h, int hot)
{
    auto& g = canvas;
    const int type = static_cast<int>(processor.get("core"));
    const float cut = norm("cutoff"), res = processor.get("res"), env = processor.get("envAmount") / 4.0f;
    const auto resp = [&](float f)
    {
        const float fc = .05f + cut * .9f, z = f / fc, peak = std::exp(-std::pow((z - 1) * 6, 2.0f));
        float gain;
        switch (type)
        {
            case 1: gain = 1 / std::sqrt(1 + std::pow(z, 4.0f)) * (1 + res * 1.5f * peak); break;
            case 3: gain = std::exp(-std::pow(std::log(z) * 4 / (1 + res * 6), 2.0f)); break;
            case 4: gain = 1 / std::sqrt(1 + std::pow(1 / z, 8.0f)) * (1 + res * 2 * peak); break;
            case 5: gain = std::min(1.0f, std::abs(std::log(z)) * 3 + .05f); break;
            case 7: case 8: gain = .5f + .45f * std::cos(f * 6.2832f * (4 + cut * 10)) * (.4f + res * .6f) * (type == 8 ? -1.0f : 1.0f); break;
            case 9: gain = .6f + .35f * std::cos(f * 3.1416f * (3 + cut * 6)) * res; break;
            case 6: case 10: gain = 1 / std::sqrt(1 + std::pow(z, 4.0f)) * .6f + .4f * std::exp(-std::pow((z - 1) * 4, 2.0f)); break;
            default: gain = 1 / std::sqrt(1 + std::pow(z, 8.0f)) * (1 + res * 2 * peak); break;
        }
        return std::clamp(gain, 0.0f, 1.6f);
    };
    const float c0 = std::floor(x + (.05f + cut * .9f) * w), ex = std::floor(x + (.05f + clamp01(cut + env * .5f) * .9f) * w);
    for (float xx = std::min(c0, ex); xx < std::max(c0, ex); xx += 2)
        g.line(xx, y + 3, xx, y + h - 4, C::m5);
    float q = -1;
    for (int i = 0; i < static_cast<int>(w); ++i)
    {
        const float Y = y + h - 4 - resp(static_cast<float>(i) / w) * (h - 10) / 1.6f;
        if (q >= 0)
            g.line(x + static_cast<float>(i) - 1, q, x + static_cast<float>(i), Y, C::white);
        for (float yy = std::floor(Y + 2); yy < y + h - 3; ++yy)
            g.hatch(x + static_cast<float>(i), yy, C::m4, 3);
        q = Y;
    }
    g.line(c0, y + 2, c0, y + h - 3, hot == 0 ? C::red : C::m4, 1);
    g.rect(c0 - 1, y + h - 6, 3, 3, C::red);
    g.glare(x, y, w, h);
}

void DeviceEditor::ampGlass(float x, float y, float w, float h, int hot)
{
    auto& g = canvas;
    const float a = norm("attack"), d = norm("ampDecay"), s = processor.get("ampSustain"), r = norm("release");
    const float A = a * w * .25f, D = d * w * .25f, Sl = w * .2f, Rr = r * w * .25f, top = y + 5, bot = y + h - 4, sy = bot - s * (bot - top);
    const std::array<std::array<float, 2>, 5> pts {{{x + 4, bot}, {x + 4 + A, top}, {x + 4 + A + D, sy}, {x + 4 + A + D + Sl, sy}, {x + 4 + A + D + Sl + Rr, bot}}};
    for (int i = 0; i < 4; ++i)
    {
        const auto& p0 = pts[static_cast<std::size_t>(i)];
        const auto& p1 = pts[static_cast<std::size_t>(i + 1)];
        for (float xx = std::floor(p0[0]); xx < p1[0]; ++xx)
        {
            const float u = (xx - p0[0]) / std::max(1.0f, p1[0] - p0[0]);
            const float yy = p0[1] + (p1[1] - p0[1]) * u;
            for (float yv = std::floor(yy + 2); yv < bot; ++yv)
                g.hatch(xx, yv, hot == i ? C::red : C::m4, 2);
        }
        g.line(p0[0], p0[1], p1[0], p1[1], hot == i ? C::red : C::white);
    }
    const float level = processor.outputLevel.load();
    if (level > .001f)
    {
        const float lx = x + 4 + std::fmod(static_cast<float>(clock) * .4f, 1.0f) * (pts[4][0] - x - 4);
        g.line(lx, top, lx, bot, C::red, 2);
    }
    g.glare(x, y, w, h);
}

void DeviceEditor::sourceGlass(int source, float x, float y, float w, float h, bool hot)
{
    auto& g = canvas;
    const float t = static_cast<float>(clock);
    const auto c = hot ? C::red : C::white;
    float q = -1;
    for (int k = 0; k < static_cast<int>(w); ++k)
    {
        const float u = static_cast<float>(k) / w;
        float s;
        switch (source)
        {
            case 1: s = .5f + .45f * std::sin(u * 12.566f - t * 5 * processor.get("modLfo1") / 2); break;
            case 2: s = .5f + .45f * std::sin(u * 12.566f - t * 5 * processor.get("modLfo2") / 2 + 1); break;
            case 3: s = u < .25f ? u / .25f : (u < .7f ? .45f + .55f * std::exp(-(u - .25f) * 6) : .45f * (1 - (u - .7f) / .3f)); break;
            case 4: case 5: s = u; break;
            case 6: s = .5f + .35f * std::sin(t * .8f); break;
            case 7: s = .3f + .5f * std::pow(u, .6f); break;
            default: s = u < .1f ? u / .1f : std::exp(-(u - .1f) * 4); break;
        }
        const float Y = y + h - 3 - clamp01(s) * (h - 7);
        if (source == 4 || source == 5)
        {
            if (k % 3 == 0)
                g.line(x + static_cast<float>(k), Y, x + static_cast<float>(k), y + h - 2, hot ? C::red : (source == 4 ? C::white : C::m4));
        }
        else
        {
            if (q >= 0)
                g.line(x + static_cast<float>(k) - 1, q, x + static_cast<float>(k), Y, c);
            for (float yy = std::floor(Y + 2); yy < y + h - 1; ++yy)
                g.hatch(x + static_cast<float>(k), yy, C::m4, 2);
        }
        q = Y;
    }
    g.glare(x, y, w, h);
}

void DeviceEditor::voicePage()
{
    auto& g = canvas;
    const int engine = static_cast<int>(processor.get("engine"));
    const auto ecol = engineColours[static_cast<std::size_t>(engine)];
    // ENGINE
    g.panel(10, 76, 370, 132, "ENGINE", ecol);
    constexpr std::array<const char*, 5> engineHelp {"virtual analog: the dco pair, saw, pulse, organ and harmonic scan",
        "seven detuned saws, the trance engine", "eight 90s rom waves with a decaying position sweep",
        "electric piano: fm bark, tine bell and a natural decay", "reed piano: growl on hard hits, hollow to buzzing"};
    for (int k = 0; k < 5; ++k)
        clickButton(380.0f - 12 - static_cast<float>(5 - k) * 36, 81, 34, 12, "eng" + juce::String(k), bliss::engineNames[static_cast<std::size_t>(k)],
                    k == engine, engineHelp[static_cast<std::size_t>(k)], [this, k] { setPlain("engine", static_cast<float>(k)); }, 8.5f,
                    engineColours[static_cast<std::size_t>(k)]);
    std::array<juce::String, 4> ids;
    std::array<int, 4> targets {};
    std::array<juce::String, 4> helps;
    if (engine == 0)
    {
        ids = {"pulse", "balance", "tune", "detune"};
        targets = {5, 6, 4, 0};
        helps = {"pulse width of the square", "level of dco b against dco a", "dco b in semitones", "dco b fine tune in cents"};
    }
    else
    {
        for (int k = 0; k < 4; ++k)
            ids[static_cast<std::size_t>(k)] = "engine" + juce::String(k + 1);
        constexpr std::array<std::array<const char*, 4>, 5> engineKnobHelp {{
            {"", "", "", ""},
            {"how far the seven saws drift apart", "centre saw against the six around it", "square one octave below", "stereo width per voice"},
            {"which rom wave: sine, organ, wood, vowels, glass, saw, digital", "how far the position sweeps on each note", "bit depth, clean to grainy", "slow lfo scan through the waves"},
            {"fm bark on hard hits", "the high tine bell", "how long the tine rings, high notes shorter", "pickup asymmetry, round to biting"},
            {"growl on hard hits", "second harmonic, hollow to nasal", "how long the reed rings", "hard reed buzz"}}};
        for (int k = 0; k < 4; ++k)
            helps[static_cast<std::size_t>(k)] = engineKnobHelp[static_cast<std::size_t>(engine)][static_cast<std::size_t>(k)];
        if (engine == 2)
            targets[0] = 13;
    }
    int hotKnob = -1;
    for (int k = 0; k < 4; ++k)
        if (hoverId == ids[static_cast<std::size_t>(k)])
            hotKnob = k;
    std::array<float, 4> values {};
    for (int k = 0; k < 4; ++k)
        values[static_cast<std::size_t>(k)] = norm(ids[static_cast<std::size_t>(k)]);
    g.glass(20, 98, 350, 48);
    engineGlass(engine, 20, 98, 350, 48, values, hotKnob);
    g.text(bliss::engineNames[static_cast<std::size_t>(engine)], 24, 107, 9.5f, C::dimw, Face::monoBold);
    if (engine == 0)
    {
        const int pair = static_cast<int>(processor.get("pair"));
        g.text(processor.state.getParameter("pair")->getCurrentValueAsText().toUpperCase(), 24, 143.5f, 9.5f, C::dimw, Face::monoMedium);
        clickButton(300, 134, 13, 11, "pairL", juce::String("<"), false, "dco pair", [this, pair]
                    { setPlain("pair", static_cast<float>((pair + 7) % 8)); setPlain("rack", 1.0f); }, 8);
        clickButton(316, 134, 13, 11, "pairR", juce::String(">"), false, "dco pair", [this, pair]
                    { setPlain("pair", static_cast<float>((pair + 1) % 8)); setPlain("rack", 1.0f); }, 8);
        const bool rack = processor.get("rack") > .5f;
        clickButton(333, 134, 32, 11, "rack", "R24", rack, "rack 24 circuit: the dco pair with contour, lfo and tracking", [this, rack]
                    { setPlain("rack", rack ? 0.0f : 1.0f); }, 8);
    }
    const auto& names = bliss::engineKnobNames[static_cast<std::size_t>(engine)];
    for (int k = 0; k < 4; ++k)
        knob(48.0f + static_cast<float>(k) * 70, 168, ids[static_cast<std::size_t>(k)], names[static_cast<std::size_t>(k)],
             juce::String(names[static_cast<std::size_t>(k)]).toLowerCase() + ": " + helps[static_cast<std::size_t>(k)], targets[static_cast<std::size_t>(k)], ecol);
    knob(328, 168, "drift", "DRIFT", "drift: slow pitch wander of every voice", 0, ecol);

    // MIX
    g.arrow(381, 140, 385, 140);
    g.panel(386, 76, 244, 132, "MIX", C::green);
    fader(414, 100, "drive", "DRIVE", "drive into the filter", 0);
    fader(468, 100, "noiseMix", "NOISE", "filtered noise, breath and hiss", 8);
    fader(522, 100, "ringMix", "RING", "ring modulation: metal and bells", 7);
    fader(576, 100, "texture", "TEXTURE", "extra harmonics before the filter", 0);
    g.arrow(320, 209, 320, 213);

    // VOICES
    g.panel(10, 214, 140, 110, "VOICES", C::yel);
    const float age = processor.get("age");
    const int era = static_cast<int>(processor.get("era"));
    const float tolerance = age * bliss::eraTolerance[static_cast<std::size_t>(std::clamp(era, 0, 2))];
    for (int i = 0; i < 8; ++i)
    {
        const float x = std::floor(18 + static_cast<float>(i) * 15.5f), y = 236;
        const auto& card = processor.voiceCard(i);
        const bool active = processor.voiceActivity(i) > 0 || processor.voiceActivity(i + 8) > 0;
        const bool hot = reg({x, y, 14, 25, "card" + juce::String(i), {}, "voice card " + juce::String(i + 1) + ": tune "
            + juce::String(card.tune * 12 * tolerance, 1) + " ct, filter " + juce::String(juce::roundToInt(card.cutoff * 8 * tolerance)) + " %, env "
            + juce::String(juce::roundToInt(card.envelope * 12 * tolerance)) + " %. every note takes the next card"});
        g.glass(x, y, 13, 24);
        const std::array<float, 3> offsets {card.tune, card.cutoff, card.envelope};
        for (int k = 0; k < 3; ++k)
        {
            const float off = offsets[static_cast<std::size_t>(k)] * tolerance * 8;
            g.line(x + 2 + static_cast<float>(k) * 4, y + 12, x + 2 + static_cast<float>(k) * 4, std::floor(y + 12 - off), active ? C::red : C::white);
            g.line(x + 3 + static_cast<float>(k) * 4, y + 12, x + 3 + static_cast<float>(k) * 4, std::floor(y + 12 - off), active ? C::red : C::white);
        }
        g.line(x + 1, y + 12, x + 11, y + 12, C::m4, 1);
        g.text(juce::String(i + 1), x + 6.5f, y + 21.5f, 8.5f, active ? C::redh : C::grey, Face::monoBold, 0);
        if (hot)
            g.box(x - 1, y - 1, 15, 26, C::red);
    }
    const int play = static_cast<int>(processor.get("playMode"));
    clickButton(18, 263, 40, 13, "poly", "POLY", play == 0, "poly: every key its own voice card", [this] { setPlain("playMode", 0); }, 9.5f, C::yel);
    clickButton(60, 263, 40, 13, "mono", "MONO", play == 1, "mono: one voice, last note wins", [this] { setPlain("playMode", 1); }, 9.5f, C::yel);
    constexpr std::array<const char*, 3> arpNames {"ARP UP", "ARP DN", "ARP PP"};
    clickButton(102, 263, 42, 13, "arp", play >= 2 ? arpNames[static_cast<std::size_t>(play - 2)] : "ARP", play >= 2,
                "arpeggiator: click again for up, down, pendulum. rate and octaves on the fx page",
                [this, play] { setPlain("playMode", static_cast<float>(play < 2 ? 2 : play == 4 ? 2 : play + 1)); }, 8.5f, C::yel);

    // FILTER
    const float X = 156;
    g.panel(156, 214, 234, 110, "FILTER", C::orange);
    const int core = static_cast<int>(processor.get("core"));
    clickButton(X + 138, 219, 13, 12, "fl", juce::String("<"), false, "filter type",
                [this, core] { setPlain("core", static_cast<float>((core + 10) % 11)); }, 8);
    g.glass(X + 154, 219, 52, 11);
    g.text(filterNames[static_cast<std::size_t>(std::clamp(core, 0, 10))], X + 180, 227.5f, 10, C::white, Face::monoBold, 0);
    reg({X + 154, 219, 52, 11, "fn", {}, "filter: classic, lp 12 and 24, bp, hp, notch, morph, combs, phaser, dual peaks"});
    clickButton(X + 209, 219, 13, 12, "fr", juce::String(">"), false, "filter type",
                [this, core] { setPlain("core", static_cast<float>((core + 1) % 11)); }, 8);
    int hotFilter = hoverId == "cutoff" ? 0 : -1;
    g.glass(X + 10, 236, 214, 32);
    filterGlass(X + 10, 236, 214, 32, hotFilter);
    knob(X + 27, 286, "cutoff", "CUTOFF", "cutoff: where the filter closes", 1, C::orange);
    knob(X + 72, 286, "res", "RES", "resonance: the peak at the cutoff", 2, C::orange);
    knob(X + 117, 286, "envAmount", "ENV", "how far the contour opens the filter (rack 24)", 0, C::orange);
    knob(X + 162, 286, "keyTrack", "KEY", "cutoff follows the keys (rack 24)", 0, C::orange);
    knob(X + 207, 286, "feedback", "FEEDB", "feedback of comb and phaser filters", 12, C::orange);
    knob(44, 288, "age", "AGE", "age: fresh from the factory to thirty years in a studio. widens every voice card. global, not saved in patches", 0, C::yel);
    knob(114, 288, "envTime", "CONTOUR", "time of the filter contour (rack 24)", 0, C::yel);

    // AMP
    const float Y = 396;
    g.panel(396, 214, 234, 110, "AMP", C::blue);
    int hotAmp = -1;
    constexpr std::array<const char*, 4> ampIds {"attack", "ampDecay", "ampSustain", "release"};
    for (int k = 0; k < 4; ++k)
        if (hoverId == ampIds[static_cast<std::size_t>(k)])
            hotAmp = k;
    g.glass(Y + 10, 236, 214, 32);
    ampGlass(Y + 10, 236, 214, 32, hotAmp);
    knob(Y + 31, 286, "attack", "ATTACK", "attack of the amp envelope", 0, C::blue);
    knob(Y + 88, 286, "ampDecay", "DECAY", "decay of the amp envelope", 0, C::blue);
    knob(Y + 145, 286, "ampSustain", "SUSTAIN", "sustain level of the amp envelope", 10, C::blue);
    knob(Y + 202, 286, "release", "RELEASE", "release of the amp envelope", 0, C::blue);
    modStrip();
}

void DeviceEditor::modStrip()
{
    auto& g = canvas;
    bool any = false;
    for (const auto& r : regions)
        any = any || (r.id == hoverId && r.source > 0);
    g.panel(10, 330, 620, 62, {}, 0);
    g.text("MOD", 20, 343, 12.5f, any ? C::red : C::silk, Face::sansBold);
    g.text(juce::String(juce::CharPointer_UTF8("drag \xe2\x96\xae\xe2\x96\xae")), 20, 354, 9.5f, C::m4, Face::monoMedium);
    g.text("to a knob", 20, 363, 9.5f, C::m4, Face::monoMedium);
    clickButton(20, 371, 48, 14, "mtx", juce::String(juce::CharPointer_UTF8("ALL \xe2\x96\xb8")), false, "all routes in one list", [this] { showPage(Page::mod); }, 9.5f);
    for (int i = 0; i < 8; ++i)
    {
        const int source = stripSources[static_cast<std::size_t>(i)];
        const float x = 78.0f + static_cast<float>(i) * 69, y = 334;
        int count = 0;
        for (int r = 0; r < bliss::modRoutes; ++r)
            count += static_cast<int>(processor.get(BlissProcessor::modRouteId(r, 0))) == source
                     && processor.get(BlissProcessor::modRouteId(r, 1)) > .5f ? 1 : 0;
        Region area {x, y, 66, 54, "src" + juce::String(i), {}, juce::String(sourceShort[static_cast<std::size_t>(source)]).toLowerCase() + ": "
                     + sourceHelp[static_cast<std::size_t>(source)] + "  - " + (count > 0 ? juce::String(count) : juce::String("no")) + " targets"};
        area.source = source;
        const bool hot = reg(area);
        g.text(sourceShort[static_cast<std::size_t>(source)], x + 2, y + 10, 10.5f, hot ? C::red : C::silk, Face::sansBold);
        if (count > 0)
            g.text(juce::String(count), x + 64, y + 10, 10, C::red, Face::monoBold, 1);
        g.glass(x + 1, y + 14, 64, 24);
        sourceGlass(source, x + 1, y + 14, 64, 24, hot);
        Region handle {x + 22, y + 42, 22, 12, "g" + juce::String(i), {}, "drag onto a knob to route " + juce::String(sourceShort[static_cast<std::size_t>(source)]).toLowerCase()};
        handle.source = source;
        handle.route = -2;
        const bool handleHot = reg(handle);
        g.button(x + 22, y + 42, 22, 11, juce::String(juce::CharPointer_UTF8("\xe2\x96\xae\xe2\x96\xae")), false, handleHot, 8.5f);
    }
}

void DeviceEditor::modPage()
{
    auto& g = canvas;
    g.panel(10, 76, 200, 316, "SOURCES", C::yel);
    for (int i = 0; i < 8; ++i)
    {
        const int source = stripSources[static_cast<std::size_t>(i)];
        const float y = 96.0f + static_cast<float>(i) * 36;
        Region area {18, y, 186, 33, "ms" + juce::String(i), {}, sourceHelp[static_cast<std::size_t>(source)]};
        area.source = source;
        const bool hot = reg(area);
        g.glass(20, y + 12, 96, 19);
        sourceGlass(source, 20, y + 12, 96, 19, hot);
        g.text(sourceShort[static_cast<std::size_t>(source)], 20, y + 8, 10.5f, hot ? C::red : C::silk, Face::sansBold);
        int count = 0;
        for (int r = 0; r < bliss::modRoutes; ++r)
            count += static_cast<int>(processor.get(BlissProcessor::modRouteId(r, 0))) == source ? 1 : 0;
        g.text(juce::String(count) + (count == 1 ? " route" : " routes"), 124, y + 25, 10, C::m4, Face::monoMedium);
    }
    const bool on = processor.get("modOn") > .5f;
    g.panel(216, 76, 414, 230, "MATRIX", C::green, false);
    clickButton(580, 80, 42, 13, "modOn", on ? "ON" : "OFF", on, "switch the whole matrix on or off for an a/b", [this, on] { setPlain("modOn", on ? 0.0f : 1.0f); }, 9.5f);
    g.text("SOURCE", 228, 103, 9.5f, C::m4, Face::monoMedium);
    g.text("TARGET", 312, 103, 9.5f, C::m4, Face::monoMedium);
    g.text("DEPTH", 420, 103, 9.5f, C::m4, Face::monoMedium);
    for (int i = 0; i < bliss::modRoutes; ++i)
    {
        const float y = 108.0f + static_cast<float>(i) * 19.4f;
        const int source = static_cast<int>(processor.get(BlissProcessor::modRouteId(i, 0)));
        const int target = static_cast<int>(processor.get(BlissProcessor::modRouteId(i, 1)));
        const float depth = processor.get(BlissProcessor::modRouteId(i, 2));
        clickButton(228, y + 3, 76, 13, "rs" + juce::String(i), sourceShort[static_cast<std::size_t>(source)], false,
                    "route " + juce::String(i + 1) + " source: click for the next one", [this, i, source]
                    { setPlain(BlissProcessor::modRouteId(i, 0), static_cast<float>((source + 1) % static_cast<int>(sourceShort.size()))); setPlain("modOn", 1); }, 9.5f);
        g.text(juce::String(juce::CharPointer_UTF8("\xe2\x86\x92")), 308, y + 13, 10, C::silk, Face::monoBold);
        clickButton(318, y + 3, 94, 13, "rt" + juce::String(i), targetShort[static_cast<std::size_t>(target)], false,
                    "route " + juce::String(i + 1) + " target: click for the next one", [this, i, target]
                    { setPlain(BlissProcessor::modRouteId(i, 1), static_cast<float>((target + 1) % static_cast<int>(targetShort.size()))); setPlain("modOn", 1); }, 9.5f);
        Region bar {420, y + 2, 170, 15, "rd" + juce::String(i), BlissProcessor::modRouteId(i, 2), "route " + juce::String(i + 1) + " depth: drag left or right, double click for 0"};
        bar.route = i;
        const bool hot = reg(bar);
        const float bx = 420, bw = 170, c = bx + bw / 2;
        g.glass(bx, y + 5, bw, 9);
        g.line(c, y + 4, c, y + 14, C::m4);
        const float ww = std::floor(depth * bw / 2);
        g.rect(std::min(c, c + ww), y + 7, std::abs(ww), 5, source > 0 && target > 0 ? (hot ? C::redh : C::red) : C::m4);
        g.text((depth > 0 ? "+" : "") + juce::String(juce::roundToInt(depth * 100)), 616, y + 13, 10, C::silk, Face::monoMedium, 1);
    }
    g.panel(216, 312, 414, 80, "LFO + ENV 3", C::green);
    knob(246, 344, "modLfo1", "LFO1", "lfo 1 rate", 0, C::green);
    knob(292, 344, "modWave1", "WAVE1", "lfo 1 wave", 0, C::green);
    knob(338, 344, "modLfo2", "LFO2", "lfo 2 rate", 0, C::green);
    knob(384, 344, "modWave2", "WAVE2", "lfo 2 wave", 0, C::green);
    knob(440, 344, "modAttack", "ATT", "env 3 attack", 0, C::green);
    knob(486, 344, "modDecay", "DEC", "env 3 decay", 0, C::green);
    knob(532, 344, "modSustain", "SUS", "env 3 sustain", 0, C::green);
    knob(578, 344, "modRelease", "REL", "env 3 release", 0, C::green);
}

void DeviceEditor::fxPage()
{
    auto& g = canvas;
    const float t = static_cast<float>(clock);
    // SPACE: the original effect with its three rooms
    g.panel(10, 76, 152, 196, "SPACE", C::cyan);
    g.glass(20, 100, 132, 88);
    const int room = static_cast<int>(processor.get("fx"));
    for (int v = 0; v < 3; ++v)
    {
        float q = -1;
        for (int k = 0; k < 132; ++k)
        {
            const float Y = 144 + std::sin(static_cast<float>(k) / 132 * 12.566f + t * (1 + static_cast<float>(v) * .3f) + static_cast<float>(v))
                * (10 + static_cast<float>(v) * 7) * (.3f + processor.get("depth"));
            if (q >= 0)
                g.line(20 + static_cast<float>(k) - 1, q, 20 + static_cast<float>(k), std::clamp(Y, 101.0f, 187.0f), v ? C::m4 : C::white);
            q = std::clamp(Y, 101.0f, 187.0f);
        }
    }
    g.glare(20, 100, 132, 88);
    constexpr std::array<const char*, 3> rooms {"CHORUS", "DUB", "BLOOM"};
    for (int k = 0; k < 3; ++k)
        clickButton(20.0f + static_cast<float>(k) * 44, 194, 42, 13, "room" + juce::String(k), rooms[static_cast<std::size_t>(k)], room == k,
                    "space type: rack chorus, dub room, glass bloom", [this, k] { setPlain("fx", static_cast<float>(k)); }, 9, C::cyan);
    knob(50, 230, "depth", "DEPTH", "how much space", 0, C::cyan);
    knob(122, 230, "fxDrive", "DRIVE", "rack drive: tape warmth before the ensemble. 0 = off", 0, C::cyan);
    // ENSEMBLE
    g.panel(166, 76, 152, 196, "ENSEMBLE", C::mag);
    g.glass(176, 100, 132, 88);
    for (int k = 0; k < 132; k += 2)
    {
        const float l = .5f + .5f * std::sin(static_cast<float>(k) / 132 * 18.85f - t * 4);
        const float depth = processor.get("fxEnsemble");
        g.line(176 + static_cast<float>(k), 142, 176 + static_cast<float>(k), 142 - l * 34 * depth, C::white);
        g.line(176 + static_cast<float>(k), 146, 176 + static_cast<float>(k), 146 + (1 - l) * 34 * depth, C::red);
    }
    g.glare(176, 100, 132, 88);
    g.led(296, 83, processor.get("fxEnsemble") > 0);
    knob(242, 230, "fxEnsemble", "ENSEMBLE", "three-phase string ensemble. 0 = off", 0, C::mag);
    // DELAY
    g.panel(322, 76, 152, 196, "DISC DELAY", C::green);
    g.glass(332, 100, 132, 88);
    const bool delayOn = processor.get("fxDelay") > 0;
    g.disc(398, 144, 50, 32, t * .6f, delayOn, C::red);
    if (delayOn)
        for (int k = 0; k < 4; ++k)
        {
            const float a = t * .6f + static_cast<float>(k) * 1.3f;
            g.line(398, 144, 398 + std::cos(a) * 48, 144 + std::sin(a) * 30, C::red);
        }
    g.glare(332, 100, 132, 88);
    g.led(452, 83, delayOn);
    knob(346, 230, "fxDelay", "MIX", "delay mix. 0 = off", 0, C::green);
    knob(398, 230, "fxDelayTime", "TIME", "delay time in song tempo, ping-pong", 0, C::green);
    knob(450, 230, "fxFeedback", "FEEDB", "delay feedback", 0, C::green);
    // HALL
    g.panel(478, 76, 152, 196, "HALL", C::orange);
    g.glass(488, 100, 132, 88);
    const float size = processor.get("fxSize"), mix = processor.get("fxReverb");
    for (int k = 0; k < 132; k += 3)
    {
        const float hh = std::exp(-static_cast<float>(k) / 132 * (5 - 3.5f * size)) * 76 * (.25f + mix);
        for (int j = 0; j < static_cast<int>(hh); j += 2)
            g.line(488 + static_cast<float>(k), 184 - static_cast<float>(j), 489 + static_cast<float>(k), 184 - static_cast<float>(j),
                   px::Canvas::noise(static_cast<float>(k + j)) > .35f ? C::white : C::m4);
    }
    g.glare(488, 100, 132, 88);
    g.led(608, 83, mix > 0);
    knob(520, 230, "fxReverb", "MIX", "hall mix. 0 = off", 0, C::orange);
    knob(588, 230, "fxSize", "SIZE", "hall size and decay", 0, C::orange);
    // SPARKLE + ARP
    g.panel(10, 278, 620, 114, "SPARKLE + ARP", C::yel);
    knob(48, 330, "sparkleMix", "SPARKLE", "short grains an octave up or scattered", 0, C::yel);
    knob(110, 330, "sparkleTime", "SIZE", "grain size", 0, C::yel);
    const bool scatter = processor.get("sparkleMode") > .5f;
    clickButton(146, 322, 64, 14, "scatter", scatter ? "SCATTER" : "OCTAVE", scatter, "sparkle mode: octave or scatter",
                [this, scatter] { setPlain("sparkleMode", scatter ? 0.0f : 1.0f); }, 9, C::yel);
    g.line(232, 296, 232, 384, C::m4, 2);
    g.text("ARP", 250, 300, 11, C::silk, Face::sansBold);
    knob(282, 330, "arpDivision", "RATE", "arp rate", 0, C::yel);
    knob(340, 330, "arpOctaves", "OCT", "arp octaves", 0, C::yel);
    knob(398, 330, "arpGate", "GATE", "arp gate length", 0, C::yel);
    knob(470, 330, "bpm", "BPM", "internal tempo when the host does not run", 0, C::yel);
    const int play = static_cast<int>(processor.get("playMode"));
    clickButton(520, 300, 98, 14, "arpOn", play >= 2 ? "ARP ON" : "ARP OFF", play >= 2, "switch the arpeggiator on or off",
                [this, play] { setPlain("playMode", play >= 2 ? 0.0f : 2.0f); }, 9.5f, C::yel);
}

void DeviceEditor::chordPage()
{
    auto& g = canvas;
    const int mode = static_cast<int>(processor.get("mode"));
    const bool on = mode > 0;
    g.panel(10, 76, 620, 46, "CHORD", C::yel, on);
    clickButton(90, 90, 56, 20, "cOn", on ? "ON" : "OFF", on, "chords are optional. on: one key plays a whole voicing",
                [this, on] { setPlain("mode", on ? 0.0f : 1.0f); }, 11, C::yel);
    for (int k = 0; k < static_cast<int>(bliss::chordMaps.size()); ++k)
    {
        constexpr std::array<const char*, 6> mapNames {"JUNGLE M9", "JUNGLE MAJ7", "UKG M9", "UKG 9>11", "HOUSE M7>6", "PROG ADD9"};
        const juce::String name = k < 6 ? juce::String(mapNames[static_cast<std::size_t>(k)]) : juce::String(bliss::chordMaps[static_cast<std::size_t>(k)].name);
        clickButton(156.0f + static_cast<float>(k) * 78, 93, 74, 15, "map" + juce::String(k), name, false,
                    "load chord map " + juce::String(bliss::chordMaps[static_cast<std::size_t>(k)].name).toLowerCase() + ". keeps your sound",
                    [this, k] { processor.loadChordMap(k); }, 8.5f);
    }
    const int step = std::clamp(processor.selectedStep.load(), 0, 3);
    for (int k = 0; k < 4; ++k)
    {
        const float x = 10.0f + static_cast<float>(k) * 156, y = 128;
        bool active = false;
        for (int s = 0; s < 4; ++s)
            active = active || (on && s == step && static_cast<int>(processor.get("slot" + juce::String(s + 1))) == k);
        g.panel(static_cast<int>(x), static_cast<int>(y), 152, 186, juce::String("VOICING ") + static_cast<char>('A' + k), active ? C::red : 0, active);
        const float gx = x + 10, gy = y + 22;
        g.glass(gx, gy, 132, 118);
        for (int n = 0; n <= 36; n += 12)
            g.line(gx + 4, gy + 100 - static_cast<float>(n) * 2.4f, gx + 128, gy + 100 - static_cast<float>(n) * 2.4f, C::m5, 1);
        for (int j = 0; j < 5; ++j)
        {
            const int v = static_cast<int>(processor.get(BlissProcessor::chordId(k, j)));
            if (v <= -25)
                continue;
            const float yy = std::clamp(gy + 100 - static_cast<float>(v) * 2.4f, gy + 2, gy + 114);
            const float xx = gx + 18 + static_cast<float>(j) * 24;
            g.rect(xx - 6, yy - 2, 13, 5, on ? (active ? C::red : C::white) : C::m4);
            if (on)
                for (float q = yy + 4; q < gy + 116; q += 2)
                    g.p(xx, q, C::m4);
        }
        g.glare(gx, gy, 132, 118);
        juce::String notes;
        for (int j = 0; j < 5; ++j)
        {
            const int v = static_cast<int>(processor.get(BlissProcessor::chordId(k, j)));
            notes << (v <= -25 ? juce::String("-") : juce::String(v)) << (j < 4 ? " " : "");
        }
        g.text(notes, x + 12, y + 158, 10.5f, C::silk, Face::monoMedium);
        g.text("edit in LAB > VOICING", x + 12, y + 172, 9.5f, C::m4, Face::monoMedium);
    }
    g.panel(10, 320, 620, 72, "ORDER", C::yel);
    for (int k = 0; k < 4; ++k)
    {
        const int letter = static_cast<int>(processor.get("slot" + juce::String(k + 1)));
        clickButton(100.0f + static_cast<float>(k) * 58, 340, 50, 32, "slot" + juce::String(k), juce::String::charToString(static_cast<juce::juce_wchar>('A' + letter)),
                    on && k == step, "step " + juce::String(k + 1) + ": click for the next voicing", [this, k, letter]
                    { setPlain("slot" + juce::String(k + 1), static_cast<float>((letter + 1) % 4)); }, 15, C::yel);
    }
    clickButton(360, 348, 72, 16, "perNote", "PER NOTE", mode == 2, "each new note moves to the next step", [this] { setPlain("mode", 2); }, 10, C::yel);
    clickButton(436, 348, 72, 16, "clock", "CLOCK", mode == 1, "steps follow the song clock", [this] { setPlain("mode", 1); }, 10, C::yel);
    const int length = static_cast<int>(processor.get("slotLength"));
    constexpr std::array<const char*, 3> lengths {"1 BEAT", "2 BEATS", "1 BAR"};
    clickButton(520, 348, 98, 16, "len", lengths[static_cast<std::size_t>(std::clamp(length, 0, 2))], false, "step length: click to change",
                [this, length] { setPlain("slotLength", static_cast<float>((length + 1) % 3)); }, 10);
}

namespace
{
juce::String noteName(int note)
{
    constexpr std::array<const char*, 12> names {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return juce::String(names[static_cast<std::size_t>(((note % 12) + 12) % 12)]) + juce::String(note / 12 - 1);
}
constexpr std::array<juce::uint32, 4> partColours {px::col::yel, px::col::cyan, px::col::mag, px::col::green};
}

bool DeviceEditor::valueBox(float x, float y, float w, const juce::String& param, const juce::String& label,
                            const juce::String& text, const juce::String& help, bool lit)
{
    auto& g = canvas;
    Region r {x, y - 9, w, 27, param, param, help, label};
    r.vertical = true;
    const bool hot = reg(r);
    g.text(label, x + w / 2, y - 2, 8.5f, hot ? C::red : C::silk, Face::monoMedium, 0);
    g.glass(x, y, w, 16);
    g.text(text, x + w / 2, y + 11.5f, 10.5f, lit ? (hot ? C::redh : C::white) : C::grey, Face::monoBold, 0);
    g.glare(x, y, w, 16);
    return hot;
}

void DeviceEditor::combiPage()
{
    auto& g = canvas;
    const bool on = processor.get("combiOn") > .5f;
    g.panel(10, 76, 620, 74, "COMBI", C::cyan, on);
    clickButton(90, 80, 56, 15, "combiOn", on ? "ON" : "OFF", on,
                "combi: up to four patches play together, each in its own key and velocity zone",
                [this, on] { setPlain("combiOn", on ? 0.0f : 1.0f); }, 10.5f, C::cyan);
    g.text(on ? "part 1 is the patch you edit. parts 2-4 play rom patches" : "off: only the patch you edit plays",
           156, 91, 9.5f, C::m4, Face::monoMedium);
    // Key map: every part's zone over the whole keyboard.
    const float kx = 20, ky = 100, kw = 600, kh = 42;
    g.glass(kx, ky, kw, kh);
    const float step = (kw - 16) / 128.0f;
    for (int note = 0; note < 128; note += 12)
    {
        const float x = std::floor(kx + 8 + static_cast<float>(note) * step);
        g.line(x, ky + 3, x, ky + kh - 10, C::m5, 1);
        g.text(noteName(note), x + 1, ky + kh - 2.5f, 7.5f, C::m4, Face::mono);
    }
    for (int part = 1; part <= bliss::combiParts; ++part)
    {
        const bool partOn = part == 1 || processor.get(BlissProcessor::partId(part, "On")) > .5f;
        const int lo = static_cast<int>(processor.get(BlissProcessor::partId(part, "KeyLo")));
        const int hi = static_cast<int>(processor.get(BlissProcessor::partId(part, "KeyHi")));
        const float y = ky + 4 + static_cast<float>(part - 1) * 6.5f;
        const float x0 = std::floor(kx + 8 + static_cast<float>(std::min(lo, hi)) * step);
        const float x1 = std::floor(kx + 8 + static_cast<float>(std::max(lo, hi) + 1) * step);
        const auto colour = on && partOn ? partColours[static_cast<std::size_t>(part - 1)] : C::m4;
        if (on && partOn)
            g.rect(x0, y, x1 - x0, 4, colour);
        else
            for (float x = x0; x < x1; x += 2)
                g.rect(x, y + 1, 1, 2, colour);
    }
    g.glare(kx, ky, kw, kh);

    for (int part = 1; part <= bliss::combiParts; ++part)
    {
        const int y = 156 + (part - 1) * 59;
        const auto fy = static_cast<float>(y);
        const auto colour = partColours[static_cast<std::size_t>(part - 1)];
        const bool partOn = part == 1 || processor.get(BlissProcessor::partId(part, "On")) > .5f;
        g.panel(10, y, 620, 55, "PART " + juce::String(part), colour, on && partOn);
        if (part == 1)
            clickButton(20, fy + 22, 34, 18, "pEdit", "EDIT", false, "part 1 is the patch on the voice page. click to edit it",
                        [this] { showPage(Page::voice); }, 9.5f, colour);
        else
        {
            const auto id = BlissProcessor::partId(part, "On");
            clickButton(20, fy + 22, 34, 18, "pOn" + juce::String(part), partOn ? "ON" : "OFF", partOn,
                        "part " + juce::String(part) + (partOn ? ": playing. click to mute" : ": muted. click to play"),
                        [this, id, partOn] { setPlain(id, partOn ? 0.0f : 1.0f); }, 9.5f, colour);
        }
        // Patch display
        const float lx = 60, ly = fy + 16;
        g.glass(lx, ly, 196, 30);
        if (part == 1)
        {
            g.text("THIS PATCH", lx + 5, ly + 10, 9, C::red, Face::monoBold);
            g.text(processor.romName().toUpperCase(), lx + 5, ly + 24, 12.5f, C::white, Face::sans);
        }
        else
        {
            const auto patchId = BlissProcessor::partId(part, "Patch");
            const int index = static_cast<int>(processor.get(patchId));
            const int bank = index / bliss::romPatches, number = index % bliss::romPatches;
            const auto& patch = BlissProcessor::rom().at(bank, number);
            g.text(bliss::romBankNames[static_cast<std::size_t>(bank)], lx + 5, ly + 10, 9, C::red, Face::monoBold);
            g.text("BANK " + juce::String(bank) + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + juce::String(number).paddedLeft('0', 3),
                   lx + 60, ly + 10, 9, C::dimw);
            g.text(patch.empty() ? juce::String("EMPTY") : patch.name.toUpperCase(), lx + 5, ly + 24, 12.5f, patch.empty() ? C::grey : C::white, Face::sans);
            const int total = bliss::romBanks * bliss::romPatches;
            auto pick = [this, patchId](int next)
            {
                setPlain(patchId, static_cast<float>(next));
                processor.rebuildCombi();
            };
            clickButton(260, fy + 17, 13, 12, "pp" + juce::String(part), juce::String("<"), false, "previous patch for part " + juce::String(part),
                        [pick, index, total] { pick((index + total - 1) % total); }, 8);
            clickButton(274, fy + 17, 13, 12, "pn" + juce::String(part), juce::String(">"), false, "next patch for part " + juce::String(part),
                        [pick, index, total] { pick((index + 1) % total); }, 8);
            clickButton(260, fy + 32, 27, 12, "pb" + juce::String(part), "BANK", false, "next bank for part " + juce::String(part),
                        [pick, bank] { pick(((bank + 1) % bliss::romBanks) * bliss::romPatches); }, 8);
        }
        g.glare(lx, ly, 196, 30);
        knob(314, fy + 20, BlissProcessor::partId(part, "Level"), "LEVEL", "part " + juce::String(part) + " level", 0, colour);
        const auto keyLo = BlissProcessor::partId(part, "KeyLo"), keyHi = BlissProcessor::partId(part, "KeyHi");
        const auto velLo = BlissProcessor::partId(part, "VelLo"), velHi = BlissProcessor::partId(part, "VelHi");
        const auto trans = BlissProcessor::partId(part, "Trans");
        const bool lit = on && partOn;
        const float bx = 352, by = fy + 27;
        valueBox(bx, by, 46, keyLo, "KEY LO", noteName(static_cast<int>(processor.get(keyLo))), "lowest key of the zone: drag up or down, double click resets", lit);
        valueBox(bx + 52, by, 46, keyHi, "KEY HI", noteName(static_cast<int>(processor.get(keyHi))), "highest key of the zone: drag up or down, double click resets", lit);
        valueBox(bx + 110, by, 40, velLo, "VEL LO", juce::String(static_cast<int>(processor.get(velLo))), "softest hit this part answers. raise it for a velocity switch", lit);
        valueBox(bx + 156, by, 40, velHi, "VEL HI", juce::String(static_cast<int>(processor.get(velHi))), "hardest hit this part answers", lit);
        const int t = static_cast<int>(processor.get(trans));
        valueBox(bx + 212, by, 46, trans, "TRANS", (t > 0 ? "+" : "") + juce::String(t), "transpose this part in semitones", lit);
    }
}

void DeviceEditor::seqPage()
{
    auto& g = canvas;
    const bool on = processor.get("seqOn") > .5f;
    g.panel(10, 76, 620, 44, "SEQ", C::orange, on);
    clickButton(70, 80, 44, 15, "seqOn", on ? "ON" : "OFF", on, "seq: three lanes, each with its own length, play what you hold",
                [this, on] { setPlain("seqOn", on ? 0.0f : 1.0f); }, 10.5f, C::orange);
    const int rate = static_cast<int>(processor.get("seqRate"));
    constexpr std::array<const char*, 4> rates {"1/32", "1/16", "1/8", "1/4"};
    g.text("RATE", 150, 88, 8.5f, C::silk, Face::monoMedium, 0);
    clickButton(132, 92, 36, 16, "seqRate", rates[static_cast<std::size_t>(std::clamp(rate, 0, 3))], false, "step length: click to change",
                [this, rate] { setPlain("seqRate", static_cast<float>((rate + 1) % 4)); }, 10);
    valueBox(180, 92, 40, "seqGate", "GATE", juce::String(juce::roundToInt(processor.get("seqGate") * 100)) + "%",
             "how long each step holds the notes", on);
    const int target = static_cast<int>(processor.get("seqModTarget"));
    constexpr std::array<const char*, 5> targets {"CUTOFF", "RES", "DRIVE", "LEVEL", "PAN"};
    g.text("MOD TO", 271, 88, 8.5f, C::silk, Face::monoMedium, 0);
    clickButton(246, 92, 50, 16, "seqTarget", targets[static_cast<std::size_t>(std::clamp(target, 0, 4))], false,
                "what the mod lane moves: click to change", [this, target] { setPlain("seqModTarget", static_cast<float>((target + 1) % 5)); }, 9.5f);
    const float depth = processor.get("seqModDepth");
    valueBox(304, 92, 40, "seqModDepth", "DEPTH", (depth > 0 ? "+" : "") + juce::String(juce::roundToInt(depth * 100)),
             "how far the mod lane moves its target", on);
    g.text(on ? "hold keys: the note lane gates and transposes them" : "off: keys play as usual", 356, 104, 9.5f, C::m4, Face::monoMedium);

    struct Lane
    {
        const char* name;
        const char* field;
        const char* length;
        int y, h;
        const char* help;
    };
    const std::array<Lane, 3> lanes {{
        {"NOTE", "Note", "seqLenNote", 126, 96, "note lane: click the top button for rest or play, drag the bar to transpose (-12..+12)"},
        {"VEL", "Vel", "seqLenVel", 226, 80, "velocity lane: drag each bar for accents"},
        {"MOD", "Mod", "seqLenMod", 310, 82, "mod lane: drag each bar, it moves the mod target"}}};
    for (std::size_t l = 0; l < lanes.size(); ++l)
    {
        const auto& lane = lanes[l];
        g.panel(10, lane.y, 620, lane.h, lane.name, C::orange, on);
        const int length = static_cast<int>(processor.get(lane.length));
        valueBox(20, static_cast<float>(lane.y + 38), 40, lane.length, "LEN", juce::String(length),
                 "lane length in steps. different lengths drift against each other", on);
        const int head = processor.seqPlayhead[l].load(std::memory_order_relaxed);
        for (int s = 0; s < bliss::seqSteps; ++s)
        {
            const float x = 70.0f + static_cast<float>(s) * 34.5f;
            const bool inside = s < length;
            const bool playing = on && head == s;
            float barY = static_cast<float>(lane.y) + 20, barH = static_cast<float>(lane.h) - 26;
            if (l == 0)
            {
                const auto stepId = BlissProcessor::seqId("Step", s + 1);
                const bool lit = processor.get(stepId) > .5f;
                clickButton(x, barY, 31, 12, "ss" + juce::String(s), juce::String(s + 1), lit && inside, lit ? "step " + juce::String(s + 1) + ": plays. click for rest"
                            : "step " + juce::String(s + 1) + ": rest. click to play", [this, stepId, lit] { setPlain(stepId, lit ? 0.0f : 1.0f); }, 8.5f, C::orange);
                barY += 15;
                barH -= 15;
            }
            const auto param = BlissProcessor::seqId(lane.field, s + 1);
            Region r {x, barY, 31, barH, param, param, juce::String(lane.help), juce::String(lane.name)};
            r.vertical = true;
            const bool hot = reg(r);
            g.glass(x, barY, 31, barH);
            const float v = processor.get(param);
            const bool rest = l == 0 && processor.get(BlissProcessor::seqId("Step", s + 1)) < .5f;
            const auto colour = !inside || !on || rest ? C::m4 : playing ? C::red : hot ? C::redh : C::white;
            if (l == 1)
            {
                const float h = std::floor(v * (barH - 12));
                g.rect(x + 7, barY + barH - 11 - h, 17, h, colour);
                g.text(juce::String(juce::roundToInt(v * 100)), x + 15.5f, barY + barH - 2.5f, 8, inside ? C::dimw : C::m4, Face::mono, 0);
            }
            else
            {
                const float scale = l == 0 ? v / 12.0f : v;
                const float mid = std::floor(barY + (barH - 10) / 2);
                const float h = std::floor(std::abs(scale) * (barH - 14) / 2);
                g.line(x + 3, mid, x + 28, mid, C::m5, 1);
                g.rect(x + 7, scale >= 0 ? mid - h : mid + 1, 17, std::max(h, 1.0f), colour);
                const int shown = l == 0 ? static_cast<int>(v) : juce::roundToInt(v * 100);
                g.text((shown > 0 ? "+" : "") + juce::String(shown), x + 15.5f, barY + barH - 2.5f, 8, inside ? C::dimw : C::m4, Face::mono, 0);
            }
            if (playing)
                g.box(x - 1, barY - 1, 33, barH + 2, C::red);
            g.glare(x, barY, 31, barH);
        }
    }
}

void DeviceEditor::popover()
{
    if (!popOpen || current != Page::voice)
        return;
    auto& g = canvas;
    std::vector<int> routes;
    for (int i = 0; i < bliss::modRoutes; ++i)
        if (static_cast<int>(processor.get(BlissProcessor::modRouteId(i, 1))) == pop.target
            && processor.get(BlissProcessor::modRouteId(i, 0)) > .5f)
            routes.push_back(i);
    const float w = 176, h = 40 + static_cast<float>(std::max<std::size_t>(1, routes.size())) * 17 + 42;
    float x = pop.x + 28, y = pop.y - 6;
    if (x + w > W - 4) x = pop.x - w - 4;
    if (y + h > H - 14) y = H - 14 - h;
    Region bg {x, y, w, h, "popbg", {}, "mods of " + pop.label.toLowerCase() + ". drag a bar left or right, x removes, + adds a source"};
    bg.inPop = true;
    reg(bg);
    g.clearText(x, y, w + 5, h + 5);
    g.rect(x + 4, y + 4, w, h, C::ink);
    g.rect(x, y, w, h, C::m2);
    g.box(x, y, w, h, C::ink);
    g.rect(x + 1, y + 1, w - 2, 13, C::red);
    g.line(x + 1, y + 14, x + w - 2, y + 14, C::ink);
    g.rect(x + 5, y + 4, 6, 6, C::white);
    const float v = pop.param.isNotEmpty() ? norm(pop.param) : 0.0f;
    g.text(pop.label + "  " + (pop.param.isNotEmpty() ? valueText(pop.param) : juce::String()), x + 15, y + 11.5f, 11, C::white, Face::sansBold);
    Region close {x + w - 16, y + 2, 13, 11, "popx", {}, "close"};
    close.inPop = true;
    close.click = [this] { popOpen = false; };
    const bool closeHot = reg(close);
    g.text(juce::String(juce::CharPointer_UTF8("\xc3\x97")), x + w - 9, y + 11.5f, 12, closeHot ? C::yel : C::white, Face::monoBold, 0);
    const float gx = x + 8, gw = w - 16;
    g.glass(gx, y + 19, gw, 12);
    const float bx = std::floor(gx + v * gw);
    for (std::size_t k = 0; k < routes.size(); ++k)
    {
        const float d = processor.get(BlissProcessor::modRouteId(routes[k], 2));
        const float a = gx + clamp01(v) * gw, b = gx + clamp01(v + d) * gw;
        for (float xx = std::floor(std::min(a, b)); xx < std::max(a, b); ++xx)
            g.hatch(xx, y + 21 + static_cast<float>(k % 4) * 2, C::red, 1);
    }
    g.line(bx, y + 19, bx, y + 30, C::white);
    if (routes.empty())
        g.text("no mods yet", x + 8, y + 46, 10, C::m4, Face::monoMedium);
    for (std::size_t k = 0; k < routes.size(); ++k)
    {
        const int i = routes[k];
        const float ry = y + 38 + static_cast<float>(k) * 17;
        const int source = static_cast<int>(processor.get(BlissProcessor::modRouteId(i, 0)));
        const float d = processor.get(BlissProcessor::modRouteId(i, 2));
        g.text(sourceShort[static_cast<std::size_t>(source)], x + 8, ry + 9, 10, C::silk, Face::monoMedium);
        const float bx0 = x + 60, bw = 72, c = bx0 + bw / 2;
        Region bar {bx0, ry, bw, 13, "rb" + juce::String(i), BlissProcessor::modRouteId(i, 2), juce::String(sourceShort[static_cast<std::size_t>(source)]).toLowerCase()
                    + " on " + pop.label.toLowerCase() + ": drag left or right"};
        bar.route = i;
        bar.inPop = true;
        const bool hot = reg(bar);
        g.glass(bx0, ry + 2, bw, 8);
        g.line(c, ry + 1, c, ry + 11, C::m4);
        const float ww = std::floor(d * bw / 2);
        g.rect(std::min(c, c + ww), ry + 3, std::abs(ww), 6, hot ? C::redh : C::red);
        g.text((d > 0 ? "+" : "") + juce::String(juce::roundToInt(d * 100)), x + w - 22, ry + 9, 9.5f, C::silk, Face::monoMedium, 1);
        Region remove {x + w - 17, ry, 12, 12, "rx" + juce::String(i), {}, "remove this mod"};
        remove.inPop = true;
        remove.click = [this, i] { setPlain(BlissProcessor::modRouteId(i, 0), 0); setPlain(BlissProcessor::modRouteId(i, 2), 0); };
        const bool removeHot = reg(remove);
        g.button(x + w - 17, ry, 12, 12, juce::String(juce::CharPointer_UTF8("\xc3\x97")), false, removeHot, 9);
    }
    const float ay = y + h - 38;
    g.text("+ ADD", x + 8, ay + 7, 9.5f, C::m4, Face::monoMedium);
    for (int k = 0; k < 8; ++k)
    {
        const int source = stripSources[static_cast<std::size_t>(k)];
        const float bx2 = x + 8 + static_cast<float>(k % 4) * 41, by2 = ay + 10 + static_cast<float>(k / 4) * 14;
        Region add {bx2, by2, 39, 12, "pa" + juce::String(k), {}, "add " + juce::String(sourceShort[static_cast<std::size_t>(source)]).toLowerCase() + " to " + pop.label.toLowerCase()};
        add.inPop = true;
        const int target = pop.target;
        add.click = [this, source, target] { addRoute(source, target, .25f); };
        const bool addHot = reg(add);
        g.button(bx2, by2, 39, 12, juce::String(sourceShort[static_cast<std::size_t>(source)]).replace("CONTOUR", "CONT"), false, addHot, 8.5f);
    }
}

// ---------- paint and mouse ----------
void DeviceEditor::paint(juce::Graphics& g)
{
    if (current == Page::lab)
    {
        g.fillAll(juce::Colour(0xff11151b));
        return;
    }
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
    g.drawImage(canvas.picture(), getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    const float scale = static_cast<float>(getWidth()) / W;
    for (const auto& t : canvas.labels())
    {
        g.setColour(juce::Colour(t.colour));
        g.setFont(font(t.face, t.size * scale * .58f));
        const auto just = t.align < 0 ? juce::Justification::left : t.align == 0 ? juce::Justification::horizontallyCentred : juce::Justification::right;
        g.drawSingleLineText(t.text, juce::roundToInt(t.x * scale), juce::roundToInt(t.y * scale), just);
    }
}

void DeviceEditor::mouseMove(const juce::MouseEvent& e)
{
    if (current == Page::lab)
        return;
    mouse = toCanvas(e.position);
    const auto* r = at(mouse.x, mouse.y);
    hoverId = r != nullptr ? r->id : juce::String();
}

void DeviceEditor::mouseExit(const juce::MouseEvent&)
{
    if (!dragging)
        hoverId = {};
}

void DeviceEditor::mouseDown(const juce::MouseEvent& e)
{
    if (current == Page::lab)
        return;
    mouse = downAt = toCanvas(e.position);
    const auto* r = at(mouse.x, mouse.y);
    if (popOpen && (r == nullptr || !r->inPop))
        popOpen = false;
    if (r == nullptr)
        return;
    status = {};
    dragRegion = *r;
    moved = false;
    modDrag = r->route == -2;
    if (modDrag)
    {
        dragging = true;
        return;
    }
    if (r->param.isNotEmpty())
    {
        dragging = true;
        dragStart = r->route >= 0 ? processor.get(r->param) : norm(r->param);
        if (auto* parameter = processor.state.getParameter(r->param))
            parameter->beginChangeGesture();
        return;
    }
    if (r->click)
        r->click();
    render();
    repaint();
}

void DeviceEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging)
        return;
    mouse = toCanvas(e.position);
    if (mouse.getDistanceFrom(downAt) > 1.5f)
        moved = true;
    if (modDrag)
    {
        const auto* r = at(mouse.x, mouse.y);
        hoverId = r != nullptr ? r->id : juce::String();
        return;
    }
    if (!moved)
        return;
    if (dragRegion.route >= 0)
        setPlain(dragRegion.param, std::clamp(dragStart + (mouse.x - downAt.x) / 60.0f, -1.0f, 1.0f));
    else
        setNorm(dragRegion.param, dragStart + (downAt.y - mouse.y) / 110.0f + (mouse.x - downAt.x) / 220.0f);
}

void DeviceEditor::mouseUp(const juce::MouseEvent&)
{
    if (!dragging)
        return;
    dragging = false;
    if (modDrag)
    {
        modDrag = false;
        const auto* r = at(mouse.x, mouse.y);
        if (r != nullptr && r->target > 0)
        {
            addRoute(dragRegion.source, r->target, .3f);
            pop = {r->target, r->label, r->param, r->x, r->y};
            popOpen = true;
        }
        else if (r != nullptr && r->param.isNotEmpty())
            status = r->label.toLowerCase() + " has no matrix target yet";
        return;
    }
    if (auto* parameter = processor.state.getParameter(dragRegion.param))
        parameter->endChangeGesture();
    if (!moved && dragRegion.route < 0 && dragRegion.target > 0 && current == Page::voice)
    {
        if (popOpen && pop.target == dragRegion.target)
            popOpen = false;
        else
        {
            pop = {dragRegion.target, dragRegion.label, dragRegion.param, dragRegion.x, dragRegion.y};
            popOpen = true;
        }
    }
}

void DeviceEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (current == Page::lab)
        return;
    const auto p = toCanvas(e.position);
    const auto* r = at(p.x, p.y);
    if (r == nullptr || r->param.isEmpty())
        return;
    if (r->route >= 0)
        setPlain(r->param, 0.0f);
    else if (auto* parameter = processor.state.getParameter(r->param))
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
    popOpen = false;
}
