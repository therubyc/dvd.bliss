#pragma once
#include "Plugin.h"

class BlissMatrixEditor final : public juce::Component
{
public:
    explicit BlissMatrixEditor(BlissProcessor&);
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    using State = BlissProcessor::State;
    void attach(juce::ComboBox&, const juce::String&, const juce::StringArray&);
    void attach(juce::Slider&, const juce::String&, bool time = false);
    juce::Rectangle<float> curve() const;
    void drawPoint(juce::Point<float>);

    BlissProcessor& processor;
    struct Row
    {
        juce::ComboBox source, target;
        juce::Slider amount;
    };
    std::array<Row, bliss::modRoutes> rows;
    juce::ToggleButton enabled {"Enable"};
    juce::ComboBox wave1, wave2, tracking;
    std::array<juce::Slider, 6> settings;
    std::vector<std::unique_ptr<State::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<State::SliderAttachment>> sliderAttachments;
    std::unique_ptr<State::ButtonAttachment> enabledAttachment;
    int dragged = -1;
};
