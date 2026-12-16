# Phase 0 option (d): plugin opens the mic itself (Spike E)

Approved by the user on 2026-12-16.

## User decisions (2026-12-16)
1. M3: yes. The user has USB-C IEMs with a built-in mic. M3 = FL's output on the IEMs while Spike E opens the IEM mic.
2. M7: FL Studio 21 is a paid licence, not the trial, so save and reopen can be tested.
3. ASIO: left out of the picker (the user left it to my judgement).
4. Meter only: confirmed. The user won't hear their hum through the plugin in this spike.

## Verified in JUCE 8.0.15 source this session (not from memory)
- Callback: `AudioIODeviceCallback::audioDeviceIOCallbackWithContext(const float* const*, int, float* const*, int, int, const AudioIODeviceCallbackContext&)`, plus `audioDeviceAboutToStart`, `audioDeviceStopped`, `audioDeviceError`.
- Windows device types from `createAudioDeviceTypes`: "Windows Audio" (WASAPI shared), "Windows Audio (Exclusive Mode)", "Windows Audio (Low Latency Mode)", "DirectSound", and "ASIO" (only with `JUCE_ASIO=1`; the default is 0). `JUCE_WASAPI` and `JUCE_DIRECTSOUND` default to 1.
- Input-only, **corrected after approval**: `AudioDeviceManager::setCurrentAudioDeviceType()` calls `insertDefaultDeviceNames()` and `setAudioDeviceSetup()`, so it immediately opens the type's default devices, output included. `initialise()` also picks a type itself (`pickCurrentDeviceTypeWithDevices`). Spike E therefore skips `AudioDeviceManager` and uses `AudioIODeviceType::createAudioIODeviceType_WASAPI(mode)` / `_DirectSound()`, then `scanForDevices()`, then `createDevice("", inputName)`. An empty output name gives an input-only WASAPI device. After that it calls `AudioIODevice::open(inputs, {}, rate, buffer)`, `start(callback)`, and on teardown `stop()` / `close()`.
- Device lists: `getAvailableDeviceTypes()`, then `scanForDevices()` and `getDeviceNames(true)`. Xruns come from `AudioIODevice::getXRunCount()`. Open errors come back as the `String` returned by `open()` (or `getLastError()`), verbatim.

## Build (throwaway spike, TDD-exempt under AGENT_RULES §4)
- New target "HumSynth Spike E" in the same `spikes/phase0-sidechain` project. It reuses the JUCE fetch and diagnostics patch and keeps Spike C's sidechain layout and behaviour unchanged. The mic code lives in a new `MicCapture.{h,cpp}`, compiled only into E. I'll log the reasoning in PROGRESS.md.
- The window gets a "Refresh devices" button, then device-type and input-device pickers, Start/Stop, a peak dBFS meter, and a status readout: type, name, rate, buffer, channels, error text verbatim, xruns, blocks received, and FIFO overflows.
- Nothing touches audio devices on load, during a scan, in the constructor, or when the editor opens. Device enumeration also waits for the Refresh click, so pluginval never reaches the audio APIs.
- Real-time rules: the device callback only copies samples into a pre-allocated `AbstractFifo` buffer and bumps atomics (block count, overflow count, error flag). The editor timer drains the FIFO and computes the peak. Error text is read on the message thread.
- The device closes on Stop, on editor close, and in the processor destructor (`stop()`, then `close()`, then the device is destroyed).

## Automated checks (real output reported)
- The build exits 0, and pluginval at strictness 5 passes on E (and still on A to D).
- Proof that pluginval doesn't open the mic: E writes a line to `%TEMP%\HumSynthSpikeE.log` from the message thread on every Refresh, Start and Stop. After a pluginval run the log must contain no Refresh or Start entries.

## Host protocol (added to docs/phase0-host-test-protocol.md), then success bar
- M1 to M7 as you specified. For each I record the readout values, what you hear, and the Windows microphone-in-use tray icon.
- Viable only if M1 or M2 shows live mic levels following your voice without breaking FL's audio, and M6 and M7 show no crash, stuck device, or mic left open. Anything else is recorded as a failure with evidence.

## Process
- Small commits, each with a staged-diff review, no AI attribution, no push. I'll ask before the elevated install into Program Files (hash check afterwards). No edits to the architecture doc.
- I finish with a decision note in PROGRESS.md covering (b), (c), Tier 2 and (d).
- Known limit to note even if (d) works: the mic runs on its own clock, separate from FL's. That's fine for offline hum-then-review, but a real build would need resampling or drift handling.
