# Buno, My Friend

**Bot Name:** Buno

**Concept:** LivingAI-এর EMO-র আদলে তৈরি একটি স্মার্ট মিনি ডেস্কটপ রোবট।

> এই ফাইলটাই Buno প্রজেক্টের **মেইন / রুট ফাইল**। এখানে শুধু মূল পরিকল্পনার সারাংশ থাকবে — প্রতিটা ধাপের বিস্তারিত আলাদা ফাইলে থাকবে, নিচে যার নাম দেওয়া আছে।
>
> **Version:** 3.2 — 2026-12-21 (v2.3 coding + v1.3 text pin map sync)। Buno এখন **দুটো ESP32-S3 N16R8 DevKitC-1** দিয়ে চলবে — **ESP-A "Mind"** (`firmware_mind`: XiaoZhi fork + `buno-mind` + `main/buno/`) আর **ESP-B "Body"** (`firmware_body`: নিজস্ব ESP-IDF project `buno-body`, display, sensor, servo, reflex)। আগের মিনি-কম্পিউটার brain বাদ: সেটা প্রয়োজনের চেয়ে ভারী, গরম আর বেশি power খেত, boot হতে দশকের সেকেন্ড লাগত, আর USB-র জন্য বাড়তি adapter/hub লাগত। দুটো chip থাকলে Wi-Fi/cloud-এর ঝামেলা reflex-কে থামাতে পারে না, আর audio কোনো link দিয়ে পাঠাতেই হয় না। সব firmware **ESP-IDF v6.x (`release/v6.1`)** C/C++-এ, আর custom "Buno" wake-word এখনো open item **[VERIFY]**। Pin-এর text map: `Buno_Pin_Diagram.md`; visual PDF v1.2 manual update pending।

---

## Prototype Plan

**বর্তমান M6 সিদ্ধান্ত:** camera/face implementation user request-এ deferred; G8 pending। M7-তে দুই-mic left/right DOA চালু হচ্ছে। Text pin map v1.3; visual PDF v1.2 manual update pending।

### প্রথম ধাপ (Phase 0a + Phase 1: Body)

**নীতি:** `Buno_Coding_Plan.md` অনুযায়ী **Milestone M0–M10** ধরে এগোব (আগে **M0**-তে ESP-A `buno-mind` XiaoZhi stock assistant + ESP-B `buno-body` board-test, তারপর M1–M5, M6 camera deferred, M7 two-mic left/right DOA G1, power G5, gait G6, OTA/dock G7)। `tools/laptop_mind.py` দিয়ে ESP-B একাও test করা যায় — final protocol দিয়েই। আসল ESP-A এলে laptop-এর জায়গায় সেটা বসবে, ESP-B firmware বদলাতে হবে না।

