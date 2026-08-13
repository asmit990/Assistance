#ifndef NETWORK_HANDLER_H
#define NETWORK_HANDLER_H

#include <Arduino.h>
#include "esp_camera.h"


void connectWiFi();

bool verifyFace(camera_fb_t* fb);


bool sendAssistantRequest(camera_fb_t* fb, const uint8_t* audio, size_t audioLength,
                            uint8_t** replyAudio, size_t* replyLength);

#endif