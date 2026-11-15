# Music Box

Music Box turns a Raspberry Pi, Waveshare WM8960 Audio HAT and Akai MPD218 into a headless stereo synthesizer, sixteen-slot live looper, sixteen-pad sampler and SoundFont pad controller.

The project deliberately stays small: one C11 process for audio/loop state/MIDI routing, JACK for low-latency audio, ALSA sequencer MIDI, FluidSynth as a separate service, and no bundled third-party source or SoundFonts.

## Quick install (fresh Raspberry Pi OS Lite)

Raspberry Pi OS Lite 64-bit (Bookworm or Trixie) is a supported, headless target; a desktop environment is neither installed nor required. After flashing the image, boot it, connect networking and log in over SSH, then:

```bash
sudo apt update && sudo apt full-upgrade -y
sudo reboot
git clone https://github.com/zupino/music-box.git
cd music-box
sudo ./scripts/install-wm8960-driver.sh --accept-third-party # only if the HAT is absent from aplay -l
sudo reboot                                                  # required after driver installation
cd music-box
sudo ./scripts/install.sh --migrate-legacy
sudo reboot
music-box-check
```

Run `aplay -l` before the driver step: skip that step when `wm8960soundcard` is already listed. This project is intentionally headless and does not draw a UI on HDMI or an attached display. See [`docs/installation.md`](docs/installation.md) for image preparation, verification, SoundFont selection and safe speaker wiring.

## Current features

- stereo recording from both WM8960 microphones;
- sixteen independent loop slots, one per MPD218 pad, on notes 52–67;
- sampler-only recording from either cleaned microphones or the speaker monitor;
- sample assignment to loop tracks, with bar-anchored starts and repeats;
- six performance modes on the same pads: loop, wave, sampler, melody, pad and files;
- sampler mode gives each pad a one-shot recording of its own;
- pad mode plays the FluidSynth SoundFont straight from the sixteen pads;
- melody mode plays the K4-selected sample chromatically around PAD 9;
- immediate, crash-safe persistence of active samples, trims and assignments;
- knob 2 switches mode without silencing anything already playing;
- knobs 3-6 select tracks and samples and trim sample heads and tails;
- non-loop MIDI forwarded to FluidSynth;
- sample-accurate shared beat/bar transport;
- beat- or bar-quantized record start, finish and stop;
- dependency-free stereo NLMS acoustic echo reduction;
- automatic JACK and ALSA MIDI connection repair;
- ordered systemd startup;
- 128x32 I2C OLED showing the mode, a 4x4 map of what each pad holds, and the beat;
- MPD218 knob control of the WM8960 hardware output volume, shown briefly on the display;
- current Raspberry Pi OS and legacy Raspbian/kernel notes.

The AEC is intentionally lightweight for Raspberry Pi 3. It is acoustic echo reduction rather than telephony-grade all-room cancellation; delay normally needs tuning for the enclosure.

## Supported targets

Primary: current Raspberry Pi OS Lite (Trixie or Bookworm), 32- or 64-bit, Raspberry Pi 3B or newer, WM8960 HAT and MPD218.

Also intended: Ubuntu Server LTS when the WM8960 driver is functioning, and the original Pi 3B Raspbian installation using kernel `4.19.66-v7+`.

## Signal flow

```text
MPD218 -> Music Box MIDI router
            |-- notes 52-67 -> loop, sampler or melody pad commands
            |                  (forwarded to FluidSynth in pad mode)
            |-- knob 2      -> performance mode
            `-- other MIDI -> FluidSynth

FluidSynth JACK L/R -----------+
Loop and sample playback L/R --+--> Music Box mixer --> WM8960 speakers
                               |          |
                               |          `--> exact AEC reference
WM8960 microphones --> AEC ----+--> unquantized sampler recorder
```

FluidSynth is routed through Music Box rather than directly to the physical playback ports so AEC sees the exact loudspeaker signal.

## Controls

All sixteen pads, notes 52 to 67, drive six performance modes. Knob 2 (K2,
bank A, CC 9 by default) chooses between them, approximately a sixth of its travel each:
loop, wave, sampler, melody, pad and files.

Pads are numbered the way the MPD218 labels them, top-left first. In the
factory bank-B preset pad 1 is note 64 and pad 16 is note 55 because MIDI notes
ascend from the controller's opposite row. The display follows printed labels.

