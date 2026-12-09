// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MouseUI.h"
#include "PluginProcessor.h"

#include <cmath>

namespace
{
const auto cardTop = juce::Colour::fromRGB (0x27, 0x2e, 0x36);
const auto cardBottom = juce::Colour::fromRGB (0x1b, 0x20, 0x26);
const auto cardEdge = juce::Colour::fromRGB (0x3d, 0x46, 0x50);
const auto cardText = juce::Colour::fromRGB (0xf1, 0xe9, 0xd9);
const auto cardMuted = juce::Colour::fromRGB (0x9d, 0xa7, 0xb0);
const auto knobTrack = juce::Colour::fromRGB (0x34, 0x3c, 0x45);
const auto knobCentre = juce::Colour::fromRGB (0x14, 0x18, 0x1d);

constexpr int gridPadding = 6;
constexpr int cardGap = 8;
constexpr int cardHeight = 138;
constexpr int minimumCardWidth = 132;
constexpr int sectionBandHeight = 18;
constexpr int sectionBandGap = 2;

// A typed value is only accepted when it can plausibly be parsed: digits with
// an optional sign, decimal separator or the 1/8 delay shorthand.  Anything
// else leaves the parameter untouched instead of silently jumping to zero.
bool looksLikeTypedValue (const juce::String& text)
{
    const auto trimmed = text.trim();
    if (trimmed.isEmpty())
        return false;

    if (! trimmed.containsOnly ("0123456789.,+-/ "))
        return false;

    for (auto character : trimmed)
        if (juce::CharacterFunctions::isDigit (character))
            return true;

    return false;
}
}

namespace lr608::ui
{

//==============================================================================
class KnobCard::KnobSlider final : public juce::Slider
{
public:
    void mouseDown (const juce::MouseEvent& event) override
    {
        if (event.mods.isPopupMenu())
        {
            if (onMouseDownCallback != nullptr) onMouseDownCallback();
            if (onPopupMenu != nullptr)
                onPopupMenu();
            return;
        }

        if (onMouseDownCallback != nullptr)
            onMouseDownCallback();

        userDragging = true;
        juce::Slider::mouseDown (event);
    }

    void mouseUp (const juce::MouseEvent& event) override
    {
        if (!userDragging) return; // right-click never starts a drag gesture
        juce::Slider::mouseUp (event);
        userDragging = false;
        if (onMouseEditFinished != nullptr) onMouseEditFinished();
    }

    void mouseDoubleClick (const juce::MouseEvent& event) override
    {
        if (event.mods.isPopupMenu()) return;
        juce::Slider::mouseDoubleClick(event);
        if (!userDragging && onMouseEditFinished != nullptr) onMouseEditFinished();
    }

    // The rotary does not use the wheel for its own value, so let the wheel
    // scroll the dashboard instead of being swallowed over a knob.
    void mouseWheelMove (const juce::MouseEvent& event,
                         const juce::MouseWheelDetails& wheel) override
    {
        if (auto* viewport = findParentComponentOfClass<juce::Viewport>())
        {
            viewport->mouseWheelMove (event.getEventRelativeTo (viewport), wheel);
            return;
        }

        juce::Slider::mouseWheelMove (event, wheel);
    }

    void focusGained (FocusChangeType cause) override
    {
        juce::Slider::focusGained (cause);
        if (onFocusChange != nullptr)
            onFocusChange();
    }

    void focusLost (FocusChangeType cause) override
    {
        juce::Slider::focusLost (cause);
        if (onFocusChange != nullptr)
            onFocusChange();
    }

