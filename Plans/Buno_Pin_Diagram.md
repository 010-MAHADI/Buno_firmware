# Buno — Pin Diagram (text)

**Version 1.4 · 2026-12-31 · LDR / final display / headset-sense / DVP-removal sync**

এই ফাইলটা হলো Buno-র সব wiring-এর লেখা সংস্করণ: ESP-র কোন pin থেকে তার গিয়ে
কোন sensor/module-এর কোন pin-এ লাগবে, সব এখানে ধাপে ধাপে দেওয়া আছে।

> **তিন ফাইলের নিয়ম:** GPIO assignment এই text map, `Buno_Pin_Diagram_Visual.pdf`
> ও `Buno_Coding_Plan.md`-এ এক হতে হবে। Text map v1.4 / coding plan v2.4; visual
> PDF এখনো v1.2 এবং manual-ভাবে regenerate করতে হবে (দুই-মাইক, LDR/GPIO10,
> final display, ESP-B GPIO1 headset sense এখনো PDF-এ নেই)।
>
> **2027-01-02 code-update note:** BH1750 (`0x23`, ESP-B I2C) ও auto-brightness
> code সম্পূর্ণ remove করা হয়েছে; ESP-A-তে bare LDR (`GPIO10`, ADC1_CH9)
> filter/hysteresis/light-sleep logic implemented (`firmware_mind/main/buno/light_logic.h`,
> `light_monitor.cc`), raw/filtered মান serial-এ log হয়। Threshold/timer constants
> শুধু `light_logic.h`-এ; real LDR room calibration এখনো hardware-এ pending।
> ESP-B-তে BH1750 probe আর নেই, `GPIO1` headset-sense reserved, display driver এখনো
> 240×240 bench module চালায়; final 240×296 panel migration আলাদা code task।
> Code-file pin headers (`config.h` / `board_pins.h`) এখন text map v1.4 / coding
> plan v2.4-এর সাথে মেলে।

## চূড়ান্ত সিদ্ধান্ত (2026-12-15, Mahadi)

- **PCA9685 নেওয়া হচ্ছে না।** ৪টা leg servo সরাসরি ESP-B-র GPIO **15, 7, 6, 5**
  থেকে LEDC PWM-এ চলবে। Servo-র power আসবে আলাদা **5–6V rail** থেকে, ESP-র
  3.3V থেকে কখনোই না। **SERVO_EN** switch থাকবে — দাঁড়িয়ে থাকা অবস্থায় servo
  বন্ধ করে power বাঁচানো যাবে। পরে হাত/কান মিলিয়ে servo ৬–৮টা হলে তখন PCA9685
  যোগ করা যাবে।
- **Buzzer আর MQ-2 বাদ।** ব্যবহার হবে না, কোনো pin-ও নেই।
- **Camera** সরাসরি ESP-A-র নিজের **'USB' Type-C port**-এ Type-C cable দিয়ে
  লাগবে (GPIO19/20, আলাদা তার নেই)। 'COM' Type-C port হলো flash/log আর power in।
  **USB UVC only; DVP fallback বাদ** (pin-এ আঁটে না); M6 camera deferred।
- **Power:** INA226 (battery gauge, I2C address 0x40) + IP2312 charger থাকছে।
- **TCRT5000L** bare drop sensor: প্রতিটার জন্য **২টা করে resistor** —
  IR LED-র জন্য **220Ω**, phototransistor-এর জন্য **10kΩ**। ৪টা sensor = মোট
  ৮টা resistor (4× 220Ω + 4× 10kΩ)।
- **Server:** MAIN = নিজের server (আগে PC-তে test, পরে আলাদা ছোট VPS; Gemini
  default, GPT switchable; বাংলা + English; custom voice)। BACKUP = official
  XiaoZhi server, শুধু English, কখনো default নয়। Mahadi-র setup-এ Docker বাধ্যতামূলক নয় — easiest UI setup।
  Smart home পরে চাওয়া হয়েছে; route এখনো ঠিক হয়নি (Home Assistant proposed)।
- **Environment sensor BMP280** (temperature + pressure, humidity নেই)।
- **ESP-A microphones (FINAL):** exactly two INMP441 at the left/right
  headphone-circle positions. GPIO6/I2S0 RX is left and remains the mono AFE
  input; GPIO15/I2S1 slave RX is right and is paired for left/right DOA. GPIO5/4
  clocks are unchanged. **GPIO6 is NOT free and NOT the LDR pin; GPIO16 stays
  `AMP_SD`.** 4-mic design is dropped.

## চূড়ান্ত সিদ্ধান্ত (2026-12-31 Mahadi; LDR/sleep code update 2027-01-02)

- **Light sensor (FINAL):** **BH1750 dropped, code removed 2027-01-02** (ESP-B I2C `0x23` probe আর নেই;
  auto-brightness বাদ)। Bare **LDR on ESP-A `GPIO10`** (spare ADC1, Wi-Fi-safe):
  `3.3V -> LDR -> GPIO10 ADC node -> 10kΩ -> GND`, top-front facing up.
  Behaviour (implemented in ESP-A firmware 2027-01-02): sudden light/dark =
  scared/startled expression + small sound + limb twitch; prolonged dark = yawn,
  sleepy slow-blink, gradual sleep; idle 10–15 min (default 12 min) = display/some
  sensors off; wake by `"Buno"` or top touch even in dark; soft sleep, not deep
  sleep. BH1750/auto-brightness code removed; LDR calibration pending real hardware.
- **ESP-B `GPIO1`:** reserved for headset sense (design/circuit unconfirmed);
  **never LDR**. `board_pins.h` now records this reservation.
- **Display (FINAL):** bare 2.01" `240×296` ST7789P3, 15-pin FPC, no PCB,
  landscape behind black acrylic. Bench `240×240` module is prototype only.
  JD9853 photo was reference only, not our driver. FPC tail thickness/stiffener/
  contact side/pin-1/connector-vs-solder still `[VERIFY]`.
