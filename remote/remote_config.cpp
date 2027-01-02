/*
 * -------------------------------------------------------------------
 * Remote Control
 * (C) 2024-2027 Thomas Winischhofer (A10001986)
 * https://github.com/realA10001986/Remote
 * https://remote.out-a-ti.me
 * This code was written without the use of artificial intelligence.
 *
 * File & Config handling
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

#include "remote_global.h"

#define ARDUINOJSON_USE_LONG_LONG 0
#define ARDUINOJSON_USE_DOUBLE 0
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 0
#define ARDUINOJSON_ENABLE_ARDUINO_STREAM 0
#define ARDUINOJSON_ENABLE_ARDUINO_PRINT 0
#define ARDUINOJSON_DECODE_UNICODE 0
#define ARDUINOJSON_ENABLE_STD_STREAM 0
#define ARDUINOJSON_ENABLE_STD_STRING 0
#define ARDUINOJSON_ENABLE_NAN 0
#include <ArduinoJson.h>  // https://github.com/bblanchon/ArduinoJson
#include "src/SD/SD-new.h"
#include <SPI.h>
#include <FS.h>
#define MYNVS LittleFS
#include <LittleFS.h>
#include <Update.h>

#include "remote_main.h"
#include "remote_config.h"
#include "remote_audio.h"
#include "remote_wifi.h"

// SPI speed for SD. We used 16000000 in the past,
// but since we have short traces and likely no
// extender, we go a bit higher now.
// 25000000 is max for SD, 20000000 is max for MMC
// SD-code automatically limits according to card type
#define SD_SPI_FREQ 20000000

// Settings transition, stage 2: Assume new settings
// are present, but still delete obsolete files.
#define SETTINGS_TRANSITION_2

// Size of main config JSON
// Needs to be adapted when config grows
#define JSON_SIZE 2500
#define JSON_SIZE_MQTT 5000
#if ARDUINOJSON_VERSION_MAJOR >= 7
#define DECLARE_S_JSON(x,n) JsonDocument n;
#define DECLARE_D_JSON(x,n) JsonDocument n;
#else
#define DECLARE_S_JSON(x,n) StaticJsonDocument<x> n;
#define DECLARE_D_JSON(x,n) DynamicJsonDocument n(x);
#endif

#define SND_REQ_VERSION "RM14"
#define AC_FMTV 4

Settings settings;
IPSettings ipsettings;
#ifdef HAVE_MQTT
MQTTSettings mqttsettings;
#endif

// Secondary settings
// Do not change or insert new values, this
// struct is saved as such. Append new stuff.
static struct [[gnu::packed]] {
    int32_t up              = 5;
    int32_t dn              = -5;
    int32_t zero            = 0;
    uint8_t brightness      = DEF_BRI;
    uint8_t curVolume       = DEFAULT_VOLUME;
    uint8_t movieMode       = DEF_MOV_MD;
    uint8_t displayTCDSMode = DEF_DISP_TCDS;
    uint8_t showUpdAvail    = 1;
    uint8_t updateV         = 0;
    uint8_t updateR         = 0;
    uint8_t carMode         = 0;
    int32_t mc_up[3]        = {  5,  5,  5 };
    int32_t mc_dn[3]        = { -5, -5, -5 };
    int32_t mc_zr[3]        = {  0,  0,  0 };
    uint8_t dialogVol       = DEFAULT_DIAGVOL;
    uint8_t calibFlag       = 0;
} secSettings;

// Tertiary settings (SD only)
// Do not change or insert new values, this
// struct is saved as such. Append new stuff.
static struct [[gnu::packed]] {
    uint16_t visMode      = 0;
    uint8_t  musFolderNum = 0;
    uint8_t  mpShuffle    = 0;
} terSettings;

static int      secSetValidBytes = 0;
static uint32_t secSettingsHash  = 0;
static int      terSetValidBytes = 0;
static uint32_t terSettingsHash  = 0;
static bool     haveTerSettings  = false;

static uint32_t mainConfigHash = 0;
static uint32_t ipHash = 0;
#ifdef HAVE_MQTT
static uint32_t mqttConfigHash = 0;
#endif

static const char *CONFN  = "/REMA.bin";
static const char *CONFND = "/REMA.old";
static const char *CONID  = "REMA";
const char        rspv[] = SND_REQ_VERSION;
static bool       newSPAvail = false;
bool              haveSoundPack = false;
static char       *uploadFileNames[MAX_SIM_UPLOADS] = { NULL };
static char       *uploadRealFileNames[MAX_SIM_UPLOADS] = { NULL };

static const uint32_t cc_table[] = {
    0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac,
    0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
    0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
    0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c
};

static const char *cfgName    = "/remconfig.json";   // Main config (flash)
#ifdef HAVE_MQTT
static const char *haCfgName  = "/remhacfg.json";    // HA/MQTT config (flash/SD)
#endif
static const char *ipCfgName  = "/remipcfg";         // IP config (flash)
static const char *idName     = "/remidid";          // Remote ID (flash)
static const char *secCfgName = "/rem2cfg";          // Secondary settings (flash/SD)
static const char *terCfgName = "/rem3cfg";          // Tertiary settings (SD)

#ifdef SETTINGS_TRANSITION_2
static const char * const obsFiles[] = {
    "/remipcfg.json", "/remid.json",     "/remvolcfg.json", "/rembricfg.json",
    "/remcacfg.json", "/remviscfg.json", "/remmcfg.json",   "/_installing.mp3",
    NULL
};
#endif

static const char *fsNoAvail = "Filesystem not available";
#ifdef REMOTE_DBG
static const char *failFileWrite = "Failed to open file for writing";
static const char *badConfig = "Settings bad/missing/incomplete; writing new file";
#endif

bool haveFS = false;
bool haveSD = false;
static bool configOnSD = false;

bool FlashROMode = false;

uint8_t musFolderNum = 0;

static uint8_t* (*r)(uint8_t *, uint32_t, int);

/*
 * Format Flash FS
 */

static bool formatFlashFS(bool userSignal)
{
    bool ret = false;

    if(userSignal) {
        // Show the user some action
        showWaitSequence();
    } else {
        #ifdef REMOTE_DBG
        Serial.println("Formatting flash FS");
        #endif
    }

    MYNVS.format();
    if(MYNVS.begin()) ret = true;

    if(userSignal) {
        endWaitSequence();
    }

    return ret;
}

/*
 * Unmount filesystems
 */

void unmount_fs()
{
    if(haveFS) {
        MYNVS.end();
        #ifdef REMOTE_DBG
        Serial.println("Unmounted Flash FS");
        #endif
        haveFS = false;
    }
    if(haveSD) {
        SD.end();
        #ifdef REMOTE_DBG
        Serial.println("Unmounted SD card");
        #endif
        haveSD = false;
    }
}

/*
 * Generic file readers/writers
 */

unsigned int check_file_len(const char *fn, int& srcMedium, uint8_t *tbuf, uint32_t tsz)
{
    unsigned int s = 0;
    File file;

    if(FlashROMode || srcMedium > 0) {
        if(haveSD) {
            file = SD.open(fn, FILE_READ);
            srcMedium = 1;
        }
    } else if(haveFS) {
        file = MYNVS.open(fn, FILE_READ);
        srcMedium = 0;
    } else
        return 0;
        
    if(file) {
        s = file.size();
        if(tbuf && tsz) {
            if(file.read(tbuf, tsz) != tsz) s = 0;
        }
        file.close();
    }

    return s;
}

static void deleteFileFromFS(const char *fn)
{
    if(haveFS) {
        MYNVS.remove(fn);
    }
}

void deleteFileFromSD(const char *fn)
{
    if(haveSD) {
        SD.remove(fn);
    }
}

static bool readFile(File& myFile, uint8_t *buf, int len)
{
    if(myFile) {
        size_t bytesr = myFile.read(buf, len);
        myFile.close();
        return (bytesr == len);
    } else
        return false;
}

static bool readFileU(File& myFile, uint8_t*& buf, int& len)
{
    if(myFile) {
        if((len = myFile.size())) {
            buf = (uint8_t *)malloc(len+1);
            if(buf) {
                buf[len] = 0;
                return readFile(myFile, buf, len);
            }
        }
        myFile.close();
    }
    return false;
}

// Read file of unknown size from SD
static bool readFileFromSDU(const char *fn, uint8_t*& buf, int& len)
{   
    if(!haveSD)
        return false;

    File myFile = SD.open(fn, FILE_READ);
    return readFileU(myFile, buf, len);
}

// Read file of unknown size from NVS
static bool readFileFromFSU(const char *fn, uint8_t*& buf, int& len)
{   
    if(!haveFS || !MYNVS.exists(fn))
        return false;

    File myFile = MYNVS.open(fn, FILE_READ);
    return readFileU(myFile, buf, len);
}

// Read file of known size from SD
bool readFileFromSD(const char *fn, uint8_t *buf, int len)
{   
    if(!haveSD)
        return false;

    File myFile = SD.open(fn, FILE_READ);
    return readFile(myFile, buf, len);
}

// Read file of known size from NVS
/*
static bool readFileFromFS(const char *fn, uint8_t *buf, int len)
{
    if(!haveFS || !MYNVS.exists(fn))
        return false;

    File myFile = MYNVS.open(fn, FILE_READ);
    return readFile(myFile, buf, len);
}
*/

