# Buno — Final Goal Plan

**Bot Name:** Buno
**Concept:** LivingAI EMO-র আদলে তৈরি স্মার্ট মিনি ডেস্কটপ রোবট।
**Version:** 3.4 — 2027-01-02 (LDR/light/idle soft-sleep implementation; pin map v1.4 / coding plan v2.4)। Buno এখন **দুটো ESP32-S3 N16R8 DevKitC-1** দিয়ে চলবে — **ESP-A "Mind"** (`firmware_mind`: XiaoZhi fork + `buno-mind` + `main/buno/`) আর **ESP-B "Body"** (`firmware_body`: নিজস্ব ESP-IDF project `buno-body`)। M6 camera work user request-এ deferred; G8 pending; DVP fallback dropped (USB UVC only)। Visual pin PDF v1.2 manual update pending (still stale)।

**মেইন ফাইল:** `Buno_plan.md` · **Prototype detail:** `prototype_plan_phase_1.md` · **Coding plan:** `Buno_Coding_Plan.md` · **Pin map:** `Buno_Pin_Diagram.md` ও `Buno_Pin_Diagram_Visual.pdf`
**Convention:** **[VERIFY]** = datasheet check বা bench test দরকার, টাকা খরচের আগে। **G-x** = decision gate — test পাস না করলে এগোনো যাবে না। *(estimate)* = অনুমান, মেপে যাচাই করতে হবে।
**Status:** M7 two-mic DOA software is implemented, pushed to `origin/main`, and CI green (run `50832156187` for commit `506fead`); G1 hardware verification remains pending. Text pin map v1.4/coding plan v2.4; visual PDF v1.2 requires manual update. M6 camera work is deferred and G8 remains pending (USB UVC only; DVP fallback dropped). M5 is **not closed**: CUSTOM/OFFICIAL switch exists, auto-fallback/auto-return decided but NOT implemented. Wake word single `"buno"` MultiNet `mn6_en` threshold 20 + `self.buno.set_emotion` implemented 2026-12-30; hardware acoustic test pending. Mahadi verified informal Dec 27 hardware checks (A↔B communication, display face/animation long run with no ESP restart, server communication); formal gates/soak and mic/speaker conversation remain pending. On 2027-01-02 BH1750/auto-brightness code was removed and ESP-A bare LDR `GPIO10` light/idle/soft-sleep behavior plus ESP-B soft sleep/servo twitch landed (`light_logic.h` constants; protocol `LIGHT` removed, `SLEEP_CMD`/`MOVE TWITCH`/9-field `STATE_SYNC.sleep_mode` added); real-room LDR calibration is pending hardware. Display driver is still the 240×240 bench module until the final 2.01" 240×296 migration.

---

## ০. আগের plan থেকে কী বদলালো, আর কেন

**v3-এর সিদ্ধান্ত:** Buno-তে **দুটো ESP32-S3 N16R8 DevKitC-1** থাকবে, কোনো মিনি-কম্পিউটার brain থাকবে না।
- **ESP-A "Mind" (voice + deferred vision):** Wi-Fi, cloud AI (Gemini default/GPT switchable), exactly ২ INMP441 microphone (left GPIO6/I2S0, right GPIO15/I2S1; GPIO6 NOT free/LDR, GPIO16 AMP_SD), speaker, single `"buno"` MultiNet wake-word (`mn6_en`, threshold 20; `"Hi ESP"` fallback), bare LDR on GPIO10 (BH1750/auto-brightness code removed 2027-01-02; serial raw/filtered logs; real-room calibration pending), camera/face recognition (M6 deferred; USB UVC only), mood/personality engine, অ্যালার্ম, web portal; own server first (no Docker requirement for Mahadi; smart home later, route unchosen)।
- **ESP-B "Body":** final display bare 2.01" 240×296 ST7789P3 landscape behind black acrylic (240×240 bench module prototype only) ও expression engine, touch, IMU, ToF, **BMP280** (temp+pressure; not BME280), ৪ drop sensor, servo, battery/power logic, সব reflex আর safe state; GPIO1 reserved headset sense (design unconfirmed, never LDR)। Final body EMO exact size (depth 64.81 mm, height 65.6 mm, width 72 mm) needs stacked custom PCB (DevKits will not fit; target 64×57 mm, max 65×58 mm, R>=4 mm) with mandatory bulk+decoupling caps on both ESP rails, servo rail, amp।
- দুটো board একটা UART link-এ কথা বলবে — শুধু command আর event, কোনো audio না।

**কেন:**
- EMO নিজেই মিনি-PC না। প্রকাশ্য সূত্রে unspecified SoC + সর্বোচ্চ ~1.2 TOPS NPU আর ESP32 chip-এর কথা আছে; কথোপকথন cloud-based (voice clip server-এ যায়, ChatGPT integration); Wi-Fi না থাকলে EMO-র শুধু automatic behavior থাকে (হাঁটা, edge avoidance, touch, expression, sound)। "1000+ expression" সম্ভবত designed animation clip + movement-এর combination, আর "নিজের সিদ্ধান্ত" সম্ভবত behavior engine (sensor event + mood + randomness) — এই দ্বিতীয় বাক্যটা inference, প্রকাশিত তথ্য না।
- আগের মিনি-কম্পিউটার brain প্রয়োজনের চেয়ে ভারী, গরম আর বেশি power খেত, boot হতে দশকের সেকেন্ড লাগত, storage corruption-এর ঝুঁকি ছিল, আর USB-র জন্য hub/adapter আর তৃতীয় converter লাগত। ওই chip-এ NPU আছে কিনা জানা নেই **[VERIFY]**।
- ESP32-S3 এই কাজে proven: open-source XiaoZhi project ESP32-S3-class chip-এ wake-word, Opus audio আর cloud ASR/LLM/TTS চালায়; ESP-DL/ESP-WHO on-device face detection/recognition দেয়; Espressif-এর `usb_stream` host component ESP32-S3-তে UVC camera support করে।
- এক chip-এ সবকিছু ঝুঁকিপূর্ণ: Wi-Fi/TLS, wake-word, camera আর display একই দুই core আর PSRAM bandwidth-এর জন্য লড়ে, flash write cache stall করে (display/audio glitch), আর crash বা Wi-Fi stall হলে reflex-ও থেমে যেত। দুটো chip এই সমস্যা আলাদা করে, EMO-জাতীয় robot-ও একাধিক chip ব্যবহার করে।
- মিনি-কম্পিউটার বাদ যাওয়ায় বাদ গেল: তার power converter, USB adapter/hub, OS storage card, link দিয়ে audio পাঠানোর সমস্যা, thermal/throttling সমস্যা, আর প্রায় 50 g *(estimate)*। Runtime প্রায় দ্বিগুণ হবে বলে আশা *(estimate, G5-তে মাপা হবে)*।

**এই সিদ্ধান্তের খরচ (সৎভাবে বলা):**
- সব software C/C++ (ESP-IDF), Python না। Portal, alarm, memory, game C++-এ লিখতে হবে।
- On-device face recognition-এর quality Linux-ভিত্তিক পদ্ধতির চেয়ে কম, camera-র দূরত্ব/resolution দিয়ে সীমাবদ্ধ।
- ESP32-S3-তে single-phrase `"buno"` MultiNet wake-word implemented 2026-12-30 (`mn6_en`, threshold 20) + `"Hi ESP"` fallback; physical acoustic accuracy/tuning still pending hardware verification।
- দুটো firmware project, দুটো flash; ESP-B-র update ESP-A হয়ে link দিয়ে যাবে।
- ESP-A-র একসাথে সব workload G4 gate পাস না করা পর্যন্ত unproven।

**সংক্ষিপ্ত ইতিহাস:** v1-এ mic, pin, link, runtime আর camera নিয়ে ভুল ছিল; v2/v2.1-এ সেগুলো ঠিক করে একটাই spec আর protocol আনা হয় (4-mic array, I2S0 full-duplex + I2S1 slave, reflex sensor body board-এ, PCA9685, ৫৪০ preset)। v3-তে brain-এর architecture বদলে দুটো ESP32-S3 করা হলো, BME280 যোগ ও unsafe gas-sensor design বাদ হলো, বাকি সিদ্ধান্ত অক্ষত।

---

## ১. Product Definition

**Buno** is a small desk companion that notices you, listens for its name, talks in Bangla and English, shows emotion on a bare 2.01″ 240×296 ST7789P3 landscape face behind black acrylic, reacts to touch and movement, and (later) walks on a desk without falling off.

### Buno কী করবে
- "Buno" (বুনো) ডাকলে জেগে উঠবে, speaker-এর দিকে চোখ ঘোরাবে, যে ভাষায় বলা হলো সেই ভাষায় উত্তর দেবে।
- সর্বোচ্চ ১০ জন চেনা মানুষকে চিনে নাম ধরে ডাকবে, অচেনা মানুষের নাম জিজ্ঞেস করবে।
- ৩৬ base expression (৫৪০ preset) + ~১৫০টা animation clip + মিলিয়ে শব্দ দেখাবে।
- মাথায় হাত দিলে, তুললে, ঝাঁকালে, উল্টো করলে — প্রতিটায় আলাদা reaction দেবে।
- ঘড়ি, অ্যালার্ম, টাইমার, রিমাইন্ডার, টু-ডু, Pomodoro, আবহাওয়া, সহজ গেম, smart-home on/off।
- Voice command-এ ছবি তুলবে।
- হাঁটবে, edge আর বাধা এড়াবে, Qi charging dock-এ ফিরে যাবে (পরের phase-এ)।

### Non-goals (স্পষ্টভাবে বাইরে)
- মিনি-কম্পিউটার brain। দুটো ESP32-S3-ই architecture।
- SLAM / mapping / path planning।
- Local LLM। Conversation cloud-based (EMO-ও তাই করে)।
- Offline Bangla speech recognition v1-এ (stretch goal, Phase 6)।
- Camera দিয়ে আগুন/বিপদ/গ্যাস শনাক্ত করা। Unreliable, আর Buno **safety device না**।
- Native mobile app। v1-এ ESP-A থেকে web portal (PWA পরে আসতে পারে)।
- EMO-র 248 g ওজনের সাথে মেলানো। Target ≤400 g, অনুমান ≈350 g (§৮)।

---

## ২. Unified Specification (একটাই সত্য)

