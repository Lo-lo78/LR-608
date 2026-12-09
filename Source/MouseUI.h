// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <vector>

class LR608AudioProcessor;

namespace lr608::ui
{

// One editable control in the mouse dashboard.
struct KnobEntry
{
    juce::String id;
    juce::String name;        // full name: speech, host automation, titles
    juce::String label;       // short card text; empty means "use name"
    int section = 0;          // 1-based group id, 0 = ungrouped
    juce::String sectionName; // non-empty only on the first card of a group
};

// Shared rotary look: a soft outer arc, a coloured value arc and a dark
// centre with a clear pointer.  The design keeps the palette warm but not
// overly saturated, matching the rest of the plug-in.
class KnobLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    KnobLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;
};

// A single parameter card: name, rotary control, live value and a right-click
// menu.  The control is bound directly to the AudioProcessorValueTreeState,
// so host automation, presets and the existing keyboard UI stay in sync.
class KnobCard final : public juce::Component
{
public:
    KnobCard (LR608AudioProcessor&, KnobLookAndFeel&, const juce::String& parameterId,
              const juce::String& displayName, const juce::String& cardLabel,
              juce::Colour accentColour);
    ~KnobCard() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

    void refreshValue();
    void setSelected(bool);
    bool hasActiveInteraction() const;

    juce::String getParameterId() const { return parameterID; }

    std::function<void()> onSelected;
    std::function<void (const juce::String&)> onEdited;
    std::function<void()> onInteractionEnded;
    std::function<void()> onAutomation;

private:
    class KnobSlider;
    class CardValueLabel;
    void updateValueText();
    void commitTypedValue (const juce::String&);
    void showContextMenu();
    void setNormalised (float normalisedValue);
    void resetToDefault();
    void setToMinimum();
    void setToMaximum();

    LR608AudioProcessor& processor;
    juce::String parameterID;
    juce::String displayName;
    juce::String cardLabel;
    juce::Colour accent;
    juce::RangedAudioParameter* parameter = nullptr;
    std::unique_ptr<KnobSlider> knob;
    std::unique_ptr<CardValueLabel> valueLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String currentValueText;
    bool hovered = false;
    bool selected = false;
    bool contextMenuOpen = false;
    bool applyingMouseValue = false;
    float defaultPlainValue = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobCard)
};

// A scrollable, responsive board of KnobCards.  It never paginates: the whole
// current section is laid out in one continuous grid.
class KnobGrid final : public juce::Component
{
public:
    explicit KnobGrid (LR608AudioProcessor&);
    ~KnobGrid() override;

    void setEntries (std::vector<KnobEntry> entries, juce::Colour accentColour);
    void clearEntries();
    void refreshValues();
    void setSelectedParameter(const juce::String&, bool reveal);
    bool hasActiveInteraction() const;
    void setAccentColour (juce::Colour);
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void (int, const juce::String&)> onKnobSelected;
    std::function<void (const juce::String&)> onKnobEdited;
    std::function<void()> onInteractionEnded;
    std::function<void(const juce::String&)> onKnobAutomation;

private:
    class Holder final : public juce::Component
    {
    public:
        Holder() = default;
        void paint (juce::Graphics&) override;
        KnobGrid* owner = nullptr;
    };

    void rebuildCards();

    LR608AudioProcessor& processor;
    juce::Colour accentColour;
    KnobLookAndFeel lookAndFeel;
    juce::Viewport viewport;
    Holder holder;
    std::vector<KnobEntry> entries;
    juce::String selectedParameter;
    std::vector<std::unique_ptr<KnobCard>> cards;
    // Group bands drawn on the holder: rectangle plus uppercase label.
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> sectionHeaders;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobGrid)
};

} // namespace lr608::ui