- **Body/PCB:** EMO exact size achieved (depth `64.81 mm`, height `65.6 mm`,
  body width `72 mm`); final uses stacked custom PCB, DevKits will not fit.
  Main PCB target `64×57 mm`, max `65×58 mm`, corners `R>=4 mm`. Capacitors
  mandatory: bulk + decoupling on both ESP rails, servo rail, and amp.
- **Charging:** coil/skateboard dock is normal charging; USB-C backup/fast.
  Exact Qi module unconfirmed (not plain 5W final). IP2312 must still never see 9V PD.
- **Wake word (implemented 2026-12-30):** single English MultiNet phrase
  `"buno"` (`mn6_en`, threshold 20) + `self.buno.set_emotion`; `"Hi ESP"` fallback
  remains (`--wake-word hiesp`). Hardware acoustic test pending (mics/speaker had
  not arrived).
- **Voice:** only the four locked references in `docs/voice_samples/reference/`;
  no override. `clone_test/` rejected Dec 27; approval withheld; EdgeTTS Bengali
  blocked (service/IP route). Do not delete the voice README or references.
- **Milestones:** M5 not closed (CUSTOM/OFFICIAL switch exists; auto-fallback to
  official XiaoZhi after failures + auto-return decided, NOT implemented);
  M6 skipped/deferred (USB UVC only); M7 two-mic CI-green, hardware/G1 pending;
  M8 battery, M9 walking, M10 final. Expression + matching sound together rule
  stays; `sound_id` append-only, never renumber.

## কোন code কোন board-এ যাবে

| Board | Upload | Build | Flash |
|---|---|---|---|
| ESP-A 'Mind' | `firmware_mind/` (XiaoZhi fork + board `buno-mind`) | `python scripts/build.py buno-mind` | 'COM' port, address 0x0 |
| ESP-B 'Body' | `firmware_body/` (নিজস্ব ESP-IDF project `buno-body`) | `idf.py build` (+ merge-bin) | 'COM' port, address 0x0 |
| কোনো board নয় | `server/` (PC বা VPS), `tools/` (laptop), `shared/`, `docs/` | — | — |

দুই board hardware-এ একই — গায়ে 'A' আর 'B' sticker লাগিয়ে রাখো।
দুটো firmware আলাদা — **A-র file কখনো B-তে flash করবে না।**

## Board-এর আসল তথ্য (তোমার board-এর ছবি + datasheet থেকে)

- দুটো USB-C: **'COM'** (CH343P serial chip: flash + log) আর **'USB'**
  (native ESP32-S3, GPIO19/20)।
- Header-এর pin official DevKitC-1-এর মতোই; 5V pin-এ লেখা **'5Vin' = INPUT**।
- Solder pad: **'IN-OUT' দুই board-এই OPEN** রাখো; **'USB-OTG' শুধু ESP-A-তে
  CLOSE** করো (camera power পাওয়ার জন্য); 'RGB' = GPIO48-এ LED।
- **GPIO35/36/37** header-এ আছে কিন্তু ব্যবহার করা যাবে না (octal PSRAM)।
  GPIO0 = BOOT button।
- **GPIO3, 45, 46 = strapping pin: ব্যবহার করবে না।** TX/RX = GPIO43/44 (console)।
- 3V3 আসে ছোট 3.3V regulator থেকে: বড় load ঝুলিও না (display backlight, amp,
  camera → 5V rail থেকে যাবে)।
- কিছু clone board-এ ভুল করে 5V pin 3V3-র সাথে জোড়া থাকে: **প্রথম power দেওয়ার
  আগে multimeter দিয়ে যাচাই করো** (checklist-এ আছে)।

**Header pin গোনার নিয়ম:** T1..T22 = উপরের header, USB-র দিক (বাম) থেকে গোনা;
B1..B22 = নিচের header। দুই board-এই header-এর ক্রম এক:

```
উপরের header (T1 → T22):
GND  5Vin  14  13  12  11  10  9  46  3  8  18  17  16  15  7  6  5  4  RST  3V3  3V3

নিচের header (B1 → B22):
GND  GND  19  20  21  47  48  45  0  35  36  37  38  39  40  41  42  2  1  RX  TX  GND
```

## তারের রং (wire colour code)

| রং | কীসের তার |
|---|---|
| লাল | power 5V / 3V3 |
| কালো | ground |
| হালকা নীল | I2S clock |
| গাঢ় নীল | I2S data in (left/right mic) |
| সবুজ-নীল | I2S data in (left/right mic) |
| বেগুনি | I2S data out (amp) |
| সবুজ | UART link A↔B |
| কমলা | I2C SDA |
| লালচে | I2C SCL |
| বেগুনি | display SPI |
| সবুজ-নীল | sensor signal |
| বাদামি | power-switch control |
| গোলাপি | reset wire |
| আকাশি | USB data |

## System map — কোন board-এ কী আছে

```
                 SERVER / CLOUD (কোনো board-এ flash হয় না)
        MAIN: নিজের server (PC test → ছোট VPS) | BACKUP: official XiaoZhi (শুধু English)
        ASR (Gemini/Whisper, বাংলা) → LLM (Gemini default, GPT switchable) → TTS (custom voice)
                              + camera প্রশ্নের জন্য vision model
                                   ▲  Wi-Fi: WebSocket + Opus audio
                                   │
┌──────────────────────────────────┴───┐   ┌────────────────────────────────────┐
│ ESP-A 'MIND' (voice+vision+cloud)    │   │ ESP-B 'BODY' (display+sensor+servo)│
│ UPLOAD → firmware_mind/              │   │ UPLOAD → firmware_body/            │
│                                      │   │                                    │
│ 2× INMP441 mic    MAX98357A amp      │   │ 2.01" 240×296 ST7789P3 I2C bus     │
│ I2S0+I2S1         + 3W speaker       │   │ (bare, final; 240×240  (GPIO8/9)   │
│ GPIO10 LDR (ADC)  wake-word, mood    │   │ bench = prototype)                 │
│                                      │   │                                    │
│ USB UVC camera      Wi-Fi, face      │   │ TTP223 touch           GPIO1 headset│
│ সরাসরি 'USB' port   recognition,     │   │ 4× TCRT5000L drop       sense (TBD) │
│ (DVP fallback বাদ)  wake-word, mood  │   │ (+2 resistor করে)      4× MG90S    │
│                                      │   │                        servo সরাসরি│
│ MIC mute switch    UART1 TX17/RX18   │◄─►│ UART1 TX17/RX18        5Vin ← 5V   │
│ → GPIO1            B_RESET GPIO2     │   │ A_RESET GPIO4          logic rail  │
└──────────────────────────────────────┘   └────────────────────────────────────┘
        UART1 921,600 baud — শুধু command + event, audio যাবে না

POWER: Battery 1S LiPo 4000–5000mAh → IP2312 charger (শুধু charge; dock/Qi normal,
       USB-C backup/fast; exact Qi module unconfirmed) + INA226 gauge
       → 5V LOGIC rail (≥2.5A) → A-র COM port, B-র 5Vin, amp VIN
       → SERVO rail 5–6V (≥3A) → SERVO_EN switch → 4 servo (+1000µF)
CAPS: bulk + decoupling mandatory on both ESP rails, servo rail, and amp.
```

