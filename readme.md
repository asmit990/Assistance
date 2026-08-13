# ESP32-CAM Voice Assistant (Face-Gated)

A DIY smart assistant: an ESP32-CAM watches for motion, checks the visitor's
face against your enrolled photo, and — only if it's you — listens, sends
your speech to Claude (with tool-use for things like controlling a smart
bulb), and speaks the reply back.

No hardware required to test the backend today — everything is curl-able.

## How it works

```
PIR detects motion → ESP32-CAM grabs a frame
                            │
                    POST frame to backend
                            │
              Backend: compare against YOUR enrolled face
                            │
                ┌───────────┴───────────┐
              match                  no match
                │                       │
        proceed to mic/STT      ignore, back to sleep
        → Claude (tool-use)
        → TTS → speaker
```

- **Face gate:** AWS Rekognition `CompareFaces` against a one-time enrolled
  reference photo of you. Anyone else is ignored.
- **Brain:** Claude, with an extensible tool registry (bulb control today,
  more devices later — adding one is just a new tool file).
- **Voice:** STT on the incoming audio, TTS on the reply.
- **Hardware:** ESP32-CAM (AI-Thinker) + PIR sensor + I2S mic + speaker,
  with pins mapped around the camera's pin usage.

## Project structure

```
backend/
  src/
    server.ts          # Express app — endpoints ESP32 hits
    faceAuth.ts         # AWS Rekognition enrollment + CompareFaces check
    stt.ts               # speech-to-text
    tts.ts               # text-to-speech
    agent.ts             # Claude tool-use loop
    tools/
      bulb.ts            # example tool — hits ESP32 relay HTTP endpoint
      registry.ts        # tool registry (add new tools here)
  package.json
  .env.example
firmware/
  esp32-cam/             # firmware for the ESP32-CAM (camera + PIR + mic)
  esp32-bulb/             # firmware for the relay-controlled bulb node
```

## Prerequisites

- Node.js 18+
- An AWS account with Rekognition access (key/secret with `rekognition:*`)
- An Anthropic API key
- (Optional, for real hardware) ESP32-CAM (AI-Thinker), PIR sensor, I2S mic,
  relay module for the bulb, Arduino IDE or PlatformIO

## Setup

```bash
cd backend
npm install
cp .env.example .env
```

Fill in `.env`:

```
ANTHROPIC_API_KEY=sk-ant-...
AWS_ACCESS_KEY_ID=...
AWS_SECRET_ACCESS_KEY=...
AWS_REGION=ap-south-1
PORT=3000
BULB_HOST=http://<esp32-bulb-ip>
```

Run it:

```bash
npm run dev
```

## Testing without hardware (curl flow)

**1. Enroll your face** (send one clear, front-facing photo):

```bash
curl -X POST http://localhost:3000/enroll \
  -F "image=@/path/to/your_face.jpg"
```

**2. Simulate a motion-triggered frame** — send a photo that includes your
face, as the ESP32-CAM would:

```bash
curl -X POST http://localhost:3000/verify-face \
  -F "image=@/path/to/test_frame.jpg"
```
Expect `{ "match": true }` for you, `{ "match": false }` for anyone else.

**3. Simulate the full voice pipeline** (audio + the verified frame):

```bash
curl -X POST http://localhost:3000/assistant \
  -F "image=@/path/to/test_frame.jpg" \
  -F "audio=@/path/to/test_command.wav"
```
This runs: face check → STT → Claude (tool-use, e.g. "turn on the bulb")
→ TTS, and returns the reply audio.

**4. Test a tool directly** (bypasses voice, useful while wiring up new
devices):

```bash
curl -X POST http://localhost:3000/tools/bulb \
  -H "Content-Type: application/json" \
  -d '{"action": "on"}'
```

## Adding a new device/tool

1. Create `backend/src/tools/<device>.ts` following the shape of `bulb.ts`.
2. Register it in `tools/registry.ts`.
3. Claude can now call it automatically when relevant to what you say.

## Flashing the firmware (once hardware arrives)

1. Open `firmware/esp32-cam/` in Arduino IDE / PlatformIO.
2. Set your WiFi credentials and backend URL in the config section.
3. Board: **AI-Thinker ESP32-CAM**, PSRAM enabled.
4. Flash `firmware/esp32-bulb/` to the relay node the same way.
5. Power on — PIR trigger will start hitting `/verify-face` automatically.

## Notes / next steps

- Face enrollment currently supports a single reference photo — re-enroll
  to replace it.
- Only you (the enrolled face) can trigger the voice pipeline; everyone
  else is silently ignored (no error responses that reveal the system).
- Tool registry is the extensibility point — this is where more smart-home
  devices, reminders, or anything else should be added later.
# Assistance
