#ifndef CONFIG_H
#define CONFIG_H


// wifi config
extern const char* WIFI_SSID;
extern const char* WIFI_PASSWORD;


// backend url 


extern const char* BACKEND_URL;


// PIR



#define PIR_PIN 13



// I25 mic 


#define I2C_MIC_PORT    I2S_NUM_0
#define I2C_MIC_WS         15
#define I2C_MIC_SD_PIN     12
#define I2C_MIC_SCK_PIN    15




// ---------- I2S Speaker (MAX98357A) ----------




#define I2S_SPK_PORT      I2S_NUM_1
#define I2S_SPK_BCLK_PIN  2
#define I2S_SPK_LRC_PIN   4
#define I2S_SPK_DIN_PIN   16



#define I2S_SPK_PORT      I2S_NUM_1
#define I2S_SPK_BCLK_PIN  2
#define I2S_SPK_LRC_PIN   4
#define I2S_SPK_DIN_PIN   16


#endif // config.h

