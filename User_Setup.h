// Copy into the TFT_eSPI library folder. See the README for the ESP32-S3 SPI port fix.
#define ILI9341_DRIVER

#define TFT_CS    10
#define TFT_RST    6
#define TFT_DC     7
#define TFT_MOSI  11
#define TFT_SCLK  12
#define TFT_MISO  13

#define LOAD_GLCD
#define LOAD_FONT4  // Used by the library's Colour_Test example.

#define SPI_FREQUENCY 10000000
