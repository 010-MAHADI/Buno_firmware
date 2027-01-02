# Buno — Coding Plan (v2.4)

তারিখ: 2027-01-02 · v2.4 pin lock (code update implemented): final LDR **ESP-A GPIO10 implemented** (`light_logic.h`/`light_monitor.cc`: filtering, hysteresis, startle/cooldown, dark yawn/sleep, idle soft sleep; serial raw/filtered logs); **BH1750/auto-brightness code removed**; protocol `LIGHT` removed, `BRIGHTNESS` value-only, `SLEEP_CMD` + 9-field `STATE_SYNC.sleep_mode`, `MOVE TWITCH` added; soft sleep = display off + IMU/ToF/BMP280 quiet while touch/drop stay live; hardware LDR calibration pending. Mics fixed left GPIO6/I2S0 + right GPIO15/I2S1, final display bare 2.01" 240×296 ST7789P3 landscape (240×240 bench module still current prototype driver; migration pending), DVP fallback dropped (USB UVC only; M6 deferred), ESP-B GPIO1 reserved headset sense, stacked custom PCB/capacitors, coil/skateboard dock normal charging + USB-C backup/fast (exact Qi module unconfirmed), wake word single `"buno"` MultiNet `mn6_en` threshold 20 implemented Dec 30 + `self.buno.set_emotion`, M5 not closed (auto-fallback/auto-return not implemented), voice references locked with `clone_test/` rejected Dec 27. Pin text map v1.4-এ মেলানো হয়েছে; visual PDF v1.2 পুরোনো এবং manual regeneration দরকার।
এই ফাইলে শুধু **coding**-এর কথা: কী বানাব, কোন code কোন board-এ যাবে, কোথা থেকে নেব, কীভাবে ধাপে ধাপে এগোব।
Hardware ও পিনের বিস্তারিত আছে `Buno_Pin_Diagram.md` (text) আর `Buno_Pin_Diagram_Visual.pdf` (ছবি)-তে — তিন ফাইলের pin হুবহু এক, বদলালে তিনটাই একসাথে বদলাবে। Product plan আছে `Buno_plan.md`, `prototype_plan_phase_1.md`, `buno-final-goal-plan.md`-তে।

> **চিহ্ন:** **[VERIFY]** = repo বা datasheet দেখে/test করে নিশ্চিত হতে হবে। *(estimate)* = অনুমান, মাপতে হবে।

---

## ০. এক নজরে — কোন code কোন board-এ upload হবে

![system diagram](buno_system_diagram.png)

| Board | কোন code upload হবে | Repo-র কোন folder | Build command | Flash কীভাবে |
|---|---|---|---|---|
| **ESP-A "Mind"** (voice + vision + cloud) | **`firmware_mind`** = XiaoZhi fork + Buno-র নিজস্ব board `buno-mind` + Buno module | `firmware_mind/` | `python scripts/build.py buno-mind` → `build/merged-binary.bin` | board-এর **COM** USB-C port দিয়ে, address `0x0` |
| **ESP-B "Body"** (display + sensor + servo + reflex) | **`firmware_body`** = নিজস্ব ESP-IDF project `buno-body` | `firmware_body/` | `idf.py build` → merged binary (`idf.py merge-bin` **[VERIFY]**) | board-এর **COM** USB-C port দিয়ে, address `0x0` |
| **কোনো board-এ না** | `server/` (PC বা VPS-এ চলে), `tools/` (laptop-এর Python script), `shared/` (protocol generator), `docs/` | — | — | — |

**তিনটা নিয়ম, ভুল board-এ ভুল code না দেওয়ার জন্য:**
1. দুই board-এর hardware হুবহু এক, তাই **দুটোতে স্টিকার লাগাও: "A" আর "B"**। Laptop-এ plug করে প্রতিটার COM port নম্বর লিখে রাখো (একটা একটা করে লাগিয়ে)।
2. **Board identity guard:** প্রতিটা board-এর MAC address `docs/BOARDS.md`-তে থাকবে (M0-তে তুমি MAC জানাবে)। Firmware বুটের সময় MAC না মিললে **pin drive না করে** serial-এ "WRONG BOARD" লিখে থেমে যাবে (শুধু dev build-এ `BUNO_ALLOW_ANY_BOARD=y` দিয়ে বন্ধ করা যাবে)।
3. **একই release bundle থেকে A আর B দুটোই flash করো।** প্রতিটা release-এ A-র binary, B-র binary আর protocol version একসাথে থাকবে (`buno-release-vX.Y/`)।

---

## ১. সিদ্ধান্ত: XiaoZhi fork-ই কি সবচেয়ে ভালো plan?

আমি research করে দেখেছি। উত্তর: **হ্যাঁ, ESP-A-র জন্য XiaoZhi fork সবচেয়ে practical** — কিন্তু কিছু শর্ত ও সীমাবদ্ধতা আছে, নিচে।

### যাচাই করা তথ্য (সূত্র §১৫-তে)

- **Firmware repo `78/xiaozhi-esp32`:** MIT license (commercial ব্যবহারও চলে), ~৩২ হাজার star, ১৩৮টা board directory আর ১৭১টা release variant।
- **যা আগে থেকেই আছে:** ESP-SR দিয়ে offline wake-word (customizable), Opus audio, WebSocket বা MQTT+UDP, streaming ASR+LLM+TTS, AEC-capable hardware-এ full-duplex, camera vision input, MCP দিয়ে device control, Wi-Fi provisioning (hotspot/BluFi), OTA, battery দেখানো, ৩৯টা interface language।
- **ESP-IDF version:** এখন **v6.0.1 বা তার ওপরে লাগে; v5.x আর সমর্থিত না।** README `release/v6.1` branch recommend করে (v6.1 tag না)। তাই **দুই board-ই IDF v6.x দিয়ে বানাব** — আমার আগের plan-এ "v5.x" লেখা ছিল, সেটা ভুল ছিল।
- **Default server:** firmware বাই-ডিফল্ট official `xiaozhi.me`-তে যায়; README বলে ব্যক্তিগত ব্যবহারকারী free-তে Qwen real-time model ব্যবহার করতে পারে।
- **নিজের server:** `xinnan-tech/xiaozhi-esp32-server` (MIT, Python/Java/Vue)। LLM হিসেবে OpenAI-compatible যেকোনো API চলে (Gemini আর OpenAI সহ), TTS-এ EdgeTTS (free), ASR-এ FunASR/Sherpa/Vosk (local) আর OpenAI ASR/Groq ASR ইত্যাদি, vision model, MCP, memory, function calling। **সতর্কতা:** server-এর নিজের README বলছে এটা production-এর জন্য না, network-security test হয়নি; public internet-এ রাখলে নিজে সুরক্ষা দিতে হবে।
- **Custom board guide:** নতুন board = `main/boards/<name>/` folder (`config.h`, `config.json`, `<name>_board.cc`) + Kconfig entry + CMake branch + `DECLARE_BOARD(...)`। Guide স্পষ্ট বলছে: **কোনো existing board-এর config overwrite করবে না, নতুন নামে নতুন board type বানাও** — নইলে OTA তোমার firmware বদলে stock firmware বসিয়ে দিতে পারে।
- **`otto-robot` board** আছে: servo walking, MCP tool, camera সংস্করণ (GC2145)। আমরা এটাকে **শুধু উদাহরণ হিসেবে পড়ব** (gait ESP-B-তে নিজেরা লিখব)।

### তুলনা

