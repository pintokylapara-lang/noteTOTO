# noteT0T0

Modular polyphonic audio-to-MIDI plugin built with JUCE 8 and C++20.

The audio callback only captures samples and publishes lock-free control/MIDI jobs.
The analysis worker performs FFT/CQT, source separation, polyphonic pitch tracking,
timbre classification and BPM/key estimation outside the real-time audio thread.

See `docs/BUILD.md`, `docs/TESTING.md` and `schemas/noteT0T0.schema.json`.
