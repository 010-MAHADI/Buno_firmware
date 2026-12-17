# Voice Clone Test Samples

OpenVoice converts each language with its own approved main/secondary reference.
Main English: `Buno_EMO_English_v1.mp3`; main Bangla: `Buno Bangla main voice.mp3`.
Secondary English: `Buno_voice_2_English.mp3`; secondary Bangla: `Buno Bangla secondary.mp3`.
EdgeTTS (`en-US-BrianNeural`/`bn-BD-PradeepNeural`) is only a pronunciation-aware base; every output is converted to the matching Buno reference.
Speech rate and pitch are configured independently; the default rate adjustment is `0%`.

| Voice | Test line | File | Size | Duration |
|---|---|---|---:|---:|
| main | english greeting | `main_english_greeting.mp3` | 32600 bytes | 4.08 s |
| main | bangla greeting | `main_bangla_greeting.mp3` | 48065 bytes | 6.01 s |
| main | bangla weather | `main_bangla_weather.mp3` | 25077 bytes | 3.13 s |
| secondary | english greeting | `secondary_english_greeting.mp3` | 32600 bytes | 4.08 s |
| secondary | bangla greeting | `secondary_bangla_greeting.mp3` | 48065 bytes | 6.01 s |
| secondary | bangla weather | `secondary_bangla_weather.mp3` | 25077 bytes | 3.13 s |

English and Bangla use their own matching approved reference recordings for each voice role. OpenVoice converts tone color only; the EdgeTTS base determines pronunciation, accent, and emotion. No voice is selected or locked by generating these samples; Mahadi's listening decision is pending.

OpenVoice does not fine-tune a complete speaker model, so these clips may not
match the reference timbre or delivery exactly. A successful conversion only
confirms that the selected reference was applied; Mahadi must judge whether the
result is acceptable.
