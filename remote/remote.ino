/*
 * -------------------------------------------------------------------
 * Remote Control
 * (C) 2024-2027 Thomas Winischhofer (A10001986)
 * https://github.com/realA10001986/Remote
 * https://remote.out-a-ti.me
 * This code was written without the use of artificial intelligence.
 *
 * -------------------------------------------------------------------
 * License: Modified MIT NON-AI
 * 
 * Permission is hereby granted, free of charge, to any person or entity
 * obtaining copy of this software and associated documentation files 
 * (the "Software"), to deal in the Software without restriction, including 
 * without limitation the rights to use, copy, modify, merge, publish, 
 * distribute, sublicense, and/or sell copies of the Software, and to 
 * permit persons to whom the Software is furnished to do so, subject to 
 * the following conditions:
 *
 * 1. The above copyright notice and this permission notice in its entirety 
 *    shall be included in all copies or substantial portions of the Software.
 *
 * 2. Links inside the Software pointing to the original source must not be
 *    changed or removed.
 *
 * 3. The Software and any modifications made to it may not be used for the
 *    purpose of training or improving machine learning algorithms, including
 *    but not limited to artificial intelligence, natural language processing, 
 *    or data mining. This condition applies to any derivatives, modifications, 
 *    or updates based on the Software code. Any usage of the Software in an 
 *    AI-training dataset is considered a breach of this License.
 *
 * 4. The Software may not be included in any dataset used for training or
 *    improving machine learning algorithms, including but not limited to 
 *    artificial intelligence, natural language processing, or data mining.
 *
 * 5. Any person or organization found to be in violation of these restrictions
 *    will be subject to legal action and may be held liable for any damages
 *    resulting from such use.
 * 
 * 6. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 *    OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF 
 *    MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. 
 *    IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY 
 *    CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, 
 *    TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE 
 *    SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

/*
 * Build instructions (for Arduino IDE)
 * 
 * - Install the Arduino IDE
 *   https://www.arduino.cc/en/software
 *    
 * - This firmware requires the "ESP32-Arduino" framework. To install this framework, 
 *   in the Arduino IDE, go to "File" > "Preferences" and add the URL   
 *   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
 *   - or (if the URL above does not work) -
 *   https://espressif.github.io/arduino-esp32/package_esp32_index.json
 *   to "Additional Boards Manager URLs". The list is comma-separated.
 *   
 * - Go to "Tools" > "Board" > "Boards Manager", then search for "esp32", and install 
 *   the latest 2.x version by Espressif Systems. Versions >=3.x are not supported.
 *   Detailed instructions for this step:
 *   https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html
 *   
 * - Go to "Tools" > "Board: ..." -> "ESP32 Arduino" and select your board model (the
 *   CircuitSetup original boards are "NodeMCU-32S")
 *   
 * - Connect your ESP32 board using a suitable USB cable.
 *   Note that NodeMCU ESP32 boards come in two flavors that differ in which serial 
 *   communications chip is used: Either SLAB CP210x USB-to-UART or CH340. Installing
 *   a driver might be required.
 *   Mac: 
 *   For the SLAB CP210x (which is used by NodeMCU-boards distributed by CircuitSetup)
 *   installing a driver is required:
 *   https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers?tab=downloads
 *   The port ("Tools -> "Port") is named /dev/cu.SLAB_USBtoUART, and the maximum
 *   upload speed ("Tools" -> "Upload Speed") can be used.
 *   The CH340 is supported out-of-the-box since Mojave. The port is named 
 *   /dev/cu.usbserial-XXXX (XXXX being some random number), and the maximum upload 
 *   speed is 460800.
 *   Windows:
 *   For the SLAB CP210x (which is on the NodeMCU-boards distributed by CircuitSetup)
 *   installing a driver is required:
 *   https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers?tab=downloads
 *   After installing this driver, connect your ESP32, start the Device Manager, 
 *   expand the "Ports (COM & LPT)" list and look for the port with the ESP32 name.
 *   Choose this port under "Tools" -> "Port" in Arduino IDE.
 *   For the CH340, another driver is needed. Try connecting the ESP32 and have
 *   Windows install a driver automatically; otherwise search google for a suitable
 *   driver. Note that the maximum upload speed is either 115200, or perhaps 460800.
 *
 * - Install required libraries. In the Arduino IDE, go to "Tools" -> "Manage Libraries" 
 *   and install the following libraries:
 *   - ArduinoJSON (>= 6.19): https://arduinojson.org/v6/doc/installation/
 *
 * - Download the complete firmware source code:
 *   https://github.com/realA10001986/Remote/archive/refs/heads/main.zip
 *   Extract this file somewhere. Enter the "remote" folder and double-click
 *   "renote.ino". This opens the firmware in the Arduino IDE.
 *
 * - Click "Sketch" -> "Upload" to compile and upload the firmware to your prop.
 *
 * - Install the sound-pack (SD card required; 32GB max, FAT32 formatted): 
 *   - Go to Web Portal, click "Update & Upload" and upload the sound-pack 
 *     (REMA-RMxx.bin) through the top file selector.
 *   Alternatively:
 *   - Copy REMA-RMxx.bin to the top folder of the SD card, rename it to "REMA.bin" and 
 *     put this card into the slot while the remote is powered down.
 *   - Now power-up. The sound-pack will now be installed. When finished, the remote will 
 *     reboot.
 */