---

# ESP-A 'Mind' — pin অনুযায়ী সব wiring

ESP-A-র কাজ: Wi-Fi, voice, wake-word, camera/face, mood engine, server-এর সাথে কথা।
Power আসে **'COM' USB-C port** দিয়ে (5V rail থেকে pigtail), কারণ camera-র power
ওই পথেই 'USB' port-এ যায়।

## ESP-A header pin table

উপরের header (T1 → T22):

| Header | GPIO | কীসের জন্য |
|---|---|---|
| T1 | GND | সব ground |
| T2 | 5Vin | **ব্যবহার নয়** (A power পায় COM port দিয়ে) |
| T3 | 14 | spare (DVP fallback dropped; current firmware defines `CAM_EN` placeholder only) |
| T4 | 13 | spare |
| T5 | 12 | spare |
| T6 | 11 | spare |
| T7 | 10 | **LDR ADC node** (final bare LDR: `3.3V -> LDR -> GPIO10 -> 10kΩ -> GND`; top-front facing up) |
| T8 | 9 | I2C SCL — ঐচ্ছিক DS3231 |
| T9 | 46 | **এড়িয়ে চলো** (strapping) |
| T10 | 3 | **এড়িয়ে চলো** (strapping) |
| T11 | 8 | I2C SDA — ঐচ্ছিক DS3231 |
| T12 | 18 | UART1 RX ← B-র TX (17), 1kΩ series |
| T13 | 17 | UART1 TX → B-র RX (18), 1kΩ series |
| T14 | 16 | AMP_SD (amp on/mute) |
| T15 | 15 | I2S1 data in — RIGHT mic |
| T16 | 7 | I2S0 data out → amp DIN |
| T17 | 6 | I2S0 data in — LEFT mic; mono AFE input |
| T18 | 5 | I2S BCLK (mic + amp সবার clock) |
| T19 | 4 | I2S WS / LRCLK |
| T20 | RST | ← B-র GPIO4 (A_RESET) |
| T21 | 3V3 | mic-দের VDD (mute switch হয়ে) |
| T22 | 3V3 | 3V3 out |

নিচের header (B1 → B22):

| Header | GPIO | কীসের জন্য |
|---|---|---|
| B1, B2 | GND | ground |
| B3 | 19 | USB D− — **তার লাগাবে না**, camera port-এই আছে |
| B4 | 20 | USB D+ — **তার লাগাবে না** |
| B5 | 21 | spare |
| B6 | 47 | spare |
| B7 | 48 | RGB LED — খালি রাখো |
| B8 | 45 | **এড়িয়ে চলো** (strapping) |
| B9 | 0 | BOOT button — ব্যবহার নয় |
| B10–B12 | 35, 36, 37 | **ব্যবহার করা যাবে না** (octal PSRAM) |
| B13 | 38 | spare |
| B14–B17 | 39, 40, 41, 42 | spare (DVP fallback dropped) |
| B18 | 2 | B_RESET → B-র RST (open-drain) |
| B19 | 1 | MIC_MUTE sense (internal pull-up) |
| B20 | RX (44) | console/flash — ব্যবহার নয় |
| B21 | TX (43) | console/flash — ব্যবহার নয় |
| B22 | GND | ground |

## ESP-A — Microphones (2× INMP441) + Amplifier (MAX98357A)

I2S0 হলো master (BCLK GPIO5, WS GPIO4): বাম mic GPIO6-এ এবং amp-এ শব্দ বেরোয়।
I2S1 slave একই clock শোনে: ডান mic GPIO15-এ। দুই mic আলাদা DIN-এ যুক্ত; GPIO
assignment বদলায়নি। I2S0-এর mono PCM XiaoZhi AFE/wake-word/ASR-এ যায়; I2S1
শুধু left/right direction estimation-এ ব্যবহৃত হয়।

| ESP-A pin | কোথায় যাবে | Module-এর pin |
|---|---|---|
| 3V3 (T21) | mute switch হয়ে → দুই mic-এর | VDD |
| GND (T1) | সব mic + amp-এর | GND |
| 5V rail (power board) | amp-এর (+100µF +100nF module-এর কাছে) | VIN |
| GPIO5 (T18) BCLK | দুই mic + amp সবার | SCK (mic) / BCLK (amp) |
| GPIO4 (T19) WS | দুই mic + amp সবার | WS (mic) / LRC (amp) |
| GPIO6 (T17) I2S0 DIN | বাম mic | SD |
| GPIO15 (T15) I2S1 DIN | ডান mic | SD |
| GPIO7 (T16) I2S0 DOUT | amp-এর | DIN |
| GPIO16 (T14) AMP_SD | amp-এর (high = on, low = mute) | SD |

প্রতিটা mic-এর **L/R pin** কোন slot-এ শব্দ দেবে তা ঠিক করে:

| Mic | L/R pin কোথায় | Slot |
|---|---|---|
| বাম (GPIO6 / I2S0 RX) | GND | left |
| ডান (GPIO15 / I2S1 RX) | GND | left |