static bool writeFile(File& myFile, uint8_t *buf, int len)
{
    if(myFile) {
        size_t bytesw = myFile.write(buf, len);
        myFile.close();
        return (bytesw == len);
    } else
        return false;
}

// Write file to SD
bool writeFileToSD(const char *fn, uint8_t *buf, int len)
{
    if(!haveSD)
        return false;

    File myFile = SD.open(fn, FILE_WRITE);
    return writeFile(myFile, buf, len);
}

// Write file to NVS
static bool writeFileToFS(const char *fn, uint8_t *buf, int len)
{
    if(!haveFS)
        return false;

    File myFile = MYNVS.open(fn, FILE_WRITE);
    return writeFile(myFile, buf, len);
}

/*
 * Config file handling
 */

static uint8_t cfChkSum(const uint8_t *buf, int len)
{
    uint16_t s = 0;
    while(len--) {
        s += *buf++;
    }
    s = (s >> 8) + (s & 0xff);
    s += (s >> 8);
    return (uint8_t)(~s);
}

bool loadConfigFile(const char *fn, uint8_t *buf, int len, int& validBytes, int forcefs = 0)
{
    bool haveConfigFile = false;
    int fl;
    uint8_t *bbuf = NULL;

    // forcefs: > 0: SD only; = 0 either (configOnSD); < 0: Flash if !FlashROMode, SD if FlashROMode

    if(haveSD && ((!forcefs && configOnSD) || forcefs > 0 || (forcefs < 0 && FlashROMode))) {
        haveConfigFile = readFileFromSDU(fn, bbuf, fl);
    }
    if(!haveConfigFile && haveFS && (!forcefs || (forcefs < 0 && !FlashROMode))) {
        haveConfigFile = readFileFromFSU(fn, bbuf, fl);
    }
    if(haveConfigFile && (fl < 2)) haveConfigFile = false;
    if(haveConfigFile) {
        uint8_t chksum = cfChkSum(bbuf, fl - 1);
        if((haveConfigFile = (bbuf[fl - 1] == chksum))) {
            validBytes = bbuf[0] | (bbuf[1] << 8);
            memcpy(buf, bbuf + 2, min(len, validBytes));
            haveConfigFile = true; // (len <= validBytes);
            #ifdef REMOTE_DBG
            Serial.printf("loadConfigFile: loaded %s: need %d, got %d bytes: ", fn, len, validBytes);
            for(int k = 0; k < len; k++) Serial.printf("%02x ", buf[k]);
            Serial.printf("chksum %02x\n", chksum);
            #endif
        } else {
            #ifdef REMOTE_DBG
            Serial.printf("loadConfigFile: Bad checksum %02x %02x\n", chksum, bbuf[fl - 1]);
            #endif
        }
    }

    if(bbuf) free(bbuf);

    return haveConfigFile;
}

bool saveConfigFile(const char *fn, uint8_t *buf, int len, int forcefs = 0)
{
    uint8_t *bbuf;
    bool ret = false;

    if(!(bbuf = (uint8_t *)malloc(len + 3)))
        return false;

    bbuf[0] = len & 0xff;
    bbuf[1] = len >> 8;
    memcpy(bbuf + 2, buf, len);
    bbuf[len + 2] = cfChkSum(bbuf, len + 2);
    
    #ifdef REMOTE_DBG
    Serial.printf("saveConfigFile: %s: ", fn);
    for(int k = 0; k < len + 3; k++) Serial.printf("0x%02x ", bbuf[k]);
    Serial.println("");
    #endif

    if((!forcefs && configOnSD) || forcefs > 0 || (forcefs < 0 && FlashROMode)) {
        ret = writeFileToSD(fn, bbuf, len + 3);
    } else if(haveFS) {
        ret = writeFileToFS(fn, bbuf, len + 3);
    }

    free(bbuf);

    return ret;
}

static uint32_t calcHash(uint8_t *buf, int len, uint32_t sh = 0)
{
    uint32_t hash = sh ? sh : 2166136261UL;
    for(int i = 0; i < len; i++) {
        hash = (hash ^ buf[i]) * 16777619;
    }
    return hash;
}

static uint8_t *f(uint8_t *buf, uint32_t sh, int l)
{
    uint32_t *u = (uint32_t*)buf, ch = calcHash(buf, l, sh);
    l >>= 2;
    while(l--) { u[l] ^= ch; ch <<= 3; ch += l&7; }
    return buf;
}

static uint32_t h(uint8_t *buf, uint32_t l, uint32_t m)
{
    uint8_t  cc = cc_table[m] & 0x7f;
    uint32_t ll = l;

    while(l--) { *buf = (*buf^cc) - cc; buf++; }

    return ll;
}

static bool saveSecSettings(bool useCache)
{
    uint32_t oldHash = secSettingsHash;

    secSettingsHash = calcHash((uint8_t *)&secSettings, sizeof(secSettings));
    
    if(useCache) {
        if(oldHash == secSettingsHash) {
            #ifdef REMOTE_DBG
            Serial.printf("saveSecSettings: Data up to date, not writing (%x)\n", secSettingsHash);
            #endif
            return true;
        }
    }
    
    return saveConfigFile(secCfgName, (uint8_t *)&secSettings, sizeof(secSettings), 0);
}

static bool saveTerSettings(bool useCache)
{
    if(!haveSD)
        return false;

    uint32_t oldHash = terSettingsHash;
    
    terSettingsHash = calcHash((uint8_t *)&terSettings, sizeof(terSettings));
    
    if(useCache) {
        if(oldHash == terSettingsHash) {
            #ifdef REMOTE_DBG
            Serial.printf("saveTerSettings: Data up to date, not writing (%x)\n", terSettingsHash);
            #endif
            return true;
        }
    }
    
    return saveConfigFile(terCfgName, (uint8_t *)&terSettings, sizeof(terSettings), 1);
}

/*
 * Load/save calibration config
 */

void loadCalib()
{
    if(useRotEnc) {
        rotEnc.setMaxStepsUp(0, secSettings.up);
        rotEnc.setMaxStepsDown(0, secSettings.dn);
        rotEnc.setZeroPos(0, secSettings.zero);
        rotEnc.setCalibStatus(0, secSettings.calibFlag & 1);
        for(int i = 1; i < 4; i++) {
            rotEnc.setMaxStepsUp(i, secSettings.mc_up[i - 1]);
            rotEnc.setMaxStepsDown(i, secSettings.mc_dn[i - 1]);
            rotEnc.setZeroPos(i, secSettings.mc_zr[i - 1]);
            rotEnc.setCalibStatus(i, secSettings.calibFlag & (1 << i));
        }
        #ifdef REMOTE_DBG
        Serial.printf("Load: Calib status 0x%x\n", secSettings.calibFlag);
        #endif
    }
}

void saveCalib()
{
    if(useRotEnc) {
        secSettings.up   = rotEnc.getMaxStepsUp(0);
        secSettings.dn   = rotEnc.getMaxStepsDown(0);
        secSettings.zero = rotEnc.getZeroPos(0);
        secSettings.calibFlag = rotEnc.getCalibStatus(0);
        for(int i = 1; i < 4; i++) {
            secSettings.mc_up[i - 1] = rotEnc.getMaxStepsUp(i);
            secSettings.mc_dn[i - 1] = rotEnc.getMaxStepsDown(i);
            secSettings.mc_zr[i - 1] = rotEnc.getZeroPos(i);
            secSettings.calibFlag |= (rotEnc.getCalibStatus(i) << i);
        }
        saveSecSettings(true);
        #ifdef REMOTE_DBG
        Serial.printf("Save: Calib status 0x%x\n", secSettings.calibFlag);
        #endif
    }
}

/*
 *  Load/save display brightness
 */

void loadBrightness()
{
    remdisplay.setBrightness(secSettings.brightness, true);
}

void storeBrightness()
{
    secSettings.brightness = remdisplay.getBrightness();
}

void saveBrightness()
{
    storeBrightness();
    saveSecSettings(true);
}

/*
 *  Load/save volume
 */

void loadCurVolume()
{
    if(secSettings.curVolume <= VOL_LEVELS - 1) {
        aud_state.curVolume = secSettings.curVolume;
    }
    if(secSettings.dialogVol <= VOL_LEVELS - 1) {
        dialogVol  = secSettings.dialogVol;
    }
}

void storeCurVolume()
{
    // Used to keep secSettings up-to-date in case
    // of delayed save
    secSettings.curVolume = aud_state.curVolume;
    secSettings.dialogVol = dialogVol;
}

void saveCurVolume()
{
    storeCurVolume();
    saveSecSettings(true);
}

/*
 * Load/save movie mode
 */

void loadMovieMode()
{
    movieMode = !!secSettings.movieMode;
}

void storeMovieMode()
{
    secSettings.movieMode = movieMode ? 1 : 0;
}

/*
 * Load/save "display TCD speed while off"
 */

void loaddisplayTCDSMode()
{
    displayTCDSMode = !!secSettings.displayTCDSMode;
}

void storedisplayTCDSMode()
{
    secSettings.displayTCDSMode = displayTCDSMode ? 1 : 0;
}

void saveMMandTCDS()
{
    storeMovieMode();
    storedisplayTCDSMode();
    saveSecSettings(true);
}

