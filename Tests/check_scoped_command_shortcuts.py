"""Static check of the actual LB-303 command catalog, dispatch and MIDI wiring."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
read=lambda f: (root/f).read_text(encoding='utf-8')
s=read('Source/ShortcutPreferences.h')
rows=[]
scopes={'general':1,'steps':2,'song':4,'midiEntry':8,'picker':16,'sequencerScopes':30}
for line in s.splitlines():
    if not line.startswith('    Definition {'): continue
    m=re.fullmatch(r'    Definition \{"([^"]+)", "[^"]+", (disabledChord|\{[^}]+\})(?:, (nullptr|"[^"]+")(?:, ([\w |]+))?)?\},?',line)
    assert m, line
    ident,key,section,scope=m.groups()
    mask=0
    for bit in (scope or 'general').split('|'): mask |= scopes[bit.strip()]
    rows.append((ident,key,mask))
assert len(rows)==160 and len({r[0] for r in rows})==160
assert all(mask & 1 for _,_,mask in rows[:37])
assert all(not mask & 1 for _,_,mask in rows[37:])
for i,(ident,key,mask) in enumerate(rows):
    for other,otherkey,othermask in rows[i+1:]:
        assert key=='disabledChord' or key != otherkey or not (mask & othermask),(ident,other,key)
for ident in ('section.bassline1','section.bassline2','section.sequencer','section.fx','editShortcuts'):
    assert (ident,'disabledChord',1) in rows
assert ('seq.send1',"{'1', ctrl}",2) in rows
assert ('seq.send2',"{'2', ctrl}",2) in rows
assert ('midi.blockNext','{K::tabKey, 0}',8) in rows
assert ('seq.status','{K::tabKey, 0}',2) in rows
ed=read('Source/PluginEditor.cpp'); seq=read('Source/SequencerStepEditor.cpp'); panel=read('Source/ShortcutEditorPanel.h'); proc=read('Source/PluginProcessor.cpp')
for term in ('executeShortcut (row, current)','shortcutSettings.original (chord)','shortcutSettings.publishMidi (processor.midiCommandRouter)','shortcutEditor.onCaptureChanged','stepEditor->dispatchShortcut (action.row)','isShowing()'):
    assert term in ed,term
assert 'current == Control::edit && (chord.mods == ctrl || chord.mods == command)' in ed
assert 'target == selected) lb303::announceToActiveScreenReader' in ed
assert 'shortcutSettings->assigned (chord, scope)' in seq
assert 'shortcutSettings->original (chord, scope)' in seq
assert 'dispatchKey (toKey (d.original))' in seq
assert 'if (songView && songConfirmClear) return handleSongKey (key);' in seq
for term in ('sequenceList','updateCurrentRowAccessibility','target.setTitle','acceptMidi','pending.changeMidi','switchList'):
    assert term in panel,term
assert 'if (!midi.isEmpty()) filterMidiCommands (midi);' in proc
assert proc.index('if (!midi.isEmpty()) filterMidiCommands (midi);') < proc.index('midiStepEntry.consume (message)')
print('PASS: 37 general + 123 sequencer commands, disjoint default contexts, stable IDs, accessibility and MIDI routing')
