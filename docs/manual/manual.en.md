# Études ouvertes DF-8 Manual

Version @VERSION@

## 1. Introduction

DF-8 is an eight-voice synthesizer that models the way classic analog polysynths make sound.

- **Three families of filter:** a Moog-style ladder, an Oberheim SEM-style multimode filter, and the two in series.
- **More than mixing:** hard sync, a ring modulator, and Poly Mod (Prophet-style modulation at audio rate).
- **Movement:** the Vintage knob gives each voice its own component tolerances and a slow drift in pitch.
- **Expression:** aftertouch per key, two LFOs that can follow the tempo, and an arpeggiator with up to 32 steps.
- **Effects:** drive, EQ, phaser, chorus, delay and reverb, in that order.
- **Voices:** 266 are included. Each voice is one file, sorted by bank, category and tags.

**How to read this manual**

- To make some sound first, read chapters 2 and 3.
- If you are new to sound design, try the steps in chapter 5.
- Appendix A lists the range and default of every knob.
- Names that appear on the screen are in **bold**.

## 2. Installing and removing

### Requirements

- Windows 10 / 11 (64-bit)
- A DAW that hosts VST3 plug-ins. Without a DAW, you can play the Standalone version (DF-8.exe) on its own.
- A MIDI keyboard (optional: you can also use the on-screen keyboard or your computer keyboard)

### Using the installer

1. Close your DAW.
2. Open `DF-8-@VERSION@-win64-setup.exe` and follow the steps. You can install only the VST3 plug-in or only the Standalone version.
3. Start your DAW and let it rescan plug-ins. DF-8 appears as an instrument.

The Standalone version and this manual are in the Start menu under "Etudes ouvertes". Install a new version over the old one.

DF-8 is not code-signed, so Windows may say "Windows protected your PC" when you open it. If you trust where the file came from, click "More info" → "Run anyway".

### From the zip: VST3 plug-in

1. Close your DAW.
2. Put `DF-8.vst3` in the folder below. Create the `Etudes ouvertes` folder if it is not there, and allow administrator access if asked.

   `C:\Program Files\Common Files\VST3\Etudes ouvertes`

3. Start your DAW and let it rescan plug-ins. DF-8 appears as an instrument.

`DF-8.vst3` is a folder. Keep it as it is, and do not take out the file inside.

### From the zip: Standalone version

Put `DF-8.exe` anywhere you like and run it. Windows may show the same warning here.

### Audio settings of the Standalone version

Choose the audio output and MIDI input under **Options** → "Audio/MIDI Settings..." at the top left of the window.

### Removing

If you used the installer, uninstall DF-8 in Windows Settings → Apps → Installed apps. Your voices and settings are kept.

If you used the zip, delete `DF-8.vst3` and `DF-8.exe`.

To remove the settings and voices as well, delete the folders listed in chapter 14. **Deleting the voice folder also deletes the voices you saved yourself.**

## 3. Making sound

1. DF-8 opens with the voice "DF SEM Brass". Play your keyboard and you will hear it.
2. Press **Library** to open the list of voices. Click one, or move with ↑ and ↓, and play it straight away.
3. Use **FILTER** on the right to narrow the list by type (Bass, Pad and so on) or character (Bright, Dark and so on).
4. Press **Library** again to go back to the knobs.

The 51 voices whose names begin with "DF" were made to show what DF-8 can do. They are a good place to start.

| Try this voice | Listen for |
|---|---|
| DF SEM Brass | Soft brass through the SEM filter |
| DF Analog Pad | A wide pad with a gentle drift |
| DF Temple Gong | A bell that changes with every key (ring modulator) |
| DF Touch Brass | Press into the keys, or raise the mod wheel: brighter, with vibrato |
| DF Arp Seq Bass | A bass line from held keys (arpeggiator) |
| DF Eighth Bass | A filter that opens in eighth notes (LFO in time with the tempo) |

**If a sound does not stop,** press the red **Panic** button. It stops every note and every effect tail.

## 4. Overview

![Figure 1 Overview](images/main.png)