/*
 *  Load/save "show update notification at boot"
 */

static void loadUpdAvail()
{
    showUpdAvail = !!secSettings.showUpdAvail;
}

void saveUpdAvail()
{
    secSettings.showUpdAvail = showUpdAvail ? 1 : 0;
    saveSecSettings(true);
}

/*
 *  Load/save curr version
 */

void loadUpdVers(int &v, int& r)
{
    v = secSettings.updateV;
    r = secSettings.updateR;
}

void saveUpdVers(int v, int r)
{
    secSettings.updateV = v;
    secSettings.updateR = r;
    saveSecSettings(true);
}

// Special for CP where several settings are possibly
// changed at the same time. We don't want to write the
// file more than once.
void saveAllSecCP()
{
    storeMovieMode();
    storedisplayTCDSMode();
    secSettings.showUpdAvail = showUpdAvail ? 1 : 0;
    saveSecSettings(true);
}

/*
 *  Load/save carMode
 */

static void loadCarMode()
{
    carMode = !!secSettings.carMode;
}

void saveCarMode()
{
    secSettings.carMode = carMode ? 1 : 0;
    saveSecSettings(true);
}


/*
 *  Load/save the visual config (SD only)
 */

bool loadVis()
{
    if(haveTerSettings) {
        visMode = terSettings.visMode;
        return true;
    }
    return false;
}

void storeVis()
{
    // Used to keep secSettings up-to-date in case
    // of delayed save
    terSettings.visMode = visMode;
}

void saveVis()
{
    storeVis();
    saveTerSettings(true);
}

/*
 *  Load/save Music Folder Number (SD only)
 */
void loadMusFoldNum()
{
    if(terSettings.musFolderNum <= 9) {
        musFolderNum = terSettings.musFolderNum;
    }
}

void saveMusFoldNum()
{
    terSettings.musFolderNum = musFolderNum;
    saveTerSettings(true);
}

void loadShuffle()
{
    aud_state.mpShuffle = terSettings.mpShuffle;
}

void saveShuffle()
{
    terSettings.mpShuffle = aud_state.mpShuffle;
    saveTerSettings(true);
}

void saveAllTerCP()
{
    terSettings.musFolderNum = musFolderNum;
    terSettings.visMode = visMode;
    saveTerSettings(true);
}

/*
 * Load/save/delete remote ID
 */

static bool loadId()
{
    uint32_t buf = 0;
    int vb = 0;
    if(loadConfigFile(idName, (uint8_t *)&buf, sizeof(buf), vb, -1)) {
        #ifdef REMOTE_DBG
        Serial.println("loadId: Loaded bin settings");
        #endif
        myRemID = buf;
        return true;
    }

    return false;
}

static uint32_t createId()
{
    return esp_random() ^ esp_random() ^ esp_random();
}

static void saveId()
{
    if(!haveFS && !FlashROMode)
        return;

    saveConfigFile(idName, (uint8_t *)&myRemID, sizeof(myRemID), -1);
}

/*
 * Helpers for JSON config files
 */

static DeserializationError readJSONCfgFile(JsonDocument& json, File& configFile, uint32_t *readHash = NULL)
{
    const char *buf = NULL;
    size_t bufSize = configFile.size();
    DeserializationError ret;

    if(!bufSize) 
        return DeserializationError::InvalidInput;

    if(!(buf = (const char *)malloc(bufSize + 1))) {
        #ifdef REMOTE_DBG
        Serial.printf("rJSON: Buffer allocation failed (%d)\n", bufSize);
        #endif
        return DeserializationError::NoMemory;
    }

    memset((void *)buf, 0, bufSize + 1);

    configFile.read((uint8_t *)buf, bufSize);

    #ifdef REMOTE_DBG
    Serial.println(buf);
    #endif

    if(readHash) {
        *readHash = calcHash((uint8_t *)buf, bufSize);
    }
    
    ret = deserializeJson(json, buf);

    free((void *)buf);

    return ret;
}

static bool writeJSONCfgFile(const JsonDocument& json, const char *fn, bool useSD, uint32_t oldHash = 0, uint32_t *newHash = NULL)
{
    char *buf;
    size_t bufSize = measureJson(json);
    bool success = false;

    if(!(buf = (char *)malloc(bufSize + 1))) {
        #ifdef REMOTE_DBG
        Serial.printf("wJSON: Buffer allocation failed (%d)\n", bufSize);
        #endif
        return false;
    }

    memset(buf, 0, bufSize + 1);
    serializeJson(json, buf, bufSize);

    #ifdef REMOTE_DBG
    Serial.printf("Writing %s to %s\n", fn, useSD ? "SD" : "FS");
    Serial.println((const char *)buf);
    #endif

    if(oldHash || newHash) {
        uint32_t newH = calcHash((uint8_t *)buf, bufSize);
        
        if(newHash) *newHash = newH;
    
        if(oldHash) {
            if(oldHash == newH) {
                #ifdef REMOTE_DBG
                Serial.printf("Not writing %s, hash identical (%x)\n", fn, oldHash);
                #endif
                free(buf);
                return true;
            }
        }
    }

    if(useSD) {
        success = writeFileToSD(fn, (uint8_t *)buf, (int)bufSize);
    } else {
        success = writeFileToFS(fn, (uint8_t *)buf, (int)bufSize);
    }

    free(buf);

    #ifdef REMOTE_DBG
    if(!success) {
        Serial.printf("wJSON: %s\n", failFileWrite);
    }
    #endif

    return success;
}

#ifdef HAVE_MQTT
static bool openCfgFileRead(const char *fn, File& f, bool SDonly = false)
{
    bool haveConfigFile = false;
    
    if(configOnSD || SDonly) {
        if(SD.exists(fn)) {
            haveConfigFile = (f = SD.open(fn, "r"));
        }
    } 
    if(!haveConfigFile && !SDonly && haveFS) {
        if(MYNVS.exists(fn)) {
            haveConfigFile = (f = MYNVS.open(fn, "r"));
        }
    }

    return haveConfigFile;
}
#endif

static bool CopyTextParm(const char *json, char *setting, int setSize)
{
    if(!json) return true;
    
    memset(setting, 0, setSize);
    strncpy(setting, json, setSize - 1);
    return false;
}

static bool CopyCBParm(const char *json, char *text, int setDefault)
{
    text[1] = 0;
    
    if(json && (*json == '0' || *json == '1')) {
        *text = *json;
        return false;
    }

    *text = setDefault ? '1' : '0';

    return true;
}

static bool CopyCheckValidNumParm(const char *json, char *text, int lowerLim, int upperLim, int setDefault)
{
    bool ret = true;
    int t = setDefault;

    if(json) {
        int u = atoi(json);    
        if(u >= lowerLim && u <= upperLim) {
            t = u;
            ret = false;
        }
    }

    // Re-do to get rid of formatting errors (eg "000")
    sprintf(text, "%d", t);

    return ret;
}

/*
static bool CopyCheckValidNumParmF(const char *json, char *text, float lowerLim, float upperLim, float setDefault)
{
    bool ret = true;
    float t = setDefault;

    if(json) {
        float u = strtof(json, NULL);
        if(u >= lowerLim && u <= upperLim) {
            t = u;
            ret = false;
        }
    }

    // Re-do to get rid of formatting errors (eg "0.")
    sprintf(text, "%.1f", t);

    return ret;
}
*/

#ifdef HAVE_MQTT
static bool handleMQTTButton(const char *json, char *text, int psize)
{
    if(!json) return true;

    memset(text, 0, psize);
    strncpy(text, json, psize-1);
    return false;
}
#endif

bool evalBool(char *s)
{
    if(*s == '0') return false;
    return true;
}

/*
 * Main settings
 */

void clearWiFiCredentials()
{
    memset(settings.ssid, 0, sizeof(settings.ssid));
    memset(settings.pass, 0, sizeof(settings.pass));
    memset(settings.bssid, 0, sizeof(settings.bssid));
}

static void initSettings()
{
    // Initialize uninitialized Settings members
    
    clearWiFiCredentials();

    *settings.cm_pass = 0;
    *settings.cm_bssid = 0;

    *settings.systemID = 0;
    *settings.appw = 0;
}