Amp-এর বাকি pin: **GAIN খালি রাখো** (9 dB), **OUT+ / OUT−** → 3W 4Ω speaker।

দুই mic আলাদা data input-এ, mono left slot-এ চলে; একই BCLK/WS ব্যবহার করে।
I2S1 slave আগে enable হবে, তারপর I2S0 master; actual sample alignment ও
direction classification G1 hardware test-এ যাচাই করতে হবে। Amp-এর VIN 5V rail
থেকে (peak ~0.65A), 3V3 pin থেকে কখনোই না।
BCLK/WS তার সমান লম্বা আর ছোট (<10 cm) রাখো; mic গুলো পরস্পর থেকে ≥5 cm দূরে;
speaker-এর box sealed, mic থেকে দূরে। M0 bench-এ একটাই mic চলতে পারে, কিন্তু
**final/M7 design exactly দুইটি INMP441** — বাম GPIO6/I2S0 ও ডান GPIO15/I2S1;
4-mic design বাদ। `GPIO6` কখনো LDR বা অন্য কাজে নয়, `GPIO16` `AMP_SD`-ই থাকে।

## ESP-A — Light sensor (final): bare LDR on GPIO10 (BH1750 dropped)

```
3V3 ──► LDR ──┬──► GPIO10 (ADC1, spare, Wi-Fi-safe)
                └──► 10kΩ ──► GND
```

- **BH1750 dropped** (ESP-B I2C `0x23` probe/code এখন removed); **auto-brightness বাদ**।
- LDR top-front facing up, light-facing surface-এ বসবে।
- **Implemented (ESP-A, 2027-01-02):** ADC1_CH9 `ADC_ATTEN_DB_12`/12-bit, 4× oversample
  per 100 ms, 8-sample window average; hysteresis `<=600` dark, `>=1200` bright;
  serial log-এ raw/filtered/state প্রতি 1 s (calibration-এর জন্য)। সব threshold/timer
  constant এক জায়গায় `firmware_mind/main/buno/light_logic.h`-এ।
- Behaviour: sudden light/dark → scared/startled expression + small sound + limb
  twitch (15 s cooldown); prolonged dark → yawn (~3 min), sleepy slow-blink (~3.5 s
  পরে), gradual sleep/asleep (~5 min), তারপর display/sensors quiet; idle 12 min
  কোনো talk/activity না হলে display/some sensors off; wake by `"Buno"` or top
  touch even in dark; **soft sleep, not deep sleep** (ESP deep sleep নয়)।
- ESP-B `GPIO1` headset sense-এর জন্য reserved, কখনো LDR নয়। Real LDR threshold
  calibration এখনো hardware test-এ pending (`docs/M3_HARDWARE_TEST.md`)।

## ESP-A — Camera (সরাসরি 'USB' Type-C port-এ)

Camera কোনো তার দিয়ে লাগে না — **UVC camera-র Type-C cable সরাসরি ESP-A-র
'USB' Type-C port-এ** ঢুকবে। GPIO19/20 ওই port-এরই, header-এর 19/20 pin-এ
কিছু লাগাবে না।

Camera 5V পাবে **শুধু যদি** ESP-A 'COM' port দিয়ে power পায় **এবং** USB-OTG
pad close করা থাকে (5Vin pin দিয়ে USB connector-এ power ঠেলে দেওয়া যায় না):

```
5V LOGIC RAIL ──► USB-C male pigtail (শুধু VBUS + GND) ──► ESP-A 'COM' port
                                                              │ USB-OTG pad CLOSE
                                                              ▼ (দুই connector-এর VBUS জোড়া)
UVC CAMERA ◄── Type-C cable (data + 5V) ── ESP-A 'USB' port
IN-OUT pad: OPEN রাখো
```

- Flash করার সময়: pigtail খুলে rail বন্ধ করে তারপর laptop 'COM'-এ লাগাও
  (camera থাকতে পারে)। **Laptop আর rail একসাথে কখনো নয়।**
- Camera power switch নেই: firmware camera power-cycle করতে পারবে না
  (ESP-A reboot করতে পারবে)।
- Camera-কে G8 test pass করতে হবে (full-speed, MJPEG)। **M6 এখন deferred**; camera path **USB UVC only**, DVP fallback বাদ।

**Camera লাগানোর আগে test:** ① ESP-A-কে COM pigtail দিয়ে 5V rail থেকে power
দাও (laptop খোলা)। ② USB-OTG pad close করো (ছোট solder blob), IN-OUT open
থাকবে। ③ 'USB' connector-এ কিছু না লাগিয়ে VBUS–GND-তে 5.0V (±0.25) মাপো
(USB-C voltage tester সহজ)। ④ তবেই camera লাগাও, G8 test চালাও।
5V না এলে বা camera না চললে DVP fallback বাদ (2026-12-31); USB UVC path-ই থাকবে
এবং সমস্যা Mahadi-কে জানাতে হবে। GPIO14 spare; পুরোনো `CAM_EN` define এখন code
থেকে removed।

## ESP-A — Mic-mute switch (DPDT slide switch)

| Switch-এর pin | কোথায় যাবে |
|---|---|
| pole1 common | দুই mic-এর VDD |
| pole1 'ON' contact | 3V3 (T21) |
| pole2 common | GPIO1 (B19) MIC_MUTE sense |
| pole2 'MUTED' contact | GND |

আসল switch mic-এর power কেটে দেয় (বিশ্বাসযোগ্য privacy); GPIO1 firmware-কে
জানায়, যাতে মুখে 'কান বন্ধ' দেখায়।

---

# ESP-B 'Body' — pin অনুযায়ী সব wiring

ESP-B-র কাজ: display/expression, সব sensor, servo, power, reflex। Wi-Fi নেই।
Reflex (কিনারা, তোলা, পড়া) ESP-B নিজেই সিদ্ধান্ত নেয়, ESP-A-র অপেক্ষা করে না।
Power আসে **5Vin pin** দিয়ে (5V logic rail থেকে)।

## ESP-B header pin table

উপরের header (T1 → T22):