**Top bar, upper row**

- **Voice name:** the current voice. Click it to open the Library page. A "*" after the name means you have changed the voice since you loaded or saved it.
- **Library / Scope / Arp / Mod / FX:** open a page; press again to close it. Only one page is open at a time. The text of **Arp** is red while the arpeggiator is on.
- **Undo / Redo:** up to 100 steps.
- **Mini Keyboard / Mini Scope:** show or hide the keyboard, and the waveform and spectrum, at the bottom.

**Top bar, lower row**

- **Open / Save / Save As / Init:** open a voice file, save it, save it under a new name, or go back to a plain starting sound (chapter 11).
- **Random:** makes a voice by chance. If you do not like it, press again, or press **Undo**.
- **Panic:** stops all sound.
- **100%:** window size, from 75% to 200%. You can also drag the bottom-right corner.
- **Eight dots:** the voices. Red is a note you are holding; light red is a note that is fading out.
- **About:** shows the version, license and voice folder. Close it with ×, Esc, or a click outside the window.
- **JA / EN:** the language of help and messages. At first it follows the display language of Windows. The names of knobs and buttons are in English either way.
- **A = 440 Hz:** the tuning of A4. Choose a value or type one from 400 to 480 Hz. It is saved with your project, not with the voice, so it stays the same when you change voices.

**Using the knobs**

| Do this | To |
|---|---|
| Drag up or down | Change the value |
| Drag with Shift held | Change it finely |
| Double-click | Go back to the default |
| Click the number under a knob | Type a value (such as `1.4 kHz`, `20 ms` or `50%`) |
| Hover over it | See its full name, as your DAW shows it, and what it does |

A faded knob has no effect with the current settings, for example **Rate** while the LFO follows the tempo.

## 5. Signal path and first steps in sound design

DF-8 makes its sound in this order:

Oscillators A, B and C, sub, ring and noise → filter → level (Amp Env) → effects

**Recipe 1: a bass**

1. Press **Init**. You get a plain sound with two saw waves.
2. Set **Mode** under **VOICE** to Mono, and **Octave** of **OSC A** and **OSC B** to 16'.
3. Turn **Cutoff** under **FILTER** down to about 250 Hz. The sound becomes muffled.
4. Set **Env** to about +45. The filter now opens with every note and gives it an attack.
5. Under **FILTER ENV**, set **Decay** to 300 ms and **Sustain** to 20% so the filter closes quickly.
6. Set **Release** under **AMP ENV** to about 120 ms for a tight ending.

**Recipe 2: a pad**

1. Press **Init**.
2. Under **AMP ENV**, set **Attack** to 800 ms and **Release** to 1.5 s. The sound now fades in and out slowly.
3. Under **FILTER**, set **Cutoff** to 900 Hz and **Env** to about +10.
4. Under **VOICE**, raise **Vintage** and **Spread** for movement and width.
5. Set **Chorus** under **OUTPUT** to I. Under **REVERB**, set **Type** to Hall and **Mix** to about 25%.

Keep the result with **Save As**.

## 6. The synthesizer

### OSC A, OSC B, OSC C

| Knob | What it does |
|---|---|
| **Wave** | Waveform. Saw is bright and full, Pulse is hollow, Tri is soft, Sine has no overtones. OSC A and B also have Saw+Pulse, which plays both together |
| **Octave** | Register. 8' is normal; larger numbers are lower |
| **Semi** | Shifts the pitch in semitones (B only) |
| **Fine** | Shifts the pitch slightly. Two oscillators a little apart sound thicker |
| **PW** | Width of the pulse wave. 50% is a square wave; towards either end the sound gets thinner |
| **Level** | Volume |
| **Sub** | Adds a tone one octave below OSC A |
| **Noise** | Adds white noise |

### Key and Freq (OSC B at a fixed frequency)

With **Key** Off, OSC B no longer follows the keyboard. It runs at **Freq** (0.5 Hz to 8 kHz) whatever you play, and ignores pitch bend, glide and vibrato. Use it with the ring modulator or Poly Mod.

