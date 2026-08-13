# ESP32-CAM Voice Assistant — Face-Gated, Tool-Using, Claude-Powered

A DIY smart assistant that only wakes up for **you**. A PIR sensor detects
motion, the ESP32-CAM grabs a frame, the backend checks that face against
your enrolled photo, and only on a match does it start listening — STT →
Claude (with tool-use, e.g. controlling a smart bulb) → TTS → speaker.

Everything backend-side is testable **today via curl**, no hardware needed.
Firmware is ready to flash the moment parts arrive.

---

## 1. Concept & Flow

```
                     ┌────────────────────┐
                     │   PIR sensor fires   │
                     └──────────┬──────────┘
                                │
                     ESP32-CAM wakes, grabs JPEG frame
                                │
                     POST /verify-face  (image)
                                │
                  Backend → AWS Rekognition CompareFaces
                     against your enrolled reference photo
                                │
                 ┌──────────────┴───────────────┐
              MATCH (it's you)              NO MATCH
                 │                               │
      ESP32 starts recording mic          Ignore silently,
      → POST /assistant (audio+image)     PIR re-arms, back to sleep
                 │
      Backend: STT → transcript
                 │
      Claude agent loop:
        - reads transcript
        - decides if a tool is needed
        - e.g. calls bulb tool → HTTP to ESP32-bulb relay
        - composes final reply text
                 │
      TTS → audio response
                 │
      ESP32-CAM plays reply on speaker
```

**Why this design:**
- **Face gate first, before audio processing** — cheaper and faster to
  reject strangers with a single image compare than to run STT/LLM on
  every motion trigger. Also means random noise/people never reach Claude.
- **Rekognition over on-device/on-server face models** — more reliable
  than trying to run embeddings on an ESP32 or even in a lightweight Node
  process, and you already have AWS/EC2 experience so it fits your stack.
- **Tool registry pattern** — Claude doesn't have bulb-specific logic
  baked in; it sees a list of available tools (name, description, input
  schema) and decides when to call them. Adding a new device is just
  dropping in a new tool file and registering it — no changes to the
  agent loop itself.

---

## 2. Project Structure

```
backend/
  src/
    server.ts            # Express app - all HTTP endpoints ESP32 hits
    faceAuth.ts           # enroll + verify against AWS Rekognition
    stt.ts                 # audio buffer -> transcript
    tts.ts                 # reply text -> audio buffer
    agent.ts               # Claude tool-use loop (system prompt, tool calls)
    tools/
      registry.ts          # central list of available tools
      bulb.ts               # example tool: turns bulb on/off via HTTP
    types.ts               # shared TypeScript types
  .env.example
  package.json
  tsconfig.json
firmware/
  esp32-cam/
    esp32-cam.ino           # camera + PIR + mic capture + HTTP client
    config.h                 # WiFi creds, backend URL, pin map
  esp32-bulb/
    esp32-bulb.ino           # relay control, exposes simple HTTP endpoint
    config.h
README.md
```

---

## 3. Backend Setup

### Prerequisites
- Node.js 18+
- npm or pnpm
- AWS account with an IAM user that has `rekognition:*` (or at minimum
  `DetectFaces`, `CompareFaces`, `IndexFaces` if you extend to a
  collection later)
- Anthropic API key
- (For hardware later) ESP32-CAM AI-Thinker board, PIR sensor (HC-SR501),
  I2S mic (e.g. INMP441), small speaker + I2S amp (e.g. MAX98357A), relay
  module for the bulb node

### Install

```bash
cd backend
npm install
cp .env.example .env
```

### Environment variables (`.env`)

| Variable | Description |
|---|---|
| `ANTHROPIC_API_KEY` | Your Claude API key |
| `AWS_ACCESS_KEY_ID` / `AWS_SECRET_ACCESS_KEY` | IAM credentials with Rekognition access |
| `AWS_REGION` | e.g. `ap-south-1` |
| `PORT` | Backend port, default `3000` |
| `BULB_HOST` | Base URL of the ESP32 bulb node, e.g. `http://192.168.1.45` |
| `FACE_MATCH_THRESHOLD` | Similarity % required to count as a match (default `90`) |