    std::function<void()> onPopupMenu;
    std::function<void()> onMouseDownCallback;
    std::function<void()> onMouseEditFinished;
    std::function<void()> onFocusChange;
    bool userDragging = false;
};

//==============================================================================
// The value readout doubles as a numeric editor: a single click opens a text
// field, Enter commits, Escape cancels and clicking elsewhere commits.  Right
// clicks still open the same parameter menu as the rotary.
class KnobCard::CardValueLabel final : public juce::Label
{
public:
    CardValueLabel()
    {
        setEditable (true, false, false);
        // Typing grabs focus inside the temporary TextEditor only; the label
        // itself never joins the tab order, so the screen-reader workflow of
        // the original selector strip is untouched.
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        setAccessible (false);
        setJustificationType (juce::Justification::centred);
        setMinimumHorizontalScale (0.68f);
        setBorderSize (juce::BorderSize<int> (0, 3, 0, 3));
        setMouseCursor (juce::MouseCursor::IBeamCursor);
        setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, cardText);
        setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textWhenEditingColourId, cardText);
        setColour (juce::Label::backgroundWhenEditingColourId, knobCentre);
        setColour (juce::Label::outlineWhenEditingColourId, cardEdge);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (onSelect != nullptr)
            onSelect();

        if (event.mods.isPopupMenu())
        {
            if (onPopupMenu != nullptr)
                onPopupMenu();
            return;
        }

        juce::Label::mouseDown (event);
    }

    void textWasEdited() override
    {
        if (onCommit != nullptr)
            onCommit (getText());
    }

    void editorAboutToBeHidden(juce::TextEditor* editor) override
    {
        juce::Label::editorAboutToBeHidden(editor);
        // Label finishes its commit/cancel first. Defer focus restoration so
        // the transient TextEditor is no longer the focused component.
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<CardValueLabel>(this)]
        { if (safe != nullptr && safe->onFinished != nullptr) safe->onFinished(); });
    }

    std::function<void()> onFinished;
    std::function<void()> onSelect;
    std::function<void()> onPopupMenu;
    std::function<void (const juce::String&)> onCommit;
};

//==============================================================================
KnobLookAndFeel::KnobLookAndFeel()
{
    setColour (juce::Slider::rotarySliderOutlineColourId, knobTrack);
    setColour (juce::Slider::rotarySliderFillColourId, juce::Colour::fromRGB (0xe0, 0x8a, 0x3c));
    setColour (juce::Slider::thumbColourId, knobCentre);
}

void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPosProportional, float rotaryStartAngle,
                                        float rotaryEndAngle, juce::Slider& slider)
{
    const auto radius = juce::jmin (static_cast<float> (width), static_cast<float> (height)) * 0.5f - 3.0f;
    const auto centreX = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
    const auto centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;

    if (radius <= 1.0f)
        return;

    const auto angle = rotaryStartAngle
                     + juce::jlimit (0.0f, 1.0f, sliderPosProportional)
                           * (rotaryEndAngle - rotaryStartAngle);
    const auto lineWidth = juce::jmax (3.0f, radius * 0.15f);
    const auto enabledAlpha = slider.isEnabled() ? 1.0f : 0.4f;

    juce::Path backgroundArc;
    backgroundArc.addCentredArc (centreX, centreY, radius, radius, 0.0f,
                                 rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (slider.findColour (juce::Slider::rotarySliderOutlineColourId)
                       .withMultipliedAlpha (enabledAlpha));
    g.strokePath (backgroundArc, juce::PathStrokeType (lineWidth,
                                                       juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));

    if (sliderPosProportional > 0.0005f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc (centreX, centreY, radius, radius, 0.0f,
                                rotaryStartAngle, angle, true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId)
                           .withMultipliedAlpha (enabledAlpha));
        g.strokePath (valueArc, juce::PathStrokeType (lineWidth,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
    }

    const auto innerRadius = juce::jmax (2.0f, radius - lineWidth * 0.95f);
    g.setColour (slider.findColour (juce::Slider::thumbColourId)
                       .withMultipliedAlpha (enabledAlpha));
    g.fillEllipse (centreX - innerRadius, centreY - innerRadius,
                   innerRadius * 2.0f, innerRadius * 2.0f);

    g.setColour (cardEdge.withMultipliedAlpha (enabledAlpha * 0.75f));
    g.drawEllipse (centreX - innerRadius, centreY - innerRadius,
                   innerRadius * 2.0f, innerRadius * 2.0f, 1.0f);

    const auto pointerLength = innerRadius * 0.76f;
    juce::Point<float> tip (centreX + std::sin (angle) * pointerLength,
                            centreY - std::cos (angle) * pointerLength);
    juce::Point<float> base (centreX + std::sin (angle) * innerRadius * 0.22f,
                             centreY - std::cos (angle) * innerRadius * 0.22f);
    g.setColour (cardText.withMultipliedAlpha (enabledAlpha));
    g.drawLine (juce::Line<float> (base, tip), juce::jmax (1.8f, lineWidth * 0.42f));

    g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId)
                       .withMultipliedAlpha (enabledAlpha));
    g.fillEllipse (centreX - 2.0f, centreY - 2.0f, 4.0f, 4.0f);
}

