# Testing in FL Studio and Ableton Live

## Audio and plugin formats

- Windows VST3: `build/noteT0T0_artefacts/Release/VST3/noteT0T0.vst3`
- macOS VST3/AU: `build/noteT0T0_artefacts/Release/VST3/noteT0T0.vst3`
  and `build/noteT0T0_artefacts/Release/AU/noteT0T0.component`
- Standalone: use `build/noteT0T0_artefacts/Release/Standalone/noteT0T0`

## FL Studio

1. Use **Options > Manage plugins > Start scan** and select the VST3 folder.
2. Add noteT0T0 to an audio mixer track and route the source to that track.
3. Set the host tempo/scale readout independently only as a reference; noteT0T0
   estimates tempo and key from the captured audio.
4. Enable `RECORD`, play 8 to 30 seconds, then disable `RECORD`.
5. Open `EDIT STUDIO`, select a layer, and edit micro-pitch or timing.
6. Press `Drag Midi` and save `notet0t0.mid`. Drag the file from the save dialog
   onto a piano roll or drop it from Windows Explorer/File Browser onto the playlist.
   The file uses type 1 with ten MIDI tracks, channels 1-10.

## Ableton Live

1. Add the VST3 or AU in **Preferences > Plug-Ins** and rescan.
2. Place noteT0T0 on an audio track, arm monitoring, and begin a capture.
3. Stop recording after 8-30 seconds and inspect `EDIT STUDIO`.
4. Press `Drag Midi`, save `.mid`, then drag it into an empty MIDI track.
5. Confirm MIDI routing: track 1 = channel 1 through track 10 = channel 10.

## Smoke test

Create a sine sweep and a 120 BPM transient click track:

```bash
python3 - <<'PY'
import numpy as np
import scipy.io.wavfile as wav
rate = 48000
t = np.arange(rate * 16) / rate
sweep = np.sin(2*np.pi*(55 + 0.0*t)*t)
sweep += 0.35*np.sin(2*np.pi*220*t)
click = np.zeros_like(t)
for at in np.arange(0.0, 16.0, 0.5):
    i=int(at*rate)
    click[i:i+200] += np.linspace(1.0, 0.0, 200)
wav.write('/tmp/notet0t0_smoke.wav', rate,
          ((sweep + click) * 16000).astype(np.int16))
PY

python3 Python/notet0t0_analyzer.py /tmp/notet0t0_smoke.wav /tmp/notet0t0.json
python3 -m json.tool /tmp/notet0t0.json >/dev/null
```

Expected: valid JSON, BPM near 120, 10 track entries, and at least one active note.
