# Buno — Prototype Plan, Phase 0a + Phase 1

**মেইন ফাইল:** `Buno_plan.md`
**এই ফাইল:** **Phase 0a (ESP-A risk spike) + Phase 1 (ESP-B body)**-এর সম্পূর্ণ বিস্তারিত পরিকল্পনা — স্ক্র্যাচ থেকে কী করতে হবে, কেন করতে হবে, কীভাবে করতে হবে।
**Version:** 3.4 — 2027-01-02 (v2.4 coding + v1.4 text pin map)। Buno এখন দুটো ESP32-S3 দিয়ে চলবে: **ESP-A "Mind"** (`firmware_mind`: XiaoZhi fork + `buno-mind` + `main/buno/`) আর **ESP-B "Body"** (`firmware_body`: নিজস্ব ESP-IDF project `buno-body`)। দুইটি INMP441 বাম/ডান headphone-circle-এ (GPIO6/I2S0 left, GPIO15/I2S1 right; GPIO6 NOT free/LDR, GPIO16 AMP_SD); final light bare LDR ESP-A GPIO10 **implemented** (`light_logic.h`/`light_monitor.cc`; BH1750/auto-brightness code removed; real-room calibration pending), final display bare 2.01" 240×296 ST7789P3 landscape (240×240 bench prototype only; driver migration pending), ESP-B GPIO1 reserved headset sense, DVP fallback dropped (USB UVC only), M6 camera user request-এ deferred, G8 pending। Visual pin PDF v1.2-কে manual regenerate করতে হবে (still stale).

---

## ১. Goal — এই ধাপে আমরা কী বানাচ্ছি, কেন বানাচ্ছি

### ১.১ Goal (এক লাইনে)
Phase 0a-তে হাতে থাকা ESP32-S3 (ESP-A) দিয়ে দুই-mic audio/DOA ও বাংলা cloud ঝুঁকি যাচাই করা; Phase 1-এ দ্বিতীয় ESP32-S3 (ESP-B) দিয়ে Buno-র **কাজ করা body** বানানো — মুখে এক্সপ্রেশন দেখাবে, স্পর্শ/ঝাঁকুনি ও পরিবেশ তথ্য নিয়ে প্রতিক্রিয়া দেবে, ESP-A না থাকলেও নিজে idle animation চালাবে — কোনো হাঁটাচলা বা মোবাইল অ্যাপ ছাড়াই। M6 camera/G8 আপাতত deferred। ESP-B প্রথম দিন থেকেই **final body controller** হিসেবে বানানো হবে।

### ১.২ কেন আগে Prototype, কেন এইভাবে?
- **দুটো chip, দুটো দায়িত্ব:** একটা chip-এ Wi-Fi/TLS, wake-word, camera আর display একই দুই core আর PSRAM bandwidth-এর জন্য লড়ে; flash write cache stall করে display/audio-তে glitch আনে; আর crash বা Wi-Fi stall হলে reflex-ও থেমে যায়। দুটো chip এই সমস্যাগুলো আলাদা করে দেয় — EMO-জাতীয় robot-ও একাধিক chip ব্যবহার করে।
- **ESP-B আগে পাকা করা:** display, expression, touch, IMU, gas, reflex — এগুলো ESP-B-তেই থাকবে final-এও। Phase 1-এ laptop script ESP-A-র ভূমিকা নেবে final protocol দিয়েই, তাই আসল ESP-A এলে ESP-B firmware বদলাতে হবে না।
- **ESP-A-র ঝুঁকি আগে যাচাই (Phase 0a):** 2-mic left/right capture ও DOA, বাংলা cloud আর একসাথে workload — G1/G3/আগাম G4 দিয়ে যাচাই হবে। Camera/G8 এখন M6-তে deferred।
- **ঝুঁকি কমানো:** একসাথে সবকিছু (camera + servo + AI) করলে কোনটা ভাঙল বোঝা যায় না। এক ধাপে একটা জিনিস।
- **EMO-র আদলে:** EMO-ও প্রথমে core (wake-word, face, touch, idle) পাকা করেছিল, তারপর vision/mobility যোগ করেছে। আমরাও সেই পথেই যাচ্ছি।

### ১.৩ এই ধাপ শেষে সফল মানে কী? (Done Criteria)
- **Phase 0a:** G1 (2-mic left/right audio/DOA), G3 (বাংলা/English cloud), আর আগাম G4 যাচাই। G8 camera test M6 deferred; pass দাবি নয়।
- **Phase 1:** **৩৬টা base expression** চোখে-মুখে দেখায় (৩৬ × ৩ × ৫ = ৫৪০ preset addressable), transition smooth, ≥২৫ fps average।
- মাথায় হাত বুলালে খুশি হয়, ঝাঁকালে বিরক্ত/অবাক হয়, পরিবেশ sensor থেকে BMP280 reading আসে — §৭.৩-এর (Final plan) সব reflex reaction কাজ করে।
- Laptop script-এর সাথে final protocol-এ চলে; G2 link test পাস (আসল ESP-A + ESP-B দিয়েও)।
- Heartbeat loss-এ ১.৫ সেকেন্ডের ভেতর safe state-এ যায়, আর ESP-A না থাকলেও ESP-B নিজে idle animation চালিয়ে যায় (display কখনো freeze হবে না)।
- টানা ২ ঘণ্টা soak-এ crash হয় না, free heap stable থাকে।

### ১.৪ এই ধাপে যা থাকবে না (Scope-এর বাইরে)
- মিনি-কম্পিউটার brain — পুরোপুরি বাদ। দুটো ESP32-S3-ই final architecture।
- হাঁটাচলা / servo পা — Phase 4 / M9 (M0 static, M1 lean/wiggle, M2a shuffle/চাকা, M2b ২ পা G6 gate-এর পর, M3 edge/obstacle/docking)। Servo সিদ্ধান্ত: **4× MG90S metal-gear + 2 spare**, সরাসরি ESP-B GPIO 15, 7, 6, 5-এ LEDC PWM দিয়ে (PCA9685 নেওয়া হচ্ছে না); SG92R শুধু হালকা ধাক্কা-খায়-না অংশে।
- পুরো vision (face recognition, enrollment) — Phase 3; Phase 0a-তে শুধু G8 camera যাচাই
- মোবাইল অ্যাপ — পরে (web portal ESP-A থেকে, Phase 2)
- লোকাল LLM — চলবে না; জটিল কথা Gemini cloud দিয়ে হবে (EMO-র মতোই)
- Battery / Qi — **Prototype battery-তে চলবে না, 5V charger-এ চলবে।** Final charging: coil/skateboard dock normal charging, USB-C backup/fast, exact Qi module unconfirmed (plain 5W final নয়); IP2312 never 9V PD — নিচে §৩.৪-এ নোট দেখো।

---

## ২. Architecture — কে কী করবে