| পথ | সুবিধা | অসুবিধা | রায় |
|---|---|---|---|
| **A. XiaoZhi fork (ESP-A) + নিজস্ব ESP-B** | voice, wake-word, audio, OTA, provisioning, MCP তৈরি আছে; বড় community; AI agent-দের জন্য AGENTS.md আছে | upstream দ্রুত বদলায় (pin না করলে ভাঙে); IDF 6.x নতুন; docs-এর অনেক অংশ চীনা; server লাগে | **✅ সুপারিশ** |
| B. শূন্য থেকে ESP-IDF + সরাসরি Gemini | পুরো নিয়ন্ত্রণ, server লাগে না | কয়েক মাসের বাড়তি কাজ, audio/AEC/wake-word নিজে জোড়া লাগাতে হবে | ❌ পরে দরকার হলে (escape hatch) |
| C. Arduino | সহজ শুরু | ESP-SR/AFE/Opus-এর জন্য কষ্ট, AI agent-দের জন্য দুর্বল | ❌ |

**Escape hatch:** Buno-র নিজস্ব code (link, mood engine, face, protocol) আলাদা folder-এ থাকবে (`firmware_mind/main/buno/`), যাতে upstream ভাঙলে বা ছাড়তে চাইলে সেটা তুলে অন্য ভিত্তিতে বসানো যায়।

### সৎ সীমাবদ্ধতা

- **Server নির্ভরতা ও সিদ্ধান্ত (Mahadi, 2026-12-15):** XiaoZhi-র কথোপকথন server দিয়ে চলে।
  **Main option = নিজের server** (`xiaozhi-esp32-server` fork; আগে PC-তে test, পরে আলাদা ছোট
  VPS — Lagbe-র production VPS-এ নয়; public IP testing-এ লাগে না, একই Wi-Fi-তে PC-র
  local IP-তেই চলে)। ভেতরে AI **Gemini default, GPT config বদলে** বসানো যাবে।
  Main option-এ **বাংলা + English দুটোই** থাকবে।
- **Backup option = XiaoZhi official server** (`xiaozhi.me`), শুধু নিজের server না চললে।
  ওখানে **শুধু English চললেই হবে**, বাংলা লাগবে না। কথা তৃতীয় পক্ষের server দিয়ে যাবে
  বলে এটা কখনো default নয়।
- **বাংলা ASR:** server-এর default SenseVoice-এ বাংলা নেই — বদলে **Gemini বা Whisper**
  বসাতে হবে। Custom (EMO-ধাঁচের) voice server-এই বানানো হবে (বাংলা TTS + pitch processing)।
  মান G3 test-এ মাপা হবে। খরচের ধারণা: VPS ~৳600/মাস, API মাসে ~৳200–400 (estimate)।
- **XiaoZhi-র AFE সাধারণত ১–২ mic channel নেয়।** M7-তে AFE-কে GPIO6-এর একটি mono stream দেওয়া হবে; GPIO15-এর দ্বিতীয় stream শুধু দুই-মাইক left/right DOA-তে ব্যবহৃত হবে।

---

## ২. কাজের ভাগ ও AI-র নিয়ম

**Mahadi:** সিদ্ধান্ত (কোন feature আগে/বাদ), hardware জোড়া লাগানো, flash করা, test করে ফল জানানো (ছবি/video/serial log)।
**AI (Codex / Antigravity / Claude Code):** সব code, build, unit test, bug fix, release। একসময়ে একটা tool, একটা branch-এ।

### Repo-র মূল ফাইল `AGENTS.md` (AI agent-দের জন্য, প্রথম commit-এই থাকবে)

AI প্রতিটা session শুরুতে পড়বে: এই plan, pin plan, `docs/STATUS.md`। নিয়মগুলো:
1. একবারে **একটা milestone**, ছোট commit, প্রতিটা শেষে build + test।
2. **Pin বদলাতে হলে** তিন ফাইলের নিয়ম মেনে চলবে: `Buno_Pin_Diagram.md`, `Buno_Pin_Diagram_Visual.pdf`, `Buno_Coding_Plan.md` এবং `config.h` / `board_pins.h` একসাথে বদলাবে; কখনো একটা না।
3. কোনো secret (API key, token, Wi-Fi password) repo বা log-এ যাবে না (`.env`, NVS, CI secret)। CI-তে secret scanning থাকবে।
4. Upstream XiaoZhi code **সরাসরি বদলাবে না**, যদি না `docs/PATCHES.md`-তে কারণসহ লেখা থাকে।
5. Hardware-এ কী ঘটছে অনুমান করবে না; Mahadi-কে test steps দিয়ে ফল চাইবে।
6. প্রতিটা session শেষে `docs/STATUS.md` ও `CHANGELOG.md` হালনাগাদ করবে।
7. GPL code কপি করবে না (§১১)।

### Mahadi-র test report (এই ফরম্যাটে AI-কে জানাবে)

```
Milestone: M_
Firmware: mind-vX.Y.Z (git SHA)   body-vX.Y.Z (git SHA)      <- বুটের log বা display-তে দেখা যায়
কী করলাম: (ধাপ ১, ২, ৩…)
কী হওয়ার কথা ছিল:
কী হলো:
ছবি/video: (সংযুক্ত)
Serial log: (COM port monitor থেকে কপি; ২০–৫০ লাইন)
Power: USB / battery   Board: A / B   Wi-Fi: ভালো / দুর্বল
```

---

## ৩. Repo গঠন ও কোন ফাইল কোন board-এর

```
buno/                                   <- একটা monorepo
├─ AGENTS.md  CHANGELOG.md  README.md
├─ docs/    STATUS.md  BOARDS.md  PATCHES.md  UPSTREAM_PIN.md  LICENSES.md  plans/
├─ shared/
│   └─ protocol/protocol.yaml           <- দুই board-এর message-এর একমাত্র সংজ্ঞা
├─ firmware_mind/                       <- ★ ESP-A-তে UPLOAD হয়
│   ├─ (XiaoZhi upstream, একটা tag-এ pinned, git subtree)
│   └─ main/
│       ├─ boards/buno-mind/            <- config.h, config.json, buno_mind_board.cc, README.md
│       └─ buno/                        <- Buno-র নিজস্ব module (link, mood, face, mcp, doa…)
├─ firmware_body/                       <- ★ ESP-B-তে UPLOAD হয়
│   ├─ main/ (link, display, expression, clips, reflex, sensors, gait, power)
│   ├─ components/ (প্রয়োজনে: renderer, drivers)
│   └─ partitions.csv  sdkconfig.defaults
├─ server/                              <- ✗ কোনো board-এ না (PC/VPS; easiest UI setup, no Docker requirement for Mahadi)
│   └─ docker-compose.yml  config/  README.md
├─ tools/                               <- ✗ কোনো board-এ না (laptop)
│   ├─ gen_protocol.py   laptop_mind.py   fake_body.py   flash_helper.md
└─ .github/workflows/                   <- CI: দুই firmware build + release bundle
```

**Git subtree কেন:** AI agent-দের submodule-এ প্রায়ই সমস্যা হয়; subtree-এ সব এক repo-তে থাকে। Upstream আপডেট নিতে `git subtree pull` ব্যবহার হবে, কিন্তু আমরা **pin করে থাকব** — প্রতিটা upstream আপডেটের পেছনে ছুটব না, শুধু security fix বা দরকারি fix নেব। Pin-করা tag ও commit SHA `docs/UPSTREAM_PIN.md`-তে লেখা থাকবে।