### Sync A>B

When On, OSC A restarts with every cycle of OSC B. OSC B sets the pitch you hear, and changing the pitch of OSC A changes the tone sharply.

### Ring (ring modulator)

Multiplies OSC A by OSC B. You hear the sum and difference of the two frequencies, which sounds like bells or metal.

- To hear the ring modulator alone, set **Level** of OSC A and OSC B to 0.
- With **Wave** of both OSC A and OSC B at Sine, the sound is clear and pure. Tri makes it brighter.
- With **Key** Off and **Freq** at about 5 Hz, it becomes a tremolo.
- With **Freq** at about 300 Hz, it becomes a bell that sounds different on every key.

### FILTER

| Knob | What it does |
|---|---|
| **Model** | Ladder 24 (full, cuts steeply), Ladder 12 (gentler), SEM (soft), SEM>Ladder (in series) |
| **SEM out** | Output of the SEM: Morph, or Band (keeps only the middle) |
| **Cutoff** | Removes what is above this frequency. Lower is darker |
| **Reso** | Emphasizes the sound around the cutoff. Near the maximum, the ladder oscillates by itself |
| **Drive** | Pushes more level into the filter, for distortion |
| **Env** | How far FILTER ENV moves the cutoff. Negative values move it the other way |
| **Key** | How much higher keys raise the cutoff |
| **Vel** | How much harder playing deepens **Env** |
| **Morph** | Moves the SEM smoothly from low-pass (LP) through notch to high-pass (HP), with **SEM out** at Morph |
| **HPF** | A separate filter that removes low frequencies |

**SEM out** and **Morph** work when **Model** is SEM or SEM>Ladder.

**Bypass** at the top right lets you listen without the filter for a moment. Click it again to return. It is only for checking what the filter does, and is not saved with the voice.

- While the filter is bypassed, the button is red and the knobs that do nothing are dimmed. **Drive** still works.
- It switches itself off when you open another voice or a project, and when you close the DF-8 window.
- Offline rendering in your DAW always goes through the filter.

### FILTER ENV, AMP ENV

How brightness (FILTER ENV) and volume (AMP ENV) move after you press a key.

- **Attack:** time to rise
- **Decay:** time to fall to the **Sustain** level
- **Sustain:** level while you hold the key
- **Release:** time to fade after you let go
- **Vel** (AMP ENV): how much your playing strength changes the volume

### VOICE

| Knob | What it does |
|---|---|
| **Mode** | Poly (chords), Unison (one note with all eight voices), Mono (one note, one voice) |
| **Stack** | In Poly, puts 2 to 4 voices on each note. The eight voices are shared, so you can play 4 notes at a time with x2, and 2 with x3 or x4 |
| **Detune** | How far apart in pitch the voices of Unison and Stack are |
| **Glide** | Time to slide from one note to the next, for Mono and Unison |
| **Vintage** | Differences between the voices, and slow drift |
| **Spread** | Stereo width |
| **Bend** | Range of the pitch bend wheel (1 to 12 semitones) |

- In Mono and Unison, the envelopes do not restart if you play a key while holding the last one (legato).
- In Poly, the eight voices take turns. Even if you repeat one key, its position from left to right and its **Vintage** tolerances change a little each time.

### OUTPUT, REVERB

The effect knobs you need most often. They are the same knobs as on the FX page (chapter 8), so use either. **Volume** is the level of the whole voice.

## 7. Mod page (modulation)

![Figure 2 Mod page](images/mod.png)

This page gathers everything that puts the sound in motion.

### LFO 1, LFO 2

Slow, repeating movement.

| Knob | What it does |
|---|---|
| **Wave** | Shape of the movement. S&H jumps to a new random value every cycle |
| **Sync** | Follows the tempo. 1/8 is an eighth note and 1/1 is four beats; D is dotted, T is a triplet |
| **Rate** | Speed while **Sync** is Off |
| **Pitch / Filter / PW / Amp** | How far it moves the pitch (vibrato), cutoff, pulse width and volume (tremolo) |
| **Delay** (LFO 1 only) | Time from the start of a note until the movement is at full depth |
| **Depth by** (LFO 1 only) | Always: always on. Mod Wheel: only as far as you raise the wheel |