| Header | GPIO | কীসের জন্য |
|---|---|---|
| T1 | GND | সব ground |
| T2 | 5Vin | ← 5V logic rail (কাছে 470µF) |
| T3 | 14 | DISP RES (display hardware reset) |
| T4 | 13 | DISP DC |
| T5 | 12 | DISP SCK (SPI clock) |
| T6 | 11 | DISP MOSI (SPI data) |
| T7 | 10 | DISP CS (module-এ CS না থাকলে খালি) |
| T8 | 9 | I2C SCL |
| T9 | 46 | **এড়িয়ে চলো** (strapping) |
| T10 | 3 | **এড়িয়ে চলো** (strapping) |
| T11 | 8 | I2C SDA |
| T12 | 18 | UART1 RX ← A-র TX (17), 1kΩ series |
| T13 | 17 | UART1 TX → A-র RX (18), 1kΩ series |
| T14 | 16 | TOUCH (TTP223 OUT) |
| T15 | 15 | SERVO 1 — hip L, PWM |
| T16 | 7 | SERVO 2 — hip R, PWM |
| T17 | 6 | SERVO 3 — ankle L, PWM |
| T18 | 5 | SERVO 4 — ankle R, PWM |
| T19 | 4 | A_RESET → A-র RST (open-drain) |
| T20 | RST | ← A-র GPIO2 (B_RESET) |
| T21 | 3V3 | display + sensor-দের VCC |
| T22 | 3V3 | 3V3 out |

নিচের header (B1 → B22):

| Header | GPIO | কীসের জন্য |
|---|---|---|
| B1, B2 | GND | ground |
| B3 | 19 | USB D− — B-তে ব্যবহার নেই, খালি |
| B4 | 20 | USB D+ — খালি |
| B5 | 21 | DISP BL (backlight PWM, transistor হয়ে) |
| B6 | 47 | spare |
| B7 | 48 | RGB LED — খালি রাখো |
| B8 | 45 | **এড়িয়ে চলো** (strapping) |
| B9 | 0 | BOOT button — ব্যবহার নয় |
| B10–B12 | 35, 36, 37 | **ব্যবহার করা যাবে না** (octal PSRAM) |
| B13 | 38 | spare |
| B14 | 39 | DROP FL (সামনে-বাম drop sensor) |
| B15 | 40 | DROP FR (সামনে-ডান) |
| B16 | 41 | DROP BL (পেছনে-বাম) |
| B17 | 42 | DROP BR (পেছনে-ডান) |
| B18 | 2 | SERVO_EN (servo rail switch control) |
| B19 | 1 | **reserved for headset sense** (design/circuit unconfirmed; never LDR) |
| B20 | RX (44) | console/flash — ব্যবহার নয় |
| B21 | TX (43) | console/flash — ব্যবহার নয় |
| B22 | GND | ground |

**ESP-B spare pin: 38, 47।** GPIO1 reserved for headset sense (design unconfirmed).
Buzzer/MQ-2 নেই — ওদের কোনো pin নেই।

## ESP-B — Display (final: bare 2.01" 240×296 ST7789P3 landscape; bench 240×240) + I2C sensor bus

**Final display:** bare 2.01" `240×296` **ST7789P3**, 15-pin FPC, **no PCB**,
landscape behind black acrylic. Bench `240×240` module is **prototype only**.
JD9853 photo was reference only, not our driver. FPC tail thickness / stiffener /
contact side / pin-1 / connector-vs-solder still `[VERIFY]`. SPI/RES/BL GPIO
assignments below stay the same; current firmware still drives the 240×240 bench
resolution until the final-panel migration task.

Display SPI chip-এর fast default pin ব্যবহার করে (CS10 MOSI11 SCK12)।
সব I2C device একই bus ভাগ করে: **SDA GPIO8, SCL GPIO9 (400 kHz)**।

| ESP-B pin | কোথায় যাবে | Module-এর pin |
|---|---|---|
| 3V3 (T21) | display + সব I2C module-এর | VCC / VIN |
| GND (T1) | সবার | GND |
| GPIO10 (T7) DISP CS | display-র (module-এ CS না থাকলে এই pin খালি) | CS |
| GPIO11 (T6) DISP MOSI | display-র (module-এ লেখা থাকে SDA) | SDA |
| GPIO12 (T5) DISP SCK | display-র (module-এ লেখা থাকে SCL) | SCL |
| GPIO13 (T4) DISP DC | display-র | DC |
| GPIO14 (T3) DISP RES | display-র | RES |
| GPIO21 (B5) DISP BL | NPN transistor (BC547)-এর base, 1kΩ হয়ে | B (via 1k) |
| — | transistor-এর collector → display-র | BLK |
| — | transistor-এর emitter → GND | E |
| GPIO8 (T11) I2C SDA | সব I2C module-এর | SDA |
| GPIO9 (T8) I2C SCL | সব I2C module-এর | SCL |

I2C bus-এ পুরো bus-এর জন্য **একটা করে 4.7kΩ pull-up**: SDA → 3V3, SCL → 3V3।
বাকি breakout board গুলোর নিজের pull-up resistor খুলে ফেলো, নাহলে bus বেশি
শক্ত হয়ে যাবে। Bring-up-এর সময় BLK সরাসরি 3V3-তে বেঁধে আগে display test
করতে পারো, transistor পরে। Backlight 20–40 mA টানতে পারে — transistor দিয়েই
switch করো, GPIO থেকে সরাসরি নয়। Prototype bench 1.54" 240×240 module-এ CS pin
থাকতে পারে না (module-এর ভেতরেই low বাঁধা) — তখন GPIO10 খালি থাকবে। Final bare
2.01" 240×296 ST7789P3 panel-এর 15-pin FPC connector-vs-solder/pin-1 `[VERIFY]`।

### I2C module গুলো — প্রতিটার pin