//==============================================================================
KnobCard::KnobCard (LR608AudioProcessor& processorToUse, KnobLookAndFeel& lookAndFeel,
                    const juce::String& parameterId, const juce::String& displayNameToUse,
                    const juce::String& cardLabelToUse, juce::Colour accentColour)
    : processor (processorToUse),
      parameterID (parameterId),
      displayName (displayNameToUse),
      cardLabel (cardLabelToUse.isNotEmpty() ? cardLabelToUse : displayNameToUse),
      accent (accentColour)
{
    setAccessible(false);
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
    parameter = processor.parameters.getParameter (parameterID);

    if (parameter != nullptr)
        defaultPlainValue = parameter->convertFrom0to1 (parameter->getDefaultValue());

    knob = std::make_unique<KnobSlider>();
    knob->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    knob->setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                               juce::MathConstants<float>::pi * 2.8f, true);
    knob->setLookAndFeel (&lookAndFeel);
    knob->setColour (juce::Slider::rotarySliderFillColourId, accent);
    knob->setColour (juce::Slider::rotarySliderOutlineColourId, knobTrack);
    knob->setColour (juce::Slider::thumbColourId, knobCentre);
    // Mouse-first control: it must not steal keyboard focus from the existing
    // accessible selector strip, so screen-reader users keep their workflow.
    knob->setAccessible(false);
    knob->setWantsKeyboardFocus (false);
    knob->setMouseClickGrabsKeyboardFocus (false);
    knob->setScrollWheelEnabled (false); // the wheel scrolls the grid instead
    knob->setMouseCursor (juce::MouseCursor::PointingHandCursor);
    knob->setMouseDragSensitivity (220);
    knob->setTitle (displayName);
    knob->setName (displayName);
    knob->setDescription ("Drag to adjust. Double-click to reset. Right-click for options.");
    knob->setDoubleClickReturnValue (true, defaultPlainValue);
    knob->onPopupMenu = [this] { showContextMenu(); };
    knob->onMouseDownCallback = [this]
    {
        if (onSelected != nullptr)
            onSelected();
    };
    knob->onFocusChange = [this]
    {
        repaint();
        if (knob->hasKeyboardFocus (false) && onSelected != nullptr)
            onSelected();
    };
    addAndMakeVisible (*knob);

    valueLabel = std::make_unique<CardValueLabel>();
    valueLabel->setFont (juce::Font (juce::FontOptions (17.0f, juce::Font::bold)));
    valueLabel->setTitle (displayName);
    valueLabel->setDescription ("Click to type a value. Enter confirms, Escape cancels. Right-click for options.");
    valueLabel->onSelect = [this]
    {
        if (onSelected != nullptr)
            onSelected();
    };
    valueLabel->onPopupMenu = [this] { showContextMenu(); };
    valueLabel->onCommit = [this] (const juce::String& text) { commitTypedValue (text); };
    valueLabel->onFinished = [this] { updateValueText(); if (onInteractionEnded) onInteractionEnded(); };
    addAndMakeVisible (*valueLabel);

    if (parameter == nullptr)
    {
        knob->setEnabled (false);
        currentValueText = "-";
        valueLabel->setText (currentValueText, juce::dontSendNotification);
        return;
    }

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.parameters, parameterID, *knob);

    // The attachment configures the slider range from the parameter.  Re-apply
    // the reset value afterwards so skewed/choice ranges keep the true default.
    knob->setDoubleClickReturnValue (true, defaultPlainValue);
    knob->onMouseEditFinished = [this] { if (onEdited != nullptr) onEdited(parameterID); };
    knob->onValueChange = [this]
    {
        updateValueText();

        // Only genuine mouse edits are propagated back to the editor.  Value
        // changes pushed in by the host (Slot load, preset, automation) must
        // not trigger capture/engine-bank logic or rebuild the grid.
        if (knob->userDragging && !lr608::isEngineSelectorId(parameterID) && onEdited != nullptr)
            onEdited (parameterID);
    };
    updateValueText();
}