| Area | Specification |
|---|---|
| Name / wake word | **Buno**। Single English MultiNet phrase `"buno"` (`mn6_en`, threshold 20) implemented 2026-12-30 + `self.buno.set_emotion`; `"Hi ESP"` built-in WakeNet fallback (`--wake-word hiesp`) ও touch-to-talk আছে। Hardware acoustic verification pending। |
| Languages | বাংলা (bn-BD) আর English। Code-switching ("Banglish") cloud model সামলাবে। |
| Body size target | EMO exact size achieved: depth **64.81 mm**, height **65.6 mm**, body width **72 mm**। Volume constraint না; **mass আর center of mass-ই constraint**। Final needs stacked custom PCB (DevKits will not fit; main PCB target 64×57 mm, max 65×58 mm, corners R>=4 mm)। |
| Mass target | ≤400 g (অনুমান ≈350 g, range 320–400 g, §৮.২)। EMO ~248 g। |
| Display | **Final: bare 2.01″ `240×296` ST7789P3, 15-pin FPC, no PCB, landscape behind black acrylic**, ESP-B-তে, non-touch, 30 fps target। Bench 1.54″ `240×240` module **prototype only**; JD9853 photo reference only, not our driver। FPC tail thickness/stiffener/contact side/pin-1/connector-vs-solder `[VERIFY]`। Current firmware still drives 240×240 bench until the final-panel migration task। |
| Expressions | **৩৬ base × ৩ intensity × ৫ modifier = ৫৪০ preset** + ~১৫০টা animation clip, সাথে runtime layer (gaze, blink, breathing)। Procedural, কোনো stored image না। ESP-B render করবে। |
| Mind (ESP-A) | ESP32-S3 N16R8 DevKitC-1 (prototype; final stacked custom PCB)। Wi-Fi, XiaoZhi WebSocket server (own server first, easiest UI setup, no Docker requirement for Mahadi; Gemini default/GPT switchable; official backup; M5 not closed — auto-fallback/auto-return NOT implemented), exactly ২ INMP441 mic, speaker (`GPIO16` stays `AMP_SD`), single `"buno"` MultiNet wake-word + `"Hi ESP"` fallback, bare LDR `GPIO10` (BH1750 dropped, no auto-brightness), camera/face recognition (M6 deferred; USB UVC only), mood engine, অ্যালার্ম। **ESP-IDF v6.x (`release/v6.1`)** (`78/xiaozhi-esp32` fork)। |
| Body (ESP-B) | দ্বিতীয় ESP32-S3 N16R8 DevKitC-1 (prototype; final stacked custom PCB)। Final bare 2.01″ 240×296 ST7789P3 landscape display (`DISP_RES` GPIO14; 240×240 bench prototype only; FPC `[VERIFY]`), touch, IMU, ToF, **BMP280** (temp+pressure), drop ×4 (bare TCRT5000L), 4 servo (সরাসরি GPIO 15/7/6/5), **INA226 (0x40)**, power logic, reflex; `GPIO1` reserved headset sense (design unconfirmed, never LDR)। Wi-Fi/BT ব্যবহার হবে না, compile-ও হবে না। **ESP-IDF v6.x (`release/v6.1`)**। |
| A↔B link | UART1, 8N1, **921,600 baud**, COBS framing, CRC16-CCITT, max payload 1024 B, heartbeat 5 Hz, 1.5 s safe-state timeout। 1 kΩ series resistor। **শুধু command/event, কোনো audio না।** |
| Audio format | **16 kHz, 16-bit, mono**, 20 ms frame। সব audio ESP-A-র ভেতরেই থাকে। |
| Microphones | Exactly 2× INMP441 **ESP-A-তে**, left GPIO6/I2S0 RX (mono AFE input) + right GPIO15/I2S1 slave RX (DOA); shared BCLK GPIO5/WS GPIO4, 16 kHz/32-bit slot. **GPIO6 NOT free and NOT LDR; GPIO16 stays `AMP_SD`; 4-mic design dropped.** Cross-correlation classifies left/right only; no 360° or angle-accuracy claim. |
| Speaker | MAX98357A + 3W 4Ω cavity speaker, ESP-A-তে (I2S0 TX)। Volume cap ~৭০%। |
| Camera | ESP-A-তে planned; M6 implementation user request-এ deferred, G8 pending. Later: USB UVC camera (720P, 120°), planning-এ 480×320; **USB UVC only, DVP fallback dropped** (pin-এ আঁটে না)। Analysis ২–৪ fps target (G4-তে যাচাই)। |
| Faces | ESP-DL/ESP-WHO detection + recognition ESP-A-তে, ≤১০ জন, embedding flash-এ। Recognition নির্ভরযোগ্য কাছাকাছি (~40–50 cm) *(estimate)*। |
| IMU | MPU6050 (GY-521) 0x68, ESP-B-তে, driver interface-এর পেছনে (BMI160 পরে বদলানো যাবে)। |
| ToF | VL53L0X 0x29, সামনের দিকে, ESP-B-তে। |
| Light sensor | **BH1750 dropped and code removed 2027-01-02; bare LDR on ESP-A `GPIO10`** (ADC1, spare, Wi-Fi-safe): `3.3V -> LDR -> GPIO10 ADC node -> 10kΩ -> GND`, top-front facing up; **no auto-brightness**। Implemented (`light_logic.h`/`light_monitor.cc`): 100 ms sample, 4× oversample, 8-sample window filter, hysteresis `<=600` dark/`>=1200` bright, 1 Hz serial raw/filtered log; sudden light/dark → scared/startled expression + small sound + limb twitch (15 s cooldown); prolonged dark → yawn (~3 min), sleepy slow-blink (~3.5 s later), asleep (~5 min), soft sleep 2.5 s later; idle 12 min (10–15 min window) → display off + IMU/ToF/BMP280 quiet while direct touch/drop reads stay live; wake by `"Buno"` or top touch even in dark; soft sleep, not deep sleep। Real-room LDR calibration pending hardware। ESP-B `GPIO1` reserved headset sense (design unconfirmed, never LDR)। |
| Environment sensor | **BMP280** 0x76, ESP-B-তে (temperature/pressure, humidity নেই; forced/sleep mode, ESP-A-র request-এ)। |
| Touch | TTP223 module, মাথায়, ESP-B-তে (native touch পরে experiment)। |
| Drop sensors | 4× bare **TCRT5000L** (+ 220Ω LED ও 10kΩ collector resistor), digital, ESP-B-তে। কালো/চকচকে desk-এ যাচাই করতে হবে (§৮)। |
| Servos | **4× MG90S metal-gear micro servo + 2 spare**, সরাসরি ESP-B GPIO **15, 7, 6, 5** থেকে LEDC PWM-এ (PCA9685 নেওয়া হচ্ছে না; ৬–৮ servo হলে তখন যোগ হবে)। SG92R শুধু হালকা ধাক্কা-খায়-না অংশে। |
| Power gauge | **INA226** monitor **0x40**, ≤20 mΩ shunt, ESP-B I2C-তে — **primary gauge**। |
| RTC | Optional DS3231, ESP-A-র I2C-তে (0x68)। |
| Battery | 1S Li-ion/LiPo, protection board সহ, **4000–5000 mAh**, PCM ≥5A। |
| Runtime | 4000 mAh-তে ~৩.৫ ঘণ্টা, 5000 mAh-তে ~৪.৪ ঘণ্টা typical *(estimate, G5-তে মাপা হবে)*। |
| Charging | **Coil/skateboard dock is normal charging; USB-C is backup/fast; exact Qi module unconfirmed (not plain 5W final)**। **IP2312 (5V input only, কখনো 9V PD নয়!)**, power-path নেই, তাই dock-sleep load ≤ ~1W রাখবে। **Capacitors mandatory:** bulk + decoupling on both ESP rails, servo rail, and amp (brownout prevention)। |
| Cloud | **Main:** নিজের `xiaozhi-esp32-server` (**own server first, easiest UI setup, no Docker requirement for Mahadi**; Gemini default / GPT switchable; বাংলা ASR/TTS; voice only four locked reference files, `clone_test/` rejected Dec 27, approval withheld; EdgeTTS Bengali blocked); **Backup:** `xiaozhi.me` (English-only)। M5 not closed (auto-fallback/auto-return NOT implemented)। Smart home wanted later, route unchosen (Home Assistant proposed)। XiaoZhi hotspot/BluFi provisioning। |
| Firmware | দুটো **ESP-IDF v6.x (`release/v6.1`)** project (`firmware_mind/`, `firmware_body/`), shared protocol (`shared/protocol/protocol.yaml`), dual OTA partition দুটোতেই। Python শুধু host tool ও server-এ। |
| Local LLM | নেই। |

---

## ৩. Architecture

```
                 ┌──────────────── Cloud (optional) ────────────────┐
                 │ Gemini (audio→text + chat) · TTS · weather · MQTT │
                 └───────────────────────▲───────────────────────────┘
                                         │ Wi-Fi (শুধু ESP-A)
┌──────────────────── ESP-A "MIND" — ESP32-S3 ───────────────────────────┐
│ mood/behavior engine · skills (alarm, games, smart home) · memory     │
│ wake-word · 2-mic left/right DOA · cloud client · TTS cache · phrase │
│ camera · face detect/recognize · photo · portal · OTA (A + B forward) │
│ USB host ── UVC camera    I2C ── optional DS3231                      │
└───────────────────────────────────────────────────│───────────────────┘
                                                    │ UART1 921,600 baud
                                                    │ command/event শুধু
                                                    │ (কোনো audio না)
┌───────────────────────────────────────────────────▼───────────────────┐
│ ESP-B "BODY" — ESP32-S3                                                │
│ core 0: link + reflex + sensors                                        │
│ core 1: display render (30 fps) + gait/servo + power logic             │
│ I2C: IMU · ToF · light · BMP280 · INA226                                │
│ GPIO: touch · 4× drop · 4 servo (15/7/6/5) · SERVO_EN                   │
│       display SPI                                                      │
└────────────────────────────────────────────────────────────────────────┘
```

### Design rules
1. **Reflex ESP-B-তে।** যা Buno-কে বাঁচাতে পারে (edge, lift, fall, stall, brownout) — সেটা ESP-B-ই সিদ্ধান্ত নেবে, ESP-A-র উত্তরের অপেক্ষা করবে না।
2. **ESP-A বলবে *কী*, ESP-B বলবে *কীভাবে*।** ESP-A বলবে "খুশি হও, বামে তাকাও, সামনে হাঁটো"; ESP-B pixel আঁকবে, gait-এর timing করবে, servo চালাবে।
3. **প্রতিটা link-এ heartbeat আর safe default আছে।** ESP-B: ESP-A ১.৫ সেকেন্ড চুপ → safe state। ESP-A: ESP-B ৩ সেকেন্ড চুপ → log, `HELLO` retry, তারপর EN line pulse।
4. **একটাই protocol definition** (`shared/protocol.yaml`) থেকে দুটো বোর্ডের C header generate হবে (§১০, §১১)।
5. **Cloud optional।** Offline-এ Buno gracefully degrade করবে (নিচের table)।
6. **আগে মাপো, তারপর commit করো।** Power, DOA, link, Bangla accuracy, gait, Qi, camera — প্রতিটার gate আছে (§১৩)।
7. **Test ছাড়া কোনো feature build-এ ঢুকবে না।**

### Two-board synchronization (সাতটা নিয়ম)
1. **প্রতিটা state-এর একজনই মালিক।** ESP-A mind state-এর মালিক (mood, speech, কী দেখাবে/বলবে)। ESP-B body state-এর মালিক (sensor, display, servo, power)। কেউ অন্যের state লেখে না।
2. **Level-triggered command, edge-triggered না।** ESP-A desired state (`EXPR_SET`, `GAZE_SET`, …) বদলালে পাঠায় **আর** অন্তত প্রতি ১ সেকেন্ডে repeat করে। হারানো frame নিজে সেরে যায়।
3. **ESP-B স্বয়ংসম্পূর্ণ।** ESP-A না থাকলে বা চুপ থাকলে ESP-B blink, saccade, breathing চালিয়ে যায় আর নিজে ঘুমিয়ে পড়ে; display কখনো ESP-A-র অপেক্ষায় freeze হবে না।
4. **গুরুত্বপূর্ণ event acknowledge হয়।** ESP-B unacknowledged event (touch, edge, fall, gas, low battery) সর্বোচ্চ N বার আবার পাঠায়। ESP-B-র reflex action কখনো ack-এর অপেক্ষা করে না।
5. **Heartbeat with state hash।** দুজনেই 5 Hz-এ `HEARTBEAT` পাঠায়। ESP-B তার বর্তমানে applied desired state-এর CRC16 hash দেয়। ESP-A-র hash-এর সাথে ২ heartbeat-এর বেশি সময় mismatch হলে ESP-A `STATE_SYNC` (পুরো desired-state dump) পাঠায়। ১.৫ সেকেন্ড নীরবতা → ESP-B safe state; ESP-B ৩ সেকেন্ড নীরব → ESP-A log করে, `HELLO` retry করে, ESP-B তবু চুপ থাকলে EN line pulse করে। ESP-B ESP-A-কে reset করতে পারবে শুধু ESP-A >১০ সেকেন্ড নীরব থাকলে আর কোনো OTA না চললে।
6. **Lip-sync আর timing।** ESP-A audio বাজায় আর বাজানো sample-এর RMS envelope হিসাব করে; `MOUTH_LEVEL` (u8 level + u16 ms timestamp) 30 Hz-এ পাঠায়। ESP-B `PING/PONG` offset estimate (প্রতি ৫ সেকেন্ডে) দিয়ে ESP-A-র clock map করে আর ~100 ms-এর পুরনো frame ফেলে দেয়। Audio–mouth offset লক্ষ্য ≤ ~50 ms (G2-তে মাপা হবে)।
7. **Boot আর version safety।** যেকোনো board আগে boot হতে পারে; কেউ কারো জন্য আটকে থাকবে না। `HELLO`-তে protocol major.minor আর firmware version থাকে। Major mismatch হলে ESP-B standalone থাকে আর "update needed" icon দেখায়।

Link: UART1, 8N1, **921,600 baud**, COBS framing (`0x00` দিয়ে শেষ), CRC16-CCITT, max payload 1024 B। Traffic শুধু control আর event (< ~5 KB/s, capacity-র ~5%)। **এই link-এ কোনো audio নেই।** Sound ESP-A বাজায়; ESP-B reflex-এ `SOUND_REQ` পাঠায়।

### Offline behavior

| Offline-এ চলে | Internet লাগবে |
|---|---|
| Wake-word, DOA, শব্দের দিকে তাকানো | বাংলা speech understanding, খোলামেলা conversation |
| Expression, sound, idle behavior, touch/motion reaction | Weather, news, general knowledge |
| Face recognition, নাম ধরে ডাকা | নতুন বাক্যের fresh TTS (cache hit চলবে) |
| Clock, alarm, timer (optional DS3231), to-do | Cloud vision ("এটা কী?") |
| Phrase bank, optional English fixed command | OTA download |
| হাঁটা, edge/obstacle avoidance, docking | |
| Local network-এ smart-home (MQTT/HTTP) | |

---

## ৪. Hardware

### ৪.১ Bill of Materials

দাম শুধু যাচাই করা দাম (BDT, অর্ডারের আগে যাচাই করবে)। বাকিগুলো "যাচাই করা হয়নি"।