**Protocol generator:** `tools/gen_protocol.py` একটা `protocol.yaml` থেকে বানাবে `firmware_mind/main/buno/protocol_gen.h`, `firmware_body/main/protocol_gen.h` আর `tools/buno_protocol.py`। এতে দুই board-এর message সবসময় মিলে থাকবে।

---

## ৪. XiaoZhi fork: নিরাপদে অপ্রয়োজনীয় code বাদ ও নিজের board বানানো

### ৪.১ Build পরিবেশ (AI সেট আপ করবে)

- **Linux/WSL2/Docker-এ build করো, Windows-এ না।** XiaoZhi-র নিজের doc-ও বলে Linux-এ দ্রুত আর driver-সমস্যা কম। Repo-তে `docker/firmware-builder` আছে।
- **CI (GitHub Actions)** প্রতিটা push-এ দুই firmware build করে artifact দেবে। তুমি artifact নামিয়ে flash করবে, নিজে toolchain বসাতে হবে না।
- **ESP-IDF:** `release/v6.1` branch (README-র পরামর্শ)। Branch বদলালে `git submodule update --init --recursive` আর `idf.py fullclean` লাগে।
- Windows-এ build করতেই হলে Ninja "command line too long" সমস্যার workaround XiaoZhi doc-এ আছে।

### ৪.২ নিজের board `buno-mind` বানানো (M0-তেই)

১. সবচেয়ে কাছের DIY breadboard board (INMP441 + MAX98357A, display ছাড়া) খুঁজে তার folder কপি করো **[VERIFY: কোনটা — `bread-compact-wifi` ধরনের]**।
২. `main/boards/buno-mind/` বানাও: `config.h` (§৫.১-এর pin), `config.json` (`"type": "buno-mind"`, `"target": "esp32s3"`; type/name-এ শুধু ছোট হাতের অক্ষর, সংখ্যা, `.` ও `-`), `buno_mind_board.cc` (`WifiBoard`-এর সাবক্লাস, `DECLARE_BOARD(BunoMindBoard)`)।
৩. `main/Kconfig.projbuild`-এ `BOARD_TYPE_BUNO_MIND` entry, `main/CMakeLists.txt`-এ branch।
৪. **Existing কোনো board-এর config বদলাবে না।** আমাদের `type` নাম অনন্য, তাই OTA কখনো stock firmware বসাবে না।
৫. Build: `python scripts/build.py buno-mind --language en-US` এখন default-এ single-phrase MultiNet `"buno"` (`mn6_en`, threshold 20) দেয় (2026-12-30 implemented, CI-green, hardware acoustic test pending)। Built-in `"Hi ESP"` fallback দরকার হলে `--wake-word hiesp`; `--wake-word disabled`-ও আছে। উপলব্ধ wake-word দেখতে `python scripts/build.py --list-wake-words`।
৬. Flash size ১৬MB, partition table project default (`partitions/v2/16m.csv`) — N16R8 module-এর সাথে মেলে। **[VERIFY]** নতুন tag-এ default বদলায়নি।

### ৪.৩ নিরাপদে অপ্রয়োজনীয় code বাদ — দুই ধাপ

**ধাপ ১ — কিছুই মুছো না (M0 থেকে M3 পর্যন্ত):** শুধু `buno-mind` board বেছে build করলে বাকি ১৩৭টা board আপনিই compile হয় না। কোনো code ছিঁড়ো না; ফলে upstream-এর দরকারি fix পরে নেওয়া সহজ থাকে। Feature বন্ধ করো **config দিয়ে** (sdkconfig/Kconfig): 4G modem (ML307/EC801E/NT26), Ethernet, RNDIS, LCD/OLED driver (ESP-A-তে display নেই), অপ্রয়োজনীয় language, ইত্যাদি।

**ধাপ ২ — "slim" commit (M3 পাস হওয়ার পর, একটাই commit-এ):**
- অন্য board-এর directory আর তাদের Kconfig/CMake entry, অপ্রয়োজনীয় display ও 4G driver মুছবে।
- **কখনো মুছবে না:** audio pipeline, protocol (WebSocket/MQTT), application/state machine, MCP server, OTA, settings/NVS, assets ও wake-word, Display base class, `boards/common` (button, codec ইত্যাদি), provisioning।
- আগে tag দাও `pre-slim`। মোছার পর: (ক) `python scripts/build.py buno-mind` সফল, (খ) binary size আর `idf.py size-components` আগে-পরে তুলনা, (গ) **M0 regression test আবার** (কথা বলা চলছে কি না) — সবই পাস না হলে `pre-slim`-এ ফিরে যাও।
- কী মুছলে, কেন — `docs/PATCHES.md`-তে।

---

## ৫. ESP-A (Mind) — সফটওয়্যার

### ৫.১ `config.h` (পিন plan থেকে; AI এটাই ব্যবহার করবে)

```c
// ===== buno-mind (ESP-A) — পিনের উৎস: Buno_Pin_Diagram.md (v1.4) =====
#define AUDIO_INPUT_SAMPLE_RATE   16000
#define AUDIO_OUTPUT_SAMPLE_RATE  16000      // duplex-এ ঘড়ি এক; পরে 24000 চেষ্টা করা যাবে
#define AUDIO_I2S_GPIO_BCLK   GPIO_NUM_5     // I2S0 master, mic + amp
#define AUDIO_I2S_GPIO_WS     GPIO_NUM_4
#define AUDIO_I2S_GPIO_DIN    GPIO_NUM_6     // mic LEFT (I2S0 RX; mono AFE input; NOT free, NOT LDR)
#define AUDIO_I2S_GPIO_DOUT   GPIO_NUM_7     // MAX98357A DIN (I2S0 TX)
#define BUNO_I2S1_GPIO_DIN    GPIO_NUM_15    // mic RIGHT (I2S1 slave RX; DOA)
#define BUNO_AMP_SD_GPIO      GPIO_NUM_16    // stays AMP_SD
#define BUNO_LINK_UART        UART_NUM_1
#define BUNO_LINK_TX_GPIO     GPIO_NUM_17    // -> B.RX(18), 1k সিরিজ
#define BUNO_LINK_RX_GPIO     GPIO_NUM_18    // <- B.TX(17), 1k সিরিজ
#define BUNO_LINK_BAUD        921600
#define BUNO_B_RESET_GPIO     GPIO_NUM_2     // open-drain, B-র RST-এ
#define BUNO_MIC_MUTE_SENSE   GPIO_NUM_1
#define BUNO_LDR_GPIO         GPIO_NUM_10    // bare LDR ADC1_CH9: 3.3V->LDR->node->10k->GND
#define BUNO_I2C_SDA_GPIO     GPIO_NUM_8     // ঐচ্ছিক DS3231 (I2C)
#define BUNO_I2C_SCL_GPIO     GPIO_NUM_9
// Camera USB UVC only (DVP fallback dropped); GPIO14 spare, BUNO_CAM_EN_GPIO removed
// USB host (ক্যামেরা, USB UVC only): GPIO19 = D-, GPIO20 = D+ (নির্দিষ্ট, বদলানো যাবে না)
// Spare: 11,12,13,14,21,38,39,40,41,42,47 (DVP fallback dropped, no longer reserved)
// এড়াতে হবে: 0,3,45,46 (strapping), 35-37 (octal PSRAM), 43/44 (console), 48 (RGB LED)
```