### Loop mode

Loop mode manages tracks; it never records or trims samples. Knob 4 selects
among recorded samples only. Holding a pad assigns the selected sample to that
pad's loop track: holding pad 2 assigns it to loop 2. A short press starts or
stops the same track. K3 does not start recording in this
mode; the GPIO button records using the source last selected in sampler mode.
Starts wait for beat one of the next bar. The trimmed sample plays once and,
if it is shorter than the bar, remains silent until beat one before restarting.
A sample longer than a bar plays fully and restarts on the first bar boundary
after its tail. Stops continue to use the configured `quantize` boundary.

1. Turn knob 4 to select a recorded sample.
2. Hold a loop pad to assign that sample to the corresponding track.
3. Tap the pad: playback starts on beat one of the next bar.
4. Press a playing pad: stop is armed for the configured boundary. The loop keeps sounding
   out the current cycle, and the display hatches its cell to show it is on the
   way out. Pressing again before the boundary cancels the stop.

The application starts in wave mode, so startup never turns a parked mode knob
into an unexpected recording or loop-control gesture.

### Sampler mode

Sampler pads are playback-only: tap or hold a loaded pad to play its sample
once. Tapping again retriggers it. Holding a pad never records or overwrites
anything. An empty pad is silent.

K4 selects the recorded sample edited by K5 (trim start) and K6 (trim end).
Sampler mode shows this target as `TRIM Sx`. Moving a trim knob displays the
retained range. K3 selects the recording source for the GPIO button.

### GPIO recording button (all modes)

Connect a normally open mechanical switch between **BCM GPIO26, physical pin
37**, and **ground, physical pin 39**, with the Pi powered off. The switch has
no polarity. GPIO26 is separate from the WM8960 I2S pins and OLED I2C pins.
The input uses an internal pull-up; do not connect it to 5 V or a power pin.

1. In sampler mode, set K3 to MIC (CC 0–59) or MONITOR (68–127). The middle
   60–67 band preserves the selection to avoid jitter. Startup selects MIC.
2. Switch to any performance mode you want to play. The selected source persists;
   K3 in wave mode continues selecting the waveform.
3. Hold the GPIO button to record immediately into the first free sampler slot.
   Release it to stop and save. There is no quantization or pad-hold pre-roll.
4. The completed take becomes the selected sample for trimming and melody.

The bottom-right microphone/speaker badge shows the source in every mode,
including wave and volume/trim overlays. It blinks during recording and shows
that take's locked source; `REC MIC Sx` or `REC MON Sx` identifies its slot.
Changing K3 mid-take changes only the next take's source. A full bank shows
`FULL` and replaces nothing. `BUSY` means another take or a session save prevents
starting; release and press again. Reaching `max_sample_seconds` saves the take;
release the button before starting another one.

MIC captures the cleaned microphones, including any sound from the room and
speakers. MONITOR captures the final digital stereo mix, including loops,
samples, wave and FluidSynth. Files-mode store/delete actions require a separate confirmation press.

The input is polled in the MIDI thread every 5 ms and debounced for 20 ms by
default, adding a small edge delay. A button held during startup is ignored until
released. A GPIO read failure closes the active take. A disconnected open switch
wire reads as released through the pull-up. GPIO open/permission failures are
logged and leave playback working; fix the input and restart the service.

Defaults apply even when your existing `/etc/music-box/music-box.conf` lacks the
new keys. To override them:

```ini
record_button_enabled=true
record_button_chip=/dev/gpiochip0
record_button_line=26
record_button_active_low=true
record_button_debounce_ms=20
```

The implementation uses the Linux GPIO character-device v2 API (kernel 5.10+),
without a new library dependency. Current Pi OS Bookworm/Trixie supports it;
legacy 4.19 kernels need upgrading for this button feature. The installer adds
the service user to the `gpio` group when available. To diagnose wiring/access:

```bash
ls -l /dev/gpiochip*
id
journalctl -u music-box -b --no-pager
```

Set `record_button_enabled=false` on a development machine without GPIO.

### Pad mode

