# Buno Voice Samples (Bangla + English)

**No final voice is locked. Mahadi will decide after listening to the clone-test samples.** Buno has two reference voices in `reference/`:

| Role | File | Line |
|---|---|---|
| **Main voice** | `reference/Buno_EMO_English_v1.mp3` | "Hello, I'm Buno, your little robot friend. I'm happy to see you." |
| **Secondary voice** | `reference/Buno_voice_2_English.mp3` | "Hello, I am Buno, you called me and here I am. The weather is so nice today, isn't it?" |

Voice character: natural 5-8 year old boy child, no/little robot effect, clear and slightly thick, pitch raise must not speed up speech, English must not sound female.

Server voice route: OpenVoice tone-color conversion over base TTS (Bangla `bn-BD-PradeepNeural`, English `en-US-BrianNeural`) so Bangla + English share the same voice; GPT-SoVITS is the alternative if Bangla quality is poor. Both reference samples are English, so a Bangla clone test is mandatory before locking the server voice — English quality alone is not acceptance.

The six OpenVoice comparison samples are in [`clone_test/`](./clone_test/). Their generation confirms that the conversion pipeline runs; it does not establish that the Bangla voice sounds good. GPT-SoVITS comparison remains conditional on Mahadi finding OpenVoice Bangla quality poor after listening.

Test lines for clone checks:
- "Hello, I'm Buno, your little robot friend. I'm happy to see you."
- "হ্যালো, আমি বুনো, তোমার ছোট্ট রোবট বন্ধু। তোমাকে দেখে আমি খুব খুশি।"
- "আজকের আবহাওয়া খুব সুন্দর, তাই না?"

Offline requirement: without Wi-Fi, Buno must still do wake word, expressions, touch response and pre-recorded main-voice phrases; full conversation needs the server.

---

## Old candidates (superseded, kept for history)

These candidate TTS replies were generated with Microsoft EdgeTTS (`edge-tts 7.4.2`) on 2026-12-17 before the final voice was chosen. They are **not** the final voice.

Shared texts:
- **Bangla:** হ্যালো! আমি বুনো, তোমার ছোট্ট রোবট বন্ধু। আজ কী করব, বলো?
- **English:** Hello! I'm Buno, your little robot buddy. What shall we do today?

| Candidate | Vibe | Bangla voice | English voice | Pitch | Rate | Bangla file | English file | Duration (BN / EN) |
|---|---|---|---|---|---|---|---|---|
| `cand1_clear` | Clear, friendly, mild lift | `bn-BD-PradeepNeural` (M) | `en-US-BrianNeural` (M) | `+10Hz` | `+0%` | `cand1_clear_bn.mp3` | `cand1_clear_en.mp3` | 6.504 s / 4.152 s |
| `cand2_cute` | Cuter / more playful lift | `bn-BD-PradeepNeural` (M) | `en-US-BrianNeural` (M) | `+20Hz` | `+0%` | `cand2_cute_bn.mp3` | `cand2_cute_en.mp3` | 6.504 s / 4.152 s |
| `cand3_bright` | Bright, warm, slightly older | `bn-IN-BashkarNeural` (M) | `en-US-AndrewNeural` (M) | `+10Hz` | `+0%` | `cand3_bright_bn.mp3` | `cand3_bright_en.mp3` | 7.200 s / 4.656 s |
| `cand4_multiling` | Slightly slower, multilingual voice | `bn-BD-PradeepNeural` (M) | `en-US-BrianMultilingualNeural` (M) | `+15Hz` | `-3%` | `cand4_multiling_bn.mp3` | `cand4_multiling_en.mp3` | 6.720 s / 4.824 s |

`(M)` = Male per EdgeTTS voice list. Bangla `bn-BD-NabanitaNeural` (female) was intentionally not used because English must not sound female.

## Pitch vs. speed check (pitch raise does NOT speed up speech)

Same voice, same text, `rate=+0%`, varying only pitch:

| Test file | Voice | Pitch | Rate | Duration | Spectral centroid (median voiced frames) |
|---|---|---|---|---|---|
| `pitchcheck_en_p0.mp3` | `en-US-BrianNeural` | `+0Hz` | `+0%` | **4.152 s** | 1396 Hz |
| `pitchcheck_en_p20.mp3` | `en-US-BrianNeural` | `+20Hz` | `+0%` | **4.152 s** | 1547 Hz (+10.8%) |
| `pitchcheck_bn_p0.mp3` | `bn-BD-PradeepNeural` | `+0Hz` | `+0%` | **6.504 s** | 1023 Hz |
| `pitchcheck_bn_p20.mp3` | `bn-BD-PradeepNeural` | `+20Hz` | `+0%` | **6.504 s** | 1051 Hz (+2.7%) |

Durations measured by decoding each MP3 with `ffmpeg` (mono, 24 kHz PCM). Pitch `+20Hz` kept duration identical to `+0Hz` in both languages while spectral centroid increased, confirming pitch changed independently of rate.

The Bing/EdgeTTS service intermittently closed connections (WebSocket 1006) during generation; retries succeeded and every committed file is complete. If `edge_tts` throws `IncompleteAudio`/`ConnectionClosedBeforeAudio` in the server, retry the request or restart the container.
