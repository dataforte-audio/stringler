A guitar-MIDI engine: it takes MIDI — from the audio input, from another
plugin, or both — and turns it into the MIDI a guitarist would expect. Legato
notes glide rather than retrigger, continuous pitch inside the bend window
becomes pitch bend, and the end of a phrase gets the vibrato a hand adds.

In MONO the audio input is tracked by an FFT-accelerated YIN detector on a
256-sample hop; in POLY a harmonic-comb detector over an ~85 ms window finds up
to four notes and suppresses octave errors by cancelling each winner's
harmonics before the next pick. Level becomes velocity, so GATE is an input
threshold. From there the same engine handles gate, chord shift and transpose,
a 17-scale filter, velocity normalisation, a mono/poly voice pool with
nearest-note stealing, the legato glide, auto vibrato, a chord wheel, an
octave-down companion, velocity-to-brightness and loudness CCs, and a
lows/highs channel split.

## Scope

It is a functional recreation of one commercial plugin's expression core. That
plugin's neural tracker, amp models, sampler banks, hex-pickup support and
backing engine are deliberately out of scope. The audio path is a transparent
mono passthrough, so it can sit in a chain that expects an effect, and the six
presets are house designs rather than transcriptions of the original's factory
bank.