The sixteen pads play the FluidSynth SoundFont. Nothing is recorded and nothing
is consumed: each pad's note is forwarded to the synthesizer with its velocity
intact, so the pads behave like any other keyboard into FluidSynth, and the
display lights a cell while its pad is held.

Loops and samples carry on playing underneath, which is the point — pad mode is
how you play over what you have already recorded. A Note Off always follows its
own Note On, so turning the knob while a pad is down cannot leave a note hanging
on the synthesizer.

### Melody mode

Knob 4 selects one of the recorded samples, using the same sparse recorded-slot
selection as loop mode. The pads play pitched one-shot voices from that
sample's trimmed range. PAD 9 is the original pitch; PAD 1 starts eight
semitones below it, and PAD 16 is seven semitones above it. Voices are
polyphonic, and pitch shifting uses resampling, so lower notes last longer and
higher notes finish sooner.

### Wave mode

Wave is a polyphonic synthesizer independent of FluidSynth and recorded samples.
Hold a pad to sustain a note; release it to fade the voice out. PAD 9 is middle C
(C4, 261.63 Hz), PAD 1 is eight semitones below, and PAD 16 seven above. Multiple
pads can sound together, and changing mode preserves held voices and release tails.
Loops and samples continue underneath.

| Knob | Wave control |
|---|---|
| K1 | Existing hardware volume control |
| K2 | Mode selection |
| K3 | Sine, triangle, square, saw (four equal zones) |
| K4 | Low-pass cutoff, logarithmic 40 Hz–16 kHz |
| K5 | Resonance, Q 0.5–8 |
| K6 | Linear amp release, logarithmic 20 ms–4 s |

The controls reuse the configured `loop_select_cc`, `sample_select_cc`,
`trim_start_cc`, and `trim_end_cc`. K3 edits the waveform in this mode; the GPIO button can still record it
when MONITOR was selected in sampler mode. Notes have a fixed 5 ms attack. Filter changes
are smoothed; square and saw discontinuities use PolyBLEP antialiasing.

The OLED updates as controls move. It shows the filtered waveform at middle C
on the left and an amp-release envelope over a fixed four-second window on the
right. This is a parameter preview, not an oscilloscope of the combined output.
The footer shows `C` cutoff in Hz, `Q` filter resonance (0.5–8.0), and `R`
release in milliseconds. K1 temporarily shows the usual volume overlay.

Wave settings start from sine, cutoff knob 100, resonance 0 and release knob 45.
They are held in memory only. Saving generated waves to sampler slots and further
envelope controls are deferred. Existing five-mode K2 positions change with the
new six-zone mapping; `mode_cc_hysteresis` now accepts 0–10 (default 2).

### Files mode: keep favorites or delete samples

Tap a pad to select its sample. The OLED asks `Sx STORE OR DEL?`; the initial
press never deletes anything. Release the pad, then press:

- **Any pad in the left two columns** to store an independent archive copy.
- **Any pad in the right two columns** to delete the selected active sample.

Hold the initial pad past `pad_hold_milliseconds` to select **ALL SAMPLES**
instead. Release it, then use the same left/store or right/delete choice for the
whole set. Even a long press never deletes without this second press. Changing
K2 or leaving the prompt untouched for ten seconds cancels the question.

Favorites go to **`/var/lib/music-box/archive`**, separate from automatic recovery
in `/var/lib/music-box/session`. Each sample is saved in the existing `.bin`
format and converted by `bin-to-wave-converter.py` to a matching stereo 16-bit
PCM `.wav`. The retained trim range is exported in both formats. Archiving keeps
the active sample, its trims and loop assignments unchanged. Deleting an active
sample never deletes an archived favorite. Loading favorites into slots is not
implemented yet.

Names use the device's current local clock, a random word and a random suffix,
for example `261115-120530-cedar-a13f45cd.bin` and `.wav`. Existing names are never
overwritten, even if the clock is unset or several samples are saved in one
second. Copy these pairs from the SD card to back them up. Full-set exports use
one independent pair per populated slot; empty slots are skipped.

Conversion runs in a background worker: playback, MIDI and mode changes continue.
While `SAVING`, new recording, trimming and deletion are blocked to keep the
export consistent. Release/retry the recording button after saving finishes.
You cannot open a Files confirmation during an active recording. The OLED reports
`SAVED`, `EMPTY`, `BUSY` or `SAVE ERROR`; detailed converter errors appear in
`journalctl -u music-box -b`. If a bulk export fails, earlier successfully saved
pairs remain; a retry makes new copies. A power interruption may leave a hidden
`.pending-*` staging folder or a lone `.bin`, which can be converted later.

