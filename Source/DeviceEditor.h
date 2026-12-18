#pragma once
#include "Editor.h"
#include "Pixel.h"
#include <functional>

// The dvd.bliss device: a pixel-drawn rack synth after the dvd.gear prompt (preview 2).
// Pages VOICE, MOD, FX and CHORD; LAB opens the classic editor with sweep, voicing, read, print and pads.
class DeviceEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DeviceEditor(BlissProcessor&);
    ~DeviceEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

    enum class Page { voice, mod, fx, chord, combi, seq, lab };
    void showPage(Page);
    Page page() const { return current; }
    juce::Image snapshot();

private:
    struct Region
    {
        float x, y, w, h;
        juce::String id, param, help, label;
        std::function<void()> click;
        int target = 0, route = -1, source = 0;
        bool inPop = false, vertical = false;
    };
    struct Popover
    {
        int target = 0;
        juce::String label, param;
        float x = 0, y = 0;
    };

    void timerCallback() override;
    void render();
    void header();
    void bankRow();
    void voicePage();
    void modStrip();
    void modPage();
    void fxPage();
    void chordPage();
    void combiPage();
    void seqPage();
    bool valueBox(float x, float y, float w, const juce::String& param, const juce::String& label,
                  const juce::String& text, const juce::String& help, bool lit);
    void popover();
    void engineGlass(int type, float x, float y, float w, float h, const std::array<float, 4>& v, int hot);
    void filterGlass(float x, float y, float w, float h, int hot);
    void ampGlass(float x, float y, float w, float h, int hot);
    void sourceGlass(int source, float x, float y, float w, float h, bool hot);

    bool reg(Region);
    const Region* at(float x, float y) const;
    juce::Point<float> toCanvas(juce::Point<float>) const;
    bool knob(float cx, float cy, const juce::String& param, const juce::String& label, const juce::String& help,
              int target, juce::uint32 colour);
    bool fader(float x, float y, const juce::String& param, const juce::String& label, const juce::String& help, int target);
    bool clickButton(float x, float y, float w, float h, const juce::String& id, const juce::String& label, bool on,
                     const juce::String& help, std::function<void()> click, float size = 10.0f, juce::uint32 colour = px::col::red);
    std::vector<std::pair<float, bool>> modsFor(int target) const;
    float norm(const juce::String& id) const;
    float plain(const juce::String& id) const { return processor.get(id); }
    void setNorm(const juce::String& id, float value);
    void setPlain(const juce::String& id, float value) { processor.set(id, value); }
    juce::String valueText(const juce::String& id) const;
    int freeRoute() const;
    void addRoute(int source, int target, float depth);
    void browse(int bank, int number);
    juce::Font font(px::Face, float size) const;

    BlissProcessor& processor;
    px::Canvas canvas;
    std::vector<Region> regions;
    juce::String hoverId, status;
    const Region* hovered = nullptr;
    Region dragRegion;
    bool dragging = false, moved = false, modDrag = false;
    float dragStart = 0.0f;
    juce::Point<float> mouse {-1, -1}, downAt;
    Popover pop;
    bool popOpen = false;
    Page current = Page::voice;
    double clock = 0.0;
    std::unique_ptr<BlissEditor> classic;
    juce::TextButton backButton {"BACK TO DEVICE"};
    std::array<juce::Typeface::Ptr, 5> faces;
    juce::ComponentBoundsConstrainer constrainer;
};