```
                    ┌─────────────────────────────┐
                    │           Cloud             │
                    │   Gemini • TTS • Weather    │
                    └──────────────▲──────────────┘
                                   │ Wi-Fi (শুধু ESP-A)
┌──────────────────────┐  UART1    ┌─────────────────────────────┐
│  Laptop script       │  921,600  │  ESP-A "MIND"               │
│  tools/laptop_mind.py│◄─────────►│  ESP32-S3 N16R8 (হাতে আছে)  │
│  (Phase 1-এ ESP-A-র  │  baud     │  2× mic • Speaker • Camera  │
│   ভূমিকায়)           │           │  LDR(GPIO10) • Wake-word    │
└──────────┬───────────┘           └──────────────┬──────────────┘
           │ UART1 921,600 baud                   │ UART1 921,600 baud
           │ (command/event শুধু)                 │ (command/event শুধু)
           ▼                                      ▼
                    ┌─────────────────────────────┐
                    │  ESP-B "BODY"               │
                    │  ESP32-S3 N16R8 (দ্বিতীয়টা) │
                    │  Display • Touch • IMU      │
                    │  ToF • Drop ×4               │
                    │  GPIO1 headset (reserved)   │
                    │  BMP280 • INA226              │
                    │  4× servo GPIO 15/7/6/5 (পরে)│
                    └─────────────────────────────┘
```

| Item | ESP-A "Mind" | ESP-B "Body" |
|---|---|---|
| Board | ESP32-S3 N16R8 DevKitC-1  | দ্বিতীয় ESP32-S3 N16R8 DevKitC-1  |
| Wi-Fi/BT | ব্যবহার হবে (শুধু Wi-Fi) | **ব্যবহার হবে না**, compile-ও হবে না |
| Audio | 2× INMP441 (left GPIO6/I2S0 master RX+TX duplex; right GPIO15/I2S1 slave RX), MAX98357A + 3 W speaker, 16 kHz mono s16 AFE input | নেই |
| Vision | camera, face detect/recognize, ArUco dock marker (পরে), photo | নেই |
| Brain logic | XiaoZhi stack (`xiaozhi-esp32-server` main / `xiaozhi.me` backup), mood/behavior engine, skill (alarm/timer/reminder/to-do/weather/games/smart home), conversation memory, XiaoZhi provisioning, offline phrase bank (M10 assets), ESP-A-র OTA আর ESP-B-তে OTA forward | নেই (কিন্তু ESP-B নিজে idle behavior animate করে) |
| Display | নেই | Final: bare 2.01″ 240×296 ST7789P3 landscape behind black acrylic; bench 240×240 prototype only; expression engine, clip player, overlay |
| Sensor/actuator | MIC-mute sense (GPIO1); bare LDR on GPIO10 implemented (BH1750/auto-brightness code removed; `light_logic.h` constants; real-room calibration pending) | touch (TTP223), IMU (MPU6050), ToF (VL53L0X), **BMP280 (0x76)**, 4 bare TCRT5000L drop sensor, 4 servo সরাসরি GPIO 15/7/6/5 (LEDC PWM), **INA226 (0x40)**, SERVO_EN (GPIO2); GPIO1 reserved headset sense (design unconfirmed) |
| Real-time নিয়ম | stall হতে পারে (Wi-Fi/TLS); safety-র জন্য কখনো দরকারি না | সব reflex (edge, lift, fall, stall, brownout) আর safe state |
| Framework | **ESP-IDF v6.x (`release/v6.1`)** — `78/xiaozhi-esp32` fork (`buno-mind` + `main/buno/`) | **ESP-IDF v6.x (`release/v6.1`)** — নিজস্ব `buno-body`, `esp_lcd` ST7789 + clean-room procedural renderer (GPL code কপি নয়) |

**Two-board sync-এর সারাংশ** (পুরো সাতটা নিয়ম Final plan §৩-তে): প্রতিটা state-এর একজনই মালিক (ESP-A mind state, ESP-B body state); command level-triggered — desired state বদলালে পাঠানো হয় আর অন্তত প্রতি ১ সেকেন্ডে repeat হয়, তাই হারানো frame নিজে সেরে যায়; ESP-B স্বয়ংসম্পূর্ণ — ESP-A না থাকলেও blink/saccade/breathing/sleep নিজে চলবে; গুরুত্বপূর্ণ event acknowledge হয়, কিন্তু reflex কখনো ack-এর অপেক্ষা করে না; দুজনেই 5 Hz `HEARTBEAT` পাঠায়, ESP-B তার applied desired state-এর CRC16 hash সহ — mismatch হলে ESP-A `STATE_SYNC` পাঠায়; ১.৫ সেকেন্ড নীরবতা → ESP-B safe state, ESP-B ৩ সেকেন্ড নীরব → ESP-A log করে `HELLO` retry করে, তারপর EN line pulse করে; lip-sync-এর জন্য ESP-A বাজানো audio-র RMS envelope `MOUTH_LEVEL` হিসেবে 30 Hz-এ পাঠায়; যেকোনো board আগে boot হতে পারে, কেউ কারো জন্য আটকে থাকবে না।

---

## ৩. Hardware — কী কী লাগবে

### ৩.১ কেনার লিস্ট (Phase 0a + Phase 1, ক্যামেরা হাতে আছে)

**ESP-A list (Phase 0a):**

| # | Component | Spec | দাম (যাচাই করা) |
|---|---|---|---|
| A1 | ESP32-S3 | N16R8 DevKitC-1 | **আগে থেকেই আছে — কিনতে হবে না** |
| A2 | Microphone ×2 | INMP441, I2S digital MEMS | ৳230 × 2 = **৳460** (VoltH BD) |
| A3 | Amplifier | MAX98357A, I2S DAC + Class-D amp | **৳210** (IoTNest BD) |
| A4 | Speaker | 4Ω 3W mini cavity | **৳85** (IoTNest BD) |
| A5 | USB-A female breakout | Fallback-এর জন্য শুধু (প্রধান পথ: camera সরাসরি ESP-A-র `'USB'` Type-C port-এ) | দাম যাচাই হয়নি |
| A6 | USB-UART adapter | 3.3V, debug/backup (board-এ onboard CH343P `'COM'` port আছে) | দাম যাচাই হয়নি |
| A7 | Camera | হাতে থাকা USB Type-C UVC (720P, 120°) | **আগে থেকেই আছে** |

**ESP-B list (Phase 1):**

| # | Component | Spec | দাম (যাচাই করা) |
|---|---|---|---|
| B1 | ESP32-S3 | দ্বিতীয় N16R8 DevKitC-1 | দাম যাচাই হয়নি |
| B2 | Display | **Prototype bench module: 1.54" ST7789, 240×240, SPI, non-touch** — **final নয়**; final bare 2.01" 240×296 ST7789P3 landscape, 15-pin FPC, no PCB (FPC details `[VERIFY]`) | Prototype module **৳495** RoboticsBD (stock যাচাই করবে) |
| B3 | Touch | TTP223 capacitive module | **৳20** (Robo Orion) |
| B4 | IMU | GY-521 MPU6050, 6-axis | **৳229** (RoboticsBD, clone chip; original gold-plated ৳410) |
| B5 | BMP280 | temperature/pressure (humidity নেই), I2C 0x76 | কেনা হয়েছে (2026-12-14) |
| B8 | Jumper wire | 60pcs combo (M-F, M-M, F-F) | **৳140** (Electrapac) |
| B9 | ToF | VL53L0X (ESP-B I2C-তে); **BH1750 dropped and code removed** — final light bare LDR ESP-A GPIO10 implemented (`light_logic.h` constants; real-room calibration pending) | দাম যাচাই হয়নি |
| B10 | Drop sensor ×4 | ৪টি bare TCRT5000L + 4×220Ω + 4×10kΩ resistor | কেনা হয়েছে |
| B11 | Power gauge | **INA226** module (I2C 0x40, ≤20 mΩ shunt) | কেনা হয়েছে |
| B12 | Power (bench) | 5V 2A phone charger + USB-C cable | ঘরে থাকা |