KnobCard::~KnobCard()
{
    if (valueLabel != nullptr) { valueLabel->onFinished = {}; valueLabel->onCommit = {}; }
    if (knob != nullptr)
        knob->setLookAndFeel (nullptr);
}

void KnobCard::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const auto focused = selected;

    auto top = cardTop;
    auto bottom = cardBottom;
    if (hovered || focused)
    {
        top = top.brighter (0.045f);
        bottom = bottom.brighter (0.03f);
    }

    g.setGradientFill (juce::ColourGradient (top, 0.0f, 0.0f,
                                             bottom, 0.0f, static_cast<float> (getHeight()), false));
    g.fillRoundedRectangle (bounds, 8.0f);

    g.setColour (accent.withAlpha (isEnabled() ? 0.9f : 0.35f));
    g.fillRoundedRectangle (bounds.getX() + 12.0f, bounds.getY() + 1.0f,
                            bounds.getWidth() - 24.0f, 2.0f, 1.0f);

    const auto border = focused ? accent.withAlpha (0.95f)
                      : hovered ? accent.withAlpha (0.48f)
                                : cardEdge.withAlpha (0.8f);
    g.setColour (border);
    g.drawRoundedRectangle (bounds, 8.0f, focused ? 1.6f : 1.0f);

    auto content = getLocalBounds().reduced (7, 5);
    auto nameArea = content.removeFromTop (50);
    auto valueArea = content.removeFromBottom (29);

    g.setColour (cardText.withAlpha (isEnabled() ? 0.94f : 0.42f));
    g.setFont (juce::FontOptions (21.0f, juce::Font::bold));
    g.drawFittedText (cardLabel, nameArea, juce::Justification::centred, 2, 0.72f);

    g.setColour (accent.withAlpha (isEnabled() ? 0.16f : 0.08f));
    g.fillRoundedRectangle (valueArea.toFloat(), 4.0f);
}

void KnobCard::resized()
{
    auto content = getLocalBounds().reduced (7, 5);
    content.removeFromTop (50);
    auto valueArea = content.removeFromBottom (29);

    if (valueLabel != nullptr)
        valueLabel->setBounds (valueArea.reduced (2, 1));

    if (knob == nullptr)
        return;

    const auto size = juce::jmin (content.getWidth(), content.getHeight());
    knob->setBounds (content.withSizeKeepingCentre (size, size));
}

void KnobCard::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void KnobCard::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void KnobCard::mouseDown (const juce::MouseEvent& event)
{
    // The whole card is the parameter's hit area: clicking the name, the gap
    // around the rotary or the value strip selects it for the fine slider and
    // right-clicking anywhere opens the same menu as the rotary.
    if (onSelected != nullptr)
        onSelected();

    if (event.mods.isPopupMenu())
        showContextMenu();
}

void KnobCard::refreshValue()
{
    updateValueText();
}

void KnobCard::setSelected(bool shouldBeSelected)
{
    if (selected == shouldBeSelected) return;
    selected = shouldBeSelected;
    repaint();
}

