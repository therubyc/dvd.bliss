#include "MatrixEditor.h"

namespace
{
const juce::Colour ink {0xffefece6}, muted {0xffb7b7b7}, enamel {0xffe4e0db};
const juce::Colour panel {0xff1b1b1b}, grid {0xff535353}, gold {0xffff655b};

template <std::size_t N>
juce::StringArray options(const std::array<const char*, N>& input)
{
    juce::StringArray result;
    for (auto label : input)
        result.add(label);
    return result;
}

void caption(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r,
             juce::Colour colour = muted, float size = 10.0f)
{
    g.setColour(colour);
    g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain)));
    g.drawText(text, r, juce::Justification::centredLeft);
}
}

BlissMatrixEditor::BlissMatrixEditor(BlissProcessor& p) : processor(p)
{
    addAndMakeVisible(enabled);
    enabledAttachment = std::make_unique<State::ButtonAttachment>(p.state, "modOn", enabled);
    attach(wave1, "modWave1", options(bliss::lfoWaves));
    attach(wave2, "modWave2", options(bliss::lfoWaves));
    attach(tracking, "modTrack", options(bliss::trackingInputs));

    constexpr std::array<const char*, 6> ids {"modLfo1", "modLfo2", "modAttack", "modDecay", "modSustain", "modRelease"};
    for (std::size_t i = 0; i < ids.size(); ++i)
        attach(settings[i], ids[i], i != 4);
    for (int i = 0; i < bliss::modRoutes; ++i)
    {
        auto& row = rows[static_cast<std::size_t>(i)];
        attach(row.source, BlissProcessor::modRouteId(i, 0), options(bliss::modSources));
        attach(row.target, BlissProcessor::modRouteId(i, 1), options(bliss::modTargets));
        attach(row.amount, BlissProcessor::modRouteId(i, 2));
        row.amount.setDoubleClickReturnValue(true, 0.0);
    }
}

void BlissMatrixEditor::attach(juce::ComboBox& box, const juce::String& id, const juce::StringArray& names)
{
    box.addItemList(names, 1);
    addAndMakeVisible(box);
    comboAttachments.push_back(std::make_unique<State::ComboBoxAttachment>(processor.state, id, box));
}

void BlissMatrixEditor::attach(juce::Slider& slider, const juce::String& id, bool time)
{
    slider.setComponentID(id);
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 18);
    slider.setNumDecimalPlacesToDisplay(time ? 3 : 2);
    addAndMakeVisible(slider);
    sliderAttachments.push_back(std::make_unique<State::SliderAttachment>(processor.state, id, slider));
}

void BlissMatrixEditor::resized()
{
    enabled.setBounds(280, 3, 73, 22);
    for (int i = 0; i < bliss::modRoutes; ++i)
    {
        auto& row = rows[static_cast<std::size_t>(i)];
        const int y = 31 + 24 * i;
        row.source.setBounds(34, y, 101, 21);
        row.target.setBounds(145, y, 106, 21);
        row.amount.setBounds(261, y, 85, 21);
    }
    wave1.setBounds(410, 31, 128, 22);
    wave2.setBounds(410, 76, 128, 22);
    settings[0].setBounds(410, 54, 128, 20);
    settings[1].setBounds(410, 99, 128, 20);
    for (int i = 2; i < 6; ++i)
        settings[static_cast<std::size_t>(i)].setBounds(418, 143 + 19 * (i - 2), 120, 19);
    tracking.setBounds(449, 232, 89, 21);
}

juce::Rectangle<float> BlissMatrixEditor::curve() const { return {371.0f, 260.0f, 167.0f, 42.0f}; }