১. **দ্বিভাষিক কথোপকথন (ESP-A + cloud):** বাংলা ও ইংরেজিতে ভয়েসে কথা বলতে ও বুঝতে পারবে। বাংলা STT/TTS cloud-এ; offline-এ wake-word, touch আর phrase bank।
২. **ডিসপ্লে এক্সপ্রেশন ও ইমোজি (ESP-B):** স্ক্রিনে বিভিন্ন ইমোশনাল এক্সপ্রেশন ও অ্যানিমেশন দেখাবে (হ্যাপি, স্যাড, থিংকিং, সারপ্রাইজড, স্লিপি ইত্যাদি — **৩৬ base × ৩ intensity × ৫ modifier = ৫৪০ preset**, procedural, কোনো stored image না)। "জীবন্ত" ভাবটা আসবে মূলত হাতে বানানো ~১৫০টা animation clip থেকে।
৩. **ইমোশনাল সাউন্ড ও রিঅ্যাকশন (ESP-A বাজাবে):** এক্সপ্রেশনের সাথে মিলিয়ে কিউট সাউন্ড শোনাবে; হাসতে, কান্না করতে ও দুষ্টুমি করতে পারবে। সব sound ESP-A-র speaker-এ বাজবে; ESP-B-তে শুধু display-ভিত্তিক alert থাকবে।
৪. **ওয়েক-ওয়ার্ড ("Buno") (ESP-A, staged):** নাম ধরে ডাকলে সাড়া দেবে ও কথা শুনবে। প্রথমে touch-to-talk, তারপর custom wake-word **[VERIFY]** — ready-made "Buno" model নেই।
৫. **হাইব্রিড AI (Offline + Cloud + Server) (ESP-A):** offline-এ reflex, touch, phrase bank (M10 XiaoZhi assets) আর face recognition চলবে; কথা বলার জন্য ESP-A XiaoZhi WebSocket protocol-এ **নিজের `xiaozhi-esp32-server`** (main: PC/VPS-এ Docker, Gemini default / GPT switchable, বাংলা + English) ব্যবহার করবে, আর `xiaozhi.me` থাকবে English-only backup হিসেবে। Local LLM নেই।
৬. **Wi-Fi প্রভিশনিং / সেটিংস (ESP-A):** XiaoZhi-র নিজস্ব hotspot/BluFi provisioning দিয়ে Wi-Fi সেট হবে (আলাদা custom portal Phase 2-তে বানানো হবে না); Buno-নির্দিষ্ট সেটিং MCP tool বা পরের ছোট পেজ দিয়ে হবে।
৭. **ভয়েস কন্ট্রোল ও নেভিগেশন (ESP-A, overlay ESP-B-তে):** ভয়েস কমান্ড দিয়ে রোবটের ফিচার স্ক্রল করা, ভলিউম কমানো বা সেটিংস কন্ট্রোল করা যাবে।
৮. **ভয়েস গেমস (ESP-A):** ভয়েস কমান্ডের মাধ্যমে সহজ কিছু মিনি গেম (যেমন — ট্রিভিয়া, কুইজ, রক-পেপার-সিজার) খেলা যাবে।
৯. **মোশন ও ঝাঁকুনি রিঅ্যাকশন (ESP-B):** MPU6050 সেন্সরের মাধ্যমে রোবটকে হাতে তুললে, উল্টো করলে বা ঝাঁকালে EMO-র মতো আলাদা এক্সপ্রেশন ও সাউন্ড দেবে।
১০. **২ মাইক্রোফোন (বাম/ডান direction detection) (ESP-A):** headphone-এর দুই circle-এ দুইটি INMP441। GPIO6/I2S0-এর বাম mic এক mono channel হিসেবে wake-word/ASR-এ যাবে; GPIO15/I2S1 slave-এর ডান mic-এর সাথে cross-correlation করে ESP-A বাম/ডান দিক নির্ণয় করে ESP-B-কে `GAZE_SET` পাঠাবে। এটি 360° বা নির্দিষ্ট কোণ মাপার দাবি নয়; G1 hardware test pending।
১১. **টাচ সেন্সর (আদর করা) (ESP-B):** রোবটের মাথায় বা উপরের অংশে টাচ করলে (TTP223) খুশি হবে ও আদরের এক্সপ্রেশন দেবে।
১২. **ডেইলি লাইফ ফিচার (ESP-A):** NTP থেকে লাইভ সময়/তারিখ সিঙ্ক, অ্যালার্ম সেট করা, টাইমার, রিমাইন্ডার এবং টু-ডু লিস্ট ইত্যাদি। ESP-A-র I2C-তে optional DS3231 RTC থাকলে offline-এও অ্যালার্ম চলবে।
১৩. **অটো Idle মোড ও পাওয়ার স্ট্যাটাস (ESP-B animation/battery, ESP-A policy):** ব্যবহার না করলে নিজে থেকেই চোখ পিটপিট করবে, হাই তুলবে বা ঘুমিয়ে পড়বে; লো-ব্যাটারি হলে স্ক্রিনে সতর্কবার্তা দেখাবে। ESP-A না থাকলেও ESP-B নিজে idle animation চালিয়ে যাবে।
১৪. **স্মার্ট হোম (IoT) কন্ট্রোল (ESP-A):** ভয়েস কমান্ডে ঘরের ফ্যান, লাইট বা অন্যান্য IoT ডিভাইস অন/অফ করতে পারবে।
১৫. **OTA আপডেট ও লোকাল স্টোরেজ (ESP-A HTTPS-এ, ESP-B ESP-A হয়ে link দিয়ে):** তার ছাড়াই Wi-Fi দিয়ে ফার্মওয়্যার আপডেট করা যাবে এবং Flash/SD-তে সেটিংস সেভ থাকবে।