The installer installs Python 3 and both helper scripts and creates the archive
folder for the service user. Existing configs use these defaults automatically:

```ini
archive_directory=/var/lib/music-box/archive
archive_script=/usr/local/libexec/music-box/archive-sample.py
```

For a custom archive directory, create it and grant the service user write access.
Archives use additional SD-card space: at 48 kHz each second occupies roughly
384 kB for the binary plus 192 kB for the WAV. Full-card/converter failures report
an error without deleting the active samples.

### Active-session persistence

Every completed recording is written immediately to `session_directory`, then
its trims and loop assignments are committed as an atomic manifest. Files are
synced before an atomic rename, so an interrupted write leaves the previous
complete version in place. At startup Music Box restores all valid samples and
loop assignments; restored loops are loaded but stopped. This is automatic
recovery of the current session, not a session browser or archive manager.

Sampler audio and assigned loop-track state are separate, so assignment does
not overwrite a sample. Assigned loops keep playing while sampler pads are used, and
samples keep playing after a switch back. That also means a sampler recording
captures any loop still running through the microphones unless the loops are
stopped first.

The mode knob is absolute, like the volume knob: the mode follows it only once
it is moved, so a freshly started service is always in wave mode regardless of
where the knob is parked. Its travel splits into six zones (ranges below with hysteresis disabled) with a switch at
each boundary:

| Knob | Mode |
|---|---|
| 0–21 | loop |
| 22–42 | wave |
| 43–64 | sampler |
| 65–85 | melody |
| 86–106 | pad |
| 107–127 | files |

Each switch has a dead band of `mode_cc_hysteresis` counts either side that
holds the current mode. That dead band is the only rotation a mode change costs
once the knob is near a switch — 2 counts out of 127 by default, roughly 8
degrees on the MPD218 pot — so lower it for a lighter switch and raise it if a
resting knob starts flapping on its own jitter. It is capped at 10, because a
dead band wider than half a zone would make sampler mode unreachable.

## Configuration

Installed at `/etc/music-box/music-box.conf`:

```ini
bpm=120.0
beats_per_bar=4
quantize=bar

aec_enabled=true
aec_taps=128
aec_delay_frames=512
```

Restart after edits:

```bash
sudo systemctl restart music-box.service
```

See `docs/aec-tuning.md` for echo calibration.

### Performance modes

```ini
mode_control_enabled=true
mode_cc=9
max_sample_seconds=10
pad_hold_milliseconds=400
```

```ini
mode_cc_hysteresis=2
```

`max_sample_seconds` allocates sixteen stereo buffers of that length at startup.
Loop tracks reference assigned sample storage, so they do not duplicate it.
The total is `16 x max_sample_seconds x 384 kB` at 48 kHz — about 369 MB with
the shipped 60-second value. The startup banner prints the figure.
`pad_hold_milliseconds` now controls loop assignment and Files select-all only.
Sampler pads never use hold gestures. Setting `mode_control_enabled=false` pins
the box to wave mode; recording then defaults to MIC.

`quantize` applies to loops only. Both GPIO recording sources are unquantized.
The GPIO button replaces the previous K3 recording toggle in every mode.

Factory MPD218 presets vary here too. Confirm which controller knob 2 sends
with `aseqdump -p MPD218`, and keep `mode_cc` and `volume_cc` distinct.

### Mode and pad display

An SSD1306-compatible 128x32 I2C OLED at address `0x3c`. The panel is wide and
short, so the screen is laid out as three columns rather than stacked rows:

```text
+-----------------+-+-----------------+---+
| [] [] [] []     | | LOOP            | . |
| [] [] [] []     | |                 | # |
| [] ## [] []     | | 120 BPM         | . |
| ## :: ~~ []     | | REC MON S6      | . |
+-----------------+-+-----------------+---+
```

