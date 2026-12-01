# Audio-to-MIDI tracking: Stringler vs GuitarMidi-LV2

Both plugins turn a guitar signal into MIDI, but their trackers are built on
opposite assumptions, so they fail and excel in complementary places. This
note compares *only the tracking stage* — not the UIs, packaging or the
MIDI-side feature set — and records the trade-offs so future work on
Stringler does not have to rediscover them.

Sources:

* Stringler: `plugins/Stringler/PluginStringler.cpp` (`struct AudioTracker`,
  `analyseMono` / `analysePoly`) and [INTERNALS.md](INTERNALS.md) §3.
* GuitarMidi-LV2: `core/src/filterbank.cpp`, `core/src/noteinferencer.cpp`,
  `core/src/modelinferencer.cpp`, `core/src/fretboardrepresentation.cpp`,
  `core/include/guitarmidi/common.hpp`, `README.md` (as of commit
  `ffe5efd`). GuitarMidi-LV2 is a separate upstream project; where its README
  and code disagree (e.g. velocity), the code is described here.

## 1. The two philosophies

* **Stringler — analytical, hand-built DSP.** An FFT-accelerated **YIN**
  periodicity detector for mono, plus an **harmonic-comb** multi-pitch
  detector for poly, feeding a MIDI expression engine. Mono-first,
  note-level *and* continuous pitch (bends), no data assets, deterministic,
  cheap.
* **GuitarMidi-LV2 — learned classifier.** 148 constant-Q bandpass filters
  (37 notes × 4 harmonics) feed a **TFLite CNN + transformer** with per-string
  branches, which outputs a 37-note probability vector. Poly-first,
  note-level only, needs a trained model and a clean standard-tuned guitar.

## 2. Pipeline, side by side

| Stage | Stringler mono | Stringler poly | GuitarMidi-LV2 |
|---|---|---|---|
| Front end | none (raw input summed to mono) | none | **148 × 4th-order Butterworth BPF** (37 notes × 4 harmonics, Q = 6), rectified (`filterbank.cpp:14-105`) |
| Analysis frame | `window = periods·lagMax + 32`, **1781 samples ≈ 37 ms** (lowest E2, res 0), rectangular | **4090 samples ≈ 85 ms**, Hann, 2× zero-pad | **148 × 256** rectified-envelope "image" (5.3 ms); each filter's own ring time (~23 ms at low E, Q = 6) provides the real integration |
| Cadence | every 256-sample hop (**5.3 ms**) | every 4th hop (**≈21 ms**) | every 256 samples; inference runs on a worker thread |
| Pitch decision | **FFT-accelerated YIN**: ACF from \|X\|², cmndf, first dip < 0.12 else global min < 0.25, parabolic interpolation, `f0 = sr/τ` | **harmonic comb**: harmonics 1–8 within ±60 cents, weights 1.0 / 0.5 / 0.3 × tilt, harmonics of each winner retired | **CNN + transformer**: local contrast normalisation, time compression, 6 parallel string branches, "hollow neighbourhood suppression", cross-string chord convolution, sparse guitar output layer → 37 probabilities |
| Polyphony | 1 | 4 (`kMaxNotes`) | 37 pitch classes (whatever the model emits) |
| Octave-error control | implicit (one f0 is accepted) | harmonic retirement suppresses octave doublings | learned, plus per-string neighbourhood suppression and the sparse valid-note output |
| Note commit / release | 2–5 agreeing analyses (`jitter`); release after 2 silent analyses | 2 agreeing; release after 2 misses | one-pole smoothed confidence vs **onset/offset thresholds**, gated by **band-energy thresholds**; α = 0.8 / 0.3 defaults |
| Velocity | RMS of the window, `−60…0 dB → 0…127` | overall level | **fundamental-band energy only** (`h == 1`), scaled by "Expressivity Range"; the README's "all notes 127" is outdated |
| Continuous pitch | **yes** — deviation inside the bend window (0.2–2.8 st, capped by Bend) is emitted as pitch bend instead of a new note | no | **no** — when exactly one note is active it force-releases the quieter of two adjacent notes, so a bend appears as a retrigger (`noteinferencer.cpp:135-145`) |
| Tuning / range | lowest note selectable 33–60, accepts MIDI 24–100 | lowNote…E6 (88) | **standard tuning only, E2–E5 (MIDI 40–76)** |
| Sample rate | any (tables rebuilt at configure) | any | **48 kHz native**, else zita-resampler |
| Assets | none | none | `guitarmidi.tflite` model in the bundle |
| Threading | entirely in `run()` | same | filterbank in `run()`, NN on 4 XNNPACK threads, 8-deep SPSC ring buffers |

## 3. Pros and cons

### 3.1 Stringler — YIN mono + harmonic-comb poly