**মোট (যাচাই করা দামের item, ২ mic): ৳1,759** (delivery আলাদা)। Camera/G8 deferred; camera হাতে আছে, এখন M6-তে কাজ হবে না। বাদ থাকল: দ্বিতীয় ESP32-S3, USB-A breakout, USB-UART adapter, BMP280, ToF, LDR/light, drop sensor, INA — এগুলোর দাম যাচাই হয়নি।

### ৩.২ কেন এই পার্টসগুলোই? (Logical সিদ্ধান্ত)
- **দুটো ESP32-S3 কেন:** এক chip-এ Wi-Fi/TLS + wake-word + camera + display প্রতিযোগিতা করে, flash write-এ glitch আসে, crash হলে reflex-ও থামে। দুটো chip-এ ESP-A stall হলেও ESP-B-র reflex আর মুখ চলতে থাকে। আর audio link দিয়ে পাঠাতেই হয় না — mic, speaker, cloud সব ESP-A-তেই।
- **INMP441, MAX4466 না:** MAX4466 analog — ESP32-র ADC-তে Wi-Fi-র শব্দ (hiss) ঢোকে, voice recognition খারাপ হয়। INMP441 digital I2S — পরিষ্কার, 24-bit, STT/cloud AI-এর জন্য সঠিক।
- **দুই mic-ই final M7 design:** headphone-এর দুই circle-এ বাম/ডান INMP441। GPIO6/I2S0-এর বাম mic mono AFE input; GPIO15/I2S1 slave-এর ডান mic cross-correlation DOA-তে জোড়া হবে। ফল শুধু left/right, 360° বা angular accuracy নয়।
- **Camera সিদ্ধান্ত (G8):** হাতে থাকা USB UVC camera-র chip আর full-speed support নিশ্চিত না। ESP32-S3-র UVC host driver-এর শর্ত: USB 1.1 full-speed compatible camera, MJPEG output, isochronous endpoint max packet ≤ 512, bandwidth < 4 Mbps (iso) / < 8.8 Mbps (bulk); প্রকাশিত example-এ 800×480@15 fps (bulk) বা 480×320@15 fps (iso) পর্যন্ত পাওয়া গেছে। Planning-এ **480×320** ধরতে হবে, 720p bonus। **USB UVC only; DVP fallback dropped (2026-12-31, pin-এ আঁটে না)**; M6 deferred, G8 pending।
- **Display touch না:** মুখ দেখানোই কাজ, input voice + touch + IMU দিয়ে হবে। Prototype bench `240×240` module ৳495; **final bare 2.01" 240×296 ST7789P3 landscape behind black acrylic** (15-pin FPC, no PCB; FPC details `[VERIFY]`); JD9853 photo reference only, not our driver.
- **Light sensor (final, implemented 2027-01-02):** BH1750 dropped and its code removed; bare LDR on ESP-A `GPIO10` ADC node (`3.3V -> LDR -> GPIO10 -> 10kΩ -> GND`, top-front facing up), **no auto-brightness**. Filtered 100 ms/4× oversample/8-sample window, hysteresis `<=600` dark/`>=1200` bright, serial raw/filtered logs every 1 s; constants only in `firmware_mind/main/buno/light_logic.h`. Sudden light/dark → scared/startled + small sound + limb twitch (15 s cooldown); prolonged dark → yawn (~3 min), sleepy slow-blink (~3.5 s later), gradual sleep (~5 min); idle 10–15 min (default 12 min) → display off + IMU/ToF/BMP280 quiet while touch/drop direct reads stay live; wake by `"Buno"` or top touch even in dark; soft sleep, not deep sleep. Real-room threshold calibration pending hardware.
- **MPU6050 clone কেন চলবে:** shake/movement-এর জন্য নির্ভুলতা দরকার নেই, শুধু ত্বরণের পরিবর্তন ধরতে পারলেই হবে।
- **Reflex sensor কেন ESP-B-তে:** edge/obstacle-এর সিদ্ধান্ত দ্রুত নিতে হয় — ESP-A-র উত্তরের অপেক্ষা করা যাবে না। Reflex sensor সব ESP-B-তে, ESP-A-তে শুধু camera/cloud/memory/সিদ্ধান্ত।

### ৩.৩ Pin Plan — দুটো বোর্ডের (text map v1.4; visual PDF v1.2 manual update pending)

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
| 8 / 9 | I2C SDA / SCL | MPU6050 0x68 · VL53L0X 0x29 · **BMP280 0x76** · **INA226 0x40** (PCA9685 না থাকায় INA 0x40-তেই থাকে)। 400 kHz; পুরো bus-এ এক জোড়া 4.7kΩ pull-up। BH1750 0x23 dropped and code removed (no probe) |
| 16 | Touch (TTP223 OUT) | |
| 39 / 40 / 41 / 42 | Drop sensor FL / FR / BL / BR | ৪ bare TCRT5000L (220Ω LED + 10kΩ collector)। debug USB-Serial/JTAG-এ GPIO 19/20 ফ্রি |
| 15 / 7 / 6 / 5 | SERVO_1..4 (hip L, hip R, ankle L, ankle R) | সরাসরি LEDC PWM, প্রতিটায় 10kΩ pull-down |
| 2 | SERVO_EN | active high, servo-rail P-FET/N-FET switch-এ; 100 kΩ pull-down |
| 17 / 18 | UART1 TX / RX → ESP-A-র link | 1 kΩ series resistor |
| 4 | A_RESET | open-drain output, ESP-A-র RST pin-এ |
| 1 | **reserved headset sense** | design/circuit unconfirmed; never LDR |
| 38, 47 | **spare** | |

**ESP-A "Mind" pin map:**