With **Sync**, the LFOs keep to the beat of the song while your DAW plays. While it is stopped, they start from the first key you press.

LFO 1 is the same as **LFO** on the main screen.

### TOUCH (aftertouch)

Press into a key you are holding to shape the sound. DF-8 responds both to aftertouch on each key (polyphonic aftertouch) and to aftertouch for the whole keyboard (channel pressure).

| Knob | What it does |
|---|---|
| **Source** | What controls it: Aftertouch, Mod Wheel, or Both |
| **Filter** | How far it moves the cutoff. Negative values make the sound darker |
| **Vibrato** | How much vibrato it adds, with the speed and shape of LFO 1 |
| **Level** | How much louder it gets (up to +12 dB) |

- If your keyboard has no aftertouch, set **Source** to Mod Wheel or Both and use the wheel instead.
- The **Now** bar at the top right shows the pressure arriving. Set **Source** to Aftertouch and press into a key: if the bar moves, your keyboard sends aftertouch.

### POLY MOD

Uses the filter envelope (**Filt env**) and OSC B (**Osc B**) to move the pitch of OSC A (**> Freq A**), its pulse width (**> PW A**) and the cutoff (**> Filter**).

- Raise **Osc B** and set **> Freq A** to On for metallic, FM-like tones. Switching **Wave** of OSC A and OSC B between Tri and Sine changes the tone.
- Set **Key** of OSC B to Off and **Freq** to around 1 Hz, and OSC B becomes a slow LFO that moves separately in every voice.

## 8. FX page (effects)

![Figure 3 FX page](images/fx.png)

The sound runs from left to right through the diagram at the top. **Click a box to switch that effect off or on.**

| Effect | Knobs |
|---|---|
| **DRIVE** | **Type** (Soft is gentle, Tube is warm, Fuzz is fierce), **Amount**, **Tone** (dark to bright) |
| **EQ** | **Low**, **Mid** (at **Mid Freq**) and **High**, ±12 dB each |
| **PHASER** | **Stages** (more stages sound denser), **Sync** or **Rate** (speed), **Depth**, **Feedback** (stronger color), **Mix** |
| **CHORUS** | **Mode** (I, II, I+II, and Ensemble in the style of string machines), **Rate**, **Depth**, **Mix** |
| **DELAY** | **Mode** (Ping-Pong goes from side to side, Stereo, Mono), **Sync** or **Time**, **Feedback** (how long it repeats), **Hi Cut / Lo Cut** (removes highs or lows from the repeats), **Wow** (tape wobble), **Mix** |
| **REVERB** | **Type** (Spring, Plate, Hall), **Pre-delay** (gap before the reverb starts), **Decay** (length), **Tone** (dark to bright), **Lo Cut**, **Mix** |

- EQ and PHASER are off at first. Click their boxes to use them.
- CHORUS does nothing while **Mode** is Off, even if its box is on. Raise **Mix** to hear DELAY and REVERB.

## 9. Arp page (arpeggiator)

![Figure 4 Arp page](images/arp.png)

Plays the chord you hold as a pattern of single notes. Turn it on with **On** at the top left.

| Knob | What it does |
|---|---|
| **Mode** | Order of the notes: Up, Down, Up/Down, Played (the order you pressed them), Random, or Chord (all of them on every step) |
| **Range** | How many octaves the pattern climbs |
| **Rate** | Length of one step |
| **Latch** | Keeps playing after you let go. The next chord replaces it |
| **Length** | Number of steps before the pattern repeats (1 to 32) |
| **Swing** | Delays every second step |
| **Tempo** | Tempo. In a DAW, DF-8 follows the DAW's tempo and this knob is not used |

**Drawing the steps**

Draw in the four lanes with the mouse.

| Lane | What it sets |
|---|---|
| **VEL** | How hard the note is played |
| **GATE** | How long the note is. At the very top it becomes a Tie, joined to the next step |
| **OCT** | Octave up or down (-2 to +2) |
| **STEP** | Play or rest |

