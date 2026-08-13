#include "config.h"
#include "camera_handler.h"
#include "audio_handler.h"
#include "network_handler.h"

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(PIR_PIN, INPUT);

  connectWiFi();

  if (!cameraInit()) {
    Serial.println("Camera init failed, halting.");
    while (true) delay(1000);
  }

  audioInit();

  Serial.println("Ready. Waiting for motion...");
}

void loop() {
  if (digitalRead(PIR_PIN) == HIGH) {
    Serial.println("Motion detected!");

    camera_fb_t* fb = captureFrame();
    if (!fb) {
      delay(1000);
      return;
    }

    bool isOwner = verifyFace(fb);

    if (isOwner) {
      Serial.println("Face matched — listening...");

      size_t audioLen = 0;
      uint8_t* audioBuf = recordAudio(&audioLen);

      if (audioBuf) {
        uint8_t* replyAudio = nullptr;
        size_t replyLen = 0;

        // Re-capture a fresh frame for the assistant request
        // (fb from the PIR trigger may be stale by now)
        camera_fb_t* fb2 = captureFrame();
        if (fb2) {
          bool ok = sendAssistantRequest(fb2, audioBuf, audioLen, &replyAudio, &replyLen);
          if (ok && replyAudio) {
            playAudio(replyAudio, replyLen);
            free(replyAudio);
          }
          esp_camera_fb_return(fb2);
        }

        free(audioBuf);
      }
    } else {
      Serial.println("No face match — ignoring.");
    }

    esp_camera_fb_return(fb);

    // Debounce: wait before re-arming so we don't immediately re-trigger
    delay(3000);
  }

  delay(200);
}
