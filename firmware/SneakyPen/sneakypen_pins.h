// SneakyPen S3: mappa hardware (rev I, vale anche per la versione da 71 mm)
#pragma once
#define CAM_PIN_PWDN     -1
#define CAM_PIN_RESET    -1
#define CAM_PIN_XCLK     10
#define CAM_PIN_SIOD     40
#define CAM_PIN_SIOC     39
#define CAM_PIN_D7       48
#define CAM_PIN_D6       11
#define CAM_PIN_D5       12
#define CAM_PIN_D4       14
#define CAM_PIN_D3       16
#define CAM_PIN_D2       18
#define CAM_PIN_D1       17
#define CAM_PIN_D0       15
#define CAM_PIN_VSYNC    38
#define CAM_PIN_HREF     47
#define CAM_PIN_PCLK     13
#define CAM_PIN_EN_N     21   // LOW = camera accesa, pull-up 100k = spenta
#define CAM_POWER_ON     LOW
#define CAM_POWER_OFF    HIGH
#define CAM_POWERUP_MS   50   // attesa dopo l'accensione prima di esp_camera_init()
#define I2C_PIN_SDA      5
#define I2C_PIN_SCL      6
#define OLED_I2C_ADDR    0x3C
#define IMU_I2C_ADDR     0x6A
#define IMU_WHO_AM_I_REG 0x0F
#define IMU_WHO_AM_I_VAL 0x6C
#define IMU_PIN_INT1     4
#define BTN_PIN          1    // premuto = LOW
#define VBAT_ADC_PIN     2    // partitore 1M/1M
#define VBAT_DIVIDER     2.0f
#define VBUS_DET_PIN     7    // partitore 100k/150k
#define VBUS_PRESENT_MV  2000
#define VBAT_LOW_MV      3300