Nothing is stacked. The 4x4 map takes the left, a rule separates it from the
status text, and the beat runs as a rail of four dots down the right edge with
the current one filled. Each column then gets the panel's full height: the pad
cells are square, and mode, tempo and the global record/source state each get
their own line instead of sharing one row. `REC MIC Sx` identifies a sampler
button recording; `REC MON Sx` identifies monitor capture in every mode, including the wave header.

The major column gutters and outer margins are 3 pixels, while the square pad
cells use a tighter 2-pixel horizontal gap. The dots share the map's row pitch,
and the text lines sit flush with the map's top and bottom, so the three columns
run on one rhythm. The beat rail is present on every screen, including the
volume overlay.

The map has the same shape as the controller, pad 1 at the top left, so a
cell's position identifies its pad without needing a number:

| Cell | Meaning |
|---|---|
| blank | the pad has no note assigned |
| baseline | mapped, but holds nothing |
| outline | holds audio, silent |
| solid | sounding |
| hatched | sounding out this cycle, stopping at the next boundary |
| blinking | armed or recording |

So in loop mode the solid cells are the loops playing back and a hatched cell is
one you have asked to stop, still finishing its current pass. In sampler mode
the outlined cells are the pads with a sample ready to trigger. In pad mode
nothing is stored, so a cell is solid only while its pad is held.

The default device is `/dev/i2c-1`; the display is optional, and an
initialization failure does not stop the audio engine. Configure it with:

```ini
display_enabled=true
display_i2c_device=/dev/i2c-1
display_i2c_address=0x3c
display_rotate_180=false
```

The display shares the I2C bus with the WM8960 but uses a different address.
Display writes happen outside the JACK callback so I2C traffic cannot block the
real-time audio thread.

Set `display_rotate_180=true` when the OLED is mounted upside-down. The SSD1306
controller rotates the complete image, including the pad grid and trim screen.

### Volume knob

The top-left MPD218 knob (K1, bank A) sets the WM8960 hardware playback volume
through the ALSA simple mixer, and the display shows the new percentage for a
moment before returning to the pad screen.

```ini
volume_control_enabled=true
volume_cc=3
volume_mixer_card=hw:wm8960soundcard
volume_mixer_control=Speaker,Headphone
display_volume_seconds=2
```

`volume_db_curve` spreads the knob over the control's decibel range rather
than its raw register range. On the WM8960 this matters a great deal: raw
values below 48 are muted, so a proportional mapping wastes the first third of
the travel in silence and crams everything from -73 dB to +6 dB into the top
few percent. The curve is the normalized mapping `alsamixer` and `pavucontrol`
present, and it falls back to proportional automatically for controls that
report no decibel range.

| Knob | Raw mapping | dB curve |
|---|---|---|
| 20% | muted | -31 dB |
| 50% | -57 dB | -11 dB |
| 80% | -19 dB | +0.5 dB |
| 100% | +6 dB | +6 dB |

`volume_mixer_control` is a comma-separated list, so one knob moves the speaker
terminals and the 3.5 mm jack together; unknown names are skipped with a
warning and a missing list falls back to the first playback control on the
card. Setting a non-zero volume also unmutes each listed output, because a
stored ALSA state can otherwise leave the jack silent. A percentage is a
position in the control's raw register range, the same scale `amixer sset
'Speaker' 70%` uses, so full clockwise is the control's true maximum.
`display_volume_seconds=0` keeps the pad screen visible.

Factory MPD218 presets vary. Confirm the controller number the knob sends
before trusting the default:

```bash
aseqdump -p MPD218
```

## Services and diagnostics

```text
music-box-jack.service
        -> music-box-fluidsynth.service
        -> music-box.service
