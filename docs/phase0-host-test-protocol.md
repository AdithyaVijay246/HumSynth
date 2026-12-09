# Phase 0 host test protocol: sidechain into an instrument

This protocol answers one question from architecture doc §9.4: can a user get a
mic, or another track's audio, into the sidechain input of a VST3 instrument?
Each host gets the same checks, and the results go in the table at the
bottom. The decision based on them is recorded in `docs/PROGRESS.md`.

The plugins come from `spikes/phase0-sidechain/` (see its README). They make
no sound of their own. Whatever reaches the sidechain comes straight out of
the plugin's output, and the plugin window reports what it receives:

| Window colour | Meaning |
|---|---|
| Red | Sidechain bus is off. The host hasn't connected anything to it. |
| Yellow | Bus is on but silent. Connected, but no audio is arriving. |
| Green | Audio is arriving. The peak line shows its level. |

The bottom line counts MIDI events. It should go up when you play notes.

Test **Spike A** first. It has the layout HumSynth would ship. Only test
**Spike B** if A fails a check, to see whether a host needs a "main" input
before it offers routing.

## Hosts in scope

- **FL Studio 21, Windows** (built-in mic, Windows default audio settings).
- Out of scope for now: Logic (Mac only, AU only). FL Studio on macOS is
  wanted but needs a Mac build first. It's tracked as an open item in
  PROGRESS.md.

## FL Studio 21 (Windows)

The steps below come from the FL Studio online manual (plugin wrapper,
mixer routing, and plugin scanning pages). If FL 21 labels something
differently, note what you actually saw in the Notes column.

### Setup: install the two plugins (one time)

FL only scans for VST3 plugins in fixed folders, and the 64-bit one is
`C:\Program Files\Common Files\VST3`. Windows protects that folder, so the
build can't copy into it without admin rights. Copy them by hand instead:

1. Open File Explorer at
   `C:\Users\adith\Desktop\Projects\HumSynth\build\spike\HumSynthSpikeA_artefacts\Release\VST3\`.
2. Copy the folder `HumSynth Spike A.vst3`. It looks like a folder, and that
   is normal: a VST3 plugin is a folder.
3. Paste it into `C:\Program Files\Common Files\VST3`. Windows will ask for
   admin permission. Click **Continue**.
4. Do the same for `HumSynth Spike B.vst3` from the
   `HumSynthSpikeB_artefacts\Release\VST3\` folder.
5. In FL Studio, open **Options > File settings > Manage plugins**. Tick
   **Verify plugins**, then click **Find installed plugins**. When the scan
   finishes, both spikes should be listed as Generators. They also show up in
   the Browser under *Plugin database > Installed > Generators > New*.

After a rebuild, copy the new `.vst3` folders over the old ones the same way,
with FL closed.

### Checks

Use a new, empty project. Set the tempo and everything else to defaults.

**C1. Loads as an instrument.** In the Channel Rack, click **+** and add
*HumSynth Spike A*. Its window should open red. In the plugin's Channel
Settings, set its Mixer track to **Insert 10**, and name Insert 10 "Spike".

**C2. A sidechain source can be found.** Open the plugin's wrapper settings
(the gear icon at the top left of the plugin window) and go to the
**Processing** tab. Look for the **Connections** section. Note whether it
shows an audio *input* for the plugin, and how many clicks it took to find it.

**C3. A track playing a file feeds the sidechain.**
1. Drag any loop or sample from the FL Browser (Packs) into the Playlist. Set
   that audio clip's channel to Mixer **Insert 1**.
2. In the Mixer, click Insert 1 to select it. Right-click the small send
   arrow at the bottom of **Insert 10** and choose **Sidechain to this
   track**.
3. In the spike's Processing tab, under Connections, right-click the input
   number field. For a Channel Rack plugin, the manual says this number is an
   offset from the plugin's own track, so Insert 10 hearing Insert 1 is
   **-9**. Pick whatever the list offers that points at Insert 1, and write
   down what it offered.
4. Press play. **Pass** = the window turns green, the peak line moves, and you
   hear the loop through Insert 10.

**C4. A live mic feeds the sidechain.**
1. Select Mixer **Insert 2**. Set its audio input to your built-in mic, using
   the input selector at the top right of the Mixer window.
2. Sidechain Insert 2 into Insert 10, as in C3 step 2.
3. Point the spike's input at Insert 2 (offset **-8**).
4. Hum. **Pass** = green window, moving peak, and you hear your hum through
   Insert 10. Wear headphones, or feedback will build up. Note any delay you
   hear between humming and hearing yourself.

**C5. Mono source.** The built-in mic is usually a mono input, so C4 already
covers mono into the plugin's stereo bus. In the Notes column, write down
whether the mic input was listed as mono or stereo, and the channel count the
spike window shows.

**C6. MIDI still arrives.** With the sidechain still routed, play a few notes
on the spike's channel (computer keyboard or piano roll). **Pass** = the
"MIDI events seen" number goes up.

**C7. Survives save and reopen.** Save the project, close FL, reopen the
project, and press play or hum again. **Pass** = still green with audio,
without redoing any routing.

**C8. Could a non-musician do this?** Your judgement: could someone follow a
written guide of about five steps to set this up? Answer *yes*, *with
difficulty*, or *no*.

**If C3 or C4 fails with Spike A:** repeat C1 to C4 with **Spike B**, and
write down where it behaved differently. Also note whether FL lets you load
either spike into a Mixer effect slot instead of the Channel Rack. FL normally
lists them only as Generators. That alternative is still useful to know about.

## Results

| Host | Version | Variant | Check | Result | Clicks / steps | Notes |
|---|---|---|---|---|---|---|
| FL Studio | 21.x | A | C1 | | | |
| FL Studio | 21.x | A | C2 | Fail | | Connections showed only an Output option, no input. Retest with Spike C (sidechain on at load). |
| FL Studio | 21.x | C | C2 | Fail | | Window yellow, "ENABLED, 2 ch": FL activates the bus, but Connections still shows only "1. Output". FL offers no audio input to Channel Rack plugins. |
| FL Studio | 21.x | A | C3 | | | |
| FL Studio | 21.x | A | C4 | | | |
| FL Studio | 21.x | A | C5 | | | |
| FL Studio | 21.x | A | C6 | | | |
| FL Studio | 21.x | A | C7 | | | |
| FL Studio | 21.x | A | C8 | | | |

## Pass bar (agreed 2026-12-09)

**Tier 1** (the user routes their mic into HumSynth's sidechain inside the DAW)
holds if C3, C4 and C7 pass and C8 is at least "with difficulty". If FL
fails, HumSynth moves to **Tier 2**, where a small companion app records the
mic outside the DAW and sends the notes to the plugin, like Vochlea's Dubler.
macOS stays open until the protocol is rerun on a Mac.