static bool read_settings(File configFile, int cfgReadCount)
{
    #ifdef REMOTE_DBG
    const char *funcName = "read_settings";
    #endif
    bool wd = false;
    size_t jsonSize = 0;
    DECLARE_D_JSON(JSON_SIZE,json);

    if(!readJSONCfgFile(json, configFile, &mainConfigHash)) {
    
        #if ARDUINOJSON_VERSION_MAJOR < 7
        jsonSize = json.memoryUsage();
        if(jsonSize > JSON_SIZE) {
            Serial.printf("ERROR: Config file too large (%d vs %d), memory corrupted, awaiting doom.\n", jsonSize, JSON_SIZE);
        }
    
        #ifdef REMOTE_DBG
        if(jsonSize > JSON_SIZE - 256) {
              Serial.printf("%s: WARNING: JSON_SIZE needs to be adapted **************\n", funcName);
        }
        Serial.printf("%s: Size of document: %d (JSON_SIZE %d)\n", funcName, jsonSize, JSON_SIZE);
        #endif
        #endif

        // WiFi Configuration

        if(!cfgReadCount) {
            clearWiFiCredentials();
        }

        if(json["ssid"]) {
            clearWiFiCredentials();
            strncpy(settings.ssid, json["ssid"], sizeof(settings.ssid) - 1);
            if(json["pass"]) {
                strncpy(settings.pass, json["pass"], sizeof(settings.pass) - 1);
            }
            if(json["bssid"]) {
                strncpy(settings.bssid, json["bssid"], sizeof(settings.bssid) - 1);
            }
        } else {
            if(!cfgReadCount) {
                // Set a marker for "no ssid tag in config file", ie read from NVS.
                settings.ssid[1] = 'X';
            } else if(settings.ssid[0] || settings.ssid[1] != 'X') {
                // FlashRO: If flash-config didn't set the marker, write new file 
                // with ssid/pass from flash-config
                wd = true;
            }
        }

        wd |= CopyTextParm(json["cmsid"], settings.cm_ssid, sizeof(settings.cm_ssid));
        wd |= CopyTextParm(json["cmpwd"], settings.cm_pass, sizeof(settings.cm_pass));
        wd |= CopyTextParm(json["cmbid"], settings.cm_bssid, sizeof(settings.cm_bssid));

        wd |= CopyTextParm(json["hostName"], settings.hostName, sizeof(settings.hostName));
        wd |= CopyCheckValidNumParm(json["wifiConRetries"], settings.wifiConRetries, 1, 10, DEF_WIFI_RETRY);
        wd |= CopyCBParm(json["rcOFP"], settings.reconOnFP, DEF_RECON_ON_FP);
    
        wd |= CopyTextParm(json["systemID"], settings.systemID, sizeof(settings.systemID));
        wd |= CopyTextParm(json["appw"], settings.appw, sizeof(settings.appw));
        wd |= CopyCheckValidNumParm(json["apch"], settings.apChnl, 0, 11, DEF_AP_CHANNEL);
        wd |= CopyCheckValidNumParm(json["wAOD"], settings.wifiAPOffDelay, 0, 99, DEF_WIFI_APOFFDELAY);
        wd |= CopyCBParm(json["rAOFP"], settings.reactAPOnFP, DEF_REACT_AP_ON_FP);

        // Settings

        // autoThrottle, doCoast, powerMaster overruled by terSettings (if available)

        wd |= CopyCBParm(json["at"], settings.autoThrottle, DEF_AT);
        wd |= CopyCBParm(json["coast"], settings.coast, DEF_COAST);
        wd |= CopyCBParm(json["pTUT"], settings.playTUT, DEF_TUT);
        wd |= CopyCBParm(json["playClick"], settings.playClick, DEF_PLAY_CLK);
        wd |= CopyCBParm(json["booo"], settings.brakeOnOnOff, DEF_BRK_ON_ON_OFF);
        
        wd |= CopyTextParm(json["tcdIP"], settings.tcdIP, sizeof(settings.tcdIP));
        wd |= CopyCBParm(json["pwM"], settings.pwrMst, DEF_PWR_MST);
        wd |= CopyCBParm(json["playALsnd"], settings.playALsnd, DEF_PLAY_ALM_SND);
        wd |= CopyCheckValidNumParm(json["reB"], settings.refBut, 0, 8, DEF_REF_BUT);
        
        wd |= CopyCBParm(json["CfgOnSD"], settings.CfgOnSD, DEF_CFG_ON_SD);

        wd |= CopyCheckValidNumParm(json["oorst"], settings.oorst, 0, 1, DEF_OORST);
        wd |= CopyCheckValidNumParm(json["oott"], settings.ooTT, 0, 1, DEF_OO_TT);
        wd |= CopyCheckValidNumParm(json["resat"], settings.resAT, 0, 1, DEF_RES_AT);

        #ifdef ALLOW_DIS_UB
        wd |= CopyCBParm(json["disBP"], settings.disBPack, DEF_DIS_BPACK);
        #endif

        wd |= CopyCBParm(json["b0Mt"], settings.bPbMaint[0], DEF_BPMAINT);
        wd |= CopyCBParm(json["b1Mt"], settings.bPbMaint[1], DEF_BPMAINT);
        wd |= CopyCBParm(json["b2Mt"], settings.bPbMaint[2], DEF_BPMAINT);
        wd |= CopyCBParm(json["b3Mt"], settings.bPbMaint[3], DEF_BPMAINT);
        wd |= CopyCBParm(json["b4Mt"], settings.bPbMaint[4], DEF_BPMAINT);
        wd |= CopyCBParm(json["b5Mt"], settings.bPbMaint[5], DEF_BPMAINT);
        wd |= CopyCBParm(json["b6Mt"], settings.bPbMaint[6], DEF_BPMAINT);
        wd |= CopyCBParm(json["b7Mt"], settings.bPbMaint[7], DEF_BPMAINT);
        
        wd |= CopyCBParm(json["b0MtO"], settings.bPbMtO[0], DEF_BPMTOO);
        wd |= CopyCBParm(json["b1MtO"], settings.bPbMtO[1], DEF_BPMTOO);
        wd |= CopyCBParm(json["b2MtO"], settings.bPbMtO[2], DEF_BPMTOO);
        wd |= CopyCBParm(json["b3MtO"], settings.bPbMtO[3], DEF_BPMTOO);
        wd |= CopyCBParm(json["b4MtO"], settings.bPbMtO[4], DEF_BPMTOO);
        wd |= CopyCBParm(json["b5MtO"], settings.bPbMtO[5], DEF_BPMTOO);
        wd |= CopyCBParm(json["b6MtO"], settings.bPbMtO[6], DEF_BPMTOO);
        wd |= CopyCBParm(json["b7MtO"], settings.bPbMtO[7], DEF_BPMTOO);

        wd |= CopyCBParm(json["uPLED"], settings.usePwrLED, DEF_USE_PLED);
        wd |= CopyCBParm(json["pLEDFP"], settings.pwrLEDonFP, DEF_PLEDFP);
        wd |= CopyCBParm(json["uLvLM"], settings.useLvlMtr, DEF_USE_LVLMTR);
        wd |= CopyCBParm(json["uLvLMFP"], settings.LvLMtronFP, DEF_LVLFP);

        #ifdef HAVE_PM
        wd |= CopyCBParm(json["uPM"], settings.usePwrMon, DEF_USE_PWRMON);
        wd |= CopyCheckValidNumParm(json["bTy"], settings.batType, 0, 4, DEF_BAT_TYPE);
        wd |= CopyCheckValidNumParm(json["bCa"], settings.batCap, 1000, 6000, DEF_BAT_CAP);
        #endif
  
        // HA/MQTT Settings in separate file

    } else {

        wd = true;

    }

    return wd;
}

void write_settings()
{
    const char *funcName = "write_settings";
    DECLARE_D_JSON(JSON_SIZE,json);

    if(!haveFS && !FlashROMode) {
        Serial.printf("%s: %s\n", funcName, fsNoAvail);
        return;
    }

    #ifdef REMOTE_DBG
    Serial.printf("%s: Writing config file\n", funcName);
    #endif

    // Write this only if either set, or also present in file read earlier
    if(settings.ssid[0] || settings.ssid[1] != 'X') {
        json["ssid"] = (const char *)settings.ssid;
        json["pass"] = (const char *)settings.pass;
        json["bssid"] = (const char *)settings.bssid;
    }

    json["cmsid"] = (const char *)settings.cm_ssid;
    json["cmpwd"] = (const char *)settings.cm_pass;
    json["cmbid"] = (const char *)settings.cm_bssid;

    json["hostName"] = (const char *)settings.hostName;
    json["wifiConRetries"] = (const char *)settings.wifiConRetries;
    json["rcOFP"] = (const char *)settings.reconOnFP;
    
    json["systemID"] = (const char *)settings.systemID;
    json["appw"] = (const char *)settings.appw;
    json["apch"] = (const char *)settings.apChnl;
    json["wAOD"] = (const char *)settings.wifiAPOffDelay;
    json["rAOFP"] = (const char *)settings.reactAPOnFP;

    json["at"] = (const char *)settings.autoThrottle;
    json["coast"] = (const char *)settings.coast;
    json["pTUT"] = (const char *)settings.playTUT;
    json["playClick"] = (const char *)settings.playClick;
    json["booo"] = (const char *)settings.brakeOnOnOff;

    json["tcdIP"] = (const char *)settings.tcdIP;
    json["pwM"] = (const char *)settings.pwrMst;
    json["playALsnd"] = (const char *)settings.playALsnd;
    json["reB"] = (const char *)settings.refBut;
    
    json["CfgOnSD"] = (const char *)settings.CfgOnSD;

    json["oorst"] = (const char *)settings.oorst;
    json["oott"] = (const char *)settings.ooTT;
    json["resat"] = (const char *)settings.resAT;

    #ifdef ALLOW_DIS_UB
    json["disBP"] = (const char *)settings.disBPack;
    #endif
    
    json["b0Mt"] = (const char *)settings.bPbMaint[0];
    json["b1Mt"] = (const char *)settings.bPbMaint[1];
    json["b2Mt"] = (const char *)settings.bPbMaint[2];
    json["b3Mt"] = (const char *)settings.bPbMaint[3];
    json["b4Mt"] = (const char *)settings.bPbMaint[4];
    json["b5Mt"] = (const char *)settings.bPbMaint[5];
    json["b6Mt"] = (const char *)settings.bPbMaint[6];
    json["b7Mt"] = (const char *)settings.bPbMaint[7];

    json["b0MtO"] = (const char *)settings.bPbMtO[0];
    json["b1MtO"] = (const char *)settings.bPbMtO[1];
    json["b2MtO"] = (const char *)settings.bPbMtO[2];
    json["b3MtO"] = (const char *)settings.bPbMtO[3];
    json["b4MtO"] = (const char *)settings.bPbMtO[4];
    json["b5MtO"] = (const char *)settings.bPbMtO[5];
    json["b6MtO"] = (const char *)settings.bPbMtO[6];
    json["b7MtO"] = (const char *)settings.bPbMtO[7];

    json["uPLED"] = (const char *)settings.usePwrLED;
    json["pLEDFP"] = (const char *)settings.pwrLEDonFP;
    json["uLvLM"] = (const char *)settings.useLvlMtr;
    json["uLvLMFP"] = (const char *)settings.LvLMtronFP;

    #ifdef HAVE_PM
    json["uPM"] = (const char *)settings.usePwrMon;
    json["bTy"] = (const char *)settings.batType;
    json["bCa"] = (const char *)settings.batCap;
    #endif

    writeJSONCfgFile(json, cfgName, FlashROMode, mainConfigHash, &mainConfigHash);
}