### Run

```bash
npm run dev      # ts-node-dev, hot reload
# or
npm run build && npm start
```

---

## 4. API Reference & curl Test Flow

You can validate the **entire pipeline** without any hardware — just feed
it images/audio files from your machine.

### 4.1 Enroll your face (one-time)

Send one clear, front-facing, well-lit photo of yourself.

```bash
curl -X POST http://localhost:3000/enroll \
  -F "image=@/path/to/your_face.jpg"
```

Response:
```json
{ "status": "enrolled", "faceId": "..." }
```

### 4.2 Verify a face (simulates the PIR-triggered frame)

```bash
curl -X POST http://localhost:3000/verify-face \
  -F "image=@/path/to/test_frame.jpg"
```

Response:
```json
{ "match": true, "similarity": 98.7 }
```
or
```json
{ "match": false }
```

### 4.3 Full assistant pipeline (face + voice)

Simulates what the ESP32-CAM sends after a positive face match: an image
(for the face re-check) plus a recorded audio clip of your command.

```bash
curl -X POST http://localhost:3000/assistant \
  -F "image=@/path/to/test_frame.jpg" \
  -F "audio=@/path/to/test_command.wav" \
  --output reply.wav
```

This runs, in order:
1. Face re-verification (defense in depth — don't trust a stale match)
2. STT on `audio` → transcript
3. Claude agent loop on the transcript, with tools available
4. If Claude calls a tool (e.g. bulb), the tool executes and its result
   feeds back into Claude's next turn
5. Final reply text → TTS → `reply.wav` returned in the response body

Play it back:
```bash
afplay reply.wav      # macOS
# or
aplay reply.wav        # Linux
```

If the face doesn't match, expect a `403` and no processing happens
beyond that check (STT/Claude are never invoked — saves cost too).

### 4.4 Call a tool directly (for wiring up new devices)

Bypasses the whole voice pipeline — useful while developing a new tool.

```bash
curl -X POST http://localhost:3000/tools/bulb \
  -H "Content-Type: application/json" \
  -d '{"action": "on"}'
```

### 4.5 Health check

```bash
curl http://localhost:3000/health
```

---

## 5. Adding a New Tool (Device)

The registry pattern makes this a 2-step process:

**Step 1** — create `backend/src/tools/<device>.ts`:
```typescript
export const myDeviceTool = {
  name: "control_fan",
  description: "Turns the bedroom fan on or off, or sets its speed 1-5",
  input_schema: {
    type: "object",
    properties: {
      action: { type: "string", enum: ["on", "off", "set_speed"] },
      speed: { type: "number", minimum: 1, maximum: 5 }
    },
    required: ["action"]
  },
  execute: async (input: { action: string; speed?: number }) => {
    // hit your device's HTTP/MQTT endpoint here
  }
};
```

**Step 2** — register it in `tools/registry.ts`:
```typescript
import { myDeviceTool } from "./fan";
export const tools = [bulbTool, myDeviceTool];
```

Claude automatically sees the new tool's name/description/schema on the
next request and will call it when relevant to what you say — no changes
needed to `agent.ts`.

---

## 6. Firmware — ESP32-CAM

### Hardware needed
- ESP32-CAM (AI-Thinker module)
- FTDI/USB-TTL adapter for flashing (ESP32-CAM has no onboard USB)
- PIR motion sensor (HC-SR501)
- I2S MEMS mic (INMP441) for voice capture
- I2S amp + small speaker (MAX98357A) for TTS playback
- 5V power supply (camera + WiFi draw more current than USB can reliably give)

### Pin budget (tight — camera uses most GPIOs)

| Peripheral | Pins |
|---|---|
| Camera (OV2640) | fixed, uses most GPIOs on the AI-Thinker pin map |
| PIR sensor | GPIO 13 |
| I2S mic (INMP441) | GPIO 12 (SD), 14 (WS), 15 (SCK) |
| I2S amp (MAX98357A) | GPIO 2 (DIN), 16 (BCLK/LRC — shared carefully with UART, verify before flashing) |
| Status LED / button (optional) | remaining free pin, check board silkscreen |

⚠️ GPIO 16 is also used for PSRAM on some AI-Thinker variants — double
check your specific board revision before wiring the amp there.

### Flashing
1. Wire FTDI adapter: `GPIO0 → GND` (flash mode), `5V`, `GND`, `TX↔RX`,
   `RX↔TX`.
2. Open `firmware/esp32-cam/esp32-cam.ino` in Arduino IDE.
3. Board: **AI Thinker ESP32-CAM**, Partition Scheme: **Huge APP (3MB No OTA)**.
4. Edit `config.h`: WiFi SSID/password, backend base URL
   (`http://<your-machine-ip>:3000`).
5. Upload. Disconnect `GPIO0` from GND, reset, board boots normally.

### Firmware behavior
- Idle, listening for PIR interrupt.
- On trigger: capture JPEG frame → `POST /verify-face`.
- If `match: true`: start I2S mic recording (fixed duration or
  silence-detection cutoff) → `POST /assistant` with image + audio.
- Play back returned WAV over I2S amp.
- Re-arm PIR, sleep.

---

## 7. Firmware — ESP32 Bulb (Relay Node)

Simple: a bare ESP32 (no camera needed) with a relay module controlling
the bulb's live wire.

- Exposes `POST /` with `{"action": "on" | "off"}` — matches what
  `tools/bulb.ts` calls.
- Edit `config.h` with WiFi credentials.
- Flash normally (standard USB, no special pin dance).

⚠️ If you're switching mains voltage, use a proper opto-isolated relay
module and double-check wiring — this is the one part of the project
where a mistake can actually hurt you or start a fire. If you're not
fully confident with mains wiring, consider a smart plug with an open
local API instead of DIY relay-to-mains.

---

## 8. Troubleshooting

| Symptom | Likely cause |
|---|---|
| `enroll` succeeds but `verify-face` always returns `false` | Reference photo too different in lighting/angle — re-enroll with a clearer, front-facing shot |
| Rekognition `AccessDeniedException` | IAM user missing `rekognition:CompareFaces` / `DetectFaces` permission |
| ESP32-CAM won't flash | `GPIO0` not grounded during upload, or insufficient current from FTDI 5V |
| Camera init fails on boot | Wrong board selected in Arduino IDE, or PSRAM not enabled |
| Bulb tool call succeeds in curl but not via voice | Check Claude's tool-use output in server logs — the model may not be recognizing the phrasing as an actionable command; adjust `agent.ts` system prompt |
| Reply audio is silent/garbled | I2S amp wiring, or TTS returning empty text if Claude's final response had no plain-text content |

---

## 9. Security Notes

- Only the enrolled face can trigger the voice/tool pipeline — non-matches
  are dropped silently, no error detail leaked back to the device.
- Face re-verification happens again at the `/assistant` step, not just
  once at `/verify-face` — avoids a stale/replayed "match" token being
  reused.
- Bulb (and any future) tool endpoints should ideally only be reachable
  from the backend's local network, not exposed publicly, since they have
  no auth of their own yet — worth adding a shared secret header if you
  ever expose the backend outside your LAN.

---

## 10. Roadmap / Ideas

- Multi-face enrollment (family members with different permission levels)
- Wake-word detection on-device instead of PIR-only trigger
- Local fallback STT/TTS if backend is unreachable
- More tools: fan, AC, door lock, reminders
- Conversation memory across sessions (currently stateless per request)