void BlissMatrixEditor::paint(juce::Graphics& g)
{
    g.setColour(panel);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
    g.setColour(grid);
    g.drawVerticalLine(357, 9.0f, 307.0f);
    caption(g, "SOURCE", {34, 3, 98, 21}, ink);
    caption(g, "DESTINATION", {145, 3, 106, 21}, ink);
    for (int i = 0; i < bliss::modRoutes; ++i)
    {
        const auto& row = rows[static_cast<std::size_t>(i)];
        const bool armed = enabled.getToggleState() && row.source.getSelectedId() > 1
            && row.target.getSelectedId() > 1 && row.amount.getValue() != 0.0;
        const int y = 31 + 24 * i;
        caption(g, juce::String(i + 1).paddedLeft('0', 2), {11, y, 23, 21}, armed ? enamel : muted);
        g.setColour(armed ? enamel : grid);
        g.drawHorizontalLine(y + 10, 136.0f, 144.0f);
        if (armed)
        {
            const auto signal = processor.modMeter[static_cast<std::size_t>(i)].load(std::memory_order_relaxed);
            const float tail = 254.5f + std::clamp(signal, -1.0f, 1.0f) * 4.0f;
            g.setColour(signal >= 0.0f ? enamel : gold);
            g.drawLine(254.5f, static_cast<float>(y + 10), tail, static_cast<float>(y + 10), 2.0f);
        }
    }
    caption(g, "SIGNED DEPTH / DOUBLE-CLICK TO ZERO", {14, 281, 300, 21});

    caption(g, "LFO 01", {370, 31, 39, 21}, ink);
    caption(g, "RATE", {370, 53, 39, 21});
    caption(g, "LFO 02", {370, 76, 39, 21}, ink);
    caption(g, "RATE", {370, 98, 39, 21});
    caption(g, "ENV 3", {370, 123, 80, 19}, ink);
    constexpr std::array<const char*, 4> names {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
    for (int i = 0; i < 4; ++i)
        caption(g, names[static_cast<std::size_t>(i)], {370, 143 + 19 * i, 50, 19});
    caption(g, "TRACKING", {370, 232, 80, 20}, gold);

    const auto graph = curve();
    g.setColour(juce::Colour(0xff111111));
    g.fillRoundedRectangle(graph, 3.0f);
    g.setColour(grid);
    g.drawHorizontalLine(juce::roundToInt(graph.getCentreY()), graph.getX(), graph.getRight());
    juce::Path transfer;
    for (int i = 0; i < bliss::trackingPoints; ++i)
    {
        const float u = static_cast<float>(i) / (bliss::trackingPoints - 1);
        const float x = graph.getX() + graph.getWidth() * u;
        const float y = graph.getCentreY() - graph.getHeight() * .5f * processor.get(BlissProcessor::trackPointId(i));
        if (i == 0) transfer.startNewSubPath(x, y); else transfer.lineTo(x, y);
        g.setColour(gold);
        g.fillEllipse(x - 2.4f, y - 2.4f, 4.8f, 4.8f);
    }
    g.setColour(gold.withAlpha(.75f));
    g.strokePath(transfer, juce::PathStrokeType(1.25f));
}

void BlissMatrixEditor::mouseDown(const juce::MouseEvent& event)
{
    const auto graph = curve();
    if (!graph.expanded(5.0f).contains(event.position))
        return;
    const auto position = std::clamp((event.position.x - graph.getX()) / graph.getWidth(), 0.0f, 1.0f);
    dragged = juce::roundToInt(position * (bliss::trackingPoints - 1));
    processor.state.getParameter(BlissProcessor::trackPointId(dragged))->beginChangeGesture();
    drawPoint(event.position);
}

void BlissMatrixEditor::mouseDrag(const juce::MouseEvent& event)
{
    if (dragged >= 0)
        drawPoint(event.position);
}

void BlissMatrixEditor::mouseUp(const juce::MouseEvent&)
{
    if (dragged >= 0)
        processor.state.getParameter(BlissProcessor::trackPointId(dragged))->endChangeGesture();
    dragged = -1;
}

void BlissMatrixEditor::drawPoint(juce::Point<float> point)
{
    const auto graph = curve();
    const float value = std::clamp(2.0f * (graph.getCentreY() - point.y) / graph.getHeight(), -1.0f, 1.0f);
    auto* parameter = processor.state.getParameter(BlissProcessor::trackPointId(dragged));
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    repaint();
}