/*
 * Load/save HA/MQTT config
 */

#ifdef HAVE_MQTT
void write_mqtt_settings()
{
    const char *funcName = "write_mqtt_settings";
    DECLARE_D_JSON(JSON_SIZE_MQTT,json);

    if(!haveFS && !configOnSD) {
        Serial.printf("%s: %s\n", funcName, fsNoAvail);
        return;
    }

    #ifdef REMOTE_DBG
    Serial.printf("%s: Writing config file\n", funcName);
    #endif
    
    json["useMQTT"] = (const char *)mqttsettings.useMQTT;
    json["mqttServer"] = (const char *)mqttsettings.mqttServer;
    json["mqttV"] = (const char *)mqttsettings.mqttVers;
    json["mqttUser"] = (const char *)mqttsettings.mqttUser;
    #ifdef HAVE_MQTT_MP
    json["pMP"] = (const char *)mqttsettings.pubMP;
    #endif
    json["mqttb1t"] = (const char *)mqttsettings.mqttbt[0];
    json["mqttb1o"] = (const char *)mqttsettings.mqttbo[0];
    json["mqttb1f"] = (const char *)mqttsettings.mqttbf[0];
    json["mqttb2t"] = (const char *)mqttsettings.mqttbt[1];
    json["mqttb2o"] = (const char *)mqttsettings.mqttbo[1];
    json["mqttb2f"] = (const char *)mqttsettings.mqttbf[1];
    json["mqttb3t"] = (const char *)mqttsettings.mqttbt[2];
    json["mqttb3o"] = (const char *)mqttsettings.mqttbo[2];
    json["mqttb3f"] = (const char *)mqttsettings.mqttbf[2];
    json["mqttb4t"] = (const char *)mqttsettings.mqttbt[3];
    json["mqttb4o"] = (const char *)mqttsettings.mqttbo[3];
    json["mqttb4f"] = (const char *)mqttsettings.mqttbf[3];
    json["mqttb5t"] = (const char *)mqttsettings.mqttbt[4];
    json["mqttb5o"] = (const char *)mqttsettings.mqttbo[4];
    json["mqttb5f"] = (const char *)mqttsettings.mqttbf[4];
    json["mqttb6t"] = (const char *)mqttsettings.mqttbt[5];
    json["mqttb6o"] = (const char *)mqttsettings.mqttbo[5];
    json["mqttb6f"] = (const char *)mqttsettings.mqttbf[5];
    json["mqttb7t"] = (const char *)mqttsettings.mqttbt[6];
    json["mqttb7o"] = (const char *)mqttsettings.mqttbo[6];
    json["mqttb7f"] = (const char *)mqttsettings.mqttbf[6];
    json["mqttb8t"] = (const char *)mqttsettings.mqttbt[7];
    json["mqttb8o"] = (const char *)mqttsettings.mqttbo[7];
    json["mqttb8f"] = (const char *)mqttsettings.mqttbf[7];

    json["mqsattt"] = (const char *)mqttsettings.mqsa_t_tt;
    json["mqsamtt"] = (const char *)mqttsettings.mqsa_m_tt;
    json["mqsamre"] = (const char *)mqttsettings.mqsa_m_re;

    writeJSONCfgFile(json, haCfgName, configOnSD, mqttConfigHash, &mqttConfigHash);
}

static void read_mqtt_settings()
{
    #ifdef REMOTE_DBG
    const char *funcName = "read_mqtt_settings";
    #endif
    File configFile;
    bool wd = true;

    if(!haveFS && !configOnSD) {
        #ifdef REMOTE_DBG
        Serial.printf("%s: %s\n", funcName, fsNoAvail);
        #endif
        return;
    }

    #ifdef REMOTE_DBG
    Serial.printf("%s: Loading from %s\n", funcName, configOnSD ? "SD" : "flash FS");
    #endif

    if(openCfgFileRead(haCfgName, configFile)) {
        DECLARE_D_JSON(JSON_SIZE_MQTT,json);
        if(!readJSONCfgFile(json, configFile, &mqttConfigHash)) {
            wd = false;
            wd |= CopyCBParm(json["useMQTT"], mqttsettings.useMQTT, 0);
            wd |= CopyTextParm(json["mqttServer"], mqttsettings.mqttServer, sizeof(mqttsettings.mqttServer));
            wd |= CopyCheckValidNumParm(json["mqttV"], mqttsettings.mqttVers, 0, 1, 0);
            wd |= CopyTextParm(json["mqttUser"], mqttsettings.mqttUser, sizeof(mqttsettings.mqttUser));
            #ifdef HAVE_MQTT_MP
            wd |= CopyCBParm(json["pMP"], mqttsettings.pubMP, 0);
            #endif
            wd |= handleMQTTButton(json["mqttb1t"], mqttsettings.mqttbt[0], sizeof(mqttsettings.mqttbt[0]));
            wd |= handleMQTTButton(json["mqttb1o"], mqttsettings.mqttbo[0], sizeof(mqttsettings.mqttbo[0]));
            wd |= handleMQTTButton(json["mqttb1f"], mqttsettings.mqttbf[0], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb2t"], mqttsettings.mqttbt[1], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb2o"], mqttsettings.mqttbo[1], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb2f"], mqttsettings.mqttbf[1], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb3t"], mqttsettings.mqttbt[2], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb3o"], mqttsettings.mqttbo[2], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb3f"], mqttsettings.mqttbf[2], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb4t"], mqttsettings.mqttbt[3], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb4o"], mqttsettings.mqttbo[3], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb4f"], mqttsettings.mqttbf[3], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb5t"], mqttsettings.mqttbt[4], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb5o"], mqttsettings.mqttbo[4], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb5f"], mqttsettings.mqttbf[4], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb6t"], mqttsettings.mqttbt[5], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb6o"], mqttsettings.mqttbo[5], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb6f"], mqttsettings.mqttbf[5], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb7t"], mqttsettings.mqttbt[6], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb7o"], mqttsettings.mqttbo[6], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb7f"], mqttsettings.mqttbf[6], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb8t"], mqttsettings.mqttbt[7], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb8o"], mqttsettings.mqttbo[7], sizeof(mqttsettings.mqttbf[0]));
            wd |= handleMQTTButton(json["mqttb8f"], mqttsettings.mqttbf[7], sizeof(mqttsettings.mqttbf[0]));

            // These are not buttons, but the subroutine works just as well
            wd |= handleMQTTButton(json["mqsattt"], mqttsettings.mqsa_t_tt, sizeof(mqttsettings.mqsa_t_tt));
            wd |= handleMQTTButton(json["mqsamtt"], mqttsettings.mqsa_m_tt, sizeof(mqttsettings.mqsa_m_tt));
            wd |= handleMQTTButton(json["mqsamre"], mqttsettings.mqsa_m_re, sizeof(mqttsettings.mqsa_m_re));
        }   
    }

    if(wd) {
        mqttConfigHash = 0;
        write_mqtt_settings();
    }
}
#endif

static void removeObsFiles()
{
    // Remove files that no longer should exist
    deleteFileFromFS("/throttleup.wav");

    #ifdef SETTINGS_TRANSITION_2
    for(int i = 0; ; i++) {
        if(!obsFiles[i]) break;
        deleteFileFromFS(obsFiles[i]);
    }
    #endif
}

void resettofactorydefault()
{
    const char *fns[] = {
        #ifdef HAVE_MQTT
        haCfgName, 
        #endif
        cfgName, ipCfgName, idName, secCfgName, terCfgName
    };
    Settings newSettings;

    for(int i = 0; i < sizeof(fns) / sizeof(fns[0]); i++) {
        deleteFileFromFS(fns[i]);
        deleteFileFromSD(fns[i]);
    }

    // Preserve hardware settings, set rest to default
    memcpy(newSettings.bPbMaint, settings.bPbMaint, sizeof(settings.bPbMaint));
    #ifdef HAVE_PM
    memcpy(newSettings.usePwrMon, settings.usePwrMon, sizeof(settings.usePwrMon));
    memcpy(newSettings.batType, settings.batType, sizeof(settings.batType));
    memcpy(newSettings.batCap, settings.batCap, sizeof(settings.batCap));
    #endif
    memcpy((void *)&settings, (void *)&newSettings, sizeof(settings));
    initSettings();
    write_settings();
}