| Pros | Cons |
|---|---|
| No training data, no model blobs, deterministic and auditable — every decision is a handful of arithmetic | Mono YIN **cannot** do chords at all; the poly comb is explicitly "experimental on dense/distorted material" |
| **Continuous pitch**, so bends, vibrato and glide are real pitch-bend data — the thing most guitar-synth players actually want | Long window for low notes → **≈48 ms (mono) / ≈128 ms (poly)** commit latency, worse at A1 or Pitch Res 3 |
| Trivial CPU: two FFTs per 5.3 ms hop plus a few lag scans; allocation-free after `activate()` | YIN needs 3–4.5 periods of the fundamental, so low E is inherently expensive and drop tunings worse |
| No tuning, pickup or gain dependence; any lowest-note setting, range MIDI 24–100 | Poly capped at 4 notes, and genuine octave doublings are merged into the lower note by design |
| Works after any effect chain (no learned assumption about "clean") | No fretboard prior → can report notes impossible on a guitar, and two-note ambiguities are resolved by ad-hoc thresholds |
| Downstream expression engine (legato glide, vibrato, chord wheel, scale filter, splits, CCs) — a tracker plus a player's brain | Velocity is gross window RMS → one velocity for every note of a chord, no per-note dynamics |
| Scales to any sample rate and host block size cheaply | Thresholds (0.12 / 0.25 / 60 cents / 20 % peak) are fixed constants; nothing adapts to the instrument |

### 3.2 GuitarMidi-LV2 — filterbank + neural net

| Pros | Cons |
|---|---|
| **Polyphony is the native mode**, not a bolt-on: 6-string chords, cross-string reasoning, learned priors about which note sets are plausible | **No pitch bend / continuous pitch at all** — the bend workaround is a note-release hack; glides and vibrato must come from somewhere else |
| Very **low onset latency claim** (README: 4 ms high E, 16 ms low E), because each filter is a narrow resonator rather than a long correlation window; high notes need no long frame | That figure is the detector's onset response; confidence smoothing (α = 0.8 ⇒ ~4.5-frame time constant), block quantisation to 256 samples and the async inference path add substantial end-to-end lag |
| Learns the hard cases hand-built detectors botch: harmonic overlap, octave ambiguity, muting, pick noise, chord voicings | **Fragile outside its training envelope**: standard tuning only, clean signal recommended, bridge pickup, "input gain at 50 %", no heavy distortion |
| Inference off the audio thread (SPSC rings) → `run()` only pays the 148-biquad cost | The ring is only 8 frames deep and **un-timestamped**: if inference falls behind, events are emitted progressively late and stamped at the current host block (`sendMidiMessage(..., pos)`) — no backpressure, growing jitter |
| Per-string branches + sparse output layer mean it never emits an invalid "note on a non-existent string" combination within its 37-note range | **Range stops at E5** (MIDI 76): everything above the 12th fret of the high E is absent, and 37 unique pitches lose which string/position was played |
| Velocity from the fundamental band (per-note, unlike Stringler's global RMS) | Velocity = fundamental-band energy only → neck pickup / dark tone under-reports; thresholds are gain-dependent by construction |
| Model is retrainable — accuracy scales with data, no hand-tuned constants to fight | Heavy dependency: TFLite, 4 XNNPACK threads (they compete with the audio thread on a Pi), a resampler for non-48 kHz, a model blob in the bundle, and a training pipeline nobody else can reproduce |
| Filterbank buffer is cheap to visualise (debug atom port) and per-band behaviour is easy to reason about | 148 × 2 biquad sections **per sample** on the audio thread is a fixed, non-trivial DSP load, and the constant-Q bands are wide up high (110 Hz at E5), so close high notes blur |
| | No MIDI panic; the README itself lists harmonic-double false notes and a major/minor bias from the training set |

## 4. Trade-off summary

| Criterion | Winner | Why |
|---|---|---|
| Single-note pitch accuracy / low notes | Stringler mono | YIN is essentially exact within a few cents; the NN is quantised to 37 notes |
| **Expressive playing** (bends, vibrato, slides) | **Stringler** | only it has continuous pitch → pitch bend |
| Chord / polyphonic transcription | **GuitarMidi** | trained multi-label model vs a 4-note comb |
| Latency on high notes | **GuitarMidi** | narrow resonators need no long frame; YIN needs 3+ periods |
| Latency on low notes | roughly a wash | GuitarMidi's Q = 6 filter ring time ≈ Stringler's window at E2 |
| Robustness to guitar, tuning and gear | **Stringler** | no learned assumptions, no fixed 37 notes |
| CPU, memory, determinism | **Stringler** | ~2 FFTs per hop vs 296 biquads/sample + transformer |
| Audio-thread safety | **Stringler** | all in `run()`, allocation-free; GuitarMidi moves the NN off-thread but with an un-timestamped 8-frame ring |
| Maintainability | **Stringler** | constants are readable and tunable; GuitarMidi's behaviour lives in opaque weights |
| Out-of-the-box chord sound | **GuitarMidi** | Stringler poly is documented as experimental |

**Practical read.** Stringler's tracker is the better *instrument* front end
(mono, expressive, cheap, predictable); its weakness is exactly what
GuitarMidi specialises in (chords). GuitarMidi's tracker is the better
*transcriber* (poly, fast onsets, fretboard-aware); its weakness is exactly
what Stringler specialises in (bends and per-note expression).

A hybrid — YIN/comb for the lead voice plus the NN for accompaniment, or the
NN's per-string probabilities fed into Stringler's voice/expression engine —
would cover both. Neither codebase currently shares a note representation
that makes that plug-and-play: Stringler's tracker emits
`(note, velocity, frame)`, while GuitarMidi's emits a 37-float confidence
vector with no pitch or timing beyond the block position.