> **Code-vs-doc note (2027-01-02):** `config.h` now carries `BUNO_LDR_GPIO = GPIO_NUM_10`, has no `BUNO_CAM_EN_GPIO`, and matches the pin list above. BH1750/auto-brightness removal and LDR runtime/protocol/soft-sleep implementation are done; final 240×296 display migration and real-LDR hardware calibration remain pending.

### ৫.২ Module তালিকা (`firmware_mind/main/buno/`)

| Module | কাজ | কোন milestone-এ |
|---|---|---|
| `buno_mind_board` | board class, pin, `GetAudioCodec()` / `GetDisplay()` | M0, M1 |
| `link` | ESP-B-র সাথে UART client: COBS + CRC16, heartbeat, retry, `HELLO` | M1 |
| `link_display` | XiaoZhi-র `Display` abstraction-এর সাবক্লাস: emotion/status/chat বার্তা B-কে পাঠায় (**local display নেই**) | M2 |
| `emotion_map` | XiaoZhi emotion → Buno base expression (নিচের টেবিল) | M2 |
| `mcp_tools` | `self.buno.*` tool: expression, `set_emotion` (added 2026-12-30), pose, move, env (BMP280), sensors, photo ইত্যাদি | M2 থেকে |
| `touch_talk` | B-র `EVT_TOUCH` → `ToggleChatState()` | M3 |
| `light_logic` | Pure LDR filter/hysteresis/startle cooldown/dark stages/idle soft-sleep state machine + named constants | M3 |
| `light_monitor` | ESP-A ADC1_CH9 GPIO10 sampling, serial raw/filtered logs, UART sleep/expression/twitch actions, wake hooks | M3 |
| `mood` | mood/behavior engine (§৫.৪) | M4 |
| `provider` | AI profile বদল (official ↔ নিজের server) | M5 |
| `camera` + `face` | UVC ক্যামেরা (G8), ESP-DL/ESP-WHO মুখ চেনা, `faces` partition | M6 |
| `doa` | 2-mic capture + normalized cross-correlation, left/right gaze | M7 |
| `ota_forward` | B-র firmware A দিয়ে পাঠানো | M10 |

### ৫.৩ Audio ধাপে ধাপে (ঝুঁকি কমাতে)

1. **M0 (bench only):** XiaoZhi-র stock duplex I2S codec, **১টা left mic (GPIO6)** + amp। Final/M7 design exactly দুইটি INMP441: বাম GPIO6/I2S0 ও ডান GPIO15/I2S1; `GPIO6` NOT free, NOT LDR; `GPIO16` stays `AMP_SD`।
2. **M7:** custom codec I2S1 slave আগে enable করে GPIO15 (right) capture করবে, এরপর existing I2S0 master-এর GPIO6 (left) capture চালু হবে। GPIO6-এর mono PCM stream আগের মতো AFE/wake-word/ASR-এ যাবে; দুই block-এর mean-normalized cross-correlation (±8-sample search, confidence ≥0.55) দিয়ে left/right নির্ণয় হবে। সীমার lag বা কম confidence হলে দিক `unknown`; একই দিকের দুই consecutive block না পাওয়া পর্যন্ত ESP-A `GAZE_SET` পাঠাবে না। Threshold/window provisional—synthetic stereo host test software যাচাই করে, actual mic phase, confidence ও acoustic accuracy hardware-এ tune/verify করতে হবে।
3. সুর/echo: প্রথমে half-duplex; AEC পরে চেষ্টা (`CONFIG_USE_DEVICE_AEC` **[VERIFY]**)।
4. G1 pass না হওয়া পর্যন্ত hardware DOA verified নয়; ব্যর্থ হলে GPIO6-এর mono AFE path বজায় থাকবে, gaze update বন্ধ থাকবে।

### ৫.৪ Mood/behavior engine ও emotion

- **Engine:** valence, arousal, energy, social, curiosity (০–১), ধীরে ক্ষয়, সময়ের প্রভাব, মানুষভিত্তিক পরিচিতি। ইনপুট: B-র event, wake/speech, মুখ দেখা, idle সময়, cloud-এর emotion tag। আউটপুট: `EXPR_SET`, `CLIP_PLAY`, `GAZE_SET`, `MOVE`, sound।
- **একঘেয়েমি এড়াতে:** মিলে যাওয়া clip-গুলো থেকে weighted random বাছাই, cooldown সহ (EMO-র রিভিউতে একই উত্তরের অভিযোগ আছে)।
- **XiaoZhi emotion → Buno base** (প্রাথমিক; আসল তালিকা repo থেকে মিলিয়ে নেবে **[VERIFY]**):

| XiaoZhi | Buno | | XiaoZhi | Buno |
|---|---|---|---|---|
| neutral | Neutral | | embarrassed | Embarrassed |
| happy | Happy | | surprised | Surprised |
| laughing | Laughing | | shocked | Shocked |
| funny | Mischievous | | thinking | Thinking |
| sad | Sad | | winking | Wink |
| angry | Angry | | cool | Smug |
| crying | Crying | | relaxed | Joy (low) |
| loving | Love | | confident | Proud |
| sleepy | Sleepy | | confused | Confused |
| delicious / kissy / silly | Joy / Love(low) / Mischievous | | | |

- **Device state → মুখ:** listening → Listening; server-এর জন্য অপেক্ষা → Thinking; speaking → `talking` modifier (মুখ `MOUTH_LEVEL` অনুসরণ করে); error → Confused/Offline; Wi-Fi setup মোড → B-র display-তে "setup" overlay।
- **Expression + matching sound rule:** প্রতিটা expression-এর সাথে matching sound একসাথে বাজবে/দেখাবে; `sound_id` enum append-only, কখনো renumber করা যাবে না (নতুন sound শুধু শেষে যোগ হবে)।
- **Light/idle behaviour (IMPLEMENTED 2027-01-02; LDR on ESP-A `GPIO10`, BH1750/auto-brightness removed):** constants live only in `firmware_mind/main/buno/light_logic.h` (`kLdrDarkThresholdRaw=600`, `kLdrBrightThresholdRaw=1200`, 100 ms/4× oversample/8-sample filter, 15 s startle cooldown, dark yawn 3 min, sleepy settle 3.5 s, asleep 5 min, sleep-entry delay 2.5 s, idle 12 min). Sudden light/dark → scared/startled expression + small sound + limb twitch (`MOVE TWITCH`); prolonged dark → yawn, sleepy slow-blink, gradual sleep; idle 10–15 min → display off + IMU/ToF/BMP280 quiet while touch/drop direct reads stay live; wake by `"Buno"` or top touch even in dark; soft sleep, not deep sleep. Raw/filtered serial logs every 1 s for real-room calibration (hardware pending).

### ৫.৫ AI provider (default আর option)

| Profile | কী | কখন |
|---|---|---|
| **CUSTOM** (**main/default**) | নিজের `xiaozhi-esp32-server` — আগে PC, পরে আলাদা ছোট VPS; LLM Gemini (default) / GPT switchable; বাংলা ASR Gemini/Whisper; custom voice server-এ | M0 থেকে PC-তে; **release default এটাই** |
| **OFFICIAL** (backup) | `xiaozhi.me`-র সেবা, server বসাতে হয় না; **শুধু English** | নিজের server না চললে fallback; দ্রুত smoke-test-এও চলবে |

- Server URL **runtime-এ বদলানো যায়** (NVS-এ, XiaoZhi-র provisioning/ settings দিয়ে), যাতে firmware নতুন করে flash না করেই profile বদলায়।
- **সিদ্ধান্ত (Mahadi, 2026-12-15):** main = নিজের server (Gemini/GPT), backup = official
  server English-only। এটা `docs/DECISIONS.md`-তে লেখা থাকবে।