/*
 * Re-format flash FS and write back all settings.
 * Used during audio file installation when flash FS needs
 * to be re-formatted.
 * Is never called in FlashROmode.
 * Needs a reboot afterwards!
 */
static void reInstallFlashFS()
{
    // Format partition
    formatFlashFS(false);

    // Rewrite all settings residing in NVS
    #ifdef REMOTE_DBG
    Serial.println("Re-writing main, ip settings and RemoteID");
    #endif

    saveId();
    
    mainConfigHash = 0;
    write_settings();

    ipHash = 0;
    writeIpSettings();

    if(!configOnSD) {
        #ifdef REMOTE_DBG
        Serial.println("Re-writing MQTT and secondary settings");
        #endif
        #ifdef HAVE_MQTT
        mqttConfigHash = 0;
        write_mqtt_settings();
        #endif
        saveSecSettings(false);
    }
}

/* 
 * Copy secondary settings from/to SD if user
 * changed "save to SD"-option in CP
 */
void moveSettings()
{       
    if(!haveSD || !haveFS)
        return;

    if(configOnSD && FlashROMode) {
        #ifdef REMOTE_DBG
        Serial.println("moveSettings: Writing to flash prohibited (FlashROMode), aborting.");
        #endif
        return;
    }

    // Flush pending saves
    flushDelayedSave();

    configOnSD = !configOnSD;
    
    #ifdef HAVE_MQTT
    mqttConfigHash = 0;
    write_mqtt_settings();
    #endif
    saveSecSettings(false);

    configOnSD = !configOnSD;

    if(configOnSD) {
        #ifdef HAVE_MQTT
        deleteFileFromSD(haCfgName);
        #endif
        deleteFileFromSD(secCfgName);
    } else {
        #ifdef HAVE_MQTT
        deleteFileFromFS(haCfgName);
        #endif
        deleteFileFromFS(secCfgName);
    }
}    

/*
 * Sound pack installer
 *
 */

static bool soundpack_present(int& alienVER)
{
    File file;
    uint8_t buf[4];
    const char *fn = "/VER";

    // alienVER is -1 if no VER found,
    //              0 if our VER-type found,
    //              1 if alien VER-type found
    alienVER = -1;

    if(FlashROMode) {
        if(!(file = SD.open(fn, FILE_READ)))
            return false;
    } else {
        // No SD, no FS - don't even bother....
        if(!haveFS)
            return true;
        if(!MYNVS.exists(fn))
            return false;
        if(!(file = MYNVS.open(fn, FILE_READ)))
            return false;
    }

    file.read(buf, 4);
    file.close();

    if(!FlashROMode) {
        alienVER = memcmp(buf, rspv, 2) ? 1 : 0;
    }

    return (!memcmp(buf, rspv, 4));
}

static uint32_t getuint32(uint8_t *buf)
{
    uint32_t t = 0;
    for(int i = 3; i >= 0; i--) {
      t <<= 8;
      t += buf[i];
    }
    return t;
}

static uint32_t ccg(uint32_t cc, uint8_t *buf, int bufSize)
{
    uint8_t  a;
    
    for(int i = 0; i < bufSize; i++) {
        a = buf[i];
        cc = cc_table[(cc ^ a) & 0x0f] ^ (cc >> 4);
        cc = cc_table[(cc ^ (a >> 4)) & 0x0f] ^ (cc >> 4);
    }

    return cc;
}

static uint32_t ccm(uint8_t *buf, int bufSize)
{
    uint32_t cc = ~0L;

    return ~ccg(cc, buf, bufSize);
}

static uint32_t cc(File& f, uint32_t s, uint8_t *buf, uint32_t bufSize)
{
    uint32_t cc = ~0L;
    size_t   rd;

    while((rd = f.read(buf, bufSize))) {
        s -= rd;
        cc = ccg(cc, buf, rd);
    }

    cc ^= s;
        
    return ~cc;
};


static bool dfile_open(File& file, bool tSD, const char *fn, uint32_t s, uint32_t c, bool& sk, uint8_t *buf, int bufSize)
{
    File t;
    fs::FS *myFS = tSD ? (fs::FS*)&SD : (fs::FS*)&MYNVS;

    if(!s) {
        myFS->remove(fn);
        sk = true;
        return true;
    }
    
    if((t = myFS->open(fn, FILE_READ))) {
        if(t.size() == s) {
            if(c == cc(t, s, buf, bufSize)) {
                sk = true;
                return true;
            }
        }
        t.close();
    }

    sk = false;
    return (file = myFS->open(fn, FILE_WRITE));
}

static void dfile_delete(const char *buf1, bool tSD)
{
    if(tSD)
        deleteFileFromSD(buf1);
    else
        deleteFileFromFS(buf1);
}

static void cfc(uint8_t *bbuf, int bbufSize, File& sfile, bool doCopy, uint32_t d, int *Err, uint32_t ts)
{
    #ifdef REMOTE_DBG
    static const char *funcName = "cfc";
    #endif
    uint8_t buf1[1+32+4+4];
    uint32_t s, c;
    bool skip = !doCopy, tSD = FlashROMode;
    File dfile;

    buf1[0] = '/';
    sfile.read(buf1 + 1, 32+4+4);
    d += sfile.position();
    s = getuint32(r(buf1 + 1, ts, 32) + 32);
    if(buf1[1] == '_') {
        tSD = true;
        skip = doCopy;
    } else if(buf1[1] == '-') {
        tSD = true;
        strcpy((char *)&buf1[1], (char *)&buf1[2]);
    }
    if(!skip) {
        c = getuint32(buf1 + 1 + 32 + 4);
        if(!dfile_open(dfile, tSD, (const char *)buf1, s, c, skip, bbuf, bbufSize)) {
            Err[0]++;
            Err[1]++;
            Serial.printf("Error opening destination file: %s\n", buf1);
        }
    }
    if(!skip && !Err[0]) {
        uint32_t t = bbufSize;
        #ifdef REMOTE_DBG
        Serial.printf("%s: Opened destination file: %s\n", funcName, (const char *)buf1);
        #endif
        while(s > 0) {
            t = (s < t) ? s : t;
            if(sfile.read(bbuf, t) != t) {
                Err[0]++;
                break;
            }
            if(dfile.write(r(bbuf, d, t), t) != t) {
                Err[0]++;
                Err[1]++;
                break;
            }
            s -= t;
        }
        dfile.close();
        if(Err[0]) dfile_delete((const char *)buf1, tSD);
    } else {
        #ifdef REMOTE_DBG
        Serial.printf("%s: Skipped file: %s\n", funcName, (const char *)buf1);
        #endif
        sfile.seek(sfile.position() + s);
    }
}

bool check_NSPA()
{
    return newSPAvail;
}

bool check_for_new_sp()
{
    bool ret = false;
    uint8_t dbuf[20]; 
    File file;

    if(haveSD && (file = SD.open(CONFN, FILE_READ))) {
        size_t ts = file.read(dbuf, 19);
        ret = ((ts == 19)                              &&
               (idSpCallback(dbuf, ts) == file.size()) &&
               (getuint32(dbuf+15) == ccm(dbuf, 15))   &&
               (!memcmp(dbuf+9, rspv, 4)));
        file.close();
    }

    return ret;
}

size_t idSpCallback(uint8_t *dbuf, size_t len)
{
    size_t t = 0;
    if(len >= 12) {
        if(!memcmp(dbuf, CONID, 4)) {
            t = 1;         
            if((*(dbuf+4) & 0x7f) == AC_FMTV) {
                t = (size_t)getuint32(dbuf+5);
            }
        }
    }
    return t;
}

static void _inst_sp_common(bool isCopy, int *haveErr)
{
    File sfile;
    int i, ii;
    uint32_t ts, c;
    uint8_t *buf;
    #define CBUFSIZE 4096

    haveErr[0] = 1;
    
    if((sfile = SD.open(CONFN, FILE_READ))) {
        if((buf = (uint8_t *)malloc(CBUFSIZE))) {
            ts = sfile.size();
            if(sfile.read(buf, 19) == 19) {
                haveErr[0] = 0;
                for(i = 0, ii = *(buf + 14), c = ccm(buf, 19); i < ii; i++) {
                    cfc(buf, CBUFSIZE, sfile, isCopy, c, haveErr, ts);
                    if(haveErr[0]) break;
                }
            }
            free(buf);
        }
        sfile.close();
    }
    #undef CBUFSIZE
}

bool prepare_install_sp()
{
    int haveErr[2] = { 0 };
    
    if(!newSPAvail)
        return true;

    _inst_sp_common(false, haveErr);

    return (haveErr[0] == 0);
}

// Returns false if copy failed because of a write error (which 
//    might be cured by a reformat of the FlashFS)
// Returns true if ok or source error (file missing, read error)
// Sets delIDfile to true in any case (to avoid repeated flash-hurting attempts)
static bool install_sp(bool& delIDfile)
{
    int haveErr[2] = { 0 };

    if(!newSPAvail) {
        delIDfile = false;
        return true;
    }

    _inst_sp_common(true, haveErr);
    
    delIDfile = true;   // (haveErr[0] == 0);

    return (haveErr[1] == 0);
}

