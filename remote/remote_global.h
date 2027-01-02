/*
 * -------------------------------------------------------------------
 * Remote Control
 * (C) 2024-2027 Thomas Winischhofer (A10001986)
 * https://github.com/realA10001986/Remote
 * https://remote.out-a-ti.me
 *
 * Global definitions
 */

#ifndef _REMOTE_GLOBAL_H
#define _REMOTE_GLOBAL_H

/*************************************************************************
 ***                          Version Strings                          ***
 *************************************************************************/

#define RM_VERSION_REV "V2.01"              // Do NOT change format.
#define REMOTE_VERSION_EXTRA "JAN022027"

/*************************************************************************
 ***             Configuration for hardware/peripherals                ***
 *************************************************************************/

// Nix...

/*************************************************************************
 ***                           Miscellaneous                           ***
 *************************************************************************/

// Uncomment for HomeAssistant MQTT protocol support
#define HAVE_MQTT

// External time travel lead time, as defined by TCD firmware
// If Remote is listening to MQTT (instead of BTTFN because TCD is configured
// to publish MQTT time travels), and external props are connected by wire,
// TCD might need a 5 second lead.
#define ETTO_LEAD 5000

// Uncomment to support a rotenc for volume
// Adafruit 4991/5880, DFRobot Gravity 360 or DuPPA I2CEncoder 2.1
// Enabling this disables volume adjustment through buttons
//#define HAVE_VOL_ROTENC

// Battery monitor support
#define HAVE_PM

// Uncomment to allow user to disable User Buttons
// (Was used for prototype)
//#define ALLOW_DIS_UB

/*************************************************************************
 ***                               Debug                               ***
 *************************************************************************/

//#define REMOTE_DBG            // Generic except below
//#define REMOTE_DBG_NET        // Prop network related
//#define REMOTE_DBG_AUDIO      // Audio-related

/*************************************************************************
 ***                             Sanitation                            ***
 *************************************************************************/

#define REMOTE_VERSION RM_VERSION_REV

/*************************************************************************
 ***                  esp32-arduino version detection                  ***
 *************************************************************************/

#if defined __has_include && __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#ifdef ESP_ARDUINO_VERSION_MAJOR
    #if ESP_ARDUINO_VERSION < ESP_ARDUINO_VERSION_VAL(2,0,8)
    #error "ESP-arduino >= 2.0.8 required"
    #elif ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3,0,0)
    #error "ESP-arduino 2.x required"
    #endif
#endif
#endif

/*************************************************************************
 ***                             GPIO pins                             ***
 *************************************************************************/

// I2S audio pins
#define I2S_BCLK_PIN      26
#define I2S_LRCLK_PIN     25
#define I2S_DIN_PIN       33

// SD Card pins
#define SD_CS_PIN          5
#define SPI_MOSI_PIN      23
#define SPI_MISO_PIN      19
#define SPI_SCK_PIN       18

                          // -------- Buttons/Switches and LEDs

#define BUTA_IO_PIN       13      // Button A "O.O" (active low)                  (has internal PU/PD) (PU on CB)
#define BUTB_IO_PIN       14      // Button B "RESET" (active low)                (has internal PU/PD) (PU on CB)

#define FPOWER_IO_PIN     15      // Fake power Switch GPIO pin (act. low)        (has internal PU)

#define STOPS_IO_PIN      27      // Stop switch (act high)                       (has internal PU) (PD on CB)

#define CALIBB_IO_PIN     32      // Calibration button (act low)                 (has no internal PU?; PU on CB)

#define STOPOUT_PIN       16      // Stop output

#define PWRLED_PIN        17      // (Fake) power LED (CB 1.3)
#define LVLMETER_PIN      12      // Battery level meter on Futaba (CB 1.5)

#define BALM_PIN          4       // Battery monitor alarm (CB 1.6; act. low)     (PU on CB 1.6)

#define DETECT_OUT_PIN    17      // Board version detection output
#define DETECT_MIRROR     35      // Board version detection input

#endif
