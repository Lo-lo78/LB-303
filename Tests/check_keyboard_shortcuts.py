from pathlib import Path
r=Path(__file__).resolve().parents[1]
e=(r/'Source/PluginEditor.cpp').read_text(encoding='utf-8')
h=(r/'Source/PluginEditor.h').read_text(encoding='utf-8')
s=(r/'Source/ShortcutPreferences.h').read_text(encoding='utf-8')
p=(r/'Source/ShortcutEditorPanel.h').read_text(encoding='utf-8')
assert s.count('    Definition {')==160
for text in ('"theme", "Toggle Standard / Keyboard theme"', "{'K', ctrl | alt}", "{'C', alt}", "{'V', alt}", 'disabledChord', 'shortcut already used'):
    assert text.lower() in s.lower(),text
for text in ('editShortcutsButton.setExplicitFocusOrder (4)', 'shortcutSettings.original (chord) >= 0', 'parameterKeyboard::keyTarget', 'parameterKeyboard::blockTarget', 'keyboard-themes.xml', 'loadKeyboardThemes();', 'saveKeyboardThemes()', 'safe->contextName() + (safe->keyboardTheme() ? ", Keyboard" : "")', 'focusShortcutButton()', 'shortcutSettings.hint ("grid")', 'shortcutSettings.hint ("numeric")'):
    assert text in e,text
assert 'std::array<bool, 4> keyboardThemes' in h
assert 'navigateList (Chord chord)' in p and 'announceSelectedRow' in p and 'disableSelected' in p
assert 'LB303ShortcutSettingsTest' in (r/'CMakeLists.txt').read_text()
assert 'LB303ParameterKeyboardTest' in (r/'CMakeLists.txt').read_text()
help=(r/'Help/LB303Help.html').read_text(encoding='utf-8')
for lang in ('en','it','es','fr','ru','zh','ja'):
    block=help.split(f'<article class="manual" id="{lang}"',1)[1].split('</article>',1)[0]
    for term in ('0.99.8','Ctrl+Alt+K','Edit Shortcuts','Alt+S','32'):
        assert term in block,(lang,term)
print('PASS: Keyboard theme and accessible shortcut integration, seven Help languages')
