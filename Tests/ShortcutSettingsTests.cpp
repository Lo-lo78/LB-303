#include "../Source/ShortcutPreferences.h"
#include <iostream>
static int testShortcutSettings()
{
    using namespace lb303::shortcuts;
    Settings settings;
    int errors = 0;
    const auto check = [&] (bool ok) { if (! ok) ++errors; };
    const auto theme = indexOf ("theme");
    const auto grid = indexOf ("grid");
    const auto defaultTheme = settings.get (theme);
    check (definitions.size() == 160);
    check (settings.get ("copy") == Chord {'C', alt});
    check (settings.change (indexOf ("copy"), {'C', ctrl}).isEmpty());
    check (settings.assigned ({'C', ctrl}) == indexOf ("copy"));
    check (settings.assigned ({'C', ctrl}, steps) == indexOf ("seq.copy"));
    check (settings.assigned ({'C', ctrl}, song) == indexOf ("song.copy"));
    check (settings.get ("section.bassline1") == disabledChord);
    check (settings.get ("section.bassline2") == disabledChord);
    check (settings.get ("section.sequencer") == disabledChord);
    check (settings.get ("section.fx") == disabledChord);
    check (settings.get ("editShortcuts") == disabledChord);
    check (settings.change (indexOf ("section.fx"), {'F', alt | shift}).isEmpty());
    check (settings.change (indexOf ("seq.copy"), {'C', alt}).isEmpty());
    check (settings.assigned ({'C', ctrl}, steps) == -1);
    check (settings.original ({'C', ctrl}, steps) == indexOf ("seq.copy"));
    check (settings.changeMidi (indexOf ("section.fx"), {lb303::midiCommands::cc, 15, 74, lb303::midiCommands::trigger, false}).isEmpty());
    for (size_t i = 0; i < definitions.size(); ++i)
        for (size_t j = i + 1; j < definitions.size(); ++j)
            check (definitions[i].original == disabledChord || definitions[i].original != definitions[j].original || (definitions[i].scopes & definitions[j].scopes) == 0);
    check (settings.get ("paste") == Chord {'V', alt});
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
        .getNonexistentChildFile ("lb303-shortcuts-test", ".xml");
    check (settings.save (file));
    const auto restored = Settings::load (file);
    check (restored.get (theme) == Chord {K::F4Key, 0});
    check (restored.get ("copy") == Chord {'C', ctrl});
    check (restored.get ("section.fx") == Chord {'F', alt | shift});
    check (restored.getMidi (indexOf ("section.fx")).kind == lb303::midiCommands::cc);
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
    check (file.replaceWithText ("<SHORTCUTS><KEY id=\"copy\" code=\"" + juce::String (static_cast<int> ('C')) + "\" mods=\"" + juce::String (ctrl) + "\"/></SHORTCUTS>"));
    const auto legacy = Settings::load (file);
    check (legacy.get ("copy") == Chord {'C', ctrl});
    check (legacy.get ("seq.copy") == Chord {'C', ctrl});
    check (legacy.get ("editShortcuts") == disabledChord);
    file.deleteFile();
    settings.reset();
    check (settings.get (theme) == defaultTheme);
    std::cout << "Shortcut settings failures: " << errors << "\n";
    return errors != 0;
}

int main() { juce::ScopedJuceInitialiser_GUI gui; return testShortcutSettings(); }