| Qty | Part | Board | Notes | Status |
|---|---|---|---|---|
| 1 | ESP32-S3 N16R8 DevKitC-1 | ESP-A | Prototype only; final uses stacked custom PCB (DevKits will not fit)। | Have |
| 1 | দ্বিতীয় ESP32-S3 N16R8 DevKitC-1 | ESP-B | Prototype only; final uses stacked custom PCB। | Buy |
| 2 | INMP441 I2S mic | ESP-A I2S | ৳230 each (মোট ৳460); exactly 2 (left GPIO6/I2S0, right GPIO15/I2S1); 4-mic dropped। | Buy |
| 1 | MAX98357A amp | ESP-A I2S | ৳210; `GPIO16` stays `AMP_SD`; mandatory bulk+decoupling caps। | Buy |
| 1 | 3W 4Ω cavity speaker | ESP-A amp | ৳85 | Buy |
| 1 | USB UVC camera (720P, 120°) | ESP-A USB host | হাতে আছে; M6 deferred, G8 gate-এ যাচাই; USB UVC only। | Have |
| 1 | ~~USB-A female breakout / DVP fallback~~ | ESP-A | **Dropped (2026-12-31)**; camera সরাসরি ESP-A-র `'USB'` Type-C port-এ, DVP pin-এ আঁটে না। | — |
| 1 | Camera load switch (optional) | ESP-A | `CAM_EN` placeholder only; DVP fallback dropped। | — |
| 1 | DS3231 RTC module (optional) | ESP-A I2C | Offline alarm/time। দাম যাচাই করা হয়নি। | Buy |
| 1 | SD module (optional) | ESP-A | Photo/phrase bank-এর জন্য। দাম যাচাই করা হয়নি। | Buy |
| 1 | 1.54″ IPS 240×240 ST7789 bench module | ESP-B SPI | **Prototype only** (৳495); final bare 2.01″ 240×296 ST7789P3 landscape, 15-pin FPC, no PCB (FPC details `[VERIFY]`)। | Buy |
| 1 | GY-521 MPU6050 | ESP-B I2C | ৳229 (clone, shake/lift-এর জন্য ঠিক) | Buy |
| 1 | TTP223 touch module | ESP-B | ৳20 | Buy |
| 1 | **BMP280** module (3.3 V) | ESP-B I2C | 0x76, temperature/pressure (humidity নেই)। | Have |
| 1 | VL53L0X ToF breakout | ESP-B I2C | সামনের বাধা। দাম যাচাই হয়নি। | Buy |
| 1 | ~~BH1750 light sensor~~ | — | **Dropped 2026-12-31; code removed 2027-01-02**; final bare LDR on ESP-A `GPIO10` (3.3V→LDR→GPIO10→10kΩ→GND, top-front facing up), no auto-brightness। | — |
| 1 | Bare LDR + 10 kΩ resistor (final light sensor) | ESP-A GPIO10 | top-front facing up; top-front light-facing surface। | Buy |
| 1 | ESP-B GPIO1 headset-sense circuit | ESP-B GPIO1 | Reserved for headset sense; design/circuit **unconfirmed**; never LDR। | Later |
| 4 | Bare **TCRT5000L** drop/cliff sensor (+ 4× 220Ω + 4× 10kΩ resistor) | ESP-B | Desk surface-এ আগে test করবে। | Have |
| — | ~~PCA9685 16-ch servo driver~~ | — | **নেওয়া হচ্ছে না** — ৪ servo সরাসরি ESP-B GPIO 15/7/6/5-এ (৬–৮ servo হলে পরে যোগ হবে)। | — |
| 4+2 | MG90S metal-gear micro servo (+ horn/screw) | ESP-B GPIO 15/7/6/5 | ৪টা + ২ spare। Torque G6 ballast test-এ যাচাই। দাম যাচাই হয়নি। | Buy |
| 1 | **INA226** module, ≤20 mΩ shunt | ESP-B I2C | Default address **0x40** (PCA9685 না থাকায় সরানোর দরকার নেই)। | Have |
| 1 | 1S Li-ion/LiPo 4000–5000 mAh, protection (PCM) + NTC | Power | Continuous rating ≥5A। দাম যাচাই হয়নি। | Later |
| 1 | **IP2312** charger module (5V in, 1.5–2.1A, NTC) | Power | শুধু 5V input (PD নয়!)। দাম যাচাই হয়নি। | Later |
| 2 | Boost converter (logic 5V ≥2.5A, servo 5–6V ≥3A) | Power | §৯.৩ দেখো। দাম যাচাই হয়নি। | Later |
| 1 | High-side load switch (AO3401 P-FET + 2N7002 N-FET), servo rail-এর জন্য | Power | `SERVO_EN` (GPIO2) দিয়ে চালাবে। দাম যাচাই হয়নি। | Later |
| 1 | Qi receiver + coil, Qi transmitter board/coil (exact module unconfirmed) | Dock | Coil/skateboard dock normal charging; USB-C backup/fast; not plain 5W final। Dock passive (কোনো microcontroller নেই)। | Later |
| — | **Mandatory capacitors:** bulk + decoupling on both ESP rails, servo rail, amp (brownout prevention) | Power | Plus 470–1000 µF + 100 µF amp cap; battery rail mandatory। | Buy |
| 1 | Slide switch (mic hard-mute), polyfuse, 1 kΩ resistor, 33 Ω resistor, magnet, wire | — | দাম যাচাই করা হয়নি। | Buy |
| 1 | 3.3V USB-UART adapter | Dev | ESP-A flash/log-এর জন্য। দাম যাচাই করা হয়নি। | Buy |
| — | 3D-printed body, পা, dock | — | সাদা PLA, touch pad-এর উপর ১–২ mm; touch/antenna-র কাছে metal নেই। | Later |

### ৪.২ Pin Map — দুটো বোর্ড (text map v1.4; visual PDF v1.2 manual update pending)

> **2027-01-02 code-vs-doc note:** `config.h` now defines `BUNO_LDR_GPIO = GPIO_NUM_10` and has removed `BUNO_CAM_EN_GPIO`; ESP-A LDR filter/light/idle/soft-sleep logic is implemented (`firmware_mind/main/buno/light_logic.h`, `light_monitor.cc`); ESP-B no longer probes BH1750 and `board_pins.h` records GPIO1 as reserved headset sense. Display driver still drives 240×240 bench until the final-panel migration task; visual PDF remains v1.2 pending manual regeneration.

দুটো বোর্ডেই এড়াবে: GPIO 0 (BOOT), 3, 45, 46 (strapping), 35–37 (octal PSRAM), 43/44 (UART0 console/CH343P `'COM'`), 48 (on-board RGB LED)। Buzzer ও MQ-2 নেই।

**ESP-B "Body" pin map:**

| GPIO | Function | Note |
|---|---|---|
| 10 | Display CS | module-এ CS না থাকলে খালি |
| 11 | Display MOSI | |
| 12 | Display SCK | 40 MHz প্রথমে, পরে 80 MHz চেষ্টা |
| 13 | Display DC | |
| 14 | Display RES | hardware reset |
| 21 | Display backlight | LEDC PWM, NPN transistor (BC547) + 1kΩ হয়ে |
| 8 / 9 | I2C SDA / SCL | MPU6050 0x68 · VL53L0X 0x29 · **BMP280 0x76** · **INA226 0x40**। 400 kHz; পুরো bus-এ এক জোড়া 4.7 kΩ pull-up। BH1750 0x23 dropped and code removed (no probe) |
| 16 | Touch (TTP223 OUT) | |
| 39 / 40 / 41 / 42 | Drop sensor FL / FR / BL / BR | ৪ bare TCRT5000L (220Ω + 10kΩ)। debug USB-Serial/JTAG-এ GPIO 19/20 ফ্রি |
| 15 / 7 / 6 / 5 | SERVO_1..4 (hip L, hip R, ankle L, ankle R) | সরাসরি LEDC PWM, প্রতিটায় 10 kΩ pull-down |
| 2 | SERVO_EN | active high, servo-rail P-FET/N-FET switch-এ; 100 kΩ pull-down |
| 17 / 18 | UART1 TX / RX → ESP-A-র link | 1 kΩ series resistor |
| 4 | A_RESET | open-drain output, ESP-A-র RST pin-এ (ESP-A hard reset) |
| 1 | **reserved headset sense** | design/circuit unconfirmed; **never LDR** |
| 38, 47 | **spare** | |

**ESP-A "Mind" pin map:**

| GPIO | Function | Note |
|---|---|---|
| 5 | I2S BCLK | I2S0 master output; I2S1 slave-এর input হিসেবেও routed |
| 4 | I2S WS | একই |
| 6 | I2S0 DIN (RX) | বাম mic (L/R=GND), mono AFE input |
| 15 | I2S1 DIN (RX, slave) | ডান mic (L/R=GND), DOA input |
| 7 | I2S0 DOUT (TX) | MAX98357A DIN (একই I2S0 port: full duplex) |
| 16 | AMP_SD | amp on/mute (high=on, low=mute) |
| 17 / 18 | UART1 TX / RX → ESP-B-র link | 1 kΩ series resistor |
| 8 / 9 | I2C SDA / SCL | optional DS3231 RTC (0x68) only; DVP fallback dropped |
| 1 | MIC_MUTE_SENSE | hardware DPDT mic-mute switch পড়বে (internal pull-up) |
| 2 | B_RESET | open-drain output, ESP-B-র RST pin-এ |
| 19 / 20 | USB D− / D+ | UVC camera (USB UVC only; DVP fallback dropped) সরাসরি বোর্ডের নিজস্ব `'USB'` Type-C port-এ (header 19/20-এ তার না)। **ESP-A-তে `USB-OTG` pad CLOSE**, `IN-OUT` OPEN, power `'COM'` port pigtail দিয়ে। Flash/log `'COM'` port দিয়ে। M6 deferred |
| 10 | **LDR ADC node** | implemented bare LDR: `3.3V -> LDR -> GPIO10 -> 10kΩ -> GND`, top-front facing up; BH1750/auto-brightness code removed; `BUNO_LDR_GPIO = GPIO_NUM_10`; **GPIO6 NOT free/LDR, GPIO16 stays `AMP_SD`** |
| 11–14, 21, 38–42, 47 | spare | DVP fallback dropped, আর reserved নয়; `BUNO_CAM_EN_GPIO` removed, GPIO14 spare |

### ৪.৩ A↔B Link ও Reset Wiring
- Cross-wiring: A.TX(17) → B.RX(18), A.RX(18) ← B.TX(17), common GND, তার < 15 cm, GND-র সাথে twisted, দুই লাইনেই 1 kΩ series resistor।
- Reset line: ESP-A GPIO 2 (B_RESET) open-drain → ESP-B RST; ESP-B GPIO 4 (A_RESET) open-drain → ESP-A RST। কে কখন reset করতে পারবে সেটা sync rule 5-এ ঠিক করা।
- Camera: ESP-A native `'USB'` Type-C port (`USB-OTG` pad CLOSE, `IN-OUT` OPEN, power `'COM'` port pigtail দিয়ে) → Type-C cable → UVC camera (USB UVC only; DVP fallback dropped; M6 deferred)। ESP-A flash/log `'COM'` port দিয়ে।

### ৪.৪ Wiring Notes
- **Mic (ESP-A):** exactly 2× INMP441; `GPIO6` NOT free and NOT the LDR pin, `GPIO16` stays `AMP_SD`; 4-mic design dropped। 3.3V, BCLK/WS short, equal-length run (star, <10 cm), shell-এ ছোট gasket দিয়ে seal, mic pair-এর মধ্যে কমপক্ষে 5 cm দূরত্ব, speaker আর servo থেকে দূরে। Left mic GPIO6/I2S0 এবং right mic GPIO15/I2S1; আলাদা DIN, উভয়ই mono left slot, Standard Philips I2S, 32-bit slot, 24-bit data left-justified।
- **LDR (ESP-A GPIO10, final; implemented 2027-01-02):** `3.3V -> LDR -> GPIO10 ADC node -> 10kΩ -> GND`; spare ADC1, Wi-Fi-safe; top-front facing up। **BH1750/auto-brightness code removed; no auto-brightness**; `light_logic.h` defines all thresholds/timers and `light_monitor.cc` logs raw/filtered ADC values every 1 s; real-room calibration pending hardware। ESP-B `GPIO1` is reserved for headset sense (design unconfirmed), never LDR।
- **Amp (ESP-A):** 5V supply, module-এ 100 µF + 100 nF, short wire। GAIN open (9 dB)। Speaker sealed back-volume-এ, mic থেকে দূরে।
- **BMP280 (ESP-B):** 3.3 V I2C module, address 0x76 (CSB → 3V3, SDO → GND)। Temp+pressure (humidity নেই)। Sleep/forced mode ব্যবহার করবে, vent ও thermally isolated mount রাখবে।
- **Servo (ESP-B):** নিজের 5–6V converter, নিজের switch (`SERVO_EN` GPIO2), servo V+-এ 1000 µF bulk cap, প্রতিটা signal-এ 10 kΩ pull-down → GND (boot twitch আটকাতে)। Star ground battery negative-এ।
- **I2C address map (ESP-B bus):** 0x29 VL53L0X · **0x40 INA226** · 0x68 MPU6050 · **0x76 BMP280** (PCA9685 না থাকায় INA 0x40-তেই থাকে; পুরো bus-এ এক জোড়া 4.7 kΩ pull-up)। BH1750 0x23 dropped and code removed (no probe)। ESP-A bus-এ optional DS3231 (0x68)।
- **3.3V budget/rails:** দুটো DevKit-এর LDO থেকে mic, IMU, ToF, INA, touch, display logic/backlight (final bare panel) — no PCA logic, no BH1750। **Mandatory bulk + decoupling capacitors on both ESP rails, servo rail, and amp** (brownout prevention)। **[VERIFY]** meter দিয়ে দুটো বোর্ডেরই 3.3V load মাপবে।

