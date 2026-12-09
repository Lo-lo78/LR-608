#include "../Source/ShortcutPreferences.h"
#include "../Source/EngineThemePreferences.h"
#include <iostream>
static int testShortcutSettings()
{
    using namespace lr608::shortcuts;
    Settings settings;
    int errors = 0;
    const auto check = [&] (bool ok) { if (! ok) ++errors; };
    const auto theme = indexOf ("theme");
    const auto grid = indexOf ("grid");
    const auto defaultTheme = settings.get (theme);
    check (definitions.size() == 51);
    check (settings.get ("copy") == Chord {'C', ctrl});
    check (settings.get ("paste") == Chord {'V', ctrl});
    check (settings.assigned ({'K', alt}) < 0);
    check (defaultTheme == Chord {'K', ctrl | alt});
    check (settings.change (theme, settings.get (grid)).isNotEmpty());
    check (settings.change (theme, {'K', alt}).isEmpty());
    check (settings.assigned ({'K', alt}) == theme);
    check (settings.hint ("theme") == name ({'K', alt}));
    check (settings.change (theme, defaultTheme).isEmpty());
    check (settings.change (theme, {'A', 0}).isNotEmpty());
    check (settings.get (theme) == defaultTheme);
    check (settings.change (theme, {K::F4Key, 0}).isEmpty());
    check (settings.assigned (defaultTheme) < 0 && settings.original (defaultTheme) == theme);
    check (settings.assigned ({K::F4Key, 0}) == theme);
    check (settings.change (grid, defaultTheme).isEmpty());
    check (settings.change (theme, defaultTheme).isNotEmpty());
    check (fromKey (toKey (defaultTheme)) == defaultTheme);
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
        .getNonexistentChildFile ("lr608-shortcuts-test", ".xml");
    check (settings.save (file));
    const auto restored = Settings::load (file);
    check (restored.get (theme) == Chord {K::F4Key, 0});
    check (restored.get (grid) == defaultTheme);
    check (restored.hint ("grid") == name (defaultTheme));
    check (restored.hint ("theme") == name ({K::F4Key, 0}));
    check (settings.hint ("grid") == name (defaultTheme));
    const auto value = indexOf ("paste");
    check (settings.change (value, {'J', alt}).isEmpty());
    check (settings.hint ("paste") == name ({'J', alt}));
    check (settings.change (value, disabledChord).isEmpty());
    check (settings.hint ("paste").isEmpty());
    check (settings.change (theme, disabledChord).isEmpty());
    check (settings.change (grid, disabledChord).isEmpty());
    check (settings.assigned (disabledChord) < 0);
    check (settings.assigned (defaultTheme) < 0);
    check (name (disabledChord) == "Disabled");
    check (settings.save (file));
    const auto disabledRestored = Settings::load (file);
    check (disabledRestored.get (theme) == disabledChord);
    check (disabledRestored.get (grid) == disabledChord);
    check (disabledRestored.hint ("grid").isEmpty());
    check (disabledRestored.hint ("paste").isEmpty());
    check (settings.change (grid, defaultTheme).isEmpty());
    check (settings.change (theme, defaultTheme).isNotEmpty());
    check (settings.change (grid, disabledChord).isEmpty());
    check (settings.change (theme, defaultTheme).isEmpty());
    file.deleteFile();
    settings.reset();
    check (settings.get (theme) == defaultTheme);
    // All default combinations must be unambiguous and each is editable.
    for (int i = 0; i < static_cast<int>(definitions.size()); ++i)
    {
        const auto& d = definitions[static_cast<size_t>(i)];
        check(settings.assigned(d.original) == (d.original==disabledChord?-1:i));
        check(settings.matches(d.id, d.original) == (d.original!=disabledChord));
        check(settings.change(i, disabledChord).isEmpty());
        check(!settings.matches(d.id, d.original));
        check(settings.change(i, d.original).isEmpty());
    }
    const auto edit = indexOf("editShortcuts");
    check(settings.get(edit)==disabledChord);
    check(settings.change(edit, {'J',alt}).isEmpty());
    check(settings.changeMidi(edit, {lr608::midiCommands::noteOn,15,60,lr608::midiCommands::trigger,true}).isEmpty());
    check(settings.get(edit)==Chord{'J',alt});
    check(settings.hasMidiBindings());
    check(settings.changeMidi(theme, settings.getMidi(edit)).isNotEmpty());
    check(settings.save(file));
    const auto midiRestored=Settings::load(file);
    check(midiRestored.get(edit)==settings.get(edit));
    check(midiRestored.getMidi(edit)==settings.getMidi(edit));
    check(settings.change(edit, disabledChord).isEmpty());
    check(settings.hasMidiBindings());
    check(settings.changeMidi(edit, {}).isEmpty());
    check(!settings.hasMidiBindings());
    file.deleteFile();
    check(settings.matches("automation", fromKey(K('A', juce::ModifierKeys(ctrl | shift), 1))));
    check(settings.matches("automation", fromKey(K('a', juce::ModifierKeys(ctrl | shift), 'a'))));
    check(settings.matches("automation", fromKey(K(1, juce::ModifierKeys(ctrl | shift), 1))));
    check(settings.matches("automation", fromKey(K(0, juce::ModifierKeys(ctrl | shift), 'a'))));
    check(settings.change(indexOf("soundFx"), {'E', alt | shift}).isEmpty());
    check(settings.matches("soundFx", {'E', alt | shift}));
    check(!settings.matches("soundFx", {'F', alt}));
    check(settings.change(indexOf("clear"), {K::backspaceKey, 0}).isNotEmpty());
    // An old configuration might already use the newly introduced default.
    juce::XmlElement oldSettings("SHORTCUTS");
    auto* oldKey=oldSettings.createNewChildElement("KEY");
    oldKey->setAttribute("id","grid");oldKey->setAttribute("code",int('F'));oldKey->setAttribute("mods",alt|shift);
    check(file.replaceWithText(oldSettings.toString()));
    const auto migrated=Settings::load(file);
    check(migrated.get("grid")==Chord{'F',alt|shift});
    check(migrated.get("soundLayerFiles")==disabledChord);
    file.deleteFile();
    const auto themes = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("lr608-themes-test", ".xml");
    using namespace lr608::engineTheme;
    check(!load("Kick 808/Sound", themes));
    check(save("Kick 808/Sound", true, themes));
    check(save("Kick 909/FX", true, themes));
    check(save("Global", true, themes));
    check(load("Kick 808/Sound", themes));
    check(!load("Kick 808/FX", themes));
    check(!load("Kick 909/Sound", themes));
    check(load("Kick 909/FX", themes));
    check(load("Global", themes));
    check(save("Kick 808/Sound", false, themes));
    check(!load("Kick 808/Sound", themes));
    check(load("Kick 909/FX", themes));
    themes.deleteFile();
    std::cout << "Shortcut settings failures: " << errors << "\n";
    return errors != 0;
}

int main() { juce::ScopedJuceInitialiser_GUI gui; return testShortcutSettings(); }