| GPIO | Function | Note |
|---|---|---|
| 5 | I2S BCLK | I2S0 master output; I2S1 slave-এর input হিসেবেও routed |
| 4 | I2S WS | একই |
| 6 | I2S0 DIN (RX) | বাম mic (L/R=GND; mono AFE input) |
| 15 | I2S1 DIN (RX, slave) | ডান mic (L/R=GND; DOA input) |
| 7 | I2S0 DOUT (TX) | MAX98357A DIN (একই I2S0 port: full duplex) |
| 16 | AMP_SD | amp on/mute (high=on, low=mute) |
| 17 / 18 | UART1 TX / RX → ESP-B-র link | 1 kΩ series resistor |
| 8 / 9 | I2C SDA / SCL | optional DS3231 RTC (0x68) only; DVP fallback dropped |
| 1 | MIC_MUTE_SENSE | hardware DPDT mic-mute switch পড়বে (internal pull-up) |
| 2 | B_RESET | open-drain output, ESP-B-র RST pin-এ |
| 19 / 20 | USB D− / D+ | UVC camera (USB UVC only; DVP fallback dropped) সরাসরি বোর্ডের নিজস্ব `'USB'` Type-C port-এ (header 19/20-এ তার না)। **ESP-A-তে `USB-OTG` pad CLOSE**, `IN-OUT` OPEN, power `'COM'` port pigtail দিয়ে। Flash/log `'COM'` port দিয়ে। M6 deferred |
| 10 | **LDR ADC node** | implemented bare LDR: `3.3V -> LDR -> GPIO10 -> 10kΩ -> GND`, top-front facing up; BH1750/auto-brightness code removed; `BUNO_LDR_GPIO = GPIO_NUM_10`; **GPIO6 NOT free/LDR, GPIO16 stays `AMP_SD`** |
| 11–14, 21, 38–42, 47 | spare | DVP fallback dropped, তাই আর reserved নয়; `BUNO_CAM_EN_GPIO` removed, GPIO14 spare |

Cross-wiring: A.TX(17) → B.RX(18), A.RX(18) ← B.TX(17), common GND, তার < 15 cm, GND-র সাথে twisted।

**I2S মূল সমাধান (ESP-A):** I2S0 **full-duplex**-এ বাম mic + amp চালায়; I2S1 **slave RX** shared BCLK/WS-এ ডান mic capture করে। Start order: আগে I2S1 slave, তারপর I2S0 master। GPIO6-এর mono channel XiaoZhi AFE-তে থাকবে; দুই channel-এর cross-correlation DOA-তে ব্যবহৃত হবে। Synthetic host test hardware sync বা G1 প্রমাণ করে না।

### ৩.৪ Power ও Safety (Prototype)
- **Prototype battery-তে চলবে না — 5V 2A charger (bench)।** Native USB port camera-র জন্য ব্যবহৃত হলে ESP-A-কে তার UART/CP2102 port দিয়ে power দেবে। Amp-এর VIN 5V দিলে জোরে বাজবে।
- **Battery gauge: INA226 monitor-ই primary gauge** (coulomb counting + resting-voltage correction), ESP-B-র I2C-তে **0x40**, ≤20 mΩ shunt (শান্ট battery + তারে)। Voltage-divider curve বা কোনো charger module-এর I2C-র উপর নির্ভর করা হবে না।
- **Low-battery threshold (সব জায়গায় একটাই table):** ≤30% notice · ≤20% low-battery face + spoken notice · ≤12% অপ্রয়োজনীয় হাঁটা বন্ধ, dock চেনা থাকলে সেদিকে যাবে · ≤8% **বা** filtered loaded voltage <3.4V (১০ s) → safe shutdown sequence।
- **Final charging (এই ধাপে বানানো হবে না, শুধু জেনে রাখো):** coil/skateboard dock normal charging; USB-C backup/fast; exact Qi module unconfirmed (plain 5W final নয়)। **IP2312 (5V input — কখনো 9V PD নয়!)** → 1S 4000–5000 mAh cell (PCM ≥5A) + আলাদা 5V logic boost (≥2.5A) ও 5–6V servo boost (≥3A, `SERVO_EN` switch)। IP2312-তে power-path নেই, তাই dock mode-এ load ≤ ~1W রাখতে হবে। **Capacitors mandatory:** bulk + decoupling on both ESP rails, servo rail, and amp। Final body: EMO exact size achieved (depth `64.81 mm`, height `65.6 mm`, width `72 mm`); final stacked custom PCB (DevKits will not fit), main PCB target `64×57 mm`, max `65×58 mm`, corners `R>=4 mm`। পুরো detail `Buno_Pin_Diagram.md`-এ। Power budget-এর সংখ্যাগুলো *(estimate)*, G5 gate-এ INA measurement দিয়ে যাচাই হবে।
- **BMP280 (ESP-B I2C 0x76):** temp+pressure (humidity নেই)। sleep/forced mode-এ default; on-demand `ENV_REQ`-এ wake করে one-shot measurement নিয়ে sleep-এ ফেরে। বন্ধ body-তে heat/self-heating bias হবে, vent ও thermally isolated mount রাখবে; reference thermometer দিয়ে offset calibrate করবে এবং ±1–2 °C comfort indication হিসেবে দেখাবে *(estimate)*।

## ৪. Software — কী দিয়ে বানাবে