| Module (address) | VCC | GND | SCL | SDA | বাকি pin |
|---|---|---|---|---|---|
| MPU6050 IMU (0x68) | 3V3 | GND | GPIO9 | GPIO8 | — |
| VL53L0X ToF (0x29) | VIN = 3V3 | GND | GPIO9 | GPIO8 | — |
| BMP280 env (0x76) | 3V3 | GND | GPIO9 | GPIO8 | CSB → 3V3, SDO → GND |
| INA226 power (0x40) | 3V3 | GND | GPIO9 | GPIO8 | A0 → GND, A1 → GND |
| ~~BH1750 light (0x23)~~ | — | — | — | — | **dropped 2026-12-31; code removed 2027-01-02**; final light sensor is bare LDR on ESP-A GPIO10, no auto-brightness. ESP-B no longer probes `0x23`. |

- GPIO10/11/12 S3-র native SPI pin → display clock সবচেয়ে fast (80 MHz চেষ্টা করো)। Final bare panel-এর 15-pin FPC connector/soldering detail `[VERIFY]`; pins same।
- I2C 8/9 S3-র standard pin। Bus-এ কোনো servo driver নেই, তাই INA226 তার
  default address 0x40-তেই থাকে।
- সবকিছু 3.3V। মোট 3V3 load ~250 mA-র নিচে রাখো (মেপে দেখো)।
- INA226-র shunt বসবে power board-এ battery-র তারে; শুধু I2C তার ESP-B-তে
  আসবে (SDA/SCL + GND পেঁচিয়ে, <30 cm)।
- **[VERIFY]** MPU6050 (GY-521) module-এর AD0 pin খালি থাকলে address 0x68/0x69
  যেকোনোটা হতে পারে — নিশ্চিত 0x68 পেতে AD0 → GND করে দাও।

## ESP-B — Touch (TTP223)

| ESP-B pin | TTP223-এর pin |
|---|---|
| 3V3 (T21) | VCC |
| GND (T1) | GND |
| GPIO16 (T14) TOUCH | OUT |

## ESP-B — Drop sensor (bare TCRT5000L ×4, পায়ের ভেতরে নিচের দিকে)

প্রতিটা sensor-এর ৪টা পা: **A** (IR LED anode), **K** (LED cathode),
**C** (phototransistor collector), **E** (emitter)। প্রতিটার জন্য ২টা resistor:

```
3V3 ──[220Ω]──► A (LED+)        K (LED−) ──► GND          (~9.5 mA)
3V3 ──[10kΩ]──┬─► GPIO          C (collector) ওই একই node-এ
              └─  E (emitter) ──► GND

মেঝে কাছে = reflection = GPIO LOW
কিনারা / দূরে / কালো = GPIO HIGH
```

| Sensor | C যাবে কোন GPIO-তে | A | K | E |
|---|---|---|---|---|
| DROP FL (সামনে-বাম) | GPIO39 (B14) + 10kΩ → 3V3 | 220Ω হয়ে 3V3 | GND | GND |
| DROP FR (সামনে-ডান) | GPIO40 (B15) + 10kΩ → 3V3 | 220Ω হয়ে 3V3 | GND | GND |
| DROP BL (পেছনে-বাম) | GPIO41 (B16) + 10kΩ → 3V3 | 220Ω হয়ে 3V3 | GND | GND |
| DROP BR (পেছনে-ডান) | GPIO42 (B17) + 10kΩ → 3V3 | 220Ω হয়ে 3V3 | GND | GND |

GPIO39–42 আসলে JTAG pin, কিন্তু সাধারণ GPIO হিসেবে খালি আছে।

## ESP-B — Servo (MG90S ×4, সরাসরি GPIO থেকে) + servo power switch

| Servo | Signal (কমলা তার) | V+ (লাল তার) | GND (বাদামি তার) |
|---|---|---|---|
| SERVO 1 — hip L | GPIO15 (T15) + 10kΩ pull-down → GND | switch-এর OUT | common GND |
| SERVO 2 — hip R | GPIO7 (T16) + 10kΩ pull-down → GND | switch-এর OUT | common GND |
| SERVO 3 — ankle L | GPIO6 (T17) + 10kΩ pull-down → GND | switch-এর OUT | common GND |
| SERVO 4 — ankle R | GPIO5 (T18) + 10kΩ pull-down → GND | switch-এর OUT | common GND |

- GPIO5/6/7/15 পাশাপাশি চারটা খালি pin: servo PWM সরাসরি ESP32-S3-র LEDC
  থেকে। প্রতিটা signal তারে **10kΩ pull-down → GND**, যাতে boot-এর সময় servo
  ঝাঁকি না খায়।
- Servo power আলাদা **5–6V rail (≥3A)**, SERVO_EN দিয়ে switch করা: boot-এ OFF,
  তোলা/পড়া/low battery/fault-এ কেটে যাবে, দাঁড়িয়ে থাকলেও বন্ধ থাকবে power
  বাঁচাতে। **ESP-র 3.3V থেকে servo power কখনোই নয়।**
- 3.3V PWM-এ MG90S ঠিকমতো চলে (আগে একটা servo দিয়ে test করো)।
- পরে কান/হাত যোগ হলে খালি pin আছে (38, 47); GPIO1 headset sense-এর জন্য reserved (design unconfirmed), তাই spare নয়। তার বেশি হলে
  PCA9685 যোগ হবে (তখন ওটা I2C 0x40-তে বসবে: PCA9685-র address বদলাবে,
  INA226-র নয়)।

Servo power switch (high-side, যেভাবে বানাবে):

```
servo rail 5–6V ──┬──────── S [P-FET AO3401-type] D ────────► 4 servo-র V+ (+1000µF servo-র কাছে)
                  │                    ▲ G
                  └──[10kΩ]────────────┤
                                       D [N-FET 2N7002] S ──► GND
GPIO2 (SERVO_EN) ──[1kΩ]──► N-FET-এর gate
GPIO2 ──[100kΩ]──► GND        (boot-এ switch OFF থাকবে)
```

GPIO2 high হলে N-FET P-FET-এর gate টেনে নামায় → servo rail চালু।
GPIO2 low/খালি থাকলে 10kΩ gate-কে rail-এ তুলে রাখে → switch বন্ধ।

---

# ESP-A ↔ ESP-B link আর reset তার

UART1, 921,600 baud — শুধু command আর event, এই link-এ audio যাবে না।
দুই board-এই একই pin, তাই একই harness দুই দিকেই খাটে।

