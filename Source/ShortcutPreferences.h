// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "MidiCommandRouter.h"

namespace lr608::shortcuts
{
// Stable command IDs, not display names or row numbers, are persisted.
struct Chord
{
    int code = 0, mods = 0;
    bool operator== (const Chord&) const = default;
};
inline constexpr Chord disabledChord {};
constexpr int alt = juce::ModifierKeys::altModifier;
constexpr int ctrl = juce::ModifierKeys::ctrlModifier;
constexpr int shift = juce::ModifierKeys::shiftModifier;
constexpr int command = juce::ModifierKeys::commandModifier;
constexpr int modifierMask = alt | ctrl | shift | command;
using K = juce::KeyPress;
struct Definition { const char* id; const char* name; Chord original; };
inline const std::array definitions {
    Definition {"theme", "Toggle Standard / Keyboard theme", {'K', ctrl | alt}},
    Definition {"automation", "Toggle parameter automation", {'A', ctrl | shift}},
    Definition {"slotGrid", "Focus Slot grid", {'D', alt}},
    Definition {"grid", "Focus engine parameter grid", {'L', alt}},
    Definition {"value", "Focus Value", {'V', alt}},
    Definition {"numeric", "Edit numeric value", {'E', alt}},
    Definition {"soundFx", "Switch Sound / FX parameters", {'F', alt}},
    Definition {"global", "Open / close Global", {'G', alt}},
    Definition {"nextSlot", "Next Slot", {'N', alt}},
    Definition {"previousSlot", "Previous Slot", {'P', alt}},
    Definition {"audition", "Audition selected Slot", {'T', alt}},
    Definition {"midiMode", "Toggle MIDI keyboard editing", {'M', alt}},
    Definition {"report", "Open / close Slot report", {'R', alt}},
    Definition {"rename", "Rename selected Slot", {K::F2Key, 0}},
    Definition {"copy", "Copy MIDI Note layers", {'C', ctrl}},
    Definition {"cut", "Cut MIDI Note layers", {'X', ctrl}},
    Definition {"paste", "Paste MIDI Note layers", {'V', ctrl}},
    Definition {"copyAlt", "Copy MIDI Note layers (alternate)", {'C', alt}},
    Definition {"cutAlt", "Cut MIDI Note layers (alternate)", {'X', alt}},
    Definition {"pasteAlt", "Paste MIDI Note layers (alternate)", {'V', alt | shift}},
    Definition {"deleteLayer", "Delete selected layer", {K::deleteKey, alt}},
    Definition {"deleteNote", "Delete MIDI Note layers", {K::deleteKey, alt | shift}},
    Definition {"clear", "Clear All Slots", {K::deleteKey, ctrl | alt | shift}},
    Definition {"reset", "Reset selected parameter", {K::backspaceKey, 0}},
    Definition {"initialize", "Initialize", {'I', alt}},
    Definition {"browser", "Open / close preset browser", {'B', alt}},
    Definition {"save", "Save preset", {'S', alt}},
    Definition {"help", "Help", {'H', alt}},
    Definition {"about", "About", {'A', alt}},
    Definition {"nextPreset", "Next preset", {'=', alt | shift}},
    Definition {"previousPreset", "Previous preset", {'-', alt}},
    Definition {"moreRows", "Increase grid rows", {'.', alt}},
    Definition {"fewerRows", "Decrease grid rows", {',', alt}},
    Definition {"up", "Increase value / previous Keyboard block", {K::upKey, alt}},
    Definition {"down", "Decrease value / next Keyboard block", {K::downKey, alt}},
    Definition {"left", "Decrease Step / Slot value", {K::leftKey, alt}},
    Definition {"right", "Increase Step / Slot value", {K::rightKey, alt}},
    Definition {"largeUp", "Increase value (large)", {K::pageUpKey, alt}},
    Definition {"largeDown", "Decrease value (large)", {K::pageDownKey, alt}},
    Definition {"maximum", "Maximum value", {K::homeKey, alt}},
    Definition {"minimum", "Minimum value", {K::endKey, alt}},
    Definition {"first", "First parameter", {K::homeKey, ctrl}},
    Definition {"last", "Last parameter", {K::endKey, ctrl}},
    Definition {"editShortcuts", "Edit Shortcuts", disabledChord},
    Definition {"soundLayerFiles", "File menu", {'F', alt | shift}},
    Definition {"saveSoundFile", "Save Sound to File", disabledChord},
    Definition {"loadSoundFile", "Load Sound from File", disabledChord},
    Definition {"saveLayerFile", "Save Layer to File", disabledChord},
    Definition {"loadLayerFile", "Load Layer from File", disabledChord},
    Definition {"resetSoundPreset", "Reset Sound to Loaded Preset", disabledChord},
    Definition {"copyParameterValue", "Copy Parameter Value", disabledChord},
    Definition {"actionsMenu", "Actions menu", {'A', alt | shift}}
};
inline Chord fromKey (const K& key)
{
    int code = key.getKeyCode();
    int mods = key.getModifiers().getRawFlags() & modifierMask;
    if (!(code >= K::F1Key && code <= K::F12Key) && code >= 'a' && code <= 'z') code -= 'a' - 'A';
    // Windows hosts may send a control character as the key code. Do not
    // mistake native Backspace, Tab, Return or Escape for a letter.
    if ((mods & ctrl) && code >= 1 && code <= 26
        && code != K::backspaceKey && code != K::tabKey && code != K::returnKey && code != K::escapeKey)
        code += 'A' - 1;
    // A hosted key event can carry the letter in textCharacter only.
    if (code == 0 && (mods & (ctrl | alt | command)))
    {
        const auto typed = juce::CharacterFunctions::toUpperCase(key.getTextCharacter());
        if (typed >= 'A' && typed <= 'Z') code = static_cast<int>(typed);
    }
    // Existing preset aliases (main page only).
    if (mods == alt && (code == K::numberPadAdd || code == '+' || key.getTextCharacter() == '+')) return {'=', alt | shift};
    if (mods == alt && (code == K::numberPadSubtract || key.getTextCharacter() == '-')) return {'-', alt};
    if (mods == (alt | shift) && (code == '+' || key.getTextCharacter() == '+')) return {'=', alt | shift};
    return {code, mods};
}
inline K toKey (Chord chord)
{
    auto character = chord.code >= K::F1Key && chord.code <= K::F12Key ? 0
                   : chord.code >= 'A' && chord.code <= 'Z' ? chord.code + 'a' - 'A'
                   : chord.code >= 32 && chord.code <= 126 ? chord.code : 0;
    if (chord == Chord {'=', alt | shift}) character = '+';
    return K (chord.code, juce::ModifierKeys (chord.mods), static_cast<juce::juce_wchar> (character));
}
inline juce::String name (Chord chord) { return chord == disabledChord ? juce::String ("Disabled") : toKey (chord).getTextDescription(); }
inline int indexOf (const char* id)
{
    for (size_t i = 0; i < definitions.size(); ++i)
        if (juce::String (definitions[i].id) == id) return static_cast<int> (i);
    return -1;
}
inline bool isFunctionKey (int code) { return code >= K::F1Key && code <= K::F12Key; }
inline bool assignable (Chord chord)
{
    if (chord == disabledChord) return true;
    if ((chord.mods & ~modifierMask) != 0) return false;
    // The existing command defaults are valid, including the few reserved navigation chords.
    for (const auto& entry : definitions) if (chord == entry.original) return true;
    if (chord.code == K::F4Key && (chord.mods & alt)) return false;
    if (isFunctionKey (chord.code)) return true;
    const bool letter = chord.code >= 'A' && chord.code <= 'Z';
    const bool digit = chord.code >= '0' && chord.code <= '9';
    const bool navigation = chord.code == K::upKey || chord.code == K::downKey || chord.code == K::leftKey || chord.code == K::rightKey
        || chord.code == K::homeKey || chord.code == K::endKey || chord.code == K::pageUpKey || chord.code == K::pageDownKey;
    if (!(letter || digit || navigation) || !(chord.mods & (alt | ctrl | command))) return false;
    // Protect ordinary native text editing; existing LR-608 defaults above remain valid.
    if ((chord.mods == ctrl || chord.mods == command) && letter
        && juce::String ("ACVXYZ").containsChar (static_cast<juce::juce_wchar> (chord.code))) return false;
    if (chord.mods == alt && chord.code == 'C') return false;
    return true;
}
using MidiBinding = midiCommands::Binding;
inline juce::String midiName (MidiBinding b)
{
    using namespace midiCommands;
    if (b.kind == none) return "Unassigned";
    juce::String result = "Ch " + juce::String (static_cast<int> (b.channel + 1)) + ", ";
    switch (b.kind) {
        case noteOn: result += "Note On "; break;
        case noteOff: result += "Note Off "; break;
        case cc: result += "CC "; break;
        case program: result += "Program "; break;
        case bend: result += "Pitch Bend"; break;
        case pressure: result += "Channel Aftertouch"; break;
        case polyPressure: result += "Poly Aftertouch "; break;
        default: return "Unassigned";
    }
    if (b.kind != bend && b.kind != pressure) result += juce::String (static_cast<int> (b.number));
    if (continuous (b.kind)) {
        constexpr const char* modes[] = {"Trigger", "Increment", "Decrement", "Release"};
        result += ", " + juce::String (modes[b.mode]);
    }
    result += b.consume ? ", Consume" : ", Pass through";
    return result;
}
using MidiRouter = midiCommands::Router<definitions.size()>;
class Settings
{
public:
    Settings() { reset(); }
    bool enabled = true;
    void clear() { values.fill(disabledChord); midiValues.fill(MidiBinding{}); }
    void reset() { enabled = true; for (size_t i = 0; i < values.size(); ++i) values[i] = definitions[i].original; midiValues.fill (MidiBinding{}); }
    MidiBinding getMidi (int row) const { return midiValues[static_cast<size_t> (row)]; }
    bool hasMidiBindings() const { for (const auto& b : midiValues) if (b.kind != midiCommands::none) return true; return false; }
    juce::String changeMidi (int row, MidiBinding binding)
    {
        if (! juce::isPositiveAndBelow (row, static_cast<int> (values.size())) || !midiCommands::valid (binding)) return "Invalid MIDI assignment";
        for (size_t i = 0; i < midiValues.size(); ++i)
            if (static_cast<int> (i) != row && midiCommands::conflicts (midiValues[i], binding))
                return "MIDI already used by " + juce::String (definitions[i].name);
        midiValues[static_cast<size_t> (row)] = binding;
        return {};
    }
    void publishMidi (MidiRouter& router) const
    {
        std::array<unsigned, definitions.size()> scopes {};
        for (size_t i = 0; i < scopes.size(); ++i) scopes[i] = 1;
        router.configure (enabled ? midiValues : decltype(midiValues){}, scopes);
    }
    Chord get (int row) const { return values[static_cast<size_t> (row)]; }
    Chord get (const char* id) const { const auto row = indexOf (id); return row >= 0 ? get (row) : Chord {}; }
    bool matches (const char* id, Chord chord) const { return enabled && chord != disabledChord && get (id) == chord; }
    juce::String hint (const char* id) const
    {
        const auto chord = get (id);
        return !enabled || chord == disabledChord ? juce::String {} : name (chord);
    }
    int assigned (Chord chord) const
    {
        if (chord == disabledChord) return -1;
        for (size_t i = 0; i < values.size(); ++i) if (values[i] == chord) return static_cast<int> (i);
        return -1;
    }
    int original (Chord chord) const
    {
        if(chord == disabledChord) return -1;
        for (size_t i = 0; i < definitions.size(); ++i)
            if (definitions[i].original == chord) return static_cast<int> (i);
        return -1;
    }
    juce::String change (int row, Chord chord)
    {
        if (! juce::isPositiveAndBelow (row, static_cast<int> (values.size()))) return "Select a command first";
        if (! assignable (chord) || (chord == Chord {K::backspaceKey, 0} && row != indexOf("reset"))) return "Reserved or unsupported shortcut";
        if (chord == Chord {'F', alt | shift} && row != indexOf("soundLayerFiles")) return "Alt+Shift+F is reserved for File";
        const int conflict = assigned (chord);
        if (conflict >= 0 && conflict != row)
            return "Shortcut already used by " + juce::String (definitions[static_cast<size_t> (conflict)].name);
        values[static_cast<size_t> (row)] = chord;
        return {};
    }
    static juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("Lo-lo78").getChildFile ("LR-608").getChildFile ("shortcuts.xml");
    }
    static Settings load (const juce::File& location = file(), bool* validFile = nullptr)
    {
        Settings result;
        if (validFile != nullptr) *validFile = false;
        auto xml = juce::XmlDocument::parse (location);
        if (xml == nullptr || ! xml->hasTagName ("SHORTCUTS")) return result;
        result.enabled = xml->getBoolAttribute("enabled", true);
        std::array<bool, definitions.size()> storedKeys {};
        bool recognised = false;
        for (auto* child = xml->getFirstChildElement(); child != nullptr; child = child->getNextElement())
        {
            if (child->hasTagName ("MIDI"))
            {
                const auto row = indexOf (child->getStringAttribute ("id").toRawUTF8());
                if (row >= 0)
                {
                    recognised = true;
                    const MidiBinding b {static_cast<unsigned> (child->getIntAttribute ("kind")),
                        static_cast<unsigned> (child->getIntAttribute ("channel")), static_cast<unsigned> (child->getIntAttribute ("number")),
                        static_cast<unsigned> (child->getIntAttribute ("mode")), child->getBoolAttribute ("consume")};
                    if (!midiCommands::valid (b) || result.changeMidi (row, b).isNotEmpty()) return Settings {};
                }
                continue;
            }
            if (! child->hasTagName ("KEY")) continue;
            const int row = indexOf (child->getStringAttribute ("id").toRawUTF8());
            if (row < 0) continue;
            recognised = true;
            if (! child->hasAttribute ("code") || ! child->hasAttribute ("mods")) return Settings {};
            const Chord chord {child->getIntAttribute ("code"), child->getIntAttribute ("mods")};
            if (! assignable (chord) || (chord == Chord {K::backspaceKey, 0} && row != indexOf("reset"))) return Settings {};
            result.values[static_cast<size_t> (row)] = (chord == Chord {'F', alt | shift} && row != indexOf("soundLayerFiles")) ? disabledChord : chord;
            storedKeys[static_cast<size_t> (row)] = true;
        }
        // Preserve existing user bindings when an added command's new default
        // collides with an earlier custom binding. Only the absent default is disabled.
        for (size_t i = 0; i < result.values.size(); ++i)
            if (!storedKeys[i] && result.values[i] != disabledChord)
                for (size_t j = 0; j < result.values.size(); ++j)
                    if (storedKeys[j] && result.values[i] == result.values[j])
                    { result.values[i] = disabledChord; break; }
        // Validate the completed snapshot, so swapped keys load correctly.
        for (size_t i = 0; i < result.values.size(); ++i)
            for (size_t j = i + 1; j < result.values.size(); ++j)
                if (result.values[i] == result.values[j] && result.values[i] != disabledChord) return Settings {};
        if (validFile != nullptr) *validFile = recognised;
        return result;
    }
    bool save (const juce::File& destination = file()) const
    {
        juce::XmlElement xml ("SHORTCUTS");
        xml.setAttribute("enabled", enabled ? 1 : 0);
        for (size_t i = 0; i < values.size(); ++i)
        {
            auto* child = xml.createNewChildElement ("KEY");
            child->setAttribute ("id", definitions[i].id);
            child->setAttribute ("code", values[i].code);
            child->setAttribute ("mods", values[i].mods);
            const auto b = midiValues[i];
            if (b.kind != midiCommands::none)
            {
                auto* m = xml.createNewChildElement ("MIDI");
                m->setAttribute ("id", definitions[i].id);
                m->setAttribute ("kind", static_cast<int> (b.kind));
                m->setAttribute ("channel", static_cast<int> (b.channel));
                m->setAttribute ("number", static_cast<int> (b.number));
                m->setAttribute ("mode", static_cast<int> (b.mode));
                m->setAttribute ("consume", b.consume ? 1 : 0);
            }
        }
        if (destination.getParentDirectory().createDirectory().failed()) return false;
        return destination.replaceWithText (xml.toString());
    }
private:
    std::array<Chord, definitions.size()> values {};
    std::array<MidiBinding, definitions.size()> midiValues {};
};
}