static void delete_ID_file()
{
    if(haveSD && newSPAvail) {
        deleteFileFromSD(CONFND);
        SD.rename(CONFN, CONFND);
    }
}

void do_install_sp()
{
    bool delIDfile = false;

    if((!install_sp(delIDfile)) && !FlashROMode) {
        // If copy fails because of a write error, re-format flash FS
        reInstallFlashFS();
        install_sp(delIDfile);// Retry copy
    }

    if(haveSD) {
        deleteFileFromSD("/_installing.mp3");
    }

    if(delIDfile) {
        delete_ID_file();
    } else {
        showCopyError();
        mydelay(5000, true);
    }

    mydelay(500, true);
    
    allOff();

    flushDelayedSave();

    unmount_fs();
    delay(1000);
    
    esp_restart();
}

/* 
 * Firmware update from SD card 
 *
 */

static void fw_error_blink(int n)
{
    bool leds = false;

    for(int i = 0; i < n * 2; i++) {
        leds = !leds;
        digitalWrite(STOPOUT_PIN, leds ? HIGH : LOW);
        delay(500);
    }
    digitalWrite(STOPOUT_PIN, LOW);
}

static void fw_spinner(unsigned long& lm, bool& leds)
{
    if(millis() - lm > 1000) {
        leds = !leds;
        digitalWrite(STOPOUT_PIN, leds ? HIGH : LOW);
        lm = millis();
    }
}

//#define SEARCH_FW
static void firmware_update()
{
    static const char *upderr  = "Update error %d\n";
    static const char *fwfnold = "/remfw.old";
    unsigned long lastMillis = millis();
    File     myFile;
    size_t   bufSize, s; nt;
    bool     leds = false;
    uint8_t  *buf;
#ifdef SEARCH_FW
    static const char *fwfnstr = "remote";
    const char *fn = NULL;
    unsigned int l;
    File     origin;
    String   fileName;
    bool     isDir;
#else
    const char *fn = "/remfw.bin";
#endif

#ifdef SEARCH_FW
    if((origin = SD.open("/"))) {
        while(1) {
            fileName = origin.getNextFileName(&isDir);
            if(!(l = fileName.length())) break;
            else if(isDir || (l < 1 + sizeof(fwfnstr) + 4)) continue;
            fileName.toLowerCase();
            fn = fileName.c_str();
            if((fn[1] != '.') && !strcmp(fn + l - 4, ".bin")) {
                if(strstr(fn, fwfnstr)) {
                    if((myFile = SD.open(fn, FILE_READ))) {
                        Serial.printf("Installing '%s'\n", fn);
                        break;
                    }
                }
            }
            fn = NULL;
        }
        origin.close();
    }
    if(!fn) return;
#else
    if(!(myFile = SD.open(fn, FILE_READ)))
        return;
#endif

    bufSize = 4096;
    if(!(buf = (uint8_t *)malloc(bufSize))) {
        bufSize = 1024;
        if(!(buf = (uint8_t *)malloc(bufSize))) {
            goto fw_cleanup;
        }
    }

    pinMode(STOPOUT_PIN, OUTPUT);
    digitalWrite(STOPOUT_PIN, LOW);
    
    if(myFile.read(buf, 12) == 12) {
        if(idCFCallback(buf, 12)) {
            size_t t, dfs = (size_t)(((uint32_t *)buf)[2]);
            File myOFile = SD.open(CONFN, FILE_WRITE);
            t = dfs;
            if(myOFile) {
                while((s = t > bufSize ? bufSize : t)) {
                    if(myFile.read(buf, s) != s) {
                        fw_error_blink(3);
                        break;
                    } else if(myOFile.write(buf, s) != s) {
                        fw_error_blink(4);
                        break;
                    }
                    t -= s;
                    fw_spinner(lastMillis, leds);
                }
                myOFile.close();
            }
            if(t) {
                deleteFileFromSD(CONFN);
                myFile.seek(12 + dfs);
            }
        } else {
            myFile.seek(0);
        }
    } else {
        fw_error_blink(2);
        goto fw_cleanup;
    }
    
    if(!Update.begin(UPDATE_SIZE_UNKNOWN)) {
        Serial.printf(upderr, Update.getError());
        fw_error_blink(5);
        goto fw_cleanup;
    }

    while((s = myFile.read(buf, bufSize))) {
        if(Update.write(buf, s) != s) {
            break;
        }
        fw_spinner(lastMillis, leds);
    }
 
    if(Update.hasError() || !Update.end(true)) {
        Serial.printf(upderr, Update.getError());
        fw_error_blink(5);
    } 
    myFile.close();
    // Rename/remove in any case, we don't
    // want an update loop hammer our flash
    deleteFileFromSD(fwfnold);
    SD.rename(fn, fwfnold);
    unmount_fs();
    fw_error_blink(0);
    delay(1000);
    esp_restart();

 fw_cleanup:
    free(buf);
    myFile.close();
}

/*
 * read_boot_config()
 *
 */

void read_boot_config()
{
    #ifdef REMOTE_DBG
    const char *funcName = "read_boot_config";
    #endif
    bool writedefault = false, freshFS = false;
    int alienVER = -1, cfgReadCount = 0; r = f;

    // Detect Board Version >= 1.7
    haveNewBoard = false;

    #if defined(DETECT_OUT_PIN) && defined(DETECT_MIRROR)
    pinMode(DETECT_OUT_PIN, OUTPUT);
    digitalWrite(DETECT_OUT_PIN, LOW);
    pinMode(DETECT_MIRROR, INPUT);
    delay(20);
    if(!digitalRead(DETECT_MIRROR)) {
        digitalWrite(DETECT_OUT_PIN, HIGH);
        delay(20);
        if(digitalRead(DETECT_MIRROR)) {
            digitalWrite(DETECT_OUT_PIN, LOW);
            delay(20);
            if(!digitalRead(DETECT_MIRROR)) {
                haveNewBoard = true;
                #ifdef REMOTE_DBG
                Serial.println("Board >= 1.7 detected");
                #endif
            }
        }
    }
    #endif

    // Initialize uninitialized Settings members
    initSettings();
    #ifdef HAVE_MQTT
    memset(mqttsettings.mqttServer, 0, sizeof(mqttsettings.mqttServer));
    memset(mqttsettings.mqttUser, 0, sizeof(mqttsettings.mqttUser));
    memset(mqttsettings.mqttbt, 0, sizeof(mqttsettings.mqttbt));
    memset(mqttsettings.mqttbo, 0, sizeof(mqttsettings.mqttbo));
    memset(mqttsettings.mqttbf, 0, sizeof(mqttsettings.mqttbf));
    #endif
    
    #ifdef REMOTE_DBG
    Serial.printf("%s: Mounting flash FS... ", funcName);
    #endif

    if(MYNVS.begin()) {
  
        haveFS = true;
  
    } else {
  
        #ifdef REMOTE_DBG
        Serial.print("failed, formatting... ");
        #endif

        haveFS = formatFlashFS(true);
        freshFS = true;
  
    }

    if(haveFS) {

        #ifdef REMOTE_DBG
        Serial.printf("ok.\nFlashFS: %d total, %d used\n", MYNVS.totalBytes(), MYNVS.usedBytes());
        #endif

        removeObsFiles();

        if(MYNVS.exists(cfgName)) {
            File configFile = MYNVS.open(cfgName, "r");
            if(configFile) {
                writedefault = read_settings(configFile, cfgReadCount);
                cfgReadCount++;
                configFile.close();
            } else {
                writedefault = true;
            }
        } else {
            writedefault = true;
        }
    
        // Write new config file after mounting SD and determining FlashROMode
  
    } else {
  
        #ifdef REMOTE_DBG
        Serial.println("failed.");
        #endif
        Serial.println("*** Mounting flash FS failed. Using SD (if available)");

    }

    // Set up SD card
    pinMode(SD_CS_PIN, OUTPUT);
    digitalWrite(SD_CS_PIN, HIGH);
    SPI.begin(SPI_SCK_PIN, SPI_MISO_PIN, SPI_MOSI_PIN);
    delay(20);
  
    #ifdef REMOTE_DBG
    Serial.printf("%s: Mounting SD... ", funcName);
    #endif

    // Two attemps. Not really a necessity after
    // the SD init changes (jul 2026), but why not.
    if(!(haveSD = SD.begin(SD_CS_PIN, SPI, SD_SPI_FREQ))) {
        delay(20);
        haveSD = SD.begin(SD_CS_PIN, SPI, SD_SPI_FREQ);
    }

    if(haveSD) {
        uint8_t cardType = SD.cardType();
       
        #ifdef REMOTE_DBG
        const char *sdTypes[5] = { "No card", "MMC", "SD", "SDHC", "unknown (SD not usable)" };
        Serial.printf("SD card type: %s\n", sdTypes[cardType > 4 ? 4 : cardType]);
        #endif

        haveSD = ((cardType != CARD_NONE) && (cardType != CARD_UNKNOWN));
    }

    if(haveSD) {

        firmware_update();
        
        if(SD.exists("/REM_FLASH_RO") || !haveFS) {
            bool writedefault2 = true;
            FlashROMode = true;
            Serial.println("Flash-RO mode: All settings/states stored on SD. Reloading settings.");
            if(SD.exists(cfgName)) {
                File configFile = SD.open(cfgName, "r");
                if(configFile) {
                    writedefault2 = read_settings(configFile, cfgReadCount);
                    configFile.close();
                }
            }
            if(writedefault2) {
                #ifdef REMOTE_DBG
                Serial.printf("%s: %s\n", funcName, badConfig);
                #endif
                mainConfigHash = 0;
                write_settings();
            }
        }

    } else {
        #ifdef REMOTE_DBG  
        Serial.println("No SD card found");
        #endif
    }

    // Check if (current) audio data is installed
    haveSoundPack = soundpack_present(alienVER);

    // Re-format flash FS if either alien VER found, or
    // neither VER nor our config file exist.
    // (Note: LittleFS crashes when flash FS is full.)
    if(!haveSoundPack && haveFS && !FlashROMode) {
        if((alienVER > 0) || 
           (alienVER < 0 && !freshFS && !cfgReadCount)) {
            #ifdef REMOTE_DBG
            Serial.printf("Reformatting. Alien VER: %d, used space %d", alienVER, MYNVS.usedBytes());
            #endif
            writedefault = true;
            formatFlashFS(true);
        }
    }

    // Now write new config to flash FS if old one somehow bad
    // Only write this file if FlashROMode is off
    if(haveFS && writedefault && !FlashROMode) {
        #ifdef REMOTE_DBG
        Serial.printf("%s: %s\n", funcName, badConfig);
        #endif
        mainConfigHash = 0;
        write_settings();
    }

    #ifdef SETTINGS_TRANSITION_2
    if(haveSD) {
        for(int i = 0; ; i++) {
            if(!obsFiles[i]) break;
            deleteFileFromSD(obsFiles[i]);
        }
    }
    #endif

    // Load/create "Remote ID"
    if(!loadId()) {
        myRemID = createId();
        #ifdef REMOTE_DBG
        Serial.printf("Created Remote ID: 0x%lx\n", myRemID);
        #endif
        saveId();
    }

    // Determine if secondary settings are to be stored on SD
    configOnSD = (haveSD && ((settings.CfgOnSD[0] != '0') || FlashROMode));

    // Load secondary config file
    if(loadConfigFile(secCfgName, (uint8_t *)&secSettings, sizeof(secSettings), secSetValidBytes)) {
        secSettingsHash = calcHash((uint8_t *)&secSettings, sizeof(secSettings));
    }

    // Load tertiary config file (SD only)
    if(haveSD) {
        if(loadConfigFile(terCfgName, (uint8_t *)&terSettings, sizeof(terSettings), terSetValidBytes, 1)) {
            terSettingsHash = calcHash((uint8_t *)&terSettings, sizeof(terSettings));
            haveTerSettings = true;
        }
    }

    // Load HA/MQTT settings
    #ifdef HAVE_MQTT
    read_mqtt_settings();
    #endif

    // Load car mode
    if(*settings.cm_ssid) {
        loadCarMode();
    }

    loadUpdAvail();
    updateConfigPortalUpdValues();

    // Check if SD contains the default sound files
    if(haveSD && (haveFS || FlashROMode)) {
        newSPAvail = check_for_new_sp();
    }

    for(int i = 0; i < MAX_SIM_UPLOADS; t = s, i++) {
        uploadFileNames[i] = uploadRealFileNames[i] = NULL;
    }
}