**বিস্তারিত:** `prototype_plan_phase_1.md`

---

### দ্বিতীয় ধাপ (Phase 2: Mind — ESP-A)

ESP-A-র আসল firmware: touch-to-talk থেকে wake-word, cloud কথোপকথন, TTS chain + cache + phrase bank, mood/behavior engine, portal, অ্যালার্ম/টাইমার/to-do, smart home, আর ESP-A ও ESP-B দুটোরই OTA (ESP-B-রটা ESP-A হয়ে link দিয়ে)। বিস্তারিত Final plan-এর Phase 2 অংশে।

### তৃতীয় ধাপ (Phase 3: Vision & Camera)

১. **ক্যামেরা ইন্টিগ্রেশন — camera ESP-A-তে (M6 deferred)।** User request অনুযায়ী এখন implementation/test হবে না; পরে হাতে থাকা USB Type-C UVC camera (720P, 120° wide-angle) G8 gate-এ যাচাই হবে। G8 fail করলে fallback হলো ESP-A-তেই **DVP OV2640/OV5640 camera** (65–90° lens)।
২. **ফেস রিকগনিশন ও মেমোরি:** ESP-A-তে on-device (ESP-DL/ESP-WHO) পরিচিত মানুষের মুখ চিনে মনে রাখতে পারবে এবং নাম ধরে ডাকতে পারবে (সর্বোচ্চ ১০ জন)। 120° lens-এ দূরে মুখ ছোট হয়ে যায়, তাই recognition নির্ভরযোগ্য শুধু কাছাকাছি (~40–50 cm) — এটা estimate, G8-তে মাপা হবে।
৩. **লাইভ ভিশন অ্যানালাইসিস:** ২–৪ fps-এ বিশ্লেষণ — মুখ, gaze following, বাধা। আগুন/বিপদ/গ্যাস শনাক্ত করা হবে না — Buno কোনো safety device না।
৪. **ভয়েস কমান্ডে ছবি তোলা:** ছবি তুলতে বললে ছবি তুলে ESP-A-তে (flash/SD) সেভ করবে ও display-তে প্রিভিউ দেখাবে (`IMG_*` message দিয়ে)।

**বিস্তারিত:** Final plan-এর Phase 3 অংশ (`buno-final-goal-plan.md`)।

---

### বর্তমান টেস্টিং কম্পোনেন্ট

**ESP-A bench (Phase 0a):**
১. ESP32-S3 N16R8 DevKitC-1 (আগে থেকেই আছে)
২. INMP441 I2S Microphone Module — **২টি** (৳২৩০ × ২ = ৳৪৬০)
৩. MAX98357A I2S Amplifier Module (৳২১০)
৪. 3W 4 Ohm Mini Cavity Speaker (৳৮৫)
৫. (Camera সরাসরি ESP-A-র নিজের `'USB'` Type-C port-এ বসবে, `USB-OTG` pad close করে; USB-A female breakout শুধু fallback)
৬. 3.3V USB-UART adapter (ESP-A/ESP-B তে চিপ onboard CH343P `'COM'` port আছে, আলাদা adapter শুধু debug/backup)
৭. হাতে থাকা USB Type-C UVC camera (720P, 120°)

**ESP-B bench (Phase 1):**
৮. দ্বিতীয় ESP32-S3 N16R8 DevKitC-1 (কিনতে হবে) — দাম যাচাই হয়নি
৯. IPS LCD **1.54″ 240×240** RGB Display ST7789 (৳৪৯৫; 1.3″ শুধু fallback — 1.54″ stock-এ না থাকলে)
১০. TTP223 Capacitive Touch Sensor (৳২০)
১১. GY-521 MPU6050 IMU Sensor (৳২২৯)
১২. পরে: VL53L0X ToF, BH1750 light sensor, **BMP280** environmental sensor (temp+pressure, কেনা হয়েছে), **INA226** gauge (0x40), ৪টি **bare TCRT5000L** IR drop sensor (+ 4× 220Ω + 4× 10kΩ resistor), ৪টি MG90S servo (সরাসরি GPIO PWM-এ, PCA9685 নেওয়া হচ্ছে না) + ২টা spare — দাম যাচাই হয়নি

