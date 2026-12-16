# AutoStemFix Pro AI (6-Stem Anti-Crash VST3)

Ultra-lightweight VST3 plugin built with JUCE 8 for **Fender Studio Pro / Studio One 6-Stem Separation** (`VOCAL`, `DRUMS`, `BASS`, `GUITAR`, `PIANO`, `OTHER`), featuring **Dual-Engine AI Auto-Setting**.

## AI Auto-Setting Engines
1. **AI AUTO-LISTEN & OPTIMIZE (10.0s Acoustic Analysis + Early Apply)**:
   - Listens for up to **10.0 seconds** (~4–6 bars of music) via lock-free accumulators (zero heap allocations, zero audio dropouts).
   - Shows live countdown (`LISTENING 8.5s (APPLY)`) — let it finish automatically at 10.0s or click early anytime after 0.4s to apply immediately.
   - Automatically classifies the stem (`VOCAL`, `DRUMS`, `BASS`, `GUITAR`, `PIANO`, `OTHER`) — or respects `LOCK STEM`.
   - Measures sub-rumble bleed, low-mid mud (160–420 Hz), spectral swish artifacts (4.5–9.5 kHz), quiet-frame bleed floor, transient crest factor, stereo width, and peak headroom, then automatically dials all 10 knobs.
2. **AI PROMPT ASSISTANT (Instant Offline Bilingual Parser + Optional Async Gemini API)**:
   - Type natural Indonesian or English mixing requests (e.g., *"vokal lebih tebal dan kurangi desis"*, *"piano lebar jernih buang mendem"*, *"drum nendang"*).
   - Works instantaneously offline (`< 1 ms`), and optionally connects asynchronously on a background thread to **Gemini 2.5 Flash** when a Gemini API key is provided.

## Anti-Crash Engineering
- `JUCE_DIRECT2D=0` (prevents Windows Direct2D GPU deadlocks).
- Zero permanent UI timers (timer runs at 10 Hz only while listening and stops immediately when finished).
- Zero heap allocations and zero mutex locks in `processBlock()`.
- Background-threaded optional HTTP requests (UI never blocks or becomes unclickable).
