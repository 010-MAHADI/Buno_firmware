# Voice Clone Test Samples

Engine: `openvoice`. Main and secondary tone colors are extracted from their English reference MP3s.
Base TTS: Bangla `bn-BD-PradeepNeural`; English `en-US-BrianNeural`.
Speech rate and pitch are configured independently; the default rate adjustment is `0%`.

| Voice | Test line | File | Size | Duration |
|---|---|---|---:|---:|
| main | english greeting | `main_english_greeting.mp3` | 32600 bytes | 4.08 s |
| main | bangla greeting | `main_bangla_greeting.mp3` | 48065 bytes | 6.01 s |
| main | bangla weather | `main_bangla_weather.mp3` | 25077 bytes | 3.13 s |
| secondary | english greeting | `secondary_english_greeting.mp3` | 32600 bytes | 4.08 s |
| secondary | bangla greeting | `secondary_bangla_greeting.mp3` | 48065 bytes | 6.01 s |
| secondary | bangla weather | `secondary_bangla_weather.mp3` | 25077 bytes | 3.13 s |

The Bangla samples are the required cross-language tone-color check. OpenVoice converts tone color only; the base TTS still determines Bangla pronunciation, accent, and emotion. No voice is selected or locked by generating these samples; Mahadi's listening decision is pending.
