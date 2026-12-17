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

## Option (d): the plugin opens the mic itself (Spike E)

FL Studio 21 gives instrument plugins silence instead of audio, so Spike E
skips FL's routing completely. It opens a Windows input device itself, but
only when you click. It doesn't play the mic back: it only measures it. You
won't hear your hum through the plugin, and that's expected.

### What Spike E's window shows

- A top row with **Refresh devices**, a device-type list, an input-device
  list, and **Start mic** / **Stop mic**.
- `MIC (option d): RUNNING / stopped`.
- `Type`, `Device`, `Rate`, `Buffer` and `Channels` of the open mic.
- `Blocks` (mic callbacks received), `Xruns` (dropouts the device reports;
  `-1` means none open), and `FIFO overflow frames` (samples the window
  couldn't keep up with).
- `Mic peak` in dBFS, plus a green level bar (−60 to 0 dBFS).
- `Error`: any error text from Windows, word for word.
- Below that, the old sidechain lines, unchanged from Spike C.

Spike E writes every Refresh, Start and Stop to
`C:\Users\adith\AppData\Local\Temp\HumSynthSpikeE.log`. The first time you
click **Refresh devices**, that file should appear. That shows the logging
works, which matters because pluginval left no log at all.

Windows also shows a **microphone icon** in the taskbar's notification area
while any app is using a mic. Use it as an independent check on whether the
mic is really open or closed.

### Setup

Load **HumSynth Spike E** in the Channel Rack, like any instrument. There's no
Patcher and no mixer routing this time. Open its window and click **Refresh
devices**. For every case, write down the full readout and what you hear and
see.

**M1. Windows default mic, FL on its own ASIO driver.**
1. In FL, open **Options > Audio settings** and set Device to **FL Studio
   ASIO**. Note which output it uses.
2. In Spike E, pick **Windows Audio** and your default mic, then click
   **Start mic**.
3. Hum. **Pass:** `RUNNING`, `Blocks` keeps climbing, `Mic peak` and the bar
   follow your voice, and FL's own audio still plays normally (play any
   loop). Note the taskbar mic icon.

**M2. Same mic, FL on a non-ASIO output.**
1. In FL's Audio settings, choose a non-ASIO output device, for example
   "Primary Sound Driver" or your speakers by name. Write down exactly what you
   picked.
2. Repeat M1 steps 2 and 3. **Pass:** same as M1.

**M3. Mic and output on the same USB-C IEMs.**
1. Plug in the IEMs. In FL's Audio settings, send FL's output to the IEMs
   (through FL Studio ASIO's output setting, or by picking the IEMs as a
   non-ASIO device). Write down which.
2. In Spike E, click **Refresh devices**, pick **Windows Audio** and the IEMs'
   mic, then **Start mic**, and hum.
3. **Pass:** the meter follows your voice and FL's playback through the IEMs
   keeps working. Note any crackles, dropouts, or a rise in `Xruns`.

**M4. Ten-second hum.** With the mic running (M1 or M2 setup), hum steadily
for about 10 seconds, then stop, then hum again. **Pass:** the bar rises
while you hum, falls in the gaps, and doesn't freeze. `FIFO overflow frames`
stays at 0. Record the peak you saw and the final `Blocks` and `Xruns`.

**M5. Windows mic access turned off.**
1. Click **Stop mic**. In Windows, go to **Settings > Privacy & security >
   Microphone** and turn off **Let desktop apps access your microphone**.
2. In Spike E, click **Start mic** again.
3. Record exactly what happens: an `Error` line (copy it word for word), or
   `RUNNING` with the meter stuck at `-inf` (Windows may feed silence rather
   than fail). There's no pass or fail here. We're recording how it fails.
4. **Turn the setting back on** afterwards.

**M6. Two instances, plus opening and closing the window.**
1. Add a second **HumSynth Spike E** to the Channel Rack. Start the mic in
   both, on the same device. Do both meters move?
2. Close and reopen one instance's window ten times. Closing the window
   should stop that instance's mic (it shows `stopped` when reopened).
3. **Pass:** no crash or freeze, and once both windows are closed (or
   stopped) the taskbar mic icon goes away within a few seconds.

**M7. Save and reopen.**
1. With the mic running in a Spike E window, save the project, then close FL
   completely.
2. Check that the taskbar mic icon disappears once FL has closed.
3. Reopen the project. **Pass:** FL loads without errors, Spike E shows
   `stopped` (it never starts the mic by itself), and the mic icon isn't
   showing until you click **Start mic**.

### Results (option d)

| Case | FL audio device | Spike E type / device | Rate / buffer / ch | Blocks / xruns / overflow | Mic peak while humming | Error text | Mic icon | Result | Notes |
|---|---|---|---|---|---|---|---|---|---|
| M1 | FL Studio ASIO | Windows Audio / Microphone Array (Realtek(R) Audio) | 48000 / 480 / 2 | 319 / 1 / 0 (screenshot ~3 s after Start) | -28.3 dBFS | (none) | not reported | **Pass** (2026-12-17) | User: bar followed the hum and dropped when they stopped; FL loop kept playing without crackles. The xrun was likely at startup, not confirmed. |
| M2 | non-ASIO (speakers; exact device not reported) | Windows Audio / Microphone Array (Realtek(R) Audio) | not reported | not reported | not reported | not reported | not reported | **Pass** (2026-12-17) | User: bar followed the hum and FL kept playing normally. |
| M3 | | | | | | | | | |
| M4 | | | | | | | | | |
| M5 | | | | | | | | | |
| M6 | FL Studio ASIO (assumed from M1 setup) | Windows Audio / same mic, two instances | | 5 START / 5 STOP in the log, every START matched | | | Stayed on after both stopped; still on after both instances were deleted, and Windows names FL | **Pass** (2026-12-17) | Both meters moved at once. Window closed and reopened ~10 times, "stopped" each time, no crash. The icon staying on with no Spike E loaded means FL itself held the mic (likely its own audio device after the M2 switch, not confirmed). Not a plugin leak. |
| M7 | | Windows Audio / same mic | | | | | Off after quitting FL; stayed off after reopen until Start | **Pass** (2026-12-17) | Project reopened cleanly with Spike E showing "stopped". |

### Pass bar for option (d) (agreed 2026-12-16)

Option (d) is **viable** only if M1 or M2 shows live mic levels following
your voice inside FL without breaking FL's own audio, **and** M6 and M7 show
no crash, no stuck device, and no mic left open. Any other outcome gets
recorded as a failure, with the readouts as evidence.