---

## ৫. Audio ও Voice Pipeline (ESP-A)

### ৫.১ Capture on ESP-A
- **I2S0 (master):** BCLK 5, WS 4, RX DIN 6 (বাম mic), TX DOUT 7 (amp)। এক port, full-duplex।
- **I2S1 (slave):** RX DIN 15 (ডান mic), BCLK/WS একই pin GPIO matrix দিয়ে নেবে।
- **Start order:** আগে I2S1 slave চালু, তারপর I2S0 master — দুটো একই প্রথম WS edge দেখবে। **[VERIFY]**
- GPIO6-এর 16 kHz mono s16 stream XiaoZhi AFE/wake-word/ASR-এ যাবে। GPIO15-এর parallel mono stream cross-correlation-এর জন্য ব্যবহৃত হবে। I2S1 আগে enable, তারপর I2S0 master; actual alignment ও left/right classification G1 hardware test-এ যাচাই হবে।
- **M6 camera/face work deferred** (user request); camera implementation ও G8 validation পরে হবে। কোনো G8 pass দাবি নয়।
- Sample rate 16 kHz, 32-bit slot, mono s16। **Gate G1:** calibration-এর পর ≤1 sample misalignment; DOA ±30° (≥৮/১০ trial); ৩০ মিনিট glitch ছাড়া। G1 fail করলে fallback: ২ mic + camera/IMU দিয়ে সামনে-পেছনে বোঝা, বা ES7210 4-channel TDM ADC + analog mic **[VERIFY]**।

### ৫.২ Processing on ESP-A
1. DC removal আর 100 Hz high-pass, per channel।
2. VAD / AFE (ESP-SR) — wake-word আর endpointing-এর জন্য।
3. **DOA:** exactly দুইটি INMP441 (left GPIO6/I2S0, right GPIO15/I2S1) দিয়ে normalized cross-correlation left/right direction + confidence (কোনো 4-mic array বা GCC-PHAT azimuth দাবি নয়)। ESP-A নিজেই DOA থেকে `GAZE_SET` বানিয়ে ESP-B-কে পাঠাবে — DOA link message হিসেবে যাবে না। Target ±30° (G1)।
4. Uplink mix: GPIO6-এর mono stream (AFE input); right channel শুধু left/right DOA/gaze-এর জন্য।

### ৫.৩ Transport — Link-এ কোনো Audio নেই
Audio ESP-A-র ভেতরেই থাকে: mic capture, cloud upload, TTS playback — সব ESP-A-তে। A↔B link-এ শুধু command/event যায় (§১০)। তাই audio bandwidth, flow control বা link latency নিয়ে কোনো হিসাবই লাগে না।

### ৫.৪ Wake-word ও Endpointing (ESP-A — implemented 2026-12-30)
- **Implemented:** single English MultiNet phrase `"buno"` (display `"Buno"`, language `"en"`, threshold `20` / 0.2), `mn6_en`, with selected/fallback model and detection score logging; board-scoped defaults in `buno-mind`. `self.buno.set_emotion` MCP tool was also added (`eb4c8c8e`, `ea0ca1d9`, recorded `977740e4`); CI-green।
- **Fallback:** `"Hi ESP"` built-in WakeNet remains selectable via `--wake-word hiesp` (or `disabled`); touch-to-talk (`EVT_TOUCH`) also remains। No current-plan `[VERIFY]`/Hey/Hello Buno wording।
- Endpointing: VAD দিয়ে ~700 ms silence-এর পর utterance শেষ, সর্বোচ্চ 15 s।
- Wake-এ ESP-A ESP-B-কে `EXPR_SET attentive` আর DOA থেকে `GAZE_SET` পাঠাবে।
- **Hardware verification pending:** physical INMP441 mics/speaker had not arrived; target ≥৯০% (১ m, শান্ত ঘর), false accept ≤১/hour, tune threshold from serial logs।

### ৫.৫ Understanding (Cloud)
- **Default (এক call):** Opus-encoded utterance Gemini-তে পাঠাবে, persona prompt সহ; structured JSON ফিরবে (Appendix A) — transcript, language, reply, emotion tag, action। এক hop-এ latency কম থাকে, Bangla/English code-switching সামলায়।
- **Fallback:** cloud STT (Google Cloud Speech-to-Text, bn-BD / en-US), তারপর text LLM-এ।
- **Gate G3:** ৫০টা আসল Bangla + English utterance দুটো cloud path-এ। বেছে নেওয়া path-এ intent accuracy ≥৮৫% লাগবে; end-to-end latency মাপা হবে।
- API key portal-এ দেওয়া হবে, NVS-এ থাকবে। Key ধরে রাখা ছোট relay (যেমন cloud function) optional পরের improvement। Wake-word/touch-এর আগের audio কখনো cloud-এ যাবে না। Quota guard: দৈনিক counter, শেষ হলে local reply। Free-tier limit আর data-use term প্রায়ই বদলায় — **[VERIFY]** নির্ভর করার আগে।

### ৫.৬ Speech Output (TTS Chain — সব Cloud)
1. **Cache:** text+voice-এর hash → Opus, flash/SD-তে।
2. **Bangla voice (locked references):** only the four locked reference files in `docs/voice_samples/reference/`; no override। `clone_test/` was rejected 2026-12-27 as unlike the references; voice approval is withheld। EdgeTTS Bengali audio is currently blocked (service/IP route); GPT-SoVITS remains non-Bangla; OpenVoice conversion required for candidate output। Do not delete the references or voice README। **[VERIFY]** final voice approval on G3।
3. **English:** একই cloud chain (character এক রাখার জন্য)।
4. **Offline phrase bank:** ~60–150 Bangla/English phrase আর number/time clip, একবার synthesize করে **Opus/ADPCM**-এ flash বা SD-তে (raw 16 kHz PCM অনেক বড় হবে)।

### ৫.৭ Local Fast Paths (Cloud ছাড়া)
- Wake-word, touch, portal button।
- Phrase bank থেকে offline উত্তর।
- Optional কয়েকটা fixed English command ESP-SR MultiNet দিয়ে **[VERIFY]**।
- Offline Bangla command: Phase 6 stretch goal, plan না।

### ৫.৮ Echo ও Barge-in
- **v1 half-duplex:** Buno কথা বলার সময় mic uplink pause থাকবে। **মাথায় touch করলে speech interrupt হবে।**
- **v2:** speaker reference দিয়ে AEC চেষ্টা করবে (ESP-SR AFE; multi-mic support **[VERIFY]**)।

### ৫.৯ Latency Budget (প্রথম audio পর্যন্ত target ≤৩.৫ s median)

| ধাপ | সময় |
|---|---|
| Wake detect | ~0.3 s |
| End-of-speech wait | ~0.7 s |
| Encode + upload | ~0.3 s |
| Cloud understanding | 1.0–1.8 s |
| প্রথম TTS chunk | 0.5–0.8 s |
| Link + playback start | ~0 s (audio ESP-A-তেই বাজে) |
| **মোট** | **~2.8–3.9 s** |

Wait-টা ঢাকবে: "thinking" দেখাবে আর 0.5 s পর ছোট chirp বাজাবে।

### ৫.১০ Conversation Memory
ESP-A-তে NVS/LittleFS: চেনা মানুষ (নাম, পছন্দ), সাম্প্রতিক turn, reminder। LLM-কে শুধু শেষ ~৬ turn + ছোট profile পাঠাবে। "Forget X / forget everything" থাকতেই হবে।

---

## ৬. Vision (ESP-A)

### ৬.১ Camera সিদ্ধান্ত (Gate G8)
- হাতে থাকা camera: **USB Type-C UVC camera** (AliExpress listing "ESP32 Camera Module 720P HD with 120-Degree Wide-Angle Lens", output YUV/MJPEG, 1280×720 বা 480×320, FOV 120°, working distance 5–20 cm, 3.3–5 V)। এর chip আর full-speed support নিশ্চিত না।
- Espressif-এর ESP32-S3 UVC host driver-এর শর্ত: **USB 1.1 full-speed compatible camera, MJPEG output, isochronous endpoint max packet ≤ 512, bandwidth < 4 Mbps (iso) / < 8.8 Mbps (bulk)**; প্রকাশিত example-এ 800×480@15 fps (bulk) বা 480×320@15 fps (iso) পর্যন্ত পাওয়া গেছে। Planning-এ **480×320** ধরতে হবে; 720p bonus।
- 120° lens-এ 480 px width-এ মুখ ছোট হয়ে যায় *(estimate)*: মুখ ≈ 85 px @30 cm, ≈ 50 px @50 cm, ≈ 25 px @1 m। তাই face *detection* আর gaze following দূর থেকে চলবে; face *recognition* নির্ভরযোগ্য শুধু কাছাকাছি (~40–50 cm)।
- **Gate G8:** (1) Espressif-এর `usb_camera_lcd_display` example দিয়ে ESP32-S3-তে enumerate; (2) স্থির 480×320 MJPEG ≥10–15 fps, ১০ মিনিট; (3) ৩ জনের recognition test 40/60/80 cm-এ (লক্ষ্য ≥৯০% @40 cm, ≥৭০% @60 cm)।
- **Decision rule (2026-12-31):** **USB UVC only; DVP fallback dropped** (does not fit the final pin map)। M6 camera work is deferred; G8 remains pending। G8 (1)–(2) fail → defer camera rather than switch to DVP; (3) fail → limit recognition expectations (detection/gaze only)।
- Build-এর আগে bench test: PC-তে camera check (Linux-এ `lsusb -v` বা Windows-এ USB Device Tree Viewer) — MJPEG আর ছোট-packet alternate setting আছে কিনা।
- ~~OV2640 DVP fallback~~ **superseded/dropped 2026-12-31**; final pin map reserves GPIO10 for LDR, so DVP no longer fits।

### ৬.২ Face Recognition (ESP-A)
- **Pipeline:** ESP-DL/ESP-WHO detection + recognition, সর্বোচ্চ ১০ জন, embedding flash-এ store, enrollment voice-এ নাম + ৫–১০টা capture, "forget X / forget everything"।
- **Greeting rule:** চেনা মানুষ → নাম ধরে ডাকা (প্রতি জনে ৩০ মিনিট cooldown)। অচেনা → নাম জিজ্ঞেস করা।
- **Gaze:** সবচেয়ে বড় বা সবচেয়ে মাঝের মুখ `GAZE_SET` চালাবে (≤10 Hz); ESP-B smooth করে চোখ নাড়াবে।
- **Analysis rate:** ২–৪ fps target, G4-তে যাচাই হবে। ESP-A ব্যস্ত থাকলে fps কমবে (resource rule)।
- **Quality trade-off সৎভাবে:** on-device recognition-এর quality Linux-ভিত্তিক পদ্ধতির চেয়ে কম, camera-র দূরত্ব দিয়ে সীমাবদ্ধ (§৬.১)। Enrollment কাছ থেকে করবে।
- **Photo:** "ছবি তোলো" → 3-2-1 expression → capture → পুরো ছবি ESP-A-তে (flash/SD) save → 240×240 RGB565 preview ESP-B-তে `IMG_*` message দিয়ে (~115 KB, 921,600 baud-এ ~১.৩ s)।
- **Dock marker:** ArUco marker পরে, ESP32-তে feasibility **[VERIFY]**।
- **Cloud vision:** শুধু request-এ ("এটা কী?"), এক frame, display-তে camera icon দেখিয়ে।

---

## ৭. Expression Engine ও Behavior

### ৭.১ Procedural Faces (ESP-B render করবে)
কোনো stored image নেই। প্রতিটা expression parameter-এর vector — `esp_lcd` (ST7789) + নিজস্ব clean-room vector renderer দিয়ে (rounded rect, arc, line; GPL code কপি না) 240×240 sprite-এ render করে DMA-তে push করবে। Target 30 fps; dirty-rectangle update; SPI 40 MHz প্রথমে (পরে 80 MHz চেষ্টা)।