- **Status (2026-12-31):** M5 **closed নয়**। `CUSTOM`/`OFFICIAL` switch code-এ আছে, কিন্তু server failure-এর পর official XiaoZhi-তে automatic fallback এবং auto-return — decided, **implemented নয়**। Mahadi-র নিজের server setup easiest UI-তে হবে; Docker বাধ্যতামূলক নয় (own server first, Gemini default / GPT switchable)। Smart home পরে চাওয়া হয়েছে; route এখনো unchosen (Home Assistant proposed)।

### ৫.৬ OTA ও Wi-Fi setup

- **Wi-Fi setup:** XiaoZhi-র নিজস্ব hotspot/BluFi provisioning-ই ব্যবহার হবে। **নিজের portal Phase 2-তে বানাব না**, অনেক কাজ বাঁচে। Buno-নির্দিষ্ট সেটিং (চোখের রং, ইত্যাদি) MCP tool বা পরে ছোট পেজ দিয়ে।
- **A-র OTA:** XiaoZhi-র নিজস্ব OTA, board type `buno-mind` অনুযায়ী।
- **B-র OTA:** A ডাউনলোড করে `FW_*` বার্তায় B-কে পাঠায়; B নিষ্ক্রিয় slot-এ লেখে, SHA-256 মেলায়, reboot করে, ৩০ সেকেন্ডে "healthy" না জানালে rollback।

---

## ৬. ESP-B (Body) — সফটওয়্যার

### ৬.১ `board_pins.h` (পিন plan থেকে)

```c
// ===== buno-body (ESP-B) — Buno_Pin_Diagram.md (v1.4) =====
#define DISP_SPI_HOST   SPI2_HOST
#define DISP_CS    GPIO_NUM_10   // (module-এ CS না থাকলে সংযোগ ছাড়া; final bare panel connector [VERIFY])
#define DISP_MOSI  GPIO_NUM_11
#define DISP_SCK   GPIO_NUM_12
#define DISP_DC    GPIO_NUM_13
#define DISP_RES   GPIO_NUM_14
#define DISP_BL    GPIO_NUM_21   // PWM, ট্রানজিস্টরের মাধ্যমে
#define I2C_SDA    GPIO_NUM_8    // IMU 0x68, ToF 0x29, BMP280 0x76, INA226 0x40 (BH1750 dropped)
#define I2C_SCL    GPIO_NUM_9
#define TOUCH_PIN  GPIO_NUM_16
#define DROP_FL GPIO_NUM_39
#define DROP_FR GPIO_NUM_40
#define DROP_BL GPIO_NUM_41
#define DROP_BR GPIO_NUM_42
#define SERVO_1    GPIO_NUM_15   // hip L, LEDC PWM, signal-এ 10k pull-down
#define SERVO_2    GPIO_NUM_7    // hip R
#define SERVO_3    GPIO_NUM_6    // ankle L
#define SERVO_4    GPIO_NUM_5    // ankle R
#define SERVO_EN   GPIO_NUM_2    // active high; 100k pull-down
#define LINK_UART  UART_NUM_1
#define LINK_TX    GPIO_NUM_17   // -> A.RX(18), 1k সিরিজ
#define LINK_RX    GPIO_NUM_18   // <- A.TX(17), 1k সিরিজ
#define LINK_BAUD  921600
#define A_RESET    GPIO_NUM_4    // open-drain, A-র RST-এ
// spare: 38, 47; GPIO1 reserved for headset sense (design unconfirmed; never LDR)
// Final display: bare 2.01" 240x296 ST7789P3 landscape, 15-pin FPC, no PCB behind black acrylic
// (240x240 bench module prototype only; current firmware still 240x240). FPC details [VERIFY].
// এড়াতে হবে: 0,3,45,46,35-37,43/44,48     buzzer/MQ-2 নেই (বাদ, 2026-12-15)
// Caps mandatory: bulk + decoupling on both ESP rails, servo rail, and amp.
```

### ৬.২ Module তালিকা (`firmware_body/main/`)

