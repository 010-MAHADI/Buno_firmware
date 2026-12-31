# Buno Voice References and Samples

## Only approved reference voices

These four files are the only approved sources for Buno's voice. Do not edit,
replace, remove, or add reference files without Mahadi's approval.

| Selection | Language | Reference file |
|---|---|---|
| Main | English | [`Buno_EMO_English_v1.mp3`](./reference/Buno_EMO_English_v1.mp3) |
| Main | Bangla | [`Buno Bangla main voice.mp3`](<./reference/Buno Bangla main voice.mp3>) |
| Secondary | English | [`Buno_voice_2_English.mp3`](./reference/Buno_voice_2_English.mp3) |
| Secondary | Bangla | [`Buno Bangla secondary.mp3`](<./reference/Buno Bangla secondary.mp3>) |

`BUNO_VOICE=main|secondary` selects the English-and-Bangla pair with the
matching role. OpenVoice always converts the language-aware EdgeTTS base using
the corresponding language-and-role reference. EdgeTTS is an intermediate
pronunciation base only: its unconverted voice, other library voices, and old
candidate clips must never be used as Buno's output. Configuration validation
locks the reference paths to the four approved files.

OpenVoice performs tone-color conversion; it is not a speaker-fine-tuned
voice-cloning model. Its output can still differ in timbre, age, and delivery
from a short reference recording. Treat the clone-test files as approximate
listening samples, not proof of an exact match.

Voice approval is withheld. Mahadi rejected the `clone_test/` comparison clips
on 2026-12-27 because they did not sound like the four locked reference
recordings; no final voice is locked, and no override or replacement reference
is permitted without Mahadi's approval. EdgeTTS Bengali audio is currently
blocked (service/IP route), so Bengali generation from an EdgeTTS base cannot
be relied on. Keep all four reference files and this README in place.
GPT-SoVITS is not currently a bilingual alternative: its upstream README lists
English, Japanese, Korean, Cantonese, and Chinese cross-lingual support, but not
Bangla.

## Clone comparison samples

[`clone_test/`](./clone_test/) contains six OpenVoice results: main and
secondary each have the English greeting and both Bangla test lines. These were
**rejected on 2026-12-27** as unlike the reference voices; they remain only as
historical listening evidence and do not imply voice approval. Do not use them
as Buno's output or delete the reference files.

Test lines:

- "Hello, I'm Buno, your little robot friend. I'm happy to see you."
- "হ্যালো, আমি বুনো, তোমার ছোট্ট রোবট বন্ধু। তোমাকে দেখে আমি খুব খুশি।"
- "আজকের আবহাওয়া খুব সুন্দর, তাই না?"

Generate or refresh the six samples from the repository root:

```powershell
& 'F:\Buno-Tools\OpenVoice\.venv\Scripts\python.exe' -m server.voice_service.generate_clone_samples
```

## Historical candidate recordings

The `cand*` and `pitchcheck*` files are old EdgeTTS base-voice experiments,
not Buno reference voices and not eligible for final output. Pitch tests kept
rate at 0% and showed that changing pitch did not change clip duration.