/*  Changelog
 *  
 *  2027/01/02 (A10001986) [2.01]
 *    - The Config Portal is now called Web Portal.
 *    - Add Dash Board: New way to remote-control the Remote through the Web Portal.
 *    - Add support for Dialogs (TCD 4.01). Dialog volume can be adjusted through TCD
 *      keypad commands 7800-7820.
 *    - Simpler calibration procedure: While fake-off, hold "Calibration" button until a
 *      double beep is emitted. Release "Calibration". Display will show "CAL" and then, 
 *      one after the other, the position of the throttle stick to calibrate. First is 
 *      neutral. Keep stick in neutral and press "Calibration". Then up: Push up, press 
 *      "Calibration". Finally, down: Pull down, press "Calibration". Done.
 *      Due to other changes a re-calibration is required after updating the firmware.
 *    - In stand-alone mode (when not connected to a TCD), the Remote can now publish
 *      MQTT messages on time travel and re-entry. Both topic and messages are user-
 *      configurable. Default: bttf/remote/pub, TIMETRAVEL, REENTRY
 *    - Add option to play "brake-on" sound also on brake off (unless user has custom
 *      file on SD) (Idea by John)
 *    - Re-arrange WiFi Configuration page for a better user experience
 *    - BTTFN: "Hostname of TCD" now defaults to "timecircuits" instead of being empty.
 *      As a result, a factory-fresh Remote now connects to a TCD in the network without
 *      any user configuration changes.
 *    - Minor BTTFN changes
 *    - Holding the "calibration" button during (real)power-on and, while still holding 
 *      "calibration", pressing "RESET" exactly five times within 10 seconds resets all 
 *      settings, except hardware configuration (battery type, switch types), to factory 
 *      defaults.
 *    - New sound-pack (RM14)
 *    - Future firmware updates will only consist of one single file instead of "main 
 *      firmware" plus "sound-pack". Firmware updates will require an SD card.
 *      Future sound-pack uploads, if any, are done through the top file selector, and
 *      no longer through the bottom one. The bottom one is for custom mp3 file upload
 *      only.
 *    - Future firmware updates can be done through SD card, without WiFi
 *    * Requirements: SD card (permanently).
 *    * Re-calibration required after updating. Stick input will be ignored until 
 *      re-calibration is done.
 *    * If updating from <1.20, some settings will be reset to defaults.
 *    * This is a pure movie-prop firmware. CRSF/ELRS is not supported. However, later
 *      versions might make use of both control sticks in both directions. So, even if 
 *      you are not into CRSF, it is recommended to connect all four pots to the control 
 *      board (>= 1.7). Check the circle markings on the board on which stick/direction
 *      is which connector pin. From left to right: Left stick H, left V, right H, 
 *      right V (= movie throttle).
 *  2026/09/20 (A10001986) [1.27]
 *    **********************************************************************************
 *    ** If updating from below 1.20, please see boxed note at version 1.21 below     **
 *    **********************************************************************************
 *    - Car Mode: Automatically pair Remote to currently connected TCD by means of the
 *      TCD's BSSID upon first successful connection in Car Mode. This avoids connecting
 *      to other people's TCDs if in close range (eg on meet-ups).
 *    - Car Mode: Fix "Enable Car Mode now" checkbox evaluation
 *    - Fix minor issues with ID3v1 tags
 *    - Speed up booting with folders containing many files
 *    - Music Player: The "TCD_DONE.TXT" file is now obsolete. The firmware instead uses
 *      a cache file in the top-most folder of the SD card ("musicXc") which needs to be
 *      deleted when files are added to the respective folder.
 *    - Protect the Remote from uploading a wrong firmware by accident. The filename of
 *      the firmware binary now must contain the word "remote". The check is case-
 *      insensitive.
 *    - Bonjour/mDNS: Send good-bye packet on controlled reboots
 *  2026/08/23 (A10001986) [1.26]
 *    **********************************************************************************
 *    ** If updating from below 1.20, please see boxed note at version 1.21 below     **
 *    **********************************************************************************
 *    - New sound-pack (RM13)
 *    - Logic fix for time travel being initiated while fake-off
 *    - More robust error handling in case of malformed config files
 *    - SD: More compatibility fixes
 *  2026/07/17 (A10001986) [1.25]
 *    **********************************************************************************
 *    ** If updating from below 1.20, please see boxed note at version 1.21 below     **
 *    **********************************************************************************
 *    - Bugfix: Fix SD initialization in ESP32-Arduino to conform to specs.
 *      Sandisk Ultra 32GB cards (and possibly others that previously were not usable) 
 *      are now recognized.
 *    - Add option to play throttle-up sound (when pushing throttle up after being in
 *      neutral) at any speed, or just 0 (as before).
 *    - Fix playing throttle-up at the beginning of a TCD-triggered P0.
 *  2026/06/26 (A10001986) [1.24]
 *    **********************************************************************************
 *    ** If updating from below 1.20, please see boxed note at version 1.21 below     **
 *    **********************************************************************************
 *    - Compatibility with Control Board 1.7
 *    - MQTT: Add "VOLUME_UP"/"VOLUME_DOWN"/"VOLUME_SET_xxx" commands
 *    - Music Player: Pre-scan folders and display status in Web Portal
 *    - Music Player: Use new sorting algorithm as the old one caused a crash on a 
 *      large number of already sorted files (due to excessive recursion).
 *    - Many internal optimizations
 *  2026/04/27 (A10001986) [1.23]
 *    **********************************************************************************
 *    ** If updating from below 1.20, please see boxed note at version 1.21 below     **
 *    **********************************************************************************
 *    - Add Car Mode: In addition to existing WiFi network connection settings, you 
 *      can now pre-configure TCD-AP SSID and password in WiFi Settings and quickly
 *      switch between normal (home, iPhone...) WiFi connection and Car WiFi connection 
 *      (through TCD-AP) by holding the Calibration button for 6 seconds (triple-beep)
 *      or through the Web Portal.
 *    - Behavior of Calibration button changed: Press is still a brief press. Holding
 *      the button to initiate Calibration (Fake power off), or to display IP address
 *      and battery state (Fake power on) means holding it until a double-beep sounds, 
 *      then the button must be released. (Previously, the function to trigger started
 *      automatically after 2 seconds, without releasing the button, and no sound was 
 *      played.)
 *    - New sound-pack (RM12)
 *  2026/04/19 (A10001986) [1.22]
 *    **********************************************************************************
 *    ** If updating from below 1.20, please see boxed note at version 1.21 below     **
 *    **********************************************************************************
 *    - Allow assigning a button/switch to "refill Plutonium". This switch/button, when
 *      switched to ON, sends a "Refill" command to the Dash Gauges through the TCD 
 *      (TCD 3.22).
 *    - Allow configuring RESET button to toggle auto-throttle -or- shuffle setting
 *      when held while fake power is on.
 *    - New sound-pack (RM11)
 *    - Code optimizations and fixes
 *  2026/03/26 (A10001986) [1.21]
 *    **********************************************************************************
 *    ** If updating from below 1.20, please install 1.20 first to have your          **
 *    ** settings converted. If 1.20 is skipped, some of your settings (static IP,    **
 *    ** volume, brightness, calibration data, movie mode, coasting, auto-throttle,   **
 *    ** display TCD speed while off) will be restored to default values. It suffices **
 *    ** to install 1.20 and boot once; you can then immediately update to a later    **
 *    ** version.                                                                     **
 *    ** https://github.com/realA10001986/Remote/releases/tag/V1.20                   **
 *    **********************************************************************************
 *    - WiFi: Allow defining a BSSID (AP MAC address) to connect to a specific AP
 *      if multiple APs with identical SSID are available.
 *    - MQTT: Disable if server can't be resolved
 *    - WiFi: Do not power down AP long as a client is connected
 *    - Brush up Web Portal a bit
 *    - Code optimizations and fixes.
 *  2026/02/15 (A10001986) [1.20]
 *    - New file format for secondary and IP settings. This version of the firmware
 *      converts old to new.
 *    - "Shuffle" setting changes through buttons are saved (SD required).
 *      (Shuffle option removed from CP)
 *    - Superfluous "Brightness" setting removed from CP. Brightness is adjustable
 *      using buttons.
 *    - Display MAC address (STA) on WiFi Configuration Page
 *    - Avoid falling back to stand-alone mode too early when TCD stops sending
 *      packets
 *    - Config files are now only written if actually changed which prolongs
 *      Flash life-span.
 *    - Code optimizations and fixes.
 *  [...]
 *  2024/08/26 (A10001986)
 *    - Initial version (with RotEnc support for throttle)
 *
 */

#include "remote_global.h"

#include <Arduino.h>
#include <Wire.h>

#include "display.h"
#include "remote_audio.h"
#include "remote_config.h"
#include "remote_main.h"
#include "remote_wifi.h"

void setup()
{
    powerupMillis = millis();

    Serial.begin(115200);
    Serial.println();

    // I2C init
    Wire.begin(-1, -1, 400000);

    main_boot();
    read_boot_config();
    main_boot2();
    wifi_setup();
    audio_setup();
    main_setup();
}

void loop()
{
    audio_loop();
    main_loop();
    audio_loop();
    wifi_loop();
    audio_loop();
    bttfn_loop();
}

#if defined(REMOTE_DBG) || defined(REMOTE_DBG_NET) || defined(REMOTE_DBG_AUDIO)
#warning "Debug output is enabled. Binary not suitable for release."
#endif