| Module | কাজ | Milestone |
|---|---|---|
| `link` | A-র সাথে UART server, heartbeat, `STATE_SYNC`, safe state | M1 |
| `display` + `renderer` | ST7789 `esp_lcd` (current 240×240 bench; final bare 2.01" 240×296 ST7789P3 landscape migration later), নিজস্ব ছোট renderer (গোল-আয়তক্ষেত্র, arc, লাইন), ৩০ fps, dirty-rect | M1–M2 |
| `expression` | ৩৬ base × ৩ intensity × ৫ modifier = ৫৪০; gaze, blink, breathing স্তর | M4 |
| `clips` | JSON timeline player (~১৫০ clip) | M4 |
| `idle` | নিজে নিজে পলক/ঘুম (A না থাকলেও চলে) | M2–M4 |
| `sensors` | MPU6050, VL53L0X, BMP280 (temp+pressure, humidity নেই), TTP223, ৪ bare TCRT5000L drop (প্রতিটায় 220Ω + 10kΩ resistor); BH1750 removed (ESP-A bare LDR GPIO10); soft-sleep quiet mode pauses IMU/ToF/BMP280 while direct touch/drop reads stay live | M3 |
| `servo` | 4× MG90S direct LEDC PWM on GPIO 15/7/6/5; `SERVO_EN` only during safe 320 ms startle twitch; walking gait M9 | M3/M9 |
| `reflex` | কিনারা/তোলা/পড়া/ধাক্কার সিদ্ধান্ত, **A-র অপেক্ষা ছাড়াই** | M3 |
| `power` | INA226/219, SoC, thresholds ৩০/২০/১২/৮%, `SERVO_EN`; mandatory bulk + decoupling caps on both ESP rails, servo rail, amp | M8 |
| `gait` | ৪ MG90S সরাসরি GPIO LEDC PWM (GPIO 15,7,6,5) — PCA9685 নেওয়া হচ্ছে না (Mahadi, 2026-12-15); servo 6–8টা হলে তখন যোগ হবে। নিজস্ব gait (clean-room) | M9 |
| `ota_rx` | A-র পাঠানো firmware লেখা, SHA-256, rollback | M10 |

**Renderer কেন নিজের:** ৩০ fps-এ procedural চোখ আর নিয়ন্ত্রণের জন্য সহজ ও ছোট; LVGL-এর ভারী stack লাগে না। ESP32_Faces-এর 8-point spline ধারণা নেওয়া যায়, কিন্তু **code কপি না** (GPL, §১১)।

---

## ৭. ESP-A ↔ ESP-B Link (সারসংক্ষেপ)

- UART1, **921,600 baud**, 8N1, COBS framing (শেষে `0x00`), CRC16-CCITT, max payload 1024 B। **কোনো audio এই link-এ যায় না** (কমান্ড ও event মাত্র ~৫%)।
- **সাতটা sync নিয়ম** (পিন plan ও Buno final plan §৩-এ বিস্তারিত): ১ তথ্যের একজন মালিক; ২ "চাওয়া অবস্থা" পাঠাও, প্রতি ১ সেকেন্ডে আবার; ৩ B নিজে চলতে পারে; ৪ গুরুত্বপূর্ণ event ack না হওয়া পর্যন্ত আবার পাঠানো; ৫ heartbeat + state hash, ১.৫ সেকেন্ড চুপ → B নিরাপদ অবস্থায়; ৬ lip-sync `MOUTH_LEVEL` ৩০ Hz + ঘড়ি-অফসেট; ৭ boot/version নিরাপত্তা (`HELLO`)।
- **Message তালিকা:** `HELLO, HEARTBEAT, ACK/NACK, LOG, TIME_SYNC, CONFIG_SET, REBOOT, PING/PONG, SOUND_REQ, MOUTH_LEVEL, SPEAKING_STATE, EXPR_SET, GAZE_SET, OVERLAY, BRIGHTNESS, CLIP_PLAY, MOVE, POSE, SERVO_POWER, MOTION_STATE, EVT_TOUCH, EVT_MOTION, EVT_EDGE, EVT_OBSTACLE, POWER, POWER_WARN/SHUTTING_DOWN, STATE_SYNC (9 fields incl. `sleep_mode`), ENV_REQ, ENV_DATA, SLEEP_CMD, FW_BEGIN/CHUNK/END/STATUS, IMG_BEGIN/CHUNK`। `LIGHT` removed; `BRIGHTNESS` is value-only; `MOVE TWITCH=5` is the safe startle twitch. ID ও payload `shared/protocol/protocol.yaml`-এ।
- **Reset তার:** A.GPIO2 → B.RST, B.GPIO4 → A.RST (open-drain)। ১০ সেকেন্ড চুপ থাকলে ও OTA না চলতে থাকলে অন্যজনকে reset করা যাবে।

---

## ৮. Server পরিকল্পনা (`server/`) — কোনো board-এ upload হয় না

XiaoZhi-র কথোপকথন (ASR → LLM → TTS) server-এ চলে। দুটো পথ:

| | OFFICIAL (backup, English-only) | CUSTOM (main — নিজের server) |
|---|---|---|
| কী | `xiaozhi.me` সেবা | `xinnan-tech/xiaozhi-esp32-server` (own server first; easiest UI setup, **Docker বাধ্যতামূলক নয়** Mahadi-র জন্য) |
| সেটআপ | কিছু না | আগে PC, পরে আলাদা ছোট VPS; easiest UI setup, no Docker requirement for Mahadi |
| LLM | সেবার নিজস্ব (Qwen ইত্যাদি) | OpenAI-compatible যেকোনোটা: **Gemini default, GPT switchable** |
| ASR | সেবার (English) | **বাংলার জন্য Gemini বা Whisper** (default SenseVoice-এ বাংলা নেই) — মান G3-এ মাপা হবে |
| TTS | সেবার (English) | চারটি locked reference only (`docs/voice_samples/reference/`), কোনো override নয়; OpenVoice conversion mandatory; `clone_test/` Dec 27 rejected, approval withheld; EdgeTTS Bengali audio blocked (service/IP route) — মান G3/voice decision pending |
| Vision | সেবার | VLLM (ছবি দেখে উত্তর) |
| গোপনীয়তা | তৃতীয় পক্ষের server-এ কথা যায় | নিজের নিয়ন্ত্রণ (তবে LLM/ASR/TTS API-র কাছে তো যায়) |

**G3 পরীক্ষা (M5):** ৫০টা আসল বাংলা + ইংরেজি বাক্য (শান্ত ঘর, টিভির শব্দ, ১–২ মিটার দূর) দিয়ে ASR/LLM/TTS জোড়া তুলনা: বাক্য বোঝার নির্ভুলতা ≥ ৮৫%, মাঝারি উত্তর-দেরি ≤ ৩.৫ সেকেন্ড (প্রথম শব্দ পর্যন্ত), বাংলা উচ্চারণ কেমন। Server-এর নিজের `performance_tester.py` দিয়ে প্রতিটা module-এর সময় মাপা যাবে।

**নিরাপত্তা (server-এর নিজের README-র সতর্কতা মেনে):** ডেভেলপমেন্টে শুধু ঘরের LAN-এ রাখো (public IP লাগে না)। **Lagbe-র production VPS-এ বসানো যাবে না** — আলাদা ছোট VPS (2 vCPU/2–4GB RAM-ই যথেষ্ট, ~৳600/মাস)। VPS-এ গেলে: firewall, `wss://` (TLS), device token, admin console ইন্টারনেটে খোলা না, নিয়মিত update। সম্ভব হলে VPN।
**খরচ:** Gemini-র free tier থাকলেও সীমা ও শর্ত বদলায়; অন্য API পেইড হতে পারে **[VERIFY]**। বাজেট ঠিক না হওয়া পর্যন্ত daily limit রাখো।

---

## ৯. Milestone পরিকল্পনা — কোন ধাপে কোন board-এ কোন code

> **নিয়ম:** প্রতিটা milestone-এর শেষে তুমি test করে "Test report" পাঠাবে, AI পাস/ফেল ঠিক করবে, তারপর tag। গেট (G1–G8) পাস না হলে পরের ধাপ না।

| M | লক্ষ্য | **ESP-A-তে upload** (`firmware_mind`) | **ESP-B-তে upload** (`firmware_body`) | নতুন wiring | তুমি যা test করবে | Tag |
|---|---|---|---|---|---|---|
| **M0** | কথা বলা assistant চালু | board `buno-mind`, XiaoZhi stock logic, **১ left mic (GPIO6)** (M0 bench; final two mics), CUSTOM profile (PC-তে নিজের server; smoke-test-এ OFFICIAL English backup চলবে), default wake-word single `"buno"` MultiNet `mn6_en` threshold 20, `"Hi ESP"` fallback `--wake-word hiesp` | শুধু board-test: নিজের role, MAC আর LED/serial print | A: INMP441 left + MAX98357A + speaker | "Buno"/"Hi ESP" বলো → উত্তর শোনো; hardware wake-word pending। দুই board-এর **MAC** জানাও | `mind-v0.1.0` `body-v0.0.1` |
| **M1** | দুই board কথা বলে | + `link` (HELLO/HEARTBEAT/PING), B-reset | + `link` server, display চালু (রঙের বার + স্থির চোখ) | UART cross-wire (১kΩ), দুই reset তার, display | B-র display চালু; একটা বন্ধ করলে অন্যটা "no link" দেখায়/log করে; reset তার কাজ করে | `0.2.0` (G2 শুরু) |
| **M2** | কথায় মুখ বদলায় | + `link_display`, `emotion_map`, `MOUTH_LEVEL` | + renderer v1, mapped ~২১ emotion, idle | — | কথা বলো: মুখের ভাব বদলায়, মুখ নড়ে | `0.3.0` |
| **M3** | ছোঁয়া, নাড়া, কিনারা | + `touch_talk`, sensor MCP tool, `light_logic` + `light_monitor` (LDR GPIO10, no BH1750) | + `sensors` + `reflex` (touch, IMU, ToF, BMP280, ৪ IR) + soft-sleep/display power + servo twitch | TTP223, MPU6050, VL53L0X, BMP280, ৪ bare TCRT5000L + resistor; bare LDR on ESP-A GPIO10 (`3.3V->LDR->10k->GND`) | মাথায় ছোঁয়া → শোনা শুরু; তোলা/ঝাঁকানো/উল্টানো; টেবিলের কিনারা; "তাপমাত্রা কত?"; light/dark startle + dark yawn/sleep + idle display/sensor sleep; wake by "Buno"/top touch | `0.4.0` → **এরপর "slim" commit (§৪.৩)** |
| **M4** | পুরো expression engine | + mood engine v1, sound effect | + ৩৬×৩×৫, ~১৫০ clip, lip-sync | — | বিভিন্ন মেজাজ, ২ ঘণ্টা soak | `0.5.0` |
| **M5** | বাংলা + custom voice (**G3**) — **not closed** | `provider` (CUSTOM main ↔ OFFICIAL backup) code-এ আছে; auto-fallback to official XiaoZhi after repeated failures + auto-return decided but **NOT implemented** | অপরিবর্তিত | server PC-তে (পরে VPS; easiest UI, Docker বাধ্যতামূলক নয়) | ৫০ বাক্য test, voice decision (approval withheld; clone_test rejected), profile বদল; G3 pending | `0.6.0` |
| **M6** | Camera ও face recognition (**G8**) — user request-এ deferred/skipped; DVP fallback dropped | এখন কোনো camera/face code নয়; future path USB UVC only (DVP pin-এ আঁটে না) | এখন কোনো `IMG_*` preview নয় | — | পরে camera/G8 test; এখনো pending | deferred; no tag |
| **M7** | 2-mic left/right DOA (**G1 pending**) | custom duplex codec, I2S1 slave capture, `doa`, mono GPIO6 AFE path implemented + CI-green | অপরিবর্তিত (`GAZE_SET` গ্রহণ) | GPIO6 left mic, GPIO15 right mic (NOT free, NOT LDR); GPIO5/4 clocks shared | synthetic delayed-stereo host test passed; physical capture/alignment/gaze validation pending (`docs/M7_HARDWARE_TEST.md`) | `0.8.0` planned, no tag |
| **M8** | ব্যাটারি ও পাওয়ার (**G5**) | + battery কথা | + `power` (INA, ৩০/২০/১২/৮%, shutdown) | ব্যাটারি (1S 4000–5000mAh, PCM ≥5A), IP2312-type Type-C charger, INA226, converter | ব্যাটারি নামলে সতর্কতা; ১০ বার জোর-shutdown; runtime মাপা | `0.9.0` |
| **M9** | হাঁটা (**G6 পাসের পর**) | + move MCP tool | + `gait` | ৪ MG90S (সরাসরি GPIO 15,7,6,5), SERVO_EN, আলাদা 5–6V servo rail | ৩৫০–৪০০ g dummy নিয়ে ১ মিটার হাঁটা | `0.10.0` |
| **M10** | OTA, dock, polish (**G7**) | + `ota_forward`, phrase bank, alarm, smart home (route unchosen; Home Assistant proposed) | + `ota_rx`, dock আচরণ | Coil/skateboard dock normal charging (exact Qi module unconfirmed), USB-C backup/fast | B-র update A দিয়ে; rollback; পুরো soak | **`1.0.0`** |

**Flash নিয়ম:** যে milestone-এ যে কলামে "অপরিবর্তিত" লেখা, সেই board-এ নতুন করে flash লাগবে না (তবে একই release bundle-এর protocol version মিলতে হবে)।

---

## ১০. Build, CI ও Flash — Mahadi-র জন্য ধাপে ধাপে

### CI/Release (AI বানাবে)
- GitHub Actions: প্রতিটা push-এ দুই firmware build; host-test (protocol, mood logic, clip parser, gait math) চলে; tag-এ release bundle: `buno-release-vX.Y/` = `buno-mind_vX.Y.Z.bin` + `buno-body_vX.Y.Z.bin` + `PROTOCOL_VERSION.txt` + `BOARDS.md`।
- Secret scanning চালু। কোনো key CI log-এ ছাপা হবে না।

### Flash (তুমি করবে)
1. **A আর B আলাদা করে চিনে নাও।** শুধু A-কে laptop-এ লাগাও → Device Manager-এ COM নম্বর লেখো (যেমন COM5)। তারপর B (যেমন COM6)। স্টিকারে লিখে রাখো।
2. **সবসময় "COM" লেখা USB-C port ব্যবহার করো** (CH343P চিপ; driver লাগতে পারে)। "USB" (native) port এখন flash-এর জন্য না। A-তে ক্যামেরা লাগানো থাকলে native port-এ কিছু লাগিও না।
3. **Flash করার সময় বোর্ডের পাওয়ার rail বন্ধ রাখো** (শুধু USB থেকে চলবে)।
4. **Flash পদ্ধতি (যেকোনো একটা):**
   - ওয়েব flasher (Chrome/Edge, Espressif-এর web-based tool, "custom image" মোড): ফাইল বাছো, address **`0x0`** দাও।
   - বা `esptool.py --chip esp32s3 -p COM5 -b 460800 write_flash 0x0 buno-mind_vX.Y.Z.bin`
5. board চিনতে না পারলে: **BOOT** চেপে ধরে **RST** একবার চাপো, তারপর BOOT ছাড়ো।
6. **ফার্মওয়্যার পরিবার বদলালে** (যেমন stock → Buno): আগে `esptool.py -p COM5 erase_flash`।
7. Log দেখতে COM port monitor, **115200**।
8. **A-র binary B-তে বা B-র binary A-তে দিও না** (ID guard আটকাবে, তবু সাবধান)।

### প্রথম পাওয়ার-অনের সতর্কতা (বিস্তারিত পিন plan-এ)
- পাওয়ার দেওয়ার আগে multimeter-এ **5Vin আর 3V3 পিনের মাঝে short আছে কি না** দেখো (কিছু ক্লোনে 5V পিন আসলে 3V3-র সাথে জোড়া বলে রিপোর্ট আছে)।
- **IN-OUT আর USB-OTG solder pad খোলা রাখো** (ডিফল্ট)।

---

## ১১. নিরাপত্তা, গোপনীয়তা ও license

**License (প্রতিটা নতুন dependency-র আগে `docs/LICENSES.md`-তে যাচাই):**
- XiaoZhi firmware ও server: MIT (ব্যবহার, পরিবর্তন, বাণিজ্যিকও চলে; copyright notice রাখতে হবে)।
- **GPL code কপি করব না:** ESP32_Faces (GPL), StackChan-এর SCServo library (GPL-3.0)। এগুলো থেকে শুধু ধারণা নেব, নিজের renderer/driver লিখব।
- Otto gait: `otto-robot` board code বা Otto library কপি করার আগে license **[VERIFY]**; নিরাপদ পথ = নিজস্ব gait (clean-room), শুধু গণিতের ধারণা।
- ESP-IDF, ESP-SR, ESP-DL: Espressif-এর শর্ত **[VERIFY]**, বিশেষত bundled model।
- Emoji/font asset (যেমন twemoji): attribution লাগতে পারে **[VERIFY]**।

**গোপনীয়তা:** hardware mic-mute সুইচ; শব্দ server-এ যায় শুধু wake-word/touch-এর পর; ছবি শুধু অনুরোধে; মুখের data (embedding) শুধু ESP-A-র flash-এ, "ভুলে যাও" কমান্ড; official server ব্যবহার করলে তৃতীয় পক্ষের কাছে শব্দ যায়, এটা স্পষ্ট জেনে থাকো।
**Secret:** API key কেবল server-এ। ডিভাইসে শুধু server URL/token (NVS)।

---

## ১২. Coding-এর ঝুঁকি

| ঝুঁকি | প্রভাব | সামাল |
|---|---|---|
| ESP-IDF 6.x নতুন; toolchain সমস্যা | M0 আটকে যায় | Linux/Docker/CI; `release/v6.1` branch; docs-এর workaround |
| Upstream বদলে ভাঙে | build ব্যর্থ | tag-pin, `PATCHES.md`, আমাদের code আলাদা folder-এ |
| Single-phrase `"buno"` MultiNet acoustic accuracy এখনো hardware-verify হয়নি | ভুল শনাক্ত/মিস | Implemented `mn6_en` threshold 20 + detection logging; `"Hi ESP"` fallback (`--wake-word hiesp`) ও touch-to-talk আছে; physical mics/speaker এলে tune/verify |
| বাংলা ASR/TTS মান দুর্বল | অভিজ্ঞতা খারাপ | G3-এ একাধিক provider তুলনা |
| ESP-A একসাথে wake + Wi-Fi + camera + audio টানতে পারে না | glitch | G4 test; ফ্রেম-রেট কমানো; মুখ চেনা শুধু দরকারে; শেষ ভরসা ESP32-P4 |
| XiaoZhi AFE stereo না নেওয়া | DOA implementation আটকে | AFE-তে GPIO6-এর একটি mono channel; GPIO15-এর আলাদা capture শুধু DOA-র জন্য |
| দুই board desync | ভুল মুখ/আচরণ | ৭ sync নিয়ম, G2 soak |
| ভুল board-এ ভুল firmware | pin ভুলভাবে চালানো | স্টিকার, MAC guard |
| Official server বাধা/নীতি বদল | কথোপকথন বন্ধ | CUSTOM profile প্রস্তুত রাখা |
| AI-র লেখা code hardware-এ ভাঙে | সময় নষ্ট | ছোট ধাপ, ফরম্যাটেড test report, পুরনো tag-এ ফেরা |

---

## ১৩. Plan-ফাইলে (Buno_plan / Phase 1 / Final plan / agent-নির্দেশ ফাইল) যা বদলাবে

| আগের কথা | এখন |
|---|---|
| ESP-IDF v5.x | **ESP-IDF v6.x (`release/v6.1`; XiaoZhi ≥ 6.0.1 চায়)** |
| ESP-A সরাসরি Gemini-তে Opus পাঠায় | ESP-A **XiaoZhi protocol (WebSocket)** দিয়ে server-এ; server ASR→LLM→TTS চালায় (official বা নিজের) |
| ESP-A-তে নিজস্ব portal | XiaoZhi-র নিজস্ব Wi-Fi provisioning; Buno সেটিং পরে MCP/ছোট পেজ |
| ESP-A-তে TTS chain/ cache/ phrase bank | TTS server-এ; offline phrase bank M10 (XiaoZhi assets partition) |
| conversation memory ESP-A-তে | server-এর memory (ঐচ্ছিক); মুখের নাম ESP-A-র flash-এ |
| Display RST: "কোনো পিন না" | **ESP-B GPIO14 = DISP_RES** (হার্ডওয়্যার reset), servo GPIO 15,7,6,5; B-র spare এখন: 38, 47 (GPIO1 headset sense-এর জন্য reserved; buzzer/MQ-2 বাদ) |
| Display 1.54" 240×240 সব জায়গায় | Bench 240×240 module শুধু prototype; final bare 2.01" 240×296 ST7789P3 landscape behind black acrylic (FPC details `[VERIFY]`) |
| Light sensor BH1750 ESP-B I2C + auto-brightness | **BH1750/auto-brightness code removed 2027-01-02**; bare LDR implemented on ESP-A GPIO10 ADC node (`light_logic`/`light_monitor`), no auto-brightness; hardware threshold calibration pending |
| DVP camera fallback | **Dropped** (pin-এ আঁটে না); USB UVC only; M6 deferred |
| 4-mic array / custom wake-word `[VERIFY]` | Exactly 2× INMP441 (GPIO6 left + GPIO15 right); single `"buno"` MultiNet `mn6_en` threshold 20 implemented Dec 30 |
| Wake-word / old open items | `self.buno.set_emotion` added; GPIO6 NOT free/LDR, GPIO16 stays `AMP_SD` |
| Server Docker required | Own server first, easiest UI setup, no Docker requirement for Mahadi; smart home later, route unchosen (Home Assistant proposed) |
| Charging "USB-C PD 9V open" | Coil/skateboard dock normal charging, USB-C backup/fast, exact Qi module unconfirmed; IP2312 never 9V PD |
| Voice "final pending / clone samples" | Four locked references only; `clone_test/` rejected Dec 27, approval withheld; EdgeTTS Bengali blocked |
| Body = DevKits | EMO exact size achieved (depth 64.81, height 65.6, width 72 mm); final stacked custom PCB target 64×57 mm, max 65×58 mm, corners R>=4 mm; caps mandatory |
| Phase 0a "ESP-A spike" | **M0: stock XiaoZhi ESP-A-তে** (board `buno-mind`) |
| Offline আচরণ: ESP-A নিজে conversation | conversation **server দরকার** (offline-এ শুধু reflex, expression, মুখ চেনা, alarm) |
| ক্যামেরা ব্যবহার | XiaoZhi-র vision (server VLLM) + নিজস্ব ESP-DL মুখ চেনা |
| Risk register | যোগ: XiaoZhi upstream churn, IDF 6 churn, server/API শর্ত, ভুল board flash |

---

## ১৪. খোলা সিদ্ধান্ত (তুমি ঠিক করবে)

1. ~~Release default AI profile~~ — **ঠিক হয়েছে (2026-12-15):** main নিজের server, backup official English-only।
2. ~~Server কোথায় চলবে~~ — **ঠিক হয়েছে:** আগে PC, পরে আলাদা ছোট VPS (Lagbe VPS নয়)।
3. ~~LLM~~ — **ঠিক হয়েছে:** Gemini default, GPT switchable।
4. ~~Wake-word~~ — **ঠিক হয়েছে (2026-12-30):** single-phrase English MultiNet `"buno"` (`mn6_en`, threshold 20), `"Hi ESP"` fallback, `self.buno.set_emotion`; hardware acoustic verification pending.
5. ~~ক্যামেরা~~ — **ঠিক হয়েছে:** USB UVC only; DVP fallback dropped (pin-এ আঁটে না); M6 deferred, G8 pending.
6. **ESP-B-র IMU/ToF ইত্যাদির শেষ মডেল** (MPU6050/VL53L0X বহাল)।
7. ~~BME280 বনাম SHT31~~ — **BMP280 3.3V কেনা হয়েছে (2026-12-14)**; temp+pressure, humidity নেই। Humidity পরে চাইলে SHT31/BME280 যোগ হবে।
8. **Open:** exact Qi module; ESP-B `GPIO1` headset sense design; final display FPC tail/stiffener/contact side/pin-1/connector-vs-solder `[VERIFY]`; smart-home route (Home Assistant proposed); voice approval (withheld).

---

## ১৫. সূত্র

- XiaoZhi firmware: https://github.com/78/xiaozhi-esp32 (README, MIT, IDF ≥ 6.0.1, board/feature তালিকা)
- Custom board guide: https://github.com/78/xiaozhi-esp32/blob/main/docs/custom-board.md
- XiaoZhi server: https://github.com/xinnan-tech/xiaozhi-esp32-server (সমর্থিত LLM/ASR/TTS, সতর্কতা)
- Otto robot board (DeepWiki): https://deepwiki.com/78/xiaozhi-esp32/7.5-otto-robot-control-system
- Espressif USB camera (UVC host) solution: https://docs.espressif.com/projects/esp-techpedia/en/latest/esp-friends/solution-introduction/camera/usb-camera-solution.html
- বোর্ড ক্লোনের IN-OUT / USB-OTG pad: https://mischianti.org/vcc-gnd-studio-yd-esp32-s3-devkitc-1-clone-high-resolution-pinout-and-specs/ ও https://github.com/rtek1000/YD-ESP32-23