**Power (bench):** 5V charger — **Prototype battery-তে চলবে না, charger-এ চলবে।** Final charging আলাদা, নিচে দেখো।

> নোট: উপরের লিস্টটা **প্রোটোটাইপ টেস্টিং**-এর জন্য। ফাইনাল রোবটের কম্পোনেন্ট আলাদা — সেটা নিচের Final Goal সেকশনে আছে।

---

## EMO থেকে যা শিখলাম

- EMO নিজেই মিনি-PC না: প্রকাশ্য সূত্রে unspecified SoC + সর্বোচ্চ ~1.2 TOPS NPU আর ESP32 chip-এর কথা আছে; কথোপকথন cloud-based (voice clip server-এ যায়, ChatGPT integration)।
- Wi-Fi না থাকলে EMO-র শুধু automatic behavior থাকে — হাঁটা, edge avoidance, touch, expression, sound।
- "1000+ expression" সম্ভবত designed animation clip + movement-এর combination, আর "নিজের সিদ্ধান্ত" সম্ভবত behavior engine (sensor event + mood + randomness) — এই দ্বিতীয় বাক্যটা inference, প্রকাশিত তথ্য না।
- তাই Buno-তেও: cloud conversation, on-device reflex/expression, mood engine + হাতে বানানো clip — আর দুটো ESP32-S3, মিনি-কম্পিউটার ছাড়াই।
- সূত্র: Hackster.io, "Living.Ai's Emo 'Pet' Uses 1.2 TOPS of Neural Compute Performance…" — https://www.hackster.io/news/living-ai-s-emo-pet-uses-1-2-tops-of-neural-compute-performance-to-liven-up-your-desk-cc42a5372c04
- সূত্র: LivingAI forum, "I've been curious about EMO's CPU information" — https://forums.living.ai/t/ive-been-curious-about-emos-cpu-information/952 (user-reported ESP32 chip; official না)
- সূত্র: LivingAI forum, "EMO Without Wi-Fi: What Can He Actually Do?" — https://forums.living.ai/t/emo-without-wi-fi-what-can-he-actually-do/16208
- সূত্র: XiaoZhi ESP32 open-source AI chatbot — https://github.com/78/xiaozhi-esp32
- সূত্র: Espressif USB camera solution / `usb_stream` — https://docs.espressif.com/projects/esp-techpedia/en/latest/esp-friends/solution-introduction/camera/usb-camera-solution.html এবং https://docs.espressif.com/projects/esp-iot-solution/en/latest/usb/usb_host/usb_stream.html
- সূত্র: Servo spec তুলনা (SG92R বনাম MG90S) — https://www.coolcomponents.co.uk/products/micro-servo ; https://www.readymaderc.com/products/details/86506-towerpro-mg90s-metal-gear-servo-90-degree-rotation

---

## Final / Main Goal

একটা **ফুল স্মার্ট ডেস্কটপ রোবট** তৈরি করতে হবে — EMO যেভাবে চলে, কাজ করে, হাঁটে, তাকায়, এক্সপ্রেশন দেয়, ঠিক সেভাবেই Buno-ও কাজ করবে।

**ফাইনাল আর্কিটেকচার (সংক্ষেপে):**