| Parameter group | Parameters |
|---|---|
| Eyes | width, height, corner radius, spacing, top-lid cut, bottom-lid cut, lid slant, pupil offset x/y |
| Brows / mouth | brow angle আর height, mouth curve, mouth openness, mouth width |
| Overlays | blush, tears, hearts, sweat, "zzz", spiral (dizzy), battery icon, camera icon |
| Palette | eye color (portal-এ set করা), emotion অনুযায়ী tint (alert = লাল, love = গোলাপি) |
| Motion | transition time (150–300 ms ease-in-out), micro-saccade, blink interval ২–৬ s random, breathing ±1 px |

**৩৬ base expression:** Neutral · Happy · Joy · Laughing · Excited · Love · Proud · Shy · Embarrassed · Mischievous · Wink · Surprised · Shocked · Curious · Thinking · Confused · Suspicious · Listening · Smug · Sad · Crying · Disappointed · Worried · Scared · Angry · Annoyed · Bored · Sleepy · Yawn · Asleep · Waking · Dizzy · Alert · Low-battery · Charging (content) · Offline।

**Preset = ৩৬ base × ৩ intensity (low/mid/high) × ৫ modifier = ৫৪০।** Modifier: none · talking (মুখ `MOUTH_LEVEL` অনুসরণ করে) · tired (droop) · bouncy · bashful (gaze সরানো + blush)। Gaze আর blink আলাদা runtime layer।

**Lip-sync:** ESP-A বাজানো audio-র RMS envelope `MOUTH_LEVEL` হিসেবে 30 Hz-এ ESP-B-কে পাঠায়; ESP-B clock offset map করে মুখ নাড়ায় (sync rule 6)।

### ৭.২ Sounds (ESP-A বাজাবে)
৩০–৬০টা ছোট synthesized chirp (tone sweep + envelope) code-এ বানানো, সাথে কয়েকটা ছোট clip। **Rule: expression + matching sound together** — প্রতিটা emotion-এর সাথে এক বা দুটো matching sound একসাথে বাজবে/দেখাবে; **`sound_id` enum append-only, কখনো renumber করা যাবে না** (নতুন sound শুধু শেষে যোগ হবে)। volume user setting আর night mode অনুযায়ী। ESP-B reflex-এ `SOUND_REQ` পাঠায়। Low-battery warning ESP-B-র display-এ দেখাবে।

### ৭.৩ Reflex ও Reaction Table (ESP-B সিদ্ধান্ত নেবে, ESP-A-কে জানাবে)

| Stimulus | Reaction | Notes |
|---|---|---|
| Head tap | Happy + chirp (`SOUND_REQ`) | `EVT_TOUCH tap` |
| Stroke / long touch | Love + purr (`SOUND_REQ`) | long touch speech interrupt-ও করবে |
| Lifted | Curious, servo relax | IMU orientation + acceleration |
| Upside-down | Dizzy + "put me down" sound (`SOUND_REQ`) | |
| Shake ×1–2 / ×3+ | Annoyed / angry | |
| Free-fall | Scared, servo off, `SERVO_EN` low | ESP-A জানার আগেই |
| Set down | Relieved | |
| Edge detected | Stop, surprised, back away | reflex, <20 ms |
| Obstacle < ~15 cm | Curious, stop; ESP-A চাইলে ঘুরতে বলবে | |
| Sound from a side | ESP-A DOA থেকে `GAZE_SET` পাঠাবে | |
| Known face | Happy + greeting (ESP-A) | |
| Battery ≤20% | Low-battery face + spoken notice | threshold table §৯.৫ |
| ESP-A silent 1.5 s | Safe state, confused/sleepy face, idle animation চলবে | sync rule 3, 5 |
| No internet | Cloud task চাইলে offline face | |
| Sudden light/dark (ESP-A LDR GPIO10, implemented 2027-01-02) | Scared/startled expression + small sound + limb twitch (15 s cooldown) | `LIGHT` removed; ESP-A reads local LDR (filtered ADC1_CH9, `light_logic.h` constants) and sends expression/`MOVE TWITCH`; no auto-brightness |

### ৭.৪ Idle ও Sleep (ESP-B নিজে চালাবে)
**Light/sleep behaviour (implemented 2027-01-02; BH1750/auto-brightness code removed, bare LDR on ESP-A GPIO10):** sudden light/dark → scared/startled expression + small sound + limb twitch (15 s cooldown); prolonged dark → yawn (~3 min), sleepy slow-blink (~3.5 s later), gradual sleep/asleep (~5 min), then soft sleep after 2.5 s; idle **12 min (10–15 min window)** no talk/activity → display off + IMU/ToF/BMP280 polling paused while direct touch/drop reads stay live; wake by `"Buno"` or top touch even in dark; **soft sleep (`SLEEP_CMD`/`STATE_SYNC.sleep_mode`), not deep sleep**। ESP-B নিজে idle/safe animation চালায়; ESP-A না থাকলেও চলবে। Threshold/timer constants শুধু `firmware_mind/main/buno/light_logic.h`-এ; real-room calibration pending hardware। Night mode: display dim, sound কম, ESP-A schedule করবে।

### ৭.৫ Daily-life Skills (ESP-A চালাবে; ESP-B overlay render করবে)
Clock, alarm, timer, reminder, to-do, Pomodoro (25/5), weather, coin/dice, game (trivia, voice rock-paper-scissors, number guess), joke/story, morning greeting, optional prayer-time announcement, music/internet radio speaker দিয়ে। Smart home পরে wanted; route still unchosen (Home Assistant proposed; MQTT/HTTP/Home Assistant TBD; প্রথমে একটা smart plug পরীক্ষা)।

### ৭.৬ Behavior Engine ও Animation Clips
- **Mood engine ESP-A-তে:** state variable valence, arousal, energy, social, curiosity (0–1), ধীরে decay আর time-of-day effect সহ; প্রতি মানুষের familiarity। Input: ESP-B-র event (touch, motion, edge, gas, power), wake/speech event, face দেখা/চেনা, idle time, cloud reply-র emotion tag। Output: `EXPR_SET`, `CLIP_PLAY`, `GAZE_SET`, `MOVE`, sound।
- **Selection:** বর্তমান mood-এর সাথে মেলা clip-গুলোর মধ্যে weighted random choice, cooldown সহ যাতে একই reaction বারবার না হয় (EMO review-তে repetitive answer নিয়ে অভিযোগ আছে)। Cloud emotion tag mood-কে nudge করে; সরাসরি মুখ control করে না।
- **ESP-B-র local autonomy:** blink ২–৬ s random, saccade, breathing, sleep sequence, reflex reaction — ESP-A ছাড়াই মুখ জীবন্ত থাকে।
- **Animation clip:** JSON timeline (face parameter-এর keyframe, optional pose, optional sound id), ESP-B play করে; লক্ষ্য ~১৫০টা হাতে বানানো clip। **৫৪০ preset** (36 base × 3 intensity × 5 modifier) parametric layer হিসেবে থাকে। ছোট web-based clip editor Phase 6 tool। স্পষ্ট কথা: "জীবন্ত" ভাবের বেশিরভাগ আসবে হাতে বানানো clip থেকে, AI থেকে না।
- **Modifier list:** none · talking (মুখ `MOUTH_LEVEL` অনুসরণ করে) · tired · bouncy · bashful।

---

## ৮. Mobility (Mechanics)

হাঁটা সবচেয়ে কঠিন অংশ, আর এটা mechanical — electronic না। Plan এমনভাবে সাজানো যাতে এখানে fail করলেও বাকি সব আটকাবে না।

### ৮.১ Reference Design
**Otto-DIY-style biped**: ২ hip + ২ ankle = ৪ servo, proven open-source gait adapt করা হবে। Buno-র face body-তে static থাকবে; expressiveness আসবে lean, shuffle, আর turn-in-place থেকে। Gait ESP-B-তে চলবে; ESP-A `MOVE` পাঠাবে।

### ৮.২ Mass Budget (অনুমান, gram)

| Item | g |
|---|---|
| দুটো ESP32-S3 DevKit | ~20 |
| Display module | ~15 |
| 5000 mAh LiPo | ~95 |
| 4 × MG90S servo | ~54 |
| Speaker + amp | ~12 |
| Camera | ~5 |
| Qi receiver + coil | ~8 |
| Converter, charger, sensor | ~30 |
| Wire, connector | ~20 |
| Shell + পা (PLA) | ~90–110 |
| **মোট** | **≈350 (range 320–400)** |

4000 mAh cell হলে ≈330 g *(estimate)*। Target ≤400 g; EMO 248 g। Volume constraint না, mass আর center of mass-ই constraint।

### ৮.৩ Torque Sanity Check (rough)
Ankle torque ≈ mass × lateral CoM shift ≈ 0.35 kg × 1.5 cm ≈ 0.55 kg·cm, MG90S-এ পাওয়া যায় ~1.8–2.2 kg·cm। কাগজে ~৩× margin, কিন্তু gait dynamics আর নরম printed part সব খেয়ে ফেলতে পারে। **[VERIFY]** ballast test দিয়ে (G6)।

### ৮.৪ Gait Stage
- **M0:** static desk companion।
- **M1:** lean/wiggle — expression-এর জন্য।
- **M2a:** shuffle বা ছোট চাকা দিয়ে behavior প্রমাণ করা।
- **M2b:** দুই পা / ৪ servo (শুধু G6 পাসের পর)।
- **M3:** edge/obstacle avoidance আর docking।

### ৮.৫ Servo Selection
- **4× MG90S metal-gear micro servo (+ 2 spare)**, সরাসরি ESP-B GPIO **15, 7, 6, 5** (LEDC PWM)-এ চলবে (PCA9685 নেওয়া হচ্ছে না; ৬–৮ servo হলে তখন যোগ হবে)। SG90 (plastic gear), MG995/MG996R (অনেক ভারী) বা continuous-rotation servo পায়ের জন্য না।
- **SG92R** (POM + carbon-fiber gear, ~9 g, ~2.5 kg·cm @4.8 V, stall 0.7–0.75 A) rated torque বেশি আর প্রতিটা ~4.4 g হালকা (চারটায় ~18 g সাশ্রয়), কিন্তু gear metal না; পা ধাক্কা খায় (পড়ে যাওয়া, তোলা, জোর করে ঘোরানো), তাই SG92R শুধু হালকা, ধাক্কা-খায়-না এমন অংশে (কান/মাথা) বা ওজন experiment-এ চলবে।
- Torque figure seller অনুযায়ী বদলায় (MG90S 1.8–2.2 kg·cm @4.8 V, ~2.2–2.5 @6 V)। Rough requirement প্রতি ankle-এ ~0.55 kg·cm; seller-এর সংখ্যায় ভরসা না করে **G6** 350–400 g ballast dummy দিয়ে সিদ্ধান্ত নেবে। G6 ankle-এ fail করলে শুধু দুটো ankle servo upgrade (যেমন MG92B-class ball-bearing metal servo **[VERIFY]**) বা পরের version-এ bus servo।
- কেনার check: counterfeit সাধারণ (ওজন ~13 g মাপবে, gear দেখবে), torque 6 V-এ spec করবে, servo rail ≥3 A + 1000 µF, stall প্রতি servo ~0.6–0.7 A।

### ৮.৬ Safety ও Sensing
- Drop sensor (IR) ESP-B-তে interrupt; trigger হলে পরের control tick-এ (<20 ms) gait থামবে, তারপর পেছনে যাবে।
- IR reflective sensor কালো বা চকচকে surface-এ ভুল পড়ে। কাঠ, কাগজ, কালো mat, কাচ — সব surface-এ test করবে। Unreliable হলে নিচের দিকে দুটো VL53L0X বসাবে।
- সর্বোচ্চ step length এমন হবে যাতে stopping distance < sensor lead distance (পায়ের edge থেকে sensor view, ≥2 cm)।
- Pose stable থাকলে idle-এ servo detach করবে (PWM off)। `SERVO_EN` rail কাটবে lift, free-fall, low battery, বা fault-এ।
- সামনের ToF (ESP-B) ~10 cm-এ stop trigger করবে। ESP-A চাইলে ঘুরতে বলবে।

### ৮.৭ Docking
Dock passive: Qi transmitter, chamfered guide rail, magnet, marker। Approach: camera marker দেখবে (ArUco পরে, **[VERIFY]**) → center না হওয়া পর্যন্ত ঘুরবে → ToF threshold না হওয়া পর্যন্ত হাঁটবে → guide rail coil align করবে। INA-তে charge current দেখলেই dock detect হবে।

### ৮.৮ Gate G6 ও Fallback
- **G6:** ৩৫০–৪০০ g ballast dummy, সঠিক CoM, desk-এ ≥১ m সোজা হাঁটবে আর ৯০° ঘুরবে ৫ বার, না পড়ে।
- **Fallback (Plan B):** চাকা/track-এর base — ছোট driver দিয়ে চালানো (PCA9685 নেওয়া হচ্ছে না)। বাকি design একই থাকবে। Final body EMO exact size achieved: depth 64.81 mm, height 65.6 mm, body width 72 mm; final stacked custom PCB (main PCB target 64×57 mm, max 65×58 mm, corners R>=4 mm; DevKits will not fit) with mandatory bulk + decoupling caps on both ESP rails, servo rail, and amp।