### ৪.১ Stack
- **Framework:** দুটো বোর্ডেই **ESP-IDF v6.x (`release/v6.1`)** (`78/xiaozhi-esp32` ≥ 6.0.1 চায়)। ESP-A = XiaoZhi fork (`buno-mind` + `main/buno/`); ESP-B = নিজস্ব ESP-IDF project (`buno-body`)।
- **Display (ESP-B):** `esp_lcd` (current bench ST7789 240×240; final bare 2.01" 240×296 ST7789P3 landscape — migration later, FPC details `[VERIFY]`, SPI, DMA) + নিজস্ব clean-room procedural renderer (৩০ fps, dirty-rect; কোনো GPL code কপি নয়)।
- **Audio (ESP-A):** ESP-IDF I2S driver — I2S0 full-duplex (RX mic + TX amp), I2S1 slave RX।
- **Python শুধু host tool-এ:** `tools/laptop_mind.py`, `tools/fake_body.py`, protocol generator। Firmware সব C/C++।
- **Storage:** NVS (settings) + LittleFS (clip/sound file); ESP-A-তে optional SD module (photo/phrase bank)। Dual OTA partition দুটো বোর্ডেই।

### ৪.২ FreeRTOS ভাগ (দুটো বোর্ড)
- **ESP-B:** Core 0-তে link + reflex + sensor; Core 1-এ display render (30 fps) + gait/servo + power logic।
- **ESP-A (প্রস্তাব, G4 measurement দিয়ে ঠিক হবে):** AFE/wake-word, Wi-Fi/TLS/cloud, Opus encode/decode, playback, camera/face, mood engine, portal, link — কোনটা কোন core-এ যাবে সেটা G4-এর CPU/PSRAM headroom মেপে ঠিক করা হবে।

### ৪.৩ State Machine
- **ESP-B reflex/idle FSM:** idle animation (blink ২–৬ s random, saccade, breathing), reflex reaction, sleep sequence, আর safe state (ESP-A ১.৫ সেকেন্ড নীরব হলে servo relax, confused/sleepy face, reflex চালু থাকবে) — ESP-A ছাড়াই চলবে। Light/idle behaviour implemented 2027-01-02: sudden light/dark → scared/startled + small sound + limb twitch (15 s cooldown); prolonged dark → yawn (~3 min), sleepy slow-blink, gradual sleep (~5 min); idle 12 min (10–15 min window) → display off + IMU/ToF/BMP280 quiet while touch/drop direct reads stay live; wake by `"Buno"` or top touch even in dark; soft sleep (`SLEEP_CMD`/`STATE_SYNC.sleep_mode`), not deep sleep; ESP-A owns LDR (`GPIO10`, no BH1750/auto-brightness) policy and commands ESP-B over UART।
- **ESP-A mood engine:** valence, arousal, energy, social, curiosity (0–1) — ধীরে decay হয়, time-of-day effect থাকে, প্রতি মানুষের familiarity থাকে। Input: ESP-B-র event, wake/speech, face দেখা/চেনা, idle time, cloud reply-র emotion tag। Output: `EXPR_SET`, `CLIP_PLAY`, `GAZE_SET`, `MOVE`, sound। Cloud emotion tag mood-কে nudge করে, সরাসরি মুখ control করে না।

### ৪.৪ Protocol — প্রথম দিন থেকেই Final Protocol
- **Transport:** UART1, 8N1, **921,600 baud**, COBS framing (`0x00` দিয়ে শেষ), CRC16-CCITT, max payload 1024 B। Traffic শুধু control আর event (< ~5 KB/s, capacity-র ~5%)। **এই link-এ কোনো audio যাবে না।** Sound ESP-A বাজাবে; ESP-B reflex-এ `SOUND_REQ` পাঠাবে।
- **Frame:** `[type u8][flags u8][seq u16][len u16][payload ≤1024 B][crc16 u16]`, COBS-encoded।
- **Sync নিয়ম:** §২-এর সারাংশ দেখো; পুরো সাতটা নিয়ম Final plan §৩-তে।
- **Tooling:** একটাই `shared/protocol.yaml` থেকে দুটো বোর্ডের জন্য C header generate হবে। Laptop script: `tools/laptop_mind.py`।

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

---

## ৫. Feature-by-Feature — ১৫টা Core Feature কীভাবে করবে

### ৫.১ দ্বিভাষিক কথোপকথন (বাংলা + ইংরেজি) — ESP-A + cloud
- **কী:** বাংলায় বললে বাংলায়, ইংরেজিতে বললে ইংরেজিতে উত্তর।
- **কীভাবে:** 2 mic (GPIO6 mono AFE input + GPIO15 DOA channel) → ESP-A → cloud। Default path: Opus-encoded mono utterance এক call-এ Gemini-তে, persona prompt সহ structured JSON ফিরবে। Fallback: cloud STT (Google Cloud Speech-to-Text bn-BD/en-US), তারপর text LLM-এ।
- **বাংলা সত্যিটা:** offline বাংলা speech recognition v1-এ নেই — **cloud STT/TTS-ই ভরসা**। Offline শুধু wake-word, touch, portal button, phrase bank (~60–150 Bangla/English phrase, Opus/ADPCM-এ flash/SD-তে) আর optional কয়েকটা fixed English command (ESP-SR MultiNet **[VERIFY]**)।
- **Done:** বাংলা প্রশ্নে বাংলা উত্তর, ইংরেজিতে ইংরেজি উত্তর — ১০টা প্রশ্নে ৮টায় সঠিক (Gate G3: ৫০টা আসল utterance-এ intent accuracy ≥৮৫%)।

### ৫.২ ডিসপ্লে এক্সপ্রেশন (৫৪০ preset) — ESP-B
- **ভুল ধারণা ভাঙা:** ৫০০+ ছবি জমিয়ে রাখা যাবে না — Flash-এ ধরবে না। EMO-ও ছবি জমায় না।
- **সঠিক পদ্ধতি — Procedural animation:** চোখের আকার, পলক, মুখের আকার, মাথার কাত, শব্দ, timing — এই কয়টা parameter মিলিয়ে expression বানানো। **৩৬ base × ৩ intensity × ৫ modifier = ৫৪০ preset**, সাথে gaze/blink/breathing layer আর ~১৫০টা হাতে বানানো animation clip (JSON timeline, ESP-B play করবে)।
- **কীভাবে:** `esp_lcd` ST7789 + নিজস্ব clean-room vector চোখ/মুখ renderer — rounded rect, arc, line দিয়ে, sprite (current bench 240×240; final landscape 240×296 bare 2.01" ST7789P3), DMA-তে push, 30 fps target, dirty-rectangle update।
- **Done:** ৩৬ base expression-এর সবগুলো চোখে দেখা যায়, ≥২৫ fps average, ৫৪০ preset addressable।

### ৫.৩ ইমোশনাল সাউন্ড — ESP-A বাজাবে
- Expression-এর সাথে ছোট beep/chirp (৩০–৬০টা, code-এ synthesize করা) — MAX98357A + speaker-এ, ESP-A থেকে। ESP-B reflex-এ `SOUND_REQ` পাঠাবে। Low-battery warning ESP-B-র display-এ দেখাবে। Volume cap ~৭০%।

### ৫.৪ ওয়েক-ওয়ার্ড "Buno" (ESP-A — implemented 2026-12-30)
- **Implemented:** board `buno-mind` defaults to a single English MultiNet phrase `"buno"` (display `"Buno"`, language `"en"`, threshold `20` / 0.2) with `mn6_en`; firmware logs selected/fallback model and every detection score. Also added `self.buno.set_emotion` MCP tool. Source commits `eb4c8c8e`, `ea0ca1d9`, recorded in `977740e4`; CI-green.
- **Fallback:** built-in WakeNet `"Hi ESP"` remains via `--wake-word hiesp` (or `disabled`); touch-to-talk (`EVT_TOUCH`) also remains.
- **Hardware test pending:** physical INMP441 mics/speaker had not arrived; verify `"buno"` wakes reliably and tune threshold/score from serial logs. Target still ≥৯০% (১ m, শান্ত ঘর), false accept ≤১/hour.
- **No current-plan wording** of custom `[VERIFY]`/Hey/Hello Buno remains; those are superseded.

### ৫.৫ হাইব্রিড AI — ESP-A
- **অফলাইন:** reflex (ESP-B), touch, phrase bank, face recognition, clock/alarm (optional DS3231), fixed জোকস — internet ছাড়াই।
- **ক্লাউড (Gemini API):** সাধারণ জ্ঞান, গল্প, জটিল প্রশ্ন, আবহাওয়া, নিউজ।
- **নিয়ম:** Wi-Fi না থাকলে অফলাইন কাজগুলো চলবে, ক্লাউড কাজে "ইন্টারনেট নেই" বলবে — crash করবে না। Local LLM নেই।

### ৫.৬ ক্যাপটিভ পোর্টাল / ওয়েব কনফিগারেশন — ESP-A
- ESP-A-তে captive portal আর web UI: চেনা Wi-Fi না থাকলে AP mode "Buno-Setup", admin PIN ESP-B-র display-তে দেখাবে।
- Wi-Fi পাসওয়ার্ড, API Key, ভাষা, থিম বদলানো যাবে। Key UI-তে write-only, NVS-এ থাকবে (পরে flash/NVS encryption ভাবা যায়), কখনো code-এ hardcode বা log-এ না।
- সাথে status page: Wi-Fi, battery, free memory, শেষ কথা — কী চলছে দেখা যাবে।

### ৫.৭ ভয়েস কন্ট্রোল ও নেভিগেশন — ESP-A, overlay ESP-B-তে
- "ভলিউম বাড়াও", "পরেরটা দেখাও", "সেটিংস খোলো" — এই কমান্ডগুলো intent হিসেবে ধরবে, display-র menu voice-এ ঘোরানো যাবে (ESP-A → ESP-B `OVERLAY`)।

### ৫.৮ ভয়েস গেমস — ESP-A
- Trivia/Quiz (Gemini থেকে প্রশ্ন), Rock-Paper-Scissors (voice-এ "পাথর/কাগজ/কাঁচি"), সংখ্যা আন্দাজ — ছোট, মজার, ১–২ মিনিটের গেম। হারলে/জিতলে আলাদা expression।

### ৫.৯ মোশন ও ঝাঁকুনি (MPU6050) — ESP-B
- Accelerometer-এর মান 2g-র বেশি হলে ঝাঁকুনি ধরা হবে। হাতে তুললে = কৌতূহলী চোখ, উল্টো করলে = মাথা ঘোরা expression + "আমাকে নামাও!" শব্দ (`SOUND_REQ`), ঝাঁকালে = বিরক্ত। Free-fall-এ servo off, `SERVO_EN` low — ESP-A-কে জানানোর আগেই।
- MPU6050-র I2C address 0x68 — ESP-B bus-এ ToF 0x29, BMP280 0x76, INA226 0x40 — আলাদা address, conflict নেই। BH1750 0x23 dropped and removed from code (no probe; LDR is on ESP-A GPIO10)।

### ৫.১০ দুই মাইক্রোফোন — left/right DOA — ESP-A
- **Final:** exactly two INMP441 headphone-এর বাম/ডান circle-এ। GPIO6/I2S0 left stream mono হিসেবে wake-word/ASR-এ যাবে; GPIO15/I2S1 slave right stream-এর সাথে normalized cross-correlation করে left/right direction নির্ণয় হবে। **GPIO6 NOT free and NOT LDR; GPIO16 stays `AMP_SD`; 4-mic design dropped.** ESP-A দিক বদলালে `GAZE_SET` পাঠায়; DOA link message হিসেবে যায় না।
- দুই mic থেকে শুধু left/right classification; 360° bearing বা ±30° accuracy দাবি নয়। Synthetic stereo host test হবে; real capture alignment, confidence threshold ও acoustic accuracy G1 hardware test pending।
- **Echo/barge-in v1 half-duplex:** Buno কথা বলার সময় mic uplink pause থাকবে; মাথায় touch করলে speech interrupt হবে। Speaker reference দিয়ে AEC (ESP-SR) v2 experiment **[VERIFY multi-mic support]**।
- Speaker থেকে mic দূরে রাখবে, volume ৬০–৭০%-এর বেশি না।

### ৫.১১ টাচ সেন্সর (TTP223) — ESP-B
- মাথার ভেতরে, প্লাস্টিকের গায়ে সমান করে লাগাবে — **কোনো ফাঁকা জায়গা (air gap) রাখা যাবে না**, ১ mm ফাঁকাই sensitivity কমিয়ে দেয়। ১–৩ mm প্লাস্টিকের ভেতর দিয়ে কাজ করে, ছিদ্র লাগে না।
- বাইরে একটা ছোট sticker/heart দিয়ে বুঝিয়ে দেবে কোথায় হাত দিতে হবে। Long touch-এ speech interrupt হবে।
- পরে ESP32-S3-র native touch + copper tape দিয়ে module ছাড়াই করা যাবে কিনা — Phase 6 experiment।

### ৫.১২ ডেইলি লাইফ — সময়, অ্যালার্ম, টাইমার, রিমাইন্ডার, টু-ডু — ESP-A
- NTP থেকে সময় সিঙ্ক (ESP-A), অ্যালার্ম/টাইমার ESP-A-তে চলবে, ESP-A `TIME_SYNC` দিয়ে ESP-B-কে সময় জানাবে। অ্যালার্ম বাজলে display-তে বড় ঘড়ি + শব্দ।
- ESP-A-র I2C-তে optional DS3231 RTC থাকলে offline-এও অ্যালার্ম চলবে।

### ৫.১৩ অটো Idle ও পাওয়ার স্ট্যাটাস — ESP-B + ESP-A policy
- Light/sleep behaviour (implemented 2027-01-02; bare LDR on ESP-A GPIO10, BH1750/auto-brightness removed): sudden light/dark → scared/startled expression + small sound + limb twitch (15 s cooldown); prolonged dark → yawn (~3 min), sleepy slow-blink, gradual sleep (~5 min); idle 12 min (10–15 min window) → display off + IMU/ToF/BMP280 quiet while touch/drop direct reads stay live; wake by `"Buno"` or top touch even in dark; **soft sleep, not deep sleep**। ESP-A না থাকলেও ESP-B নিজে idle/safe animation চালাবে; thresholds শুধু `light_logic.h`-এ; hardware calibration pending।
- **Threshold একটাই table:** ≤30% notice · ≤20% low-battery face + spoken notice · ≤12% অপ্রয়োজনীয় হাঁটা বন্ধ, dock চেনা থাকলে সেদিকে যাবে · ≤8% বা filtered loaded voltage <3.4V (১০ s) → safe shutdown। Prototype charger-এ চলবে বলে low-battery আচরণ display-তে simulated দেখানো যাবে; আসল battery logic Phase 5-এ।

### ৫.১৪ স্মার্ট হোম (IoT) — ESP-A (wanted later; route unchosen)
- Smart home পরে চাওয়া হয়েছে; route এখনো ঠিক হয়নি (Home Assistant proposed)। Voice-এ "লাইট জ্বালাও / ফ্যান বন্ধ করো" → ESP-A থেকে MQTT/Home Assistant-এ পাঠাবে (route decide হলে)। শুরুতে একটা smart plug/bulb দিয়ে টেস্ট করবে, পুরো বাড়ি একসাথে না।
- Wi-Fi না থাকলে "স্মার্ট হোম পাচ্ছি না" বলবে, hang করবে না।

### ৫.১৫ OTA ও লোকাল স্টোরেজ — ESP-A HTTPS, ESP-B ESP-A হয়ে
- ESP-A নিজের OTA HTTPS-এ dual-slot-এ নেবে। ESP-B-র image ESP-A download করে `FW_*` message-এ link দিয়ে stream করবে; ESP-B inactive slot-এ লিখবে, SHA-256 verify করবে, reboot করে ৩০ সেকেন্ডের ভেতর "healthy" confirm না করলে rollback হবে।
- Settings NVS-এ, ছোট sound/clip file LittleFS-এ, ESP-A-তে optional SD module photo/phrase bank-এর জন্য।

---

## ৬. নতুন ১২টা সহজ EMO ফিচার

| # | ফিচার | কীভাবে (সংক্ষেপে) | কোথায় |
|---|---|---|---|
| 1 | **আবহাওয়া** | Cloud/weather API থেকে আজকের আবহাওয়া বাংলায় বলবে + display-তে আইকন | ESP-A → ESP-B overlay |
| 2 | **মিউজিক / ইন্টারনেট রেডিও** | ছোট stream URL থেকে গান/রেডিও বাজাবে (speaker-এ) | ESP-A |
| 3 | **ঘড়ি ও ফটো মোড** | Display-তে বড় ঘড়ি; "ছবি তোলো" Phase 3-তে (camera ESP-A-তে) | ESP-B / Phase 3 |
| 4 | **Pomodoro** | ২৫ মিনিট কাজ + ৫ মিনিট বিরতি — টাইমার + expression | ESP-A |
| 5 | **জোকস ও গল্প** | Gemini থেকে ছোট জোকস/গল্প বাংলায় | ESP-A |
| 6 | **কয়েন টস / ডাইস** | "কয়েন ছুঁড়ো" বললে random — display-তে ফলাফল | ESP-A → ESP-B |
| 7 | **সকালের শুভেচ্ছা + নামাজের সময়** | সকালে জাগলে শুভেচ্ছা; নামাজের সময় (option) জানাবে | ESP-A |
| 8 | **কথোপকথনের স্মৃতি** | নাম, পছন্দ, আগের কথা ESP-A-র NVS/LittleFS-এ মনে রাখবে (শেষ ~৬ turn + ছোট profile) | ESP-A |
| 9 | **নাইট মোড / ঘুমের সময়সূচি** | রাতে display dim, শব্দ কম, সকালে জাগবে | ESP-A policy + ESP-B |
| 10 | **রুমের তাপমাত্রা-চাপ** | BMP280 ESP-B I2C 0x76-এ (temp+pressure); forced/sleep mode, ESP-A-র `ENV_REQ`-এ reading | ESP-B |
| 11 | **Light reaction (implemented 2027-01-02)** | **BH1750/auto-brightness code removed; bare LDR ESP-A GPIO10 (`light_logic`/`light_monitor`)** — sudden light/dark → scared/startled + small sound + limb twitch (15 s cooldown); prolonged dark → yawn, sleepy slow-blink, gradual sleep; idle 12 min → display off + IMU/ToF/BMP280 quiet (touch/drop stay live); wake by `"Buno"` or top touch even in dark; soft sleep, not deep sleep; real-room calibration pending | ESP-A (LDR) + ESP-B display/limbs |
| 12 | **ওয়েব পোর্টাল self-check** | ফোন থেকে status page — Wi-Fi, memory, শেষ error দেখা যাবে | ESP-A |

---

## ৭. বডি ডিজাইন (Prototype)

- **আকার:** টেবিলে বসার মতো ছোট বাক্স/মাথা — display সামনে, mic চারদিকে ছোট ছিদ্র, speaker নিচে/পেছনে sealed back-volume-এ, BMP280-এর জন্য ছোট vent ও thermal isolation, camera window আর shutter-এর জায়গা। **Final EMO exact size achieved: depth `64.81 mm`, height `65.6 mm`, body width `72 mm`.**
- **দুটো DevKit-এর জায়গা (prototype only):** prototype-এ ESP-A আর ESP-B DevKit বসবে; **final-এ DevKits fit হবে না — stacked custom PCB লাগবে**: main PCB target `64×57 mm`, max `65×58 mm`, corners `R>=4 mm`। DevKit-এর PCB antenna battery/metal/Qi coil থেকে দূরে রাখবে। **Capacitors mandatory:** bulk + decoupling on both ESP rails, servo rail, and amp (brownout prevention)।
- **Touch:** মাথার উপরে ভেতরে TTP223, বাইরে sticker দিয়ে চিহ্ন।
- **Metal বডি না:** metal/metallic paint touch-কে ব্লক করে, Wi-Fi signal-ও কমায়। সাদা প্লাস্টিক/PLA ১–২ mm সবচেয়ে ভালো।
- **Display:** **bench 240×240 module prototype only** (৳495-ish 1.54" module); **final bare 2.01" 240×296 ST7789P3 landscape behind black acrylic, 15-pin FPC, no PCB** (FPC tail/stiffener/contact side/pin-1/connector-vs-solder `[VERIFY]`); JD9853 photo reference only, not our driver।
- **Rough body আগেই:** শুরুতেই rough 3D-print / কার্ডবোর্ড body বানিয়ে সব component (দুটো DevKit, battery, Qi coil, servo, camera) বসিয়ে দেখবে — EMO সাইজে টাইট হবে। Volume constraint না, mass আর center of mass-ই constraint।

---

## ৮. বানানোর ধাপ (Build Order — একটার পর একটা)

**Phase 0a — ESP-A risk spike (২–৩ সপ্তাহ):**
১. **Audio (G1):** GPIO6/I2S0 left + GPIO15/I2S1 slave right capture; host-এ synthetic delayed stereo দিয়ে left/right classification। Parts এলে দুই দিক থেকে audio দিয়ে hardware sync, continuous capture ও gaze verify হবে; G1 এখনো pending।
২. **বাংলা cloud (G3):** ৫০টা আসল Bangla + English utterance দুটো cloud path-এ — intent accuracy ≥৮৫%।
৩. **Camera (G8):** M6 user request-এ deferred; এখন camera test বা implementation নয়। পরে G8 test হবে।
৪. **আগাম workload (G4):** wake-word/AFE + 2-mic capture + Wi-Fi TLS upload + TTS playback ৩০ মিনিট; camera 2 fps workload M6/G8 deferred থাকা পর্যন্ত pending।

**Phase 1 — ESP-B body (৪–৬ সপ্তাহ):**
৫. **Display একা:** ST7789-এ "Hello Buno" + চোখ আঁকা।
৬. **Expression engine + clip player:** ৩৬ base expression, ≥২৫ fps, ৫৪০ preset addressable।
৭. **Touch + IMU + ToF + LDR + BMP280 + INA226:** প্রতিটা sensor আলাদা টেস্ট, তারপর একসাথে। Light sensor এখন ESP-A-তে bare LDR `GPIO10` (`light_logic.h` constants, serial raw/filtered log; BH1750/auto-brightness code removed; real-room calibration hardware test-এ pending)।
৮. **Protocol + laptop script:** `tools/laptop_mind.py` দিয়ে `EXPR_SET`/`GAZE_SET` পাঠানো, event নেওয়া, heartbeat দেখা।
৯. **Reflex FSM + heartbeat/safe state + ESP-B idle autonomy:** heartbeat miss-এ ১.৫ সেকেন্ডে safe state; ESP-A না থাকলেও মুখ জীবন্ত থাকে।
১০. **আসল ESP-A-র সাথে link:** lip-sync test (`MOUTH_LEVEL`) + G2 gate।
১১. **২ ঘণ্টা soak test:** টেবিলে চালিয়ে রাখা — crash, গরম, free heap দেখা।

**নিয়ম:** এক ধাপে একটা জিনিস — দুটো জিনিস একসাথে ভাঙলে কোনটা ভাঙল বোঝা যায় না।

---

## ৯. টেস্ট চেকলিস্ট ও Gate (Phase 0a–1)

| Gate | Test | Pass |
|---|---|---|
| **G1 Audio (ESP-A)** | 2-mic capture GPIO6/I2S0 + GPIO15/I2S1 slave, audio বাজানোর সময়; left/right source test | Host synthetic left/right tests verify the estimator only; hardware must verify capture alignment, left/right classification and 30-minute stability. G1 remains pending until then. |
| **G2 Link A↔B** | UART 921,600 soak, kill-A আর kill-B test, lip-sync test | ৩০ মিনিট, frame loss ≤0.1%, command-to-display latency p99 <10 ms, audio–mouth offset ≤ ~50 ms; ESP-A kill করলে ESP-B ≤১.৫ s-এ safe state-এ যায় আর idle animation চালায়; ESP-A ESP-B-র loss ≤৩ s-এ ধরে |
| **G3 Bangla/English cloud** | ৫০টা আসল utterance দুটো cloud path-এ | বেছে নেওয়া path-এ intent accuracy ≥৮৫%; end-to-end latency মাপা |
| **G4 ESP-A workload** | Wake-word/AFE + 2-mic capture + Wi-Fi TLS upload + TTS playback, ৩০ মিনিট; camera load M6 deferred | Audio glitch নেই, free heap stable, CPU/PSRAM headroom মাপা; camera portion remains pending with M6/G8 |
| **G8 Camera** | M6 user request-এ deferred; কোনো camera test এখন করা হবে না | Pending; no G8 pass claim |
| — | Display-তে ৩৬ base expression স্পষ্ট, ≥২৫ fps average, ৫৪০ preset addressable | ✓ |
| — | Touch-এ জাগে, বাঁদিকে ডাকলে বাঁদিকে তাকায় | ✓ |
| — | ঝাঁকালে / উল্টো করলে আলাদা reaction; low-battery display alert | ✓ |
| — | ESP-A না থাকলেও ESP-B blink/saccade/breathing/sleep নিজে চালায় | ✓ |
| — | ২ ঘণ্টা টানা চললে crash হয় না, free heap stable | ✓ |

**G1 fail করলে:** mono GPIO6 AFE path বজায় থাকবে, gaze update বন্ধ থাকবে; অন্য microphone/ADC architecture শুধু নতুন hardware decision-এর পর।

---

## ১০. সীমাবদ্ধতা ও ঝুঁকি (আগে থেকে জানা থাকলে ভালো)

- **সব software C/C++:** portal, alarm, memory, game — সব ESP-IDF C/C++-এ লিখতে হবে, Python-এর সুবিধা নেই (Python শুধু host tool-এ)।
- **ESP-A overload:** wake-word + Wi-Fi + camera + audio একসাথে ESP-A-তে unproven — G4 gate না পাস করলে fps কমানো / on-demand recognition fallback নিতে হবে।
- **Single-phrase `"buno"` MultiNet wake-word:** implemented 2026-12-30 + CI-green, but physical acoustic accuracy/threshold tuning still pending because mics/speaker had not arrived; `"Hi ESP"` fallback ও touch-to-talk আছে।
- **Camera:** UVC camera full-speed compatible নাও হতে পারে, 120° lens-এ দূরে মুখ ছোট (estimate: ~85 px @30 cm, ~50 px @50 cm, ~25 px @1 m, 480 px width-এ) — USB UVC only; **DVP fallback dropped (pin-এ আঁটে না)**; M6 deferred, G8 pending। On-device face recognition-এর quality Linux-ভিত্তিক পদ্ধতির চেয়ে কম, দূরত্বে সীমাবদ্ধ।
- **বাংলা TTS-এর মান:** cloud TTS-এর বাংলা সবসময় নিখুঁত না — ছোট বাক্য ভালো শোনায়, লম্বা বাক্য ভেঙে বলবে। Azure bn-BD / Google-Gemini Bengali availability, accent, quota, price **[VERIFY]**।
- **Gemini quota:** free API-তে দৈনিক limit আছে — বেশি প্রশ্ন করলে থেমে যাবে, offline phrase bank তখন কাজ করবে। API key কখনো code/log-এ দেবে না।
- **Mic feedback:** speaker জোরে বাজলে mic নিজের শব্দ ধরবে — দূরত্ব + volume ৬০–৭০% + half-duplex v1 (§৫.১০)।
- **I2S1 slave misalignment:** G1-র সবচেয়ে বড় ঝুঁকি — slave-first start order ও confidence gating আছে; actual sample lag মেপে hardware G1-তে verify করতে হবে। Low confidence বা ±8-sample boundary হলে firmware gaze update করবে না; automatic self-calibration এখনো নেই।
- **দুই বোর্ড desync / একটা crash:** সাতটা sync নিয়ম, heartbeat, reset line, G2 দিয়ে সামলানো হবে। ESP-B-র OTA ESP-A হয়ে fail করলে dual slot + rollback।
- **Pin plan bench-test হয়নি:** কাগজের plan — wiring-এর আগে বোর্ডের ছাপা pinout মিলিয়ে নেবে।
- **Clone MPU6050:** shake-এর জন্য ঠিক, নির্ভুল angle-এর জন্য original লাগতে পারে।
- **DevKit deep-sleep current/fit:** DevKit board deep sleep-এও milliamp টানে (LDO, USB bridge, LED); final-এ DevKits fit হবে না — stacked custom PCB (target 64×57 mm, max 65×58 mm, R>=4 mm) ও mandatory bulk+decoupling caps লাগবে। Sleep final-এ soft sleep, not deep sleep (idle 10–15 min-এ display/some sensors off; `"Buno"`/top touch wake even in dark)।

> **Charging / PCB / voice note (2026-12-31):** coil/skateboard dock is normal charging, USB-C backup/fast; exact Qi module unconfirmed (not plain 5W final); IP2312 never 9V PD. Final stacked custom PCB with mandatory caps. Voice uses only the four locked references (`docs/voice_samples/reference/`); `clone_test/` rejected Dec 27, approval withheld; EdgeTTS Bengali blocked (service/IP route).

---

## ১১. Phase 2 (Mind)-এ যাওয়ার আগে

Phase 0a + Phase 1 শেষ হলে তবেই Phase 2 (Mind — ESP-A) শুরু হবে। Checklist:

- G1, G2, G3 gate পাস; G8 camera সিদ্ধান্ত: USB UVC only, DVP fallback dropped, M6 deferred.
- G2 আসল ESP-A + ESP-B দিয়ে পাস (শুধু laptop script দিয়ে না)। Mahadi-র Dec 27 informal hardware checks (A↔B communication, display/animation long run, no ESP restart, server communication) formal gate/soak নয়।
- Wake-word: single `"buno"` MultiNet (`mn6_en`, threshold 20) implemented; `"Hi ESP"` fallback ও touch-to-talk ready; physical acoustic verification/tuning pending.
- ESP-B-র ২ ঘণ্টা soak পাস, free heap stable। Voice approval এখনো withheld; `clone_test/` rejected Dec 27; শুধু four locked reference files।

তারপর Phase 2-তে ESP-A-র পুরো firmware (voice, mood engine, portal, skill, OTA), Phase 3-তে vision — বিস্তারিত Final plan-এর §১৩ roadmap-এ (`buno-final-goal-plan.md`)।