| ESP-A pin | তার | ESP-B pin |
|---|---|---|
| GPIO17 (T13) UART TX | ──[1kΩ]──► | GPIO18 (T12) UART RX |
| GPIO18 (T12) UART RX | ◄──[1kΩ]── | GPIO17 (T13) UART TX |
| GPIO2 (B18) B_RESET | ─────────► | RST (T20) |
| RST (T20) | ◄───────── | GPIO4 (T19) A_RESET |
| GND (T1) | ───────── | GND (T1) — common ground, TX/RX-এর সাথে পেঁচিয়ে |

- একজনের TX অন্যজনের RX-এ যাবে (crossed)। Series-এ 1kΩ — একটা board বন্ধ
  থাকলেও pin বাঁচবে। তার <15 cm রাখো, TX/RX/GND একসাথে পেঁচাও।
  **Common ground বাধ্যতামূলক।**
- Reset তার GPIO2 (A-তে) আর GPIO4 (B-তে): strapping pin নয়, boot-এ default
  INPUT, তাই চালু হওয়া board ভুল করে সঙ্গীকে reset করতে পারবে না। LOW টেনে
  (open-drain) reset, তারপর ছেড়ে দাও। নিয়ম: **১০ সেকেন্ড কোনো সাড়া না পেলে
  তবেই** সঙ্গীকে reset, OTA চলার সময় কখনো নয়।
- প্রতিটা board নিজের 'COM' USB-C দিয়ে flash হবে; link-এর তার লাগানো থাকতে পারে।

Link-এ যা যা যাবে:
- A → B: `EXPR_SET, GAZE_SET, CLIP_PLAY, MOUTH_LEVEL` (30 Hz lip-sync),
  `MOVE` (includes safe `TWITCH=5` startle twitch), `POSE, OVERLAY, BRIGHTNESS` (value only),
  `SLEEP_CMD` (`AWAKE=0`/`SOFT_SLEEP=1`), `STATE_SYNC` (9 fields incl. `sleep_mode`),
  `TIME_SYNC, FW_*` (B-র update), `HEARTBEAT`
- B → A: `EVT_TOUCH, EVT_MOTION, EVT_EDGE, EVT_OBSTACLE, ENV_DATA,
  POWER, POWER_WARN, SOUND_REQ, HEARTBEAT` (state hash-সহ)। `LIGHT (0x45)` removed
  (ESP-A-তে local LDR `GPIO10`; ESP-B কোনো light message পাঠায় না)
- ১.৫ সেকেন্ড heartbeat না এলে ESP-B safe pose-এ গিয়ে animation চালিয়ে যাবে।
  B-র কাছ থেকে ৩ সেকেন্ড না এলে ESP-A log করে, আবার চেষ্টা করে, তারপর B-র
  reset pulse দেয়।

---

# Power distribution (firmware নয়)

IP2312 শুধু **charge** করে (5V input, PD নয়, output নেই)। 5V rail আসে দুটো
আলাদা boost converter থেকে। একটাই star ground। **Charging:** coil/skateboard
dock normal charging; USB-C backup/fast; exact Qi module unconfirmed (plain 5W
final নয়)। **Capacitors mandatory:** bulk + decoupling on both ESP rails, servo
rail, and amp।

```
USB-C 5V adapter (9V PD নয়!) ──► IP2312 CHARGER ──► BATTERY 1S LiPo 4000–5000mAh
   CC1+CC2-তে 5.1kΩ              charge only,        + protection board (≥5A)
                                  5V in (4.5–5.5V,     │
                                  কখনো 9V নয়)         ├─► INA226 (0x40): shunt ≤20mΩ
                                  ICHG: খালি=2.1A,     │   battery-র + তারে → I2C ESP-B-তে
                                  91k=1.5A, 45k=3A     │
                                  NTC pin, 4.2V        ├─► 5V LOGIC boost (≥2.5A, সবসময় on)
Qi receiver 5V (coil/skateboard dock — normal charging, exact module unconfirmed)
                                  ►│                    │     → ESP-A COM port (pigtail)
                                                       │     → ESP-B 5Vin (+470µF কাছে)
                                                       │     → MAX98357A VIN (+100µF +100nF)
                                                       └─► SERVO boost 5–6V (≥3A, current-limited)
                                                             → SERVO_EN switch → 4 servo (+1000µF)
```

নিয়ম:
1. IP2312 শুধু 5V নেয় (absolute max 6.5V): **PD 9V/12V source কখনো লাগাবে না।**
2. ESP-B power পায় 5Vin pin দিয়ে; ESP-A 'COM' USB-C port দিয়ে (camera-র জন্য দরকার)।
3. Board-এর 3V3 pin থেকে শুধু কম-current জিনিস নাও।
4. বড় load (amp, servo) 5V rail থেকে আসবে।
5. Battery negative-এ একটাই star ground; servo-র return মোটা আলাদা তার।
6. Flash করার সময় 5V rail OFF আর pigtail খোলা থাকবে।
7. IP2312-তে power-path নেই: charge-এর সময় load battery node-এই থাকে, তাই
   battery 4.2V stage-এ থেকে যেতে পারে আর charger-এর 24h timeout-এ charge শেষ
   হতে পারে। এটা নিরাপদ (over-charge হবে না), কিন্তু Buno জেগে থাকলে 'full'
   light নাও আসতে পারে। Dock mode-এ load কম থাকে।

---

# কোন pin কখনো ব্যবহার করবে না / spare pin

**নিজের wiring-এর জন্য কখনো নয়:** 0 (BOOT), 3, 45, 46 (strapping),
35, 36, 37 (octal PSRAM), 43/44 (console), 48 (RGB LED)।

- **ESP-A spare:** 11, 12, 13, 14, 21, 38–42, 47 (DVP fallback dropped, তাই আর reserved নয়)। `GPIO10` = LDR final; `GPIO6`/`GPIO15` = mics (NOT free); `GPIO16` = `AMP_SD`।
- **ESP-B spare:** 38, 47। `GPIO1` reserved for headset sense (design unconfirmed), never LDR।