---

## ৯. Power ও Charging

সব সংখ্যা *(estimate)* — G5-তে INA measurement দিয়ে বদলাবে।

### ৯.১ Budget (watt, rail-side)

| Load | Active (হাঁটা, কথা, vision) | Attentive (desk, হাঁটা নেই) | Dock-sleep (camera ও BMP280 off) |
|---|---|---|---|
| ESP-A (Wi-Fi, wake-word, mic, cloud) | 0.9 | 0.6 | 0.35 |
| Camera (USB UVC only; DVP dropped) | 0.6 | 0.6 | 0 |
| ESP-B | 0.4 | 0.3 | 0.15 |
| Display + backlight | 0.35 | 0.3 | 0.05 |
| Sensor (mic, IMU, ToF, light, INA, touch) | 0.1 | 0.1 | 0.05 |
| Amp (average) | 0.3 | 0.05 | 0 |
| Servo (average) | 1.5 | 0.1 | 0 |
| **Rail-side total** | **4.2** | **2.1** | **0.6** |
| **Battery-side (÷ 0.85)** | **4.9** | **2.4** | **0.7** |

**Typical দিন** (২০% active, ৮০% attentive) ≈ **2.9 W** battery-side *(estimate)*।

| Cell | Runtime (usable 90%, typical দিনে) |
|---|---|
| 4000 mAh | ~৪.৬ ঘণ্টা *(estimate)* |
| **5000 mAh** | **~৫.৮ ঘণ্টা** *(estimate)* |

4000–5000 mAh cell-ই এখন যথেষ্ট; ছোট/হালকা cell-ও option। Runtime আশার চেয়ে কম হলে lever: camera duty-cycle, display dim, Wi-Fi modem sleep।

### ৯.২ Requirements
- **P1** Servo surge-এ ESP board কখনো reset হবে না (আলাদা servo rail, **mandatory bulk + decoupling caps on both ESP rails, servo rail, and amp**, current-limited servo rail)।
- **P2** Charger-এ power-path/load-sharing আর NTC input থাকবে; 0°C-এর নিচে বা 45°C-এর উপরে charge হবে না।
- **P3** Battery gauge INA monitor-ই primary (coulomb counting + resting-voltage correction); কোনো charger module-এর I2C-র উপর নির্ভর করা হবে না।
- **P4** Cell protection cut-off-এর আগেই safe shutdown হবে।
- **P5** Servo আলাদাভাবে কাটা যাবে (`SERVO_EN`)।
- **P6** **Coil/skateboard dock is normal charging; USB-C is backup/fast**; exact Qi module unconfirmed (not plain 5W final)। দুই input-এ ideal-diode/priority OR; IP2312 never 9V PD।

### ৯.৩ Reference Topology (2026-12-31 synced — IP2312 + INA226; dock normal, USB-C backup/fast)

```
USB-C 5V (backup/fast; 9V PD নয়!) ─► [IP2312 charger, 5V in, NTC] ──► BATT 1S (PCM ≥5A)
Qi RX 5V (coil/skateboard dock — normal charging; exact module unconfirmed) ► │
                                                    [INA226 0x40, ≤20 mΩ shunt → I2C → ESP-B]
                                                                          │
                                           ┌──────────────────────────────┴──────────────┐
                                    [boost 5V ≥2.5A logic]                    [boost 5–6V ≥3A servo]
                                     ESP-A ('COM' pigtail),                    └► high-side switch
                                     ESP-B (5Vin +470µF),                         (SERVO_EN GPIO2) ► 4 servo
                                     amp VIN, camera (USB-OTG)                    (+1000 µF)
```

দুটো converter-ই যথেষ্ট: (1) 5V logic rail ≥2.5A (ESP-A COM port, ESP-B 5Vin, amp VIN, sensor, BMP280, camera); (2) servo rail 5–6V ≥3A, P-FET/N-FET high-side switch (`SERVO_EN` GPIO2) আর 1000 µF সহ। **Mandatory capacitors: bulk + decoupling on both ESP rails, servo rail, and amp** (brownout prevention)। Cell/PCM ≥5A continuous। Gauge: **INA226** monitor, ≤20 mΩ shunt, ESP-B I2C-তে **0x40**, **primary** gauge। MAX17048-type fuel gauge optional simple SoC alternative **[VERIFY]**।

### ৯.৪ Battery
1S LiPo pouch বা 18650 pack, 4000–5000 mAh, PCM (over-charge, over-discharge, short-circuit) সহ, polyfuse, NTC। নিচে বসাবে — stability-র জন্য। ফুলে যাওয়া cell সাথে সাথে বাদ দেবে।

### ৯.৫ Gauge ও Threshold

| Event | Action |
|---|---|
| SoC ≤30% | UI-তে notice |
| SoC ≤20% | Low-battery face + spoken notice |
| SoC ≤12% | অপ্রয়োজনীয় হাঁটা বন্ধ, dock চেনা থাকলে সেদিকে যাবে |
| SoC ≤8% **বা** filtered loaded voltage <3.4V (১০ s) | Safe shutdown sequence |

**Shutdown sequence:** ESP-B `POWER_WARN` পাঠাবে → ESP-A state save করবে (face, setting, to-do) আর reply দেবে → ESP-B servo off করবে, display fade করবে, low-battery safe shutdown-এ যাবে (touch বা charger-এ wake)। Note: this low-battery shutdown is separate from the normal final **soft sleep** (idle 10–15 min → display/some sensors off; wake by `"Buno"` or top touch even in dark; **not deep sleep**)। DevKit board deep sleep-এও milliamp টানে (LDO, USB bridge, LED), তাই final stacked custom PCB (main PCB target 64×57 mm, max 65×58 mm, corners R>=4 mm) ও main-rail load switch fix লাগবে **[VERIFY]**; PCM শেষ defense, plan না।

### ৯.৬ Charging — IP2312 (5V only; dock normal, USB-C backup/fast; exact Qi module unconfirmed)

**Design (2026-12-31 sync):**
- **Charging priority:** coil/skateboard dock is **normal charging**; USB-C is **backup/fast**। Exact Qi module still **unconfirmed** (not plain 5W final); IP2312 must never see 9V PD।
- **Charger:** **IP2312** (5V in: 4.5–5.5V, absolute max 6.5V — **কখনো 9V/12V PD source লাগাবে না!**), ICHG = open 2.1A / 91k 1.5A / 45k 3A, NTC pin, 4.2V। USB-C CC1+CC2-তে 5.1kΩ pull-down।
- **Power-path নোট:** IP2312-তে power-path নেই — charge-এর সময় load battery node-এই থাকে। তাই Buno জেগে থাকলে CV stage-এ 'full' LED নাও জ্বলতে পারে (24h timeout-এ বন্ধ হয়, নিরাপদ); dock-sleep mode-এ load ≤ ~1W রাখবে। (ভবিষ্যতে 9V USB-C PD + power-path charger IC লাগালে তবেই দ্রুত PD charging হবে)।
- **Cell/PCM:** ≥5A continuous, polyfuse, NTC।

**Charge time — সত্যিকারের হিসাব:**
- **5V 2A+ (IP2312):** net ≈ 5–7W → খালি থেকে ~৩.৫–৪ ঘণ্টা।
- **Qi/dock (exact module unconfirmed; illustrative 5W-class number only, not a final 5W decision):** ~4W out, 90% charger, ~0.7W dock-sleep load → net ≈ 2.9W → 5000 mAh-তে ~৬.৫–৭.৫ ঘণ্টা, 4000 mAh-তে ~৫.৫–৬ ঘণ্টা — overnight; actual module to be verified before treating as final। Docked load ≥3W হলে Qi charging impractical; USB-C is backup/fast path।

**Dock-sleep mode:** camera আর vision off, servo off, display dim, BMP280 sleep mode-এ থাকবে, ESP-A modem-sleep-এ wake-word শুনবে। Docked load ≤ ~1W রাখার লক্ষ্য।

### ৯.৭ Thermal
বন্ধ body-তে দুটো ESP, charger, converter ও Qi coil। BMP280-কে vent ও battery/charger heat source থেকে thermally isolate করতে হবে। Limit: charge-এ battery ≤45°C NTC cutoff। **[VERIFY]** closed-body soak test দিয়ে।

### ৯.৮ Safety Rules
- প্রথম ৫+ supervised charge cycle clean না হওয়া পর্যন্ত unattended charge করবে না।
- Qi coil-এর উপর metal রাখবে না; ফুলে যাওয়া বা গরম cell charge করবে না।
- Battery lead-এ fuse/PCM; high-current path-এ ছোট, মোটা wire।
- Common ground এক star point-এ, battery-র কাছে।
- DevKit-এর দুটো power path (header/USB) একসাথে এমনভাবে দেবে না যাতে back-power হয় — wiring-এর আগে যাচাই করবে।

---

## ১০. A ↔ B Protocol

### ১০.১ Physical ও Framing
- **UART1, 3.3V, 8N1, 921,600 baud।** Cross-wired (A.TX 17 → B.RX 18, A.RX 18 ← B.TX 17), 1 kΩ series resistor, common GND, তার < 15 cm twisted।
- **Frame:** `[type u8][flags u8][seq u16][len u16][payload ≤1024 B][crc16 u16]`, COBS-encoded, `0x00` দিয়ে শেষ। CRC16-CCITT। COBS মানে boot chatter আর noise ignore হবে, receiver পরের `0x00`-এ resync করবে।
- **Flags:** `ACK_REQ`, `IS_RETRY`।
- **Versioning:** `HELLO`-তে protocol major.minor আর firmware version থাকবে; major mismatch হলে ESP-B standalone থাকবে আর "update needed" icon দেখাবে (sync rule 7)।

### ১০.২ Stream Class
| Class | Behavior |
|---|---|
| Control command | Level-triggered desired state, বদলালে + প্রতি ১ সেকেন্ডে repeat (sync rule 2); গুরুত্বপূর্ণ হলে `ACK_REQ` |
| Telemetry / event | Fire-and-forget, গুরুত্বপূর্ণ event acknowledge + retry (sync rule 4) |
| Firmware / image | Chunked, per-chunk ACK, শেষে SHA-256 |

### ১০.৩ Bandwidth Budget
Traffic শুধু control আর event: heartbeat, desired-state repeat, `MOUTH_LEVEL` 30 Hz, telemetry — সব মিলিয়ে < ~5 KB/s, 921,600 baud-এর (~92 KB/s) প্রায় 5%। Preview image 115 KB burst ~১.৩ s। **কোনো audio এই link-এ যায় না।**

### ১০.৪ Message Table

| ID | Name | Dir | Payload | Rate |
|---|---|---|---|---|
| 0x01 | HELLO | both | proto ver, fw ver, capabilities | boot |
| 0x02 | HEARTBEAT | both | uptime, state, flags, state hash, battery mV (B) | 5 Hz |
| 0x03 / 0x04 | ACK / NACK | both | seq, code | on demand |
| 0x05 | LOG | both | level, text | on demand |
| 0x06 | TIME_SYNC | A→B | epoch, timezone | boot, hourly |
| 0x07 | CONFIG_SET | A→B | key, value (eye color, night mode, brightness mode, env_interval_s) | on demand |
| 0x08 | REBOOT | both | reason | on demand |
| 0x09 | PING / PONG | both | t0/t1 for clock offset | every 5 s |
| 0x16 | SOUND_REQ | B→A | sound id, volume | event |
| 0x17 | MOUTH_LEVEL | A→B | level u8, ts u16 | 30 Hz while speaking |
| 0x18 | SPEAKING_STATE | A→B | start / stop | event |
| 0x20 | EXPR_SET | A→B | base u8, intensity u8, modifier u8, hold_ms u16 | on change + 1 Hz |
| 0x21 | GAZE_SET | A→B | x i8, y i8, speed u8 | ≤ 10 Hz |
| 0x22 | OVERLAY | A→B | type (clock/timer/text/icon), data | on demand |
| 0x23 | BRIGHTNESS | A→B | value u8 only (no auto_mode) | on demand |
| 0x24 | CLIP_PLAY | A→B | clip id, loop, intensity | on demand |
| 0x30 | MOVE | A→B | cmd (fwd/back/left/right/stop/twitch), speed, steps | on demand |
| 0x31 | POSE | A→B | pose id | on demand |
| 0x32 | SERVO_POWER | A→B | on / relax / off | on demand |
| 0x33 | MOTION_STATE | B→A | idle / walking / blocked / docked | on change |
| 0x40 | EVT_TOUCH | B→A | tap / long / stroke | event |
| 0x41 | EVT_MOTION | B→A | lifted / shake n / upside-down / fall / set-down | event |
| 0x42 | EVT_EDGE | B→A | sensor mask | event |
| 0x43 | EVT_OBSTACLE | B→A | distance mm | on change |
| ~~0x45~~ | ~~LIGHT~~ | — | removed 2027-01-02 (ESP-A reads bare LDR GPIO10 locally; ESP-B sends no light message) | — |
| 0x46 | POWER | B→A | vbat mV, current mA, SoC %, flags (charging, dock), temp | 1 Hz |
| 0x47 | POWER_WARN / SHUTTING_DOWN | both | level / reason | event |
| 0x48 | STATE_SYNC | A→B | full desired state (9 fields incl. `sleep_mode`) | on mismatch |
| 0x49 | ENV_REQ | A→B | request one BMP280 reading | on demand |
| 0x4A | ENV_DATA | B→A | temp×100 i16, humidity×100 u16, pressure Pa u32, ok | reply/periodic |
| 0x4B | SLEEP_CMD | A→B | mode u8 (`AWAKE=0`, `SOFT_SLEEP=1`) | on change |
| 0x50–0x53 | FW_BEGIN / CHUNK / END / STATUS | A→B, B→A | image size, chunk, SHA-256, result | OTA of B |
| 0x60–0x61 | IMG_BEGIN / IMG_CHUNK | A→B | RGB565 240×240 preview (~115 KB, ~1.3 s at 921,600 baud) | on demand |