```

The application replaces the old `mpd-connect` polling service and repairs connections itself.

```bash
music-box-check
jack_lsp -c
aconnect -l
journalctl -u music-box -b --no-pager
```

`arecord: Device or resource busy` while JACK is healthy is expected because JACK owns the WM8960 exclusively.

## Build and tests

```bash
make
make test
```

The unit suite covers transport boundaries, lock-free queues, assigned-loop and
sampler states, microphone gating, and synthetic AEC convergence.

## Development notes

`docs/dev-notes.md` holds the running session log. Points that repeatedly cost
time:

### Updating a device that already runs Music Box

`scripts/install.sh` is idempotent and is the supported update path; there is
no need to uninstall first.

```bash
cd ~/music-box
git pull
sudo ./scripts/install.sh --skip-packages
```

It rebuilds, reinstalls the binary and helpers, regenerates the three unit
files and restarts the service chain. Two caveats: it never overwrites an
existing `/etc/music-box/music-box.conf`, so keys added by a pull must be
appended by hand; and it always rewrites `/etc/music-box/music-box.env`, so
re-pass `--soundfont` if the original install used a custom one.

### Disabling the onboard Raspberry Pi audio

The built-in `bcm2835` headphone and HDMI audio devices compete with the HAT
for card numbering and can capture applications that open the default device.
Music Box itself addresses the card by name (`hw:wm8960soundcard`), so it is
unaffected, but disabling the onboard devices removes a class of confusion:

```bash
sudo sed -i 's/^dtparam=audio=on/dtparam=audio=off/' /boot/firmware/config.txt
sudo sed -i 's/^dtoverlay=vc4-kms-v3d$/dtoverlay=vc4-kms-v3d,noaudio/' /boot/firmware/config.txt
printf 'blacklist snd_bcm2835\n' | sudo tee /etc/modprobe.d/music-box-no-onboard-audio.conf
sudo reboot
```

Older Raspbian uses `/boot/config.txt`. After the reboot `aplay -l` should list
only `wm8960soundcard`, and `music-box-check` reports whether `snd_bcm2835` is
still loaded.

### Output volume is lower than the hardware maximum

Three attenuation stages sit in front of the speakers, and the knob only moves
the last one:

| Stage | Where | Default |
|---|---|---|
| FluidSynth gain | `FLUIDSYNTH_GAIN` in `/etc/music-box/music-box.env` | 0.70 |
| Mixer gains | `synth_gain` x `master_gain` in `music-box.conf` | 0.70 x 0.80 |
| Codec playback | ALSA `Speaker`/`Headphone`, driven by the knob | knob position |

The digital stages multiply to roughly 0.39 for synth material, about 8 dB
below full scale, before the codec is reached. Raise `master_gain` and
`synth_gain` toward 1.0 for more level, keeping in mind that
`audio_engine.c` hard-clips the sum of four loops plus the synth at +/-1.0, so
headroom exists on purpose. The codec also has its own stages ahead of the
speaker amplifier: check `PCM` and the output mixer switches with `amixer -c
wm8960soundcard scontrols` before concluding that the knob is the limit.
Because the codec register is dB-scaled, the lower half of the knob travel is
nearly inaudible; this is the hardware curve, not the mapping.

There is no volume above 100%: for an ALSA control, 100% *is* the top of its
raw register range, and the knob reaches it exactly. The one place the WM8960
offers above-unity gain is the class-D amplifier boost, exposed as the separate
`Speaker DC` and `Speaker AC` controls (six steps, roughly 1.0x to 1.7x). They
are not part of the ordinary volume control and are left at whatever the stored
ALSA state holds:

```bash
amixer -c wm8960soundcard sget 'Speaker DC'
amixer -c wm8960soundcard sset 'Speaker DC' 5
amixer -c wm8960soundcard sset 'Speaker AC' 5
sudo alsactl -f /etc/wm8960-soundcard/wm8960_asound.state store wm8960soundcard
```

Boost drives the amplifier harder and increases distortion and speaker load, so
raise the digital gains first and treat this as the last resort.

## Documentation

- `docs/installation.md` — Raspberry Pi OS/Ubuntu installation, migration and complete cleanup
- `docs/architecture.md` — real-time ownership, signal graph and DSP structure
- `docs/implementation-history.md` — complete intervention summary
- `docs/legacy-raspbian.md` — Stretch/4.19/DKMS/JACK special cases
- `docs/aec-tuning.md` — echo cancellation tuning
- `docs/troubleshooting.md` — boot, codec, MIDI and JACK diagnosis
- `docs/dev-notes.md` — session log, hardware findings and device update recipes
- `docs/roadmap.md` — deferred pad-tap handling and future features

## License

Project-owned code, scripts and documentation are MIT licensed; see `LICENSE`. External drivers, FluidSynth, JACK, ALSA and SoundFonts retain their own licenses and are not redistributed here. See `THIRD_PARTY.md` and `LICENSES/README.md`.