bool KnobCard::hasActiveInteraction() const
{
    return contextMenuOpen || applyingMouseValue || (knob != nullptr && knob->userDragging)
        || (valueLabel != nullptr && valueLabel->isBeingEdited());
}

void KnobCard::updateValueText()
{
    if (parameter == nullptr)
        return;

    const auto next = parameter->getCurrentValueAsText();
    const auto changed = next != currentValueText;
    currentValueText = next;

    if (valueLabel != nullptr && ! valueLabel->isBeingEdited())
        valueLabel->setText (currentValueText, juce::dontSendNotification);

    if (changed)
        repaint();
}

void KnobCard::commitTypedValue (const juce::String& text)
{
    if (parameter == nullptr || valueLabel == nullptr)
        return;

    const juce::ScopedValueSetter<bool> guard(applyingMouseValue, true);
    const auto trimmed = text.trim();

    // Choice parameters display a name, so accept either that name (case
    // insensitive) or its 1-based position in the list.  Their generic
    // getValueForText() would otherwise read a number as -1 and jump to the
    // first item.
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (parameter))
    {
        int index = -1;
        const auto lower = trimmed.toLowerCase();

        for (int i = 0; i < choice->choices.size(); ++i)
            if (choice->choices[i].trim().toLowerCase() == lower)
            {
                index = i;
                break;
            }

        if (index < 0 && looksLikeTypedValue (trimmed))
        {
            const auto typed = trimmed.getIntValue();
            if (typed >= 1 && typed <= choice->choices.size())
                index = typed - 1;
        }

        if (index < 0)
        {
            updateValueText();
            return;
        }

        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (static_cast<float> (index)));
        parameter->endChangeGesture();
        updateValueText();

        if (onEdited != nullptr)
            onEdited (parameterID);

        return;
    }

    if (! looksLikeTypedValue (trimmed))
    {
        // Restore the canonical readout instead of leaving junk in the field.
        updateValueText();
        return;
    }

    const auto normalised = parameter->getValueForText (trimmed);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, normalised));
    parameter->endChangeGesture();
    updateValueText();

    if (onEdited != nullptr)
        onEdited (parameterID);
}

void KnobCard::setNormalised (float normalisedValue)
{
    if (parameter == nullptr)
        return;

    const juce::ScopedValueSetter<bool> guard(applyingMouseValue, true);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, normalisedValue));
    parameter->endChangeGesture();
    updateValueText();

    if (onEdited != nullptr)
        onEdited (parameterID);
}

void KnobCard::resetToDefault()
{
    if (parameter == nullptr)
        return;

    setNormalised(parameter->getDefaultValue());
}

void KnobCard::setToMinimum()
{
    setNormalised (0.0f);
}

void KnobCard::setToMaximum()
{
    setNormalised (1.0f);
}

void KnobCard::showContextMenu()
{
    if (parameter == nullptr || contextMenuOpen)
        return;

    contextMenuOpen = true;
    juce::PopupMenu menu;
    menu.addItem (1, "Reset to default");
    menu.addSeparator();
    menu.addItem (2, "Set to minimum");
    menu.addItem (3, "Set to maximum");
    menu.addSeparator();
    menu.addItem (4, "Copy value");
    menu.addSeparator();
    menu.addItem (5, "Toggle automation envelope", onAutomation != nullptr);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe = juce::Component::SafePointer<KnobCard> (this)] (int result)
    {
        if (safe == nullptr) return;
        safe->contextMenuOpen = false;
        if (!safe->isShowing() || !safe->isEnabled()) return;

        if (result == 1)
            safe->resetToDefault();
        else if (result == 2)
            safe->setToMinimum();
        else if (result == 3)
            safe->setToMaximum();
        else if (result == 4)
            juce::SystemClipboard::copyTextToClipboard (safe->parameter->getCurrentValueAsText());
        else if (result == 5 && safe->onAutomation != nullptr)
            safe->onAutomation();
        if (safe != nullptr && safe->onInteractionEnded != nullptr) safe->onInteractionEnded();
    });
}