# কিছু ভাঙলে কী চলতে থাকবে (failure isolation)

দুটো board ব্যবহারের কারণই এটা:

| যা ভাঙল | যা চলবে | যা থামবে | নিজে থেকে যা হবে |
|---|---|---|---|
| ESP-A মরে/ঝুলে গেলে | ESP-B: মুখ (idle blink, ঘুম), সব reflex, servo safe pose, display-তে battery warning | Voice, camera, Wi-Fi, mood | B: ১.৫s heartbeat নেই → safe pose। ১০s চুপ থাকলে B A-কে reset করতে পারে (OTA-র সময় নয়) |
| ESP-B মরে/ঝুলে গেলে | ESP-A: voice কথা, camera, face recognition | মুখের display, sensor, reflex, servo (pull-down-এ servo power OFF হয়ে যায়) | A: ৩s heartbeat নেই → 'body problem' বলে, আবার চেষ্টা করে, B-র reset pulse দেয় |
| Link-এর তার ছিঁড়লে | দুই board-ই একা চলতে থাকে | Synchronization | B 'no link' icon দেখায়; A কথা চালিয়ে যায়; দুজনেই HELLO আবার চেষ্টা করে |
| Wi-Fi / server বন্ধ | ESP-B সবকিছু; ESP-A-র local feature, touch, reflex, face recognition | কথা বলা | B 'offline' মুখ দেখায়; A user-কে জানায় |
| Camera খোলা/জমে গেলে | বাকি সব | Vision feature | A ESP-A reboot করে, তারপর vision বন্ধ করে দেয় |
| একটা sensor নেই/খারাপ | বাকি সব | শুধু ওই sensor | Driver 'unavailable' জানায়; boot কখনো sensor-এর জন্য আটকায় না |
| Battery কম | Warning, তারপর safe shutdown | — | 30/20/12/8% ধাপ: notice, low মুখ, dock-এ যাও, safe shutdown |
| Servo stall / brownout | Board চালু থাকে (আলাদা servo rail) | হাঁটা | SERVO_EN servo rail কেটে দেয়; reflex ঘটনাটা log করে |
| ভুল firmware ভুল board-এ | কিছুই ভুলভাবে চালু হয় না | ওই board idle থাকে | MAC guard 'WRONG BOARD' ছাপিয়ে pin ছোঁয় না |

# প্রথম power-on checklist (এই ক্রমেই করো)

বেশিরভাগ নতুনদের ক্ষতি প্রথম মিনিটেই হয়। সময় নাও।

1. Board দুটোতে 'A' আর 'B' label লাগাও। 'IN-OUT' pad দুটোতেই OPEN থাকবে।
   'USB-OTG' camera test-এর আগ পর্যন্ত open (তারপর শুধু A-তে close)।
2. Multimeter, board-এ **power ছাড়া**: '5Vin' pin আর '3V3' pin-এর মধ্যে
   continuity OPEN থাকতে হবে। Beep করলে ওই board ব্যবহার করবে না।
3. শুধু board A-র 'COM' USB-C laptop-এ লাগাও। 3V3 pin মাপো: ~3.3V।
   5Vin pin মাপো: 5V না থাকলেও ঠিক আছে (ওটা input দিক)।
4. Board A flash করো (M0)। Log থেকে MAC পড়ে AI-কে জানাও। Board B-র জন্যও
   একই (blink/role test)।
5. একবারে **একটা module** লাগাও (M0: একটা mic + amp)। প্রতিটার পর power দিয়ে
   test করে তবেই পরেরটা।
6. কোনো GPIO-তে কখনো 5V দেবে না। 5V শুধু এই জায়গাগুলোতে: board-এর 5Vin pin,
   amp VIN, camera VBUS, servo power। বাকি সব 3.3V।
7. Link লাগানোর আগে দেখো TX → RX (crossed) গেছে কিনা, দুই দিকেই 1kΩ আছে
   কিনা, GND জোড়া আছে কিনা।
8. Harness যাচাইয়ের পরই 5V rail-এ power দাও। Board লাগানোর **আগে** rail
   মাপো: 5.0V ±0.2V।
9. Servo সবার শেষে। আগে SERVO_EN low রেখে rail 0V কিনা দেখো, তারপর enable
   করে load ছাড়া একটা একটা servo test করো।
10. Camera: উপরের 'camera লাগানোর আগে test' ধাপগুলো ওই ক্রমেই করো।
11. গরম গন্ধ পেলে বা ১০ সেকেন্ডে board গরম হলে: খুলে ফেলো, তারপর মাপো।
    'দেখি কী হয়' করবে না।

# Resistor / ছোট parts — এক নজরে

| Parts | কয়টা | কোথায় |
|---|---|---|
| 220Ω resistor | 4 | প্রতিটা TCRT5000L-র IR LED (A pin) |
| 10kΩ resistor | 1 | ESP-A LDR divider (GPIO10 node → GND) |
| 10kΩ resistor | 4 | প্রতিটা TCRT5000L-র collector pull-up |
| 10kΩ resistor | 4 | প্রতিটা servo signal pull-down |
| 10kΩ resistor | 1 | servo switch-এ P-FET gate pull-up |
| 1kΩ resistor | 2 | UART link TX/RX series (দুই দিকে একটা করে) |
| 1kΩ resistor | 1 | display backlight transistor base |
| 1kΩ resistor | 1 | SERVO_EN → N-FET gate |
| 100kΩ resistor | 1 | GPIO2 pull-down (boot-এ servo OFF) |
| 4.7kΩ resistor | 2 | I2C SDA + SCL pull-up (পুরো bus-এর জন্য এক জোড়া) |
| BC547 NPN transistor | 1 | display backlight switch |
| AO3401-type P-FET | 1 | servo rail switch (high-side) |
| 2N7002 N-FET | 1 | servo switch driver |
| 1000µF capacitor | 1 | servo-দের কাছে, switch OUT-এ |
| 470µF capacitor | 1 | ESP-B 5Vin-এর কাছে |
| 100µF + 100nF capacitor | 1 জোড়া | MAX98357A VIN-এর কাছে |