`LIGHT` removed 2027-01-02 (ESP-A local bare LDR GPIO10; ESP-B sends no light message; soft sleep via `SLEEP_CMD` and `STATE_SYNC.sleep_mode`)। DOA ESP-A-তেই হিসাব হয়, ESP-A নিজেই সেটাকে `GAZE_SET` বানায়। `IMG_*` preview currently 240×240; final bare display is 240×296 landscape (240×240 bench prototype only; final-panel migration pending)। `sound_id` append-only, never renumber.

### ১০.৫ Safe States
- **ESP-B safe state** (ESP-A silent >1.5 s): servo relax, বসার pose-এর পর `SERVO_EN` low, "confused/sleepy" face, reflex আর idle animation চালু থাকবে, re-handshake চেষ্টা করবে (sync rule 3, 5)।
- **ESP-A reaction** (ESP-B silent >3 s): log, `HELLO` retry, তারপর ESP-B EN line pulse, portal-এ notify করবে।
- **ESP-B ESP-A reset** শুধু ESP-A >১০ s নীরব থাকলে আর OTA না চললে।

### ১০.৬ ESP-B Firmware OTA (ESP-A হয়ে Link দিয়ে)
ESP-A HTTPS-এ image download করবে (নিজের dual-slot OTA সহ), তারপর `FW_*` message-এ ESP-B-কে stream করবে। ESP-B dual OTA partition ব্যবহার করবে: inactive slot-এ লিখবে, SHA-256 verify করবে, reboot করবে, ৩০ সেকেন্ডের ভেতর "healthy" confirmation পাঠাতে হবে — নাহলে bootloader rollback করবে। Development flashing DevKit-এর USB/UART port দিয়ে।

### ১০.৭ Tooling
`shared/protocol.yaml` একটাই জায়গা — ID আর payload সেখানেই define হবে। Generator থেকে দুটো project-এর জন্য C header বের হবে। Test: frame fuzzing, CRC failure, garbage-এর পর resync, ৩০ মিনিট soak (G2)।

---

## ১১. Software Architecture

### ১১.১ ESP-A Firmware Modules (ESP-IDF v6.x `release/v6.1`, `78/xiaozhi-esp32` fork, C/C++)
| Module | Role |
|---|---|
| link | UART protocol, sync rules, heartbeat/state hash |
| audio I/O + AFE | M0 bench: 1 mic duplex; M7/final: **exactly 2× INMP441** (left GPIO6/I2S0, right GPIO15/I2S1), mono AFE input, left/right DOA + playback + VAD implemented CI-green (G1 pending) |
| wake-word | implemented 2026-12-30: single `"buno"` English MultiNet `mn6_en` threshold 20 + `self.buno.set_emotion`; `"Hi ESP"` WakeNet fallback (`--wake-word hiesp`) + touch-to-talk; hardware acoustic test pending |
| server client | XiaoZhi WebSocket → own `xiaozhi-esp32-server` first (easiest UI setup, no Docker requirement for Mahadi; Gemini default/GPT switchable + বাংলা ASR/TTS; voice only four locked reference files) বা `xiaozhi.me` (English backup); M5 not closed (auto-fallback/auto-return NOT implemented) |
| assets / phrase bank | M10: XiaoZhi assets partition-এ offline phrase |
| mood engine + MCP tools | behavior engine, `self.buno.*` MCP tool, alarm/timer/to-do, games, smart home |
| camera + face | M6 deferred; USB UVC only (`'USB'` Type-C port; DVP fallback dropped), ESP-DL detect/recognize, photo |
| provisioning | XiaoZhi hotspot/BluFi Wi-Fi provisioning (নিজের portal Phase 2-তে না) |
| OTA | নিজের HTTPS OTA (`buno-mind`) + ESP-B-তে forward |

### ১১.২ ESP-B Firmware Tasks (ESP-IDF v6.x `release/v6.1`, নিজস্ব `buno-body`, C/C++)

| Task | Core | Period | Notes |
|---|---|---|---|
| Link RX/TX | 0 | event-driven | heartbeat, desired-state apply |
| Reflex FSM (drop, lift, fall, touch) | 0 | 5 ms + interrupt | ESP-A-র উপর নির্ভর করে না |
| Sensor polling (IMU 100 Hz, ToF 20 Hz, INA 10 Hz) | 0 | mixed | I2C mutex; soft sleep pauses IMU/ToF/BMP280 polling while direct touch/drop reads stay live; BH1750 removed (bare LDR on ESP-A GPIO10, no auto-brightness) |
| Display render + clip player | 1 | 33 ms | `esp_lcd` ST7789 + clean-room renderer, PSRAM double buffer; current bench 240×240, final bare 2.01" 240×296 ST7789P3 landscape behind black acrylic (FPC details `[VERIFY]`) |
| Gait / servo control | 1 | 10–20 ms | সরাসরি GPIO 15/7/6/5 LEDC PWM |
| Power logic | 1 | 1 Hz | threshold, shutdown sequence |

**Memory:** PSRAM-এ display frame buffer (২ × 115 KB), sprite cache। Internal RAM-এ DMA buffer আর UART ring।

**Partition (16 MB, প্রস্তাব):** ESP-A: dual OTA + ESP-SR/ESP-DL model partition + storage। ESP-B: dual OTA + LittleFS। Exact size Phase 2-তে ঠিক হবে।

### ১১.৩ Repository Layout
```
buno/
  shared/protocol.yaml        # single source of truth + generator
  firmware_mind/              # ESP-A firmware (ESP-IDF)
  firmware_body/              # ESP-B firmware (ESP-IDF)
  tools/laptop_mind.py        # Phase 1-এ ESP-A-র ভূমিকায় laptop script
  tools/fake_body.py          # ESP-B ছাড়া ESP-A test
  hardware/                   # pin map, wiring notes, BOM, পরে KiCad/CAD
  docs/                       # এই plan, test log, measurement
  tests/
```

### ১১.৪ Development Rules
- Phase 1-এ ESP-B firmware final protocol-এ laptop script-এর সাথে কথা বলবে; আসল ESP-A পরে laptop-এর জায়গা নেবে, ESP-B-তে কোনো বদল লাগবে না।
- প্রতিটা gate (G1–G8)-এর script আর logged result `docs/`-এ থাকবে।
- Persona, language, tool schema repo-তে versioned থাকবে।
- Protocol আগে: নতুন message আগে `protocol.yaml`-এ, তারপর দুই দিকের code।

---

## ১২. Feature Map (সব feature → কোথায় → কখন)

| Feature | Location | Phase |
|---|---|---|
| Bilingual conversation | ESP-A + cloud | 2 (Phase 0a-তে G3 যাচাই) |
| 36 base / 540 expression, procedural | ESP-B | 1 |
| Animation clips (~150) | ESP-B play, ESP-A select | 1–2, 6 |
| Emotional sound | ESP-A | 1–2 |
| Wake-word "Buno" | ESP-A, single `"buno"` MultiNet `mn6_en` threshold 20 implemented 2026-12-30 (`"Hi ESP"` fallback; hardware test pending) | 2 |
| Hybrid AI (local fast path + cloud) | ESP-A | 2 |
| Captive portal / web config | ESP-A | 2 |
| Voice control আর display navigation | ESP-A → ESP-B overlay | 2 |
| Voice game | ESP-A (+ ESP-B overlay) | 2–6 |
| Motion/shake reaction | ESP-B | 1 |
| 2-mic left/right direction detection (exactly 2× INMP441: left GPIO6/I2S0, right GPIO15/I2S1) | ESP-A | M7 software CI-green, G1 hardware pending |
| Touch (petting) | ESP-B | 1 |
| Daily life (time, alarm, timer, reminder, to-do) | ESP-A (+ optional DS3231) | 2 |
| Idle / sleep / low-battery warning (implemented 2027-01-02: soft sleep, not deep sleep; idle 12 min (10–15 min window) → display off + IMU/ToF/BMP280 quiet; wake by `"Buno"`/top touch even in dark) | ESP-B behavior + ESP-A LDR light reaction, ESP-A policy | 1 / 5 (implemented) |
| Smart home (wanted later; route unchosen; Home Assistant proposed) | ESP-A | 2 / 6 |
| OTA (ESP-A HTTPS, ESP-B ESP-A হয়ে) | ESP-A + ESP-B | 2 |
| Local storage | ESP-A flash/SD (optional) + ESP-B LittleFS/NVS | 1–2 |
| Camera + face recognition + memory (M6 deferred; USB UVC only; DVP dropped) | ESP-A | 3 (G8 pending) |
| Live vision ২–৪ fps analysis (M6 deferred) | ESP-A | 3 |
| Photo on command (M6 deferred) | ESP-A + ESP-B preview | 3 |
| ~~Camera fire/danger detection~~ | removed | — |
| Walking, edge/obstacle avoidance | ESP-B (+ ESP-A decision) | 4 |
| Docking, battery, Qi (coil/skateboard dock normal charging; USB-C backup/fast; exact Qi module unconfirmed) | ESP-B + ESP-A + hardware | 5 |
| Weather, radio/music, Pomodoro, joke, coin/dice, morning greeting, prayer time, conversation memory, night mode, room temp/pressure (**BMP280** ESP-B I2C 0x76-এ; humidity নেই), light reaction (bare LDR ESP-A GPIO10 implemented 2027-01-02; **no auto-brightness**; BH1750 removed), portal self-check | ESP-A (+ ESP-B) | 6 backlog |

---

## ১৩. Roadmap ও Gates

Phase numbering সব ফাইলে একটাই: **Phase 0a, 0b, 1 Body, 2 Mind, 3 Vision, 4 Mobility, 5 Power/Dock/Integration, 6 Polish।** Time অনুমান rough part-time range, বদলাতে পারে।

### Gates (G1–G8)

| Gate | Test | Pass condition |
|---|---|---|
| **G1 Audio (ESP-A)** | 2-mic capture on GPIO6/I2S0 + GPIO15/I2S1, audio বাজানোর সময়; physical left/right source trials | Left/right classification, channel synchronization and 30-minute capture stability verified on hardware. Synthetic host tests do not pass G1. |
| **G2 Link A↔B** | UART 921,600 soak, kill-A আর kill-B test, lip-sync test | ৩০ মিনিট, frame loss ≤0.1%, command-to-display latency p99 <10 ms, audio–mouth offset ≤ ~50 ms; ESP-A kill করলে ESP-B ≤১.৫ s-এ safe state-এ যায় আর idle animation চালায়; ESP-A ESP-B-র loss ≤৩ s-এ ধরে |
| **G3 Bangla/English cloud** | ৫০টা আসল utterance দুটো cloud path-এ | বেছে নেওয়া path-এ intent accuracy ≥৮৫%; end-to-end latency মাপা |
| **G4 ESP-A workload** | Wake-word/AFE + 2-mic capture + Wi-Fi TLS upload + TTS playback, ৩০ মিনিট; camera workload deferred with M6 | Audio glitch নেই, free heap stable, CPU/PSRAM headroom মাপা; camera portion remains pending |
| **G5 Power** | INA দিয়ে §৯.১-এর তিন scenario-র bench measurement | Budget update, cell size / converter topology সিদ্ধান্ত |
| **G6 Mobility** | Ballast walking test (§৮.৮) | ≥১ m সোজা আর পাঁচটা ৯০° turn না পড়ে, নাহলে Plan B |
| **G7 Charging/dock** | Coil/skateboard dock alignment/efficiency (exact Qi module unconfirmed), USB-C backup/fast rate (IP2312 5V only), cell C-rate, charge-heat test | Alignment tolerance জানা; dock-sleep load ≤ ~1W সম্ভব; cell ≤45°C |
| **G8 Camera** | M6 user request-এ deferred | Pending; no G8 pass claim |

