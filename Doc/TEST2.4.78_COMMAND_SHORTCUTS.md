# LB-303 0.99.8 TEST2.4.78 — General, Sequencer and MIDI command shortcuts

This test is based on the public 0.99.8 source and ports the LJuno-116 TEST146 shortcut editor and MIDI command router. The version and existing public release notes are unchanged until validation.

## Italiano

- Edit Shortcuts: General (37 comandi) e Sequencer (123 comandi); freccia destra/sinistra cambia lista, su/giù cambia riga. NVDA può interrogare la riga corrente tramite il nome accessibile aggiornato.
- Invio acquisisce una combinazione o un evento MIDI; Shift+Invio solo MIDI. Canc elimina la tastiera, Shift+Canc elimina MIDI. Alt+S cerca una combinazione o un evento MIDI. OK salva, Cancel annulla. Reset key ripristina la tastiera; Reset all ripristina le scorciatoie e azzera il MIDI.
- Ctrl+C e Ctrl+V sono assegnabili nella griglia e in Value; nel campo Edit mantengono la normale funzione di testo. Alt+C e Alt+V restano i default per copia/incolla della bassline.
- Bassline 1, Bassline 2, Sequencer, FX ed Edit Shortcuts hanno assegnazioni indipendenti, inizialmente vuote. Alt+Q resta in General e apre/chiude l'editor del sequencer. Ctrl+Tab e Ctrl+Shift+Tab conservano il cambio sezione.
- La lista Sequencer include Steps, Song, MIDI Step Entry e Parameter Lock picker, con le effettive funzioni LB-303 (8/9: abilitazione delle bassline; Ctrl+1/2: Send; Tab/Shift+Tab in MIDI Entry: blocchi). I conflitti sono verificati per contesto.
- Le assegnazioni MIDI sono indipendenti dalla tastiera e supportano Note On/Off, CC, Program Change, Pitch Bend, Channel/Poly Aftertouch, se consegnati dall'host. MIDI Mode: Trigger, Increment, Decrement, Release; Consume MIDI inizialmente disattivato. I comandi sono attivi solo con l'interfaccia aperta, e anche gli eventi MIDI provenienti dalla traccia possono attivarli. Space non invia un comando di trasporto al DAW via MIDI; controlla la preview quando abilitata.
- Il tema Keyboard conserva la ripetizione del valore quando si preme il tasto già selezionato. I 36 tasti diretti e la navigazione nativa dei controlli, del browser e dei dialoghi restano fissi. Le conferme distruttive e un percorso di uscita dal sequencer sono protetti. Per acquisire letteralmente Esc o Tab nel dialogo di apprendimento usare prima Ctrl+Shift+F12.
- Le preferenze si salvano nello stesso shortcuts.xml locale, con ID stabili e righe MIDI separate. Le guide pubbliche della 0.99.8 descrivono i default storici; questo documento descrive le novità del test.

## English

- Edit Shortcuts has General (37) and Sequencer (123) lists; Left/Right switches lists, Up/Down moves between commands. The accessible list title follows the selected row for current-line reading.
- Enter learns keyboard or MIDI, Shift+Enter MIDI only; Delete clears keyboard, Shift+Delete clears MIDI. Alt+S searches by keyboard or MIDI. OK saves, Cancel discards. Ctrl+Shift+F12 before a literal Escape/Tab captures the key rather than cancelling.
- Ctrl+C and Ctrl+V may be assigned in Grid/Value; native text editing takes priority in numeric Edit. Bassline copy/paste defaults remain Alt+C/Alt+V.
- Bassline 1, Bassline 2, Sequencer, FX and Edit Shortcuts are initially unassigned. Alt+Q remains in General. Steps, Song, MIDI Entry and Lock Picker commands are context-aware; the original LB-303 send pages, lane enable controls and MIDI entry behavior are retained.
- MIDI command bindings are independent of keyboard bindings. Learn supports channel voice events exposed by the host; continuous messages offer Trigger, Increment, Decrement and Release modes. Consume MIDI defaults to off. Command routing runs only while the UI is open; host-played MIDI can also trigger commands. Space controls preview only when routed to the sequencer; MIDI commands do not simulate host transport keys.
- Direct Keyboard parameter keys still announce the selected parameter on repeated presses. Native text editing, direct Keyboard keys, preset browser/dialog navigation, destructive confirmations and an escape path remain protected.
- Preferences migrate by stable command IDs. The public version, DSP algorithms, preset format and VST3 parameter IDs are unchanged. Windows VST3 compilation, JUCE preference tests and NVDA/REAPER behavior require validation.
