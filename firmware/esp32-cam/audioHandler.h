#ifndef AUDIO_HANDLER_H
#define AUDIO_HANDLER_H

#include <Arduino.h>



void audioInit();



uint8_t* recordAudio(size_t* outLength);

void playAudio(const uint8_t* data, size_t length);

#endif