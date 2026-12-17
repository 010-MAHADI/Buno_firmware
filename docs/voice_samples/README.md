# Buno Voice Samples (Bangla + English)

These are **candidate** TTS replies generated with Microsoft EdgeTTS (`edge-tts 7.4.2`) on 2026-12-17 to help pick Buno's voice. **No final voice is locked.** All English candidates use **male** voices; pitches are kept modest so the English voice stays clearly male (not female) while feeling cute/robotic and clear.

## Shared texts

- **Bangla:** হ্যালো! আমি বুনো, তোমার ছোট্ট রোবট বন্ধু। আজ কী করব, বলো?
- **English:** Hello! I'm Buno, your little robot buddy. What shall we do today?

## Candidate pairs (volume `+0%`)

| Candidate | Vibe | Bangla voice | English voice | Pitch | Rate | Bangla file | English file | Duration (BN / EN) |
|---|---|---|---|---|---|---|---|---|
| `cand1_clear` | Clear, friendly, mild lift | `bn-BD-PradeepNeural` (M) | `en-US-BrianNeural` (M) | `+10Hz` | `+0%` | `cand1_clear_bn.mp3` | `cand1_clear_en.mp3` | 6.504 s / 4.152 s |
| `cand2_cute` | Cuter / more playful lift | `bn-BD-PradeepNeural` (M) | `en-US-BrianNeural` (M) | `+20Hz` | `+0%` | `cand2_cute_bn.mp3` | `cand2_cute_en.mp3` | 6.504 s / 4.152 s |
| `cand3_bright` | Bright, warm, slightly older | `bn-IN-BashkarNeural` (M) | `en-US-AndrewNeural` (M) | `+10Hz` | `+0%` | `cand3_bright_bn.mp3` | `cand3_bright_en.mp3` | 7.200 s / 4.656 s |
| `cand4_multiling` | Slightly slower, multilingual voice | `bn-BD-PradeepNeural` (M) | `en-US-BrianMultilingualNeural` (M) | `+15Hz` | `-3%` | `cand4_multiling_bn.mp3` | `cand4_multiling_en.mp3` | 6.720 s / 4.824 s |

`(M)` = Male per EdgeTTS voice list. Bangla `bn-BD-NabanitaNeural` (female) was intentionally not used as a candidate because English must not sound female.

## Pitch vs. speed check (pitch raise does NOT speed up speech)

Same voice, same text, `rate=+0%`, varying only pitch:

| Test file | Voice | Pitch | Rate | Duration | Spectral centroid (median voiced frames) |
|---|---|---|---|---|---|
| `pitchcheck_en_p0.mp3` | `en-US-BrianNeural` | `+0Hz` | `+0%` | **4.152 s** | 1396 Hz |
| `pitchcheck_en_p20.mp3` | `en-US-BrianNeural` | `+20Hz` | `+0%` | **4.152 s** | 1547 Hz (+10.8%) |
| `pitchcheck_bn_p0.mp3` | `bn-BD-PradeepNeural` | `+0Hz` | `+0%` | **6.504 s** | 1023 Hz |
| `pitchcheck_bn_p20.mp3` | `bn-BD-PradeepNeural` | `+20Hz` | `+0%` | **6.504 s** | 1051 Hz (+2.7%) |

- Durations were measured by decoding each MP3 with `ffmpeg` (mono, 24 kHz PCM) and dividing sample count by sample rate. Pitch `+20Hz` kept duration identical to `+0Hz` in both languages while spectral centroid increased, confirming pitch changed **independently** of rate.
- The Bing/EdgeTTS service intermittently closed connections (WebSocket 1006) during generation; retries succeeded and every committed file is complete and non-truncated. If `edge_tts` throws `IncompleteAudio`/`ConnectionClosedBeforeAudio` in the server, retry the request or restart the container.

## How to choose

1. Listen to the 8 candidate clips (`cand1_clear_*` .. `cand4_multiling_*`).
2. Reply with e.g. "use cand2 for both" or "cand1 Bangla + cand3 English", and optionally a pitch tweak (`-10` to `+25` Hz) or rate tweak.
3. We will then set `EDGE_VOICE`, `EDGE_PITCH`, `EDGE_RATE` in `server/.env` (Bangla default) and note the English voice for a future per-language switch. Until then `server/.env.example` only carries a starting default (`bn-BD-PradeepNeural`, `EDGE_PITCH=10`) and does not lock the final voice.