- **ESP-A "Mind" — ESP32-S3 N16R8 (হাতে থাকা DevKit):** Wi-Fi, cloud AI (Gemini), ২ mic, speaker, wake-word, deferred camera/face recognition, mood/personality engine, অ্যালার্ম, web portal। Local LLM নেই — EMO-র মতো cloud LLM (Gemini)।
- **ESP-B "Body" — দ্বিতীয় ESP32-S3 N16R8 DevKit (কিনতে হবে):** display ও expression engine (`DISP_RES` GPIO14), touch, IMU, ToF, light, **BMP280** (temp+pressure, 0x76), ৪ bare TCRT5000L drop sensor, ৪ servo (সরাসরি GPIO 15/7/6/5 LEDC PWM), **INA226** (0x40), battery/power logic, সব reflex আর safe state। ESP-B-তে Wi-Fi/BT ব্যবহার হবে না, compile-ও হবে না। **SuperMini ফাইনালে থাকবে না।** ESP32-C3 শুধু optional extra node। **Buzzer আর MQ-2 বাদ।**
- **সেন্সর ভাগ:** reflex sensor (ToF, light, IMU, drop, touch) আর environment sensor (BMP280) সব ESP-B-তে — edge/lift/fall-এর সিদ্ধান্ত ESP-B-ই নেবে, ESP-A-র উত্তরের অপেক্ষা করবে না। ESP-A-তে থাকবে camera, cloud, memory, সিদ্ধান্ত।
- **ক্যামেরা:** ESP-A-তে — হাতে থাকা USB UVC camera সরাসরি ESP-A-র `'USB'` Type-C port-এ (`USB-OTG` pad close, `'COM'` port দিয়ে 5V), G8 gate-এ যাচাই হবে, fail করলে DVP OV2640/OV5640 fallback।
- **মাইক্রোফোন — ২টি, ESP-A-তে:** বাম mic GPIO6/I2S0, ডান mic GPIO15/I2S1 slave; BCLK GPIO5 ও WS GPIO4 shared। GPIO6-এর mono stream AFE/wake-word/ASR-এ যাবে; দুই mic cross-correlation থেকে left/right DOA হবে। ESP-B শুধু `GAZE_SET` পাবে। Audio format 16 kHz mono s16, 20 ms frame।
- **দুই বোর্ডের link:** একটাই UART1, **921,600 baud**, COBS + CRC16, শুধু command আর event (< ~5 KB/s)। **এই link-এ কোনো audio যাবে না** — sound ESP-A বাজাবে, ESP-B reflex-এ `SOUND_REQ` পাঠাবে। Link-টা G2 gate-এ যাচাই হবে।
- **হাঁটাচলা (M-stage):** M0 static, M1 lean/wiggle, M2a shuffle / ছোট চাকা দিয়ে behavior প্রমাণ, M2b ২ পা ৪ servo (শুধু G6 ballast gate পাসের পর), M3 edge/obstacle avoidance আর docking। Servo: **4× MG90S metal-gear + 2 spare**, সরাসরি ESP-B GPIO 15, 7, 6, 5-এ LEDC PWM দিয়ে (PCA9685 নেওয়া হচ্ছে না; servo 6–8টা হলে তখন যোগ হবে)। SG92R শুধু হালকা, ধাক্কা-খায়-না এমন অংশে (কান/মাথা) বা ওজন experiment-এ। ToF + drop sensor দিয়ে কিনারা এড়িয়ে চলা — EMO-র মতোই, কোনো SLAM/mapping না।
- **ফেসিয়াল এক্সপ্রেশন:** ছবি জমিয়ে রাখা না — procedural animation, **৩৬ base × ৩ × ৫ = ৫৪০ preset**, তার উপর ~১৫০টা হাতে বানানো animation clip।
- **ব্যাটারি ও চার্জিং:** Li-Po 4000–5000 mAh (+ protection ≥5A), 4000 mAh-তে runtime **~৪.৬ ঘণ্টা** *(estimate, G5-তে মাপা হবে)*। **IP2312 চার্জার (5V USB-C বা Qi 5V dock — কখনো 9V PD নয়!)** + **INA226 (0x40)** gauge + আলাদা 5V logic boost (≥2.5A) ও 5–6V servo boost (≥3A, `SERVO_EN` switch)। IP2312-তে power-path নেই, তাই dock-sleep load ≤ ~1W রাখবে (camera/BMP280/servo off)। (USB-C PD 9V শুধু পরে IP2312 বদলে PD charger IC নিলে প্রযোজ্য)।
- **ভয়েস:** wake-word ESP-A-তে local (custom "Buno", staged) **[VERIFY]**, বাংলা STT/TTS cloud-এ, cached phrase bank (Opus) offline — EMO-র মতো হাইব্রিড পদ্ধতি।
- **আকার/ওজন:** ≤100 × 75 × 125 mm, **≈350 g (range 320–400 g)**, target ≤400 g (EMO 95×67×118 mm, 248 g — Buno সামান্য বড়, খুব বেশি না)।

Gate G1–G8 আর পুরো roadmap (Phase 0a, 0b, 1 Body, 2 Mind, 3 Vision, 4 Mobility, 5 Power/Dock, 6 Polish) Final plan-এর §১৩-তে আছে।

**বিস্তারিত:** `buno-final-goal-plan.md`