- Click a step number to end the pattern there.
- Double-click in VEL, GATE or OCT to reset one step.
- **Reset Steps** resets every step.

While your DAW plays, the pattern keeps to the beat of the song. While the arpeggiator is on, the sustain pedal does not hold notes; it keeps the keys you let go in the pattern.

The pattern is saved with the voice.

## 10. Waveform and spectrum (Scope)

![Figure 5 Scope page (3D)](images/scope.png)

**Scope** shows the waveform (left) and spectrum (right) of the output in large. It does not affect the sound.

- **2D / 3D:** 3D shows the last three seconds in depth, with the newest in front.
- **Span:** how much time the waveform shows.
- **Normalize:** shows quiet sounds at a readable size.
- **Freeze:** holds the display.
- In 2D, hover over the spectrum to see the frequency and note name of the nearest peak.

**Mini Scope** at the bottom of the window is a small version that you can leave open.

## 11. Managing voices (Library)

![Figure 6 Library page](images/library.png)

### Files and banks

- Each voice is saved as one `.df8` file.
- Each folder inside the voice folder is a **bank**. Voices placed directly in the voice folder are **Unsorted**.
- At first, the voice folder is `Documents\Etudes ouvertes\DF-8\Voices`.

### Finding and choosing

- Choose a bank under **BANK** on the left, and categories and tags under **FILTER** on the right. Voices match any of the chosen categories, and all of the chosen tags.
- The search box looks in names and comments.
- Click a column heading to sort.
- If you have changed the current voice, DF-8 asks whether to save it before loading another.

### Saving

- **Save:** overwrites the open file. If there is no file yet, or it is a Factory voice, the Save As window opens instead.
- **Save As:** saves with a name, bank, category, tags and comment.

![Figure 7 Save As](images/save_as.png)

Red text tells you if a file with that name exists. To replace it, press **Save**, then **Overwrite**.

### Organizing

**Organize**, to the right of **BANK**, opens the organizer.

![Figure 8 Organizer](images/organizer.png)

- Choose a bank in each column and copy or move voices with the buttons in the middle.
- Set the category, and add or remove tags, for all selected voices at once.
- **Delete (to Bin)** moves the selected voices to the Windows Recycle Bin.
- **New / Rename / Delete** above a column create, rename or delete a bank. Only an empty bank can be deleted.
- **TAGS** at the bottom right edits the list of tags. Renaming a tag also changes it inside your voice files.
- **Back to List** returns to the list.

### Folders

- **Change Folder:** choose another voice folder, or go back to the default. The VST3 and Standalone versions share this setting.
- **Open Folder:** opens it in Explorer.
- **Rescan:** reads the folder again after you have moved files in Explorer.

### Factory voices

The included voices are written to the `Factory` bank the first time you open DF-8.

**When a new version changes an included voice, the one in Factory is overwritten.** Save voices you have edited to another bank. Factory voices you delete are not written back.

## 12. Playing

### On-screen and computer keyboard

Show the on-screen keyboard with **Mini Keyboard** and play it with the mouse. While the DF-8 window is selected, your computer keyboard plays too, even with the on-screen keyboard hidden. In a DAW, click the DF-8 window once first.

| Note | C | C♯ | D | D♯ | E | F | F♯ | G | G♯ | A | A♯ | B | C | C♯ | D | D♯ | E |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Lower row (from C4) | Z | S | X | D | C | V | G | B | H | N | J | M | , | L | . | ; | / |
| Upper row (from C5) | Q | 2 | W | 3 | E | R | 5 | T | 6 | Y | 7 | U | I | 9 | O | 0 | P |

The lower row uses the Z row, with the black keys on the A row above it. The upper row uses the Q row, with the black keys on the number row.

**PC Key**, to the left of the on-screen keyboard, sets the note of the Z key from C1 to C7. While **Mini Keyboard** is shown, ← and → also move it by an octave.