/*
 * Load/save/delete settings for static IP configuration
 */

bool loadIpSettings()
{
    memset((void *)&ipsettings, 0, sizeof(ipsettings));

    if(!haveFS && !FlashROMode)
        return false;

    int vb = 0;
    if(loadConfigFile(ipCfgName, (uint8_t *)&ipsettings, sizeof(ipsettings), vb, -1)) {
        #ifdef REMOTE_DBG
        Serial.println("loadIpSettings: Loaded bin settings");
        #endif
        if(*ipsettings.ip) {
            if(checkIPConfig()) {
                ipHash = calcHash((uint8_t *)&ipsettings, sizeof(ipsettings));
                return true;
            } else {
                #ifdef REMOTE_DBG
                Serial.println("loadIpSettings: IP settings invalid; deleting file");
                #endif
                memset((void *)&ipsettings, 0, sizeof(ipsettings));
                deleteIpSettings();
            }
        }
    }

    ipHash = 0;
    return false;
}

void writeIpSettings()
{
    if(!haveFS && !FlashROMode)
        return;

    if(!*ipsettings.ip)
        return;

    uint32_t nh = calcHash((uint8_t *)&ipsettings, sizeof(ipsettings));
    
    if(ipHash) {
        if(nh == ipHash) {
            #ifdef REMOTE_DBG
            Serial.printf("writeIpSettings: Not writing, hash identical (%x)\n", ipHash);
            #endif
            return;
        }
    }

    ipHash = nh;
    
    saveConfigFile(ipCfgName, (uint8_t *)&ipsettings, sizeof(ipsettings), -1);
}

void deleteIpSettings()
{
    #ifdef REMOTE_DBG
    Serial.println("deleteIpSettings: Deleting ip config");
    #endif

    ipHash = 0;

    if(FlashROMode) {
        deleteFileFromSD(ipCfgName);
    } else if(haveFS) {
        deleteFileFromFS(ipCfgName);
    }
}

/*
 * File upload
 */

static char *allocateUploadFileName(const char *fn, int idx)
{
    if(uploadFileNames[idx]) {
        free(uploadFileNames[idx]);
    }
    if(uploadRealFileNames[idx]) {
        free(uploadRealFileNames[idx]);
    }
    uploadFileNames[idx] = uploadRealFileNames[idx] = NULL;

    if(!strlen(fn))
        return NULL;
  
    if(!(uploadFileNames[idx] = (char *)malloc(strlen(fn)+4)))
        return NULL;

    if(!(uploadRealFileNames[idx] = (char *)malloc(strlen(fn)+4))) {
        free(uploadFileNames[idx]);
        uploadFileNames[idx] = NULL;
        return NULL;
    }

    return uploadRealFileNames[idx];
}

bool openUploadFile(String& fn, File& file, int idx, bool haveAC, int& opType, int& errNo)
{
    char *uploadFileName = NULL;
    bool ret = false;
    
    if(haveSD) {

        errNo = 0;
        opType = 0;  // 0=normal, 1=AC, -1=deletion

        if(!(uploadFileName = allocateUploadFileName(fn.c_str(), idx))) {
            errNo = UPL_MEMERR;
            return false;
        }
        strcpy(uploadFileNames[idx], fn.c_str());
        
        strcpy(uploadFileName, "/-");

        if(fn.length() > 4 && fn.endsWith(".mp3")) {

            strcat(uploadFileName, fn.c_str());

            if((strlen(uploadFileName) > 9) &&
               (strstr(uploadFileName, "/-delete-") == uploadFileName)) {

                uploadFileName[8] = '/';
                deleteFileFromSD(uploadFileName+8);
                opType = -1;
                
            }

        } else if(fn.endsWith(".bin")) {

            if(!haveAC) {
                strcat(uploadFileName, CONFN+1);  // Skip '/', already there
                opType = 1;
            } else {
                errNo = UPL_DPLBIN;
                opType = -1;
            }

        } else {

            errNo = UPL_UNKNOWN;
            opType = -1;
            // ret must be false!

        }

        if(opType >= 0) {
            if((file = SD.open(uploadFileName, FILE_WRITE))) {
                ret = true;
            } else {
                errNo = UPL_OPENERR;
            }
        }

    } else {
      
        errNo = UPL_NOSDERR;
        
    }

    return ret;
}

size_t writeACFile(File& file, uint8_t *buf, size_t len)
{
    return file.write(buf, len);
}

void closeACFile(File& file)
{
    file.close();
}

void removeACFile(int idx)
{
    if(haveSD) {
        if(uploadRealFileNames[idx]) {
            deleteFileFromSD(uploadRealFileNames[idx]);
        }
    }
}

int getUploadFileNameLen(int idx)
{
    if(idx >= MAX_SIM_UPLOADS) return 0; 
    if(!uploadFileNames[idx]) return 0;
    return strlen(uploadFileNames[idx]);
}

char *getUploadFileName(int idx)
{
    if(idx >= MAX_SIM_UPLOADS) return NULL; 
    return uploadFileNames[idx];
}

void freeUploadFileNames()
{
    for(int i = 0; i < MAX_SIM_UPLOADS; i++) {
        if(uploadFileNames[i]) {
            free(uploadFileNames[i]);
            uploadFileNames[i] = NULL;
        }
        if(uploadRealFileNames[i]) {
            free(uploadRealFileNames[i]);
            uploadRealFileNames[i] = NULL;
        }
    }
}

void renameUploadFile(int idx)
{
    char *uploadFileName = uploadRealFileNames[idx];
    
    if(haveSD && uploadFileName) {

        char *t = (char *)malloc(strlen(uploadFileName)+4);
        t[0] = uploadFileName[0];
        t[1] = 0;
        strcat(t, uploadFileName+2);
        
        deleteFileFromSD(t);
        
        SD.rename(uploadFileName, t);

        // Real name is now changed
        strcpy(uploadFileName, t);
        
        free(t);
    }
}