//==============================================================================
KnobGrid::KnobGrid (LR608AudioProcessor& processorToUse)
    : processor (processorToUse),
      accentColour (juce::Colour::fromRGB (0xe0, 0x8a, 0x3c))
{
    addAndMakeVisible (viewport);
    holder.owner = this;
    viewport.setViewedComponent (&holder, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    viewport.getVerticalScrollBar().setMouseClickGrabsKeyboardFocus(false);
    viewport.getHorizontalScrollBar().setMouseClickGrabsKeyboardFocus(false);
    viewport.setMouseClickGrabsKeyboardFocus(false);
    holder.setMouseClickGrabsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
    viewport.getVerticalScrollBar().setWantsKeyboardFocus(false);
    viewport.getHorizontalScrollBar().setWantsKeyboardFocus(false);
    viewport.setWantsKeyboardFocus (false);
    viewport.setAccessible(false);
    holder.setAccessible(false);
    holder.setWantsKeyboardFocus(false);
    setWantsKeyboardFocus (false);
    // Keep the assistive-technology tree identical to the old accessible UI:
    // the mouse dashboard is an additional surface, not a replacement.
    setAccessible (false);
}

KnobGrid::~KnobGrid() { cards.clear(); viewport.setViewedComponent(nullptr, false); }

void KnobGrid::setEntries (std::vector<KnobEntry> newEntries, juce::Colour accent)
{
    bool same = newEntries.size() == entries.size();
    if (same)
    {
        for (std::size_t i = 0; i < newEntries.size(); ++i)
        {
            if (newEntries[i].id != entries[i].id
                || newEntries[i].name != entries[i].name
                || newEntries[i].label != entries[i].label
                || newEntries[i].section != entries[i].section
                || newEntries[i].sectionName != entries[i].sectionName)
            {
                same = false;
                break;
            }
        }
    }

    const auto accentChanged = accent != accentColour;
    accentColour = accent;

    if (same && ! accentChanged)
    {
        refreshValues();
        return;
    }

    entries = std::move (newEntries);
    rebuildCards();
}

void KnobGrid::clearEntries()
{
    if (entries.empty() && cards.empty())
        return;

    entries.clear();
    rebuildCards();
    viewport.setViewPosition(0, 0);
}

void KnobGrid::refreshValues()
{
    for (auto& card : cards)
        card->refreshValue();
}

bool KnobGrid::hasActiveInteraction() const
{
    for (const auto& card : cards)
        if (card->hasActiveInteraction()) return true;
    return false;
}

void KnobGrid::setSelectedParameter(const juce::String& id, bool reveal)
{
    selectedParameter = id;
    for (auto& card : cards)
    {
        const bool selected = card->getParameterId() == id;
        card->setSelected(selected);
        if (selected && reveal)
        {
            // Scroll only on actual keyboard navigation, never on automation.
            const auto view = viewport.getViewArea();
            const auto bounds = card->getBounds();
            if (bounds.getY() < view.getY()) viewport.setViewPosition(view.getX(), bounds.getY());
            else if (bounds.getBottom() > view.getBottom())
                viewport.setViewPosition(view.getX(), bounds.getBottom() - view.getHeight());
        }
    }
}

void KnobGrid::setAccentColour (juce::Colour accent)
{
    if (accent == accentColour)
        return;

    accentColour = accent;
    rebuildCards();
}

void KnobGrid::paint (juce::Graphics& g)
{
    if (! cards.empty())
        return;

    g.setColour (cardMuted.withAlpha (0.85f));
    g.setFont (juce::FontOptions (13.5f));
    g.drawFittedText ("No parameters for this slot.\nChoose an engine, or switch to another Slot.",
                      getLocalBounds().reduced (24), juce::Justification::centred, 3, 0.8f);
}

void KnobGrid::resized()
{
    viewport.setBounds (getLocalBounds().reduced (5));

    if (getWidth() <= 0)
        return;

    // Leave room for the vertical scrollbar so the number of columns does not
    // oscillate while JUCE adds or removes it.
    const auto availableWidth = juce::jmax (minimumCardWidth,
                                            viewport.getWidth() - viewport.getScrollBarThickness() - 2 - 2 * gridPadding);
    auto columns = juce::jmax (1, (availableWidth + cardGap) / (minimumCardWidth + cardGap));
    const auto cardWidth = juce::jmax (minimumCardWidth,
                                       (availableWidth - cardGap * (columns - 1)) / columns);

    sectionHeaders.clear();

    // Cards flow left to right, but a new group always starts on its own row
    // and is introduced by a full-width band, so parameters never change
    // meaning halfway across a line.
    int column = 0;
    int y = gridPadding;
    auto placeRow = [&]
    {
        column = 0;
        y += cardHeight + cardGap;
    };

    for (std::size_t i = 0; i < cards.size(); ++i)
    {
        if (! entries[i].sectionName.isEmpty())
        {
            if (column != 0)
                placeRow();

            sectionHeaders.emplace_back (juce::Rectangle<int> (gridPadding, y, availableWidth, sectionBandHeight),
                                         entries[i].sectionName);
            y += sectionBandHeight + sectionBandGap;
            column = 0;
        }

        if (column >= columns)
            placeRow();

        cards[i]->setBounds (gridPadding + column * (cardWidth + cardGap),
                             y, cardWidth, cardHeight);
        ++column;
    }

    const auto contentHeight = (column > 0 ? y + cardHeight : y) + gridPadding;

    holder.setSize (availableWidth + 2 * gridPadding, contentHeight);
    holder.repaint();
}

void KnobGrid::Holder::paint (juce::Graphics& g)
{
    if (owner == nullptr)
        return;

    for (const auto& [rect, text] : owner->sectionHeaders)
    {
        auto font = juce::FontOptions (13.5f, juce::Font::bold);
        g.setFont (font);
        g.setColour (cardMuted.withAlpha (0.95f));

        const auto textWidth = juce::GlyphArrangement::getStringWidthInt (juce::Font (font), text) + 10;
        g.drawText (text, rect.withWidth (textWidth), juce::Justification::centredLeft, false);

        // Thin rule after the label, aligned with the text baseline.
        const auto ruleY = rect.getCentreY() + 1;
        g.setColour (cardMuted.withAlpha (0.30f));
        g.fillRect (rect.getX() + textWidth + 6, ruleY,
                    juce::jmax (0, rect.getWidth() - textWidth - 6), 1);
    }
}

void KnobGrid::rebuildCards()
{
    cards.clear();

    for (const auto& entry : entries)
    {
        auto card = std::make_unique<KnobCard> (processor, lookAndFeel, entry.id, entry.name,
                                                entry.label, accentColour);
        const auto id = entry.id;
        card->onSelected = [this, id]
        {
            for (std::size_t i = 0; i < entries.size(); ++i)
            {
                if (entries[i].id == id)
                {
                    if (onKnobSelected != nullptr)
                        onKnobSelected (static_cast<int> (i), id);
                    break;
                }
            }
        };
        card->onEdited = [this] (const juce::String& parameterId)
        {
            if (onKnobEdited != nullptr)
                onKnobEdited (parameterId);
        };
        card->onInteractionEnded = [this] { if (onInteractionEnded) onInteractionEnded(); };
        card->onAutomation = [this, id] { if (onKnobAutomation) onKnobAutomation(id); };
        card->setSelected(entry.id == selectedParameter);
        holder.addAndMakeVisible (*card);
        cards.push_back (std::move (card));
    }

    // With no cards the viewport would hide the "no parameters" message, so it
    // is only shown when there is something to scroll.
    viewport.setVisible (! cards.empty());
    resized();
    repaint();
}

} // namespace lr608::ui
