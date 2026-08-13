#ifndef CAMERA_HANDLER_H
#define CAMERA_HANDLER_H

#include "esp_camera.h"


bool cameraInit();


camera_fb_t* captureFrame();


#endif