If these keys clash with shortcuts in your DAW, click the DAW window before you use the shortcut.

### MIDI

| MIDI | What it does |
|---|---|
| Notes, velocity | Plays. The **Vel** knobs set how much velocity matters |
| Pitch bend | Pitch, over the range set by **Bend** |
| Mod wheel (CC 1) | Depth of LFO 1 (with **Depth by** at Mod Wheel), and TOUCH (with **Source** at Mod Wheel or Both) |
| Sustain (CC 64) | Holds notes after you let go |
| Aftertouch (per key or channel) | Whatever TOUCH is set to |
| CC 120 / 121 / 123 | Stop all sound / reset the wheels and pedal / release all keys |

### In a DAW

- Your DAW can automate every knob. Appendix A lists the names it shows.
- The included voices also appear in your DAW's program list.
- The whole voice is saved in your DAW project, which sounds the same even without the `.df8` file.

## 13. Keyboard shortcuts

| Key | What it does |
|---|---|
| The Z and Q rows and their black keys (chapter 12) | Play notes |
| ← → | Move the computer keyboard down or up an octave (while **Mini Keyboard** is shown) |
| ↑ ↓ | Previous or next voice on the Library page |
| Ctrl+Z | Undo |
| Ctrl+Y / Ctrl+Shift+Z | Redo |
| Esc | Close the Save As or confirmation window |

## 14. Troubleshooting

**No sound**

- Standalone: check the audio output and MIDI input under **Options** → "Audio/MIDI Settings...".
- DAW: check that the MIDI input of the track is the keyboard you are playing.
- Check that **Volume**, the **Level** of the oscillators and **Cutoff** are not too low.
- Choose one of the included voices and see whether it sounds.

**A sound does not stop**

- Press **Panic**.
- With **Latch** on, the arpeggiator keeps playing after you let go.

**Chords do not play, or notes are missing**

- Check that **Mode** under **VOICE** is Poly.
- **Stack** reduces how many notes can sound at a time.

**Every key sounds much the same, or the pitch is off**

- With **Key** of **OSC B** Off, OSC B does not follow the keyboard.
- Check the tuning at the top right. It is normally 440 Hz.

**An effect does nothing**

- On the FX page, check that its box is on and that **Mix** or **Amount** is not 0.

**Aftertouch does nothing**

- On the Mod page, check that **Filter**, **Vibrato** or **Level** is not 0.
- If the **Now** bar does not move when you press into a key, your keyboard has no aftertouch or has it switched off. Set **Source** to Both and use the wheel.

**Voices are missing from the Library**

- Press **Clear Filter**.
- Press **Rescan**.
- Check the voice folder with **Change Folder**. DF-8 reads up to 5000 voices, in folders up to four levels down.

**Where things are kept**

| What | Where |
|---|---|
| Voices (default) | `Documents\Etudes ouvertes\DF-8\Voices` |
| Settings (voice folder, window size, language and so on) | `%APPDATA%\Etudes ouvertes\DF-8` |
| Audio and MIDI settings of the Standalone version | `%APPDATA%\DF-8` |

**Bug reports and requests**

Please use Issues at https://github.com/etudesouvertes/DF-8. It helps to include the version of DF-8 (shown in **About**), your version of Windows, and the name and version of your DAW.

## 15. License

DF-8 is free software under the GNU Affero General Public License, version 3 (AGPLv3). You may use it free of charge, change it and pass it on. If you distribute a changed version, publish its source code under the same AGPLv3. It comes with no warranty.

The sounds and voices you make with DF-8 are yours to use as you like.

The Études ouvertes logo is not covered by the AGPLv3 (© 2026 Études ouvertes. All rights reserved).

VST is a trademark of Steinberg Media Technologies GmbH. Names such as Moog, Oberheim and Prophet are used only to describe families of sound. They are trademarks of their owners, who are not connected with DF-8.

## Appendix A. Parameters

The names your DAW shows, with their ranges and defaults. The arpeggiator adds 128 more, one for each setting of each step, with names such as "Arp Step 1 Velocity".

<!-- PARAMS -->