### Phase 0a — ESP-A Risk Spikes (২–৩ সপ্তাহ)
G1 (two-mic left/right DOA), G3, আগাম G4। G8 camera test M6 deferred; pass দাবি নয়। লাগবে হাতে থাকা ESP32-S3, **২টা** INMP441 mic, amp + speaker ও USB-UART adapter।

### Phase 0b — Parts আসার সাথে সাথে (parallel)
দ্বিতীয় ESP32-S3; G2 link; INA দিয়ে G5 bench power; G6 servo/ballast; G7 charging/Qi।

### Phase 1 — Body (ESP-B), Laptop Script ESP-A-র ভূমিকায় (৪–৬ সপ্তাহ)
Build order: display → expression engine ও clip player → touch/IMU/ToF/light/BMP280/INA → protocol ও `tools/laptop_mind.py` → reflex FSM + heartbeat/safe state + ESP-B idle autonomy → আসল ESP-A-র সাথে link (lip-sync/G2 test) → ২ ঘণ্টা soak।

**Exit criteria**
- ৩৬ base expression ≥২৫ fps average, ৫৪০ preset addressable (final bare 2.01" 240×296 ST7789P3 landscape; 240×240 bench prototype only)।
- §৭.৩-এর সব reflex reaction কাজ করে; BMP280 on-demand/periodic reading ও ±1–2 °C calibration caveat verify করা হয়।
- Heartbeat loss-এ ১.৫ সেকেন্ডের ভেতর safe state; ESP-A না থাকলেও ESP-B animating থাকে।
- G2 পাস; ২ ঘণ্টা soak crash ছাড়া, free heap stable।

### Phase 2 — Mind (ESP-A) (৪–৬ সপ্তাহ)
Touch-to-talk থেকে wake-word, cloud conversation, TTS chain + cache + phrase bank, mood engine, portal, alarm/timer/to-do, smart home, ESP-A ও ESP-B OTA (ESP-B ESP-A হয়ে)।

**Exit criteria**
- Bangla + English: ১০টা করে prompt-এ প্রতিটায় ≥৮/১০ সঠিক।
- Median reply latency ≤৩.৫ s; offline behavior §৩ অনুযায়ী।
- Portal ফোন থেকে চলে; key repo বা log-এ নেই; G4 পাস; ২ ঘণ্টা soak।
- Wake-word target (≥৯০% @1 m শান্ত ঘরে, false accept ≤১/hour) — single `"buno"` MultiNet `mn6_en` threshold 20 implemented 2026-12-30, physical acoustic verification pending। Voice approval withheld; only four locked reference files; `clone_test/` rejected Dec 27; EdgeTTS Bengali blocked।

### Phase 3 — Vision (ESP-A) (৩–৪ সপ্তাহ, M6 deferred)
User request অনুযায়ী M6 camera implementation আপাতত skip/defer করা হয়েছে। **USB UVC only; DVP fallback dropped (2026-12-31)**। পরে G8 test শেষে camera, detect/recognize/enroll, gaze following, greeting, photo, privacy indicator implement হবে। G8 pending।

**Exit criteria**
- ৩ জন enrolled মানুষ G8-তে ঠিক করা দূরত্বে recognized, অচেনা reject।
- Photo আর "forget me" command কাজ করে; G4 তখনো পাস করে।

### Phase 4 — Mobility (ESP-B) (৬–১০ সপ্তাহ)
Servo, gait M1→M3, edge/obstacle/lift/fall reflex।

**Exit criteria**
- G6 পাস।
- ৩ surface-এ ২০ edge trial: ০ fall।
- Lift, fall, ESP-A-lost behavior verify করা।

### Phase 5 — Power, Dock, Integration (৪–৬ সপ্তাহ)
Battery, charger, converter, INA gauge, shutdown sequence, thermal test, Qi/coil dock (normal charging; exact module unconfirmed), USB-C backup/fast, docking, mandatory bulk+decoupling caps on both ESP rails, servo rail, and amp, stacked custom PCB (target 64×57 mm, max 65×58 mm, R>=4 mm) in EMO exact size (depth 64.81 mm, height 65.6 mm, width 72 mm)।

**Exit criteria**
- Measured runtime document করা।
- ১০টা forced low-battery shutdown — data loss নেই (setting/face অক্ষত)।
- ৫+ supervised charge cycle clean; dock success ≥৮/১০; G7 পাস।

### Phase 6 — Polish ও Backlog (ongoing)
§১২-এর backlog item, clip editor tool, offline Bangla experiment, PWA, AEC experiment, native touch।

---

## ১৪. Risk Register

| # | Risk | L | I | Mitigation / fallback | Gate |
|---|---|---|---|---|---|
| 1 | I2S1 slave, I2S0 master-এর সাথে misaligned | M | H | Slave-first start + confidence gate; low-confidence/±8-sample boundary-তে gaze update নয়; actual lag G1 hardware-এ মাপতে হবে; automatic self-calibration নেই **[VERIFY]** | G1 |
| 2 | ESP-A overload (wake-word + Wi-Fi + camera + audio) | M | H | G4 measurement; fps কমানো, recognition on-demand, camera deferred, পরে ESP32-P4 **[VERIFY]** | G4 |
| 3 | Single-phrase `"buno"` MultiNet acoustic accuracy not yet hardware-verified | M | H | Implemented `mn6_en` threshold 20 + detection logging; `"Hi ESP"` fallback (`--wake-word hiesp`) ও touch-to-talk; tune with physical mics/speaker | Phase 2 |
| 4 | UVC camera full-speed compatible না / মুখ অনেক ছোট | M | M | G8 decision rule; USB UVC only, DVP fallback dropped | G8 |
| 5 | দুই board desync বা একটা crash | M | H | সাতটা sync নিয়ম, heartbeat, reset line | G2 |
| 6 | ESP-B-র OTA ESP-A হয়ে fail | L | M | Dual slot + rollback | Phase 2 |
| 7 | DevKit deep-sleep current বেশি / DevKits final body-তে fit করে না | M | M | Main-rail load switch; **stacked custom PCB** (main target 64×57 mm, max 65×58 mm, R>=4 mm) with mandatory bulk+decoupling caps; final soft sleep not deep sleep **[VERIFY]** | Phase 5 |
| 8 | Face recognition quality কম | M | M | দূরত্বের সীমা মেনে চলা, কাছ থেকে enrollment | G8, Phase 3 |
| 9 | ESP-A native USB port conflict | L | M | Camera native USB-তে, programming UART port দিয়ে | Phase 0a |
| 10 | Bangla recognition accent/noise-এ খারাপ | M | H | দুটো cloud path, phrase bank, touch/portal control, prompt tuning | G3 |
| 11 | Runtime target-এর অনেক নিচে | M | M | Camera duty-cycle, display dim, modem sleep, বড় cell | G5 |
| 12 | বন্ধ body-তে গরম (charge heat সহ) | M | H | Vent, NTC cutoff 45°C, charge rate কমানো | G7, Phase 5 |
| 13 | আসল mass-এ হাঁটা fail | M | H | আগে ballast test; Plan B চাকা/track | G6 |
| 14 | Qi dock alignment/efficiency খারাপ / exact Qi module unconfirmed | M | M | Dock normal charging, USB-C backup/fast; guide আর magnet; dock-sleep mode; verify exact module (not plain 5W final) | G7 |
| 15 | Cloud quota/price/policy বদল | H | M | Provider chain, caching, quota guard, local fallback | Phase 2 |
| 16 | Speaker-এর শব্দ mic-এ ঢোকে | M | M | Mechanical separation, half-duplex, calibration click | Phase 0a |
| 17 | DevKit PCB antenna battery/metal/Qi coil-এ block হয় | M | M | Antenna position battery, metal আর coil থেকে দূরে | Phase 5 |
| 18 | Counterfeit/variant part (clone MPU6050, mic batch, servo) | M | L | Extra কিনবে, এক batch-এর mic, প্রতিটা bench-test করবে, servo ওজন/gear check | Phase 0a–1 |
| 19 | Scope creep | H | H | Gate, backlog list, একটায় একটা নতুন জিনিস | all |
| 20 | Charger module ভুল profile নেয় | M | M | IP2312 must never see 9V PD; 5V only; bench verify | G7 |
| 21 | BMP280 wrong chip বা closed-body self-heating bias | M | M | Chip ID check (BMP280 0x58 / BME280 0x60), vent/thermal isolation, 30-min offset calibration | G5, Phase 1 |

---

## ১৫. Privacy ও Safety

- **Mic hard-mute:** slide switch — সব mic-এর 3.3V কেটে দেবে। ESP-A GPIO 1 (MIC_MUTE_SENSE) পড়ে ESP-B-কে "ears closed" face দেখাতে বলবে; streaming বন্ধ থাকবে।
- **Camera:** physical sliding shutter; frame process বা send হলেই display-তে camera icon দেখাবে। Cloud vision শুধু request-এ, এক frame।
- **Audio:** wake-word/touch-এর পরেই cloud-এ যাবে; default-এ raw audio store হবে না; debug capture opt-in, ২৪ ঘণ্টায় auto-delete।
- **Face:** embedding ESP-A flash-এ local only (তবুও biometric data — device private রাখবে); voice আর portal-এ "forget X" / "forget everything" থাকবে।
- **Key:** NVS-এ, write-only portal field, কখনো log বা commit-এ যাবে না।
- **Network:** portal শুধু local AP/LAN-এ, admin PIN ESP-B display-তে দেখানো; internet থেকে inbound exposure নেই।
- **Environment:** BMP280 comfort indication only; ±1–2 °C bias possible, no safety claim.
- **Electrical:** battery rule §৯.৮-এ; প্রথম charge supervised।

---

## ১৬. Open Decisions (Default Bold-এ)

| Decision | Default | Decided by |
|---|---|---|
| Cell type | **1S LiPo pouch, 4000–5000 mAh, PCM সহ** | body mock-up, G5 |
| Servo model | **MG90S ×4 + 2 spare** (SG92R শুধু হালকা অংশে) | G6 |
| Ankle servo upgrade | **লাগবে না ধরে নেওয়া** (MG92B-class **[VERIFY]**) | G6 |
| IMU | **MPU6050** | Phase 1 |
| Primary Bangla understanding path | **Gemini audio** | G3 |
| TTS/voice | **Four locked reference files only (`docs/voice_samples/reference/`); no override; OpenVoice conversion; approval withheld; `clone_test/` rejected Dec 27; EdgeTTS Bengali blocked; GPT-SoVITS non-Bangla** | G3 |
| Wake-word route | **Single `"buno"` MultiNet `mn6_en` threshold 20 implemented 2026-12-30; `"Hi ESP"` fallback; hardware acoustic verification pending** | Phase 2 |
| Camera | **USB UVC only; DVP fallback dropped; M6 deferred; G8 pending** | G8 |
| Charging | **Coil/skateboard dock normal charging; USB-C backup/fast; exact Qi module unconfirmed; IP2312 5V only (never 9V PD)** | G7 |
| Light sensor | **BH1750/auto-brightness code removed 2027-01-02; bare LDR ESP-A GPIO10 implemented (`light_logic.h` constants); real-room calibration pending hardware** | Phase 1 |
| Display | **Final bare 2.01" 240×296 ST7789P3 landscape behind black acrylic; 240×240 bench module prototype only; FPC details `[VERIFY]`** | Phase 1 |
| Headset | **ESP-B GPIO1 reserved for headset sense; design unconfirmed; never LDR** | Phase 2 |
| Mobility | **M2a shuffle/চাকা আগে, M2b পা G6-এর পর** | G6 |
| API-key relay | **পরে optional** (আপাতত key NVS-এ) | Phase 6 |
| Dock design | **passive Qi TX + rail + magnet + marker** | G7 |
| Body material | **সাদা PLA, touch pad-এর উপর ১–২ mm** | Phase 1 mock-up |

---

## Appendix A — Persona ও Cloud Reply Schema (Starting Point)

System prompt gist: *You are Buno, a small friendly desk robot. Reply in the language the user spoke (Bangla or English; mix if they mix). Keep replies to one or two short sentences unless asked for more. Never claim abilities you do not have. Choose one emotion for the reply.*

```json
{
  "lang": "bn | en",
  "transcript": "what the user said",
  "reply": "text for TTS",
  "emotion": "one of the 36 base expression names",
  "intensity": 1,
  "actions": [
    {"type": "timer", "seconds": 300},
    {"type": "alarm", "time": "07:30"},
    {"type": "light", "device": "desk_lamp", "state": "on"},
    {"type": "game", "name": "trivia"},
    {"type": "photo"},
    {"type": "move", "cmd": "forward", "steps": 3}
  ]
}
```

Action ESP-A-তে allow-list দিয়ে validate হবে। অচেনা কিছু ignore হবে।
