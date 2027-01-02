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

#ifndef _REMOTE_SETTINGS_H
#define _REMOTE_SETTINGS_H

void unmount_fs();

unsigned int check_file_len(const char *audio_file, int& srcMedium, uint8_t *tbuf, uint32_t tsz);

void deleteFileFromSD(const char *fn);
bool readFileFromSD(const char *fn, uint8_t *buf, int len);
bool writeFileToSD(const char *fn, uint8_t *buf, int len);

void loadCalib();
void saveCalib();

void loadBrightness();
void storeBrightness();
void saveBrightness();

void loadCurVolume();
void storeCurVolume();
void saveCurVolume();

void loadMovieMode();
void storeMovieMode();

void loaddisplayTCDSMode();
void storedisplayTCDSMode();

void saveMMandTCDS();

void saveUpdAvail();

void loadUpdVers(int &v, int& r);
void saveUpdVers(int v, int r);

void saveAllSecCP();

void saveCarMode();

bool loadVis();
void storeVis();
void saveVis();

void loadMusFoldNum();
void saveMusFoldNum();

void loadShuffle();
void saveShuffle();

void saveAllTerCP();

bool evalBool(char *s);

void clearWiFiCredentials();

void write_settings();
#ifdef HAVE_MQTT
void write_mqtt_settings();
#endif

void resettofactorydefault();
void moveSettings();

bool check_NSPA();
bool check_for_new_sp();
size_t idSpCallback(uint8_t *buf, size_t len);
bool prepare_install_sp();
void do_install_sp();

void read_boot_config();

bool loadIpSettings();
void writeIpSettings();
void deleteIpSettings();

#define MAX_SIM_UPLOADS 16
#define UPL_OPENERR 1
#define UPL_NOSDERR 2
#define UPL_WRERR   3
#define UPL_BADERR  4
#define UPL_MEMERR  5
#define UPL_UNKNOWN 6
#define UPL_DPLBIN  7
#include <FS.h>
bool   openUploadFile(String& fn, File& file, int idx, bool haveAC, int& opType, int& errNo);
extern uint32_t (*t)(uint8_t *, uint32_t, uint32_t);
size_t writeACFile(File& file, uint8_t *buf, size_t len);
void   closeACFile(File& file);
void   removeACFile(int idx);
void   renameUploadFile(int idx);
char   *getUploadFileName(int idx);
int    getUploadFileNameLen(int idx);
void   freeUploadFileNames();

#define MS(s) XMS(s)
#define XMS(s) #s
#define s h

// Default settings

#define DEF_HOSTNAME        "dtmremote"
#define DEF_WIFI_RETRY      3     // 1-10; Default: 3 retries
#define DEF_RECON_ON_FP     1     // 1: Reconnection attempt on Fake Power, 0: no
#define DEF_AP_CHANNEL      1     // 1-13; 0 = random(1-11)
#define DEF_WIFI_APOFFDELAY 0
#define DEF_REACT_AP_ON_FP  1     // 1: Re-activate AP on Fake Power, 0: don't.

#define DEF_COAST           0     // Engine braking / coasting
#define DEF_AT              0     // Auto-throttle: Default off
#define DEF_MOV_MD          1     // 1: movie-accurate accel pace, 0: linear and faster
#define DEF_TUT             0     // 0: Play throttle-up sound only when speed is 0; 1: any time when throttle is pushed up
#define DEF_PLAY_CLK        1     // 1: Play accel-clicks, 0: Do not
#define DEF_BRK_ON_ON_OFF   0     // 1: Play "brake on" also on brake-off, 0: Do not
#define DEF_DISP_TCDS       0     // 1: Display TCD speed (GPS, RotEnc) when fake-off, 0: Do not
#define DEF_BRI             15    // Default display brightness

#define DEF_TCD_IP          "timecircuits"    // TCD hostname for BTTFN
#define DEF_PWR_MST         0     // 0: Remote is not BTTFN-wide power-master, 1: Remote is.
#define DEF_PLAY_ALM_SND    0     // 1: Play TCD-alarm sound, 0: do not
#define DEF_REF_BUT         0     // Button for "Refill". 0 = none; 1-8 button number

#define DEF_CFG_ON_SD       1     // Save secondary settings on SD card. Default: Yes (1)

#define DEF_OORST           0     // 0: O.O/RESET used for bri adjustment; 1: used for toggling powermaster
#define DEF_OO_TT           1     // O.O:   1: trigger BTTFN-wide TT; 0: musicplayer prev track
#define DEF_RES_AT          0     // RESET: 1: toggle "auto-throttle" setting; 0: MP toggle shuffle

#define DEF_DIS_BPACK       0     // 1: Disable ButtonPack (Buttons 1-8), 0: Use buttons 1-8 if detected
#define DEF_BPMAINT         1     // ButtonPack button is momentary (0) or maintained (1)
#define DEF_BPMTOO          1     // Maintained switch: Play audio on ON only (1), or on each flip (0)

#define DEF_USE_PLED        0     // 1: Use power LED, 0: do not, leave dark (like mostly in movie)
#define DEF_PLEDFP          0     // 1: Power LED on fake power, 0: on real power
#define DEF_USE_LVLMTR      0     // 1: Use Batt. Level Meter, 0: do not, leave at zero (like in movie)
#define DEF_LVLFP           1     // 1: Meter on fake power, 0: on real power

#define DEF_USE_PWRMON      1     // 1: Use Power Monitor (if present), 0: do not
#define DEF_BAT_TYPE        0     // 0=3.7/4.2V (fits CS-provided battery)
#define DEF_BAT_CAP         2500  // battery capacity per cell (2500 fits CS-provided battery)

struct Settings {
    char ssid[34];
    char pass[66];
    char bssid[18];

    char cm_ssid[14]        = "TCD-AP";
    char cm_pass[10];
    char cm_bssid[18];

    char hostName[32]       = DEF_HOSTNAME;
    char wifiConRetries[4]  = MS(DEF_WIFI_RETRY);
    char reconOnFP[2]       = MS(DEF_RECON_ON_FP);
    char systemID[8];
    char appw[10];
    char apChnl[4]          = MS(DEF_AP_CHANNEL);
    char wifiAPOffDelay[4]  = MS(DEF_WIFI_APOFFDELAY);
    char reactAPOnFP[2]     = MS(DEF_REACT_AP_ON_FP);

    char autoThrottle[2]    = MS(DEF_AT);
    char coast[2]           = MS(DEF_COAST);
    char playTUT[2]         = MS(DEF_TUT);
    char playClick[2]       = MS(DEF_PLAY_CLK);
    char brakeOnOnOff[2]    = MS(DEF_BRK_ON_ON_OFF);

    char tcdIP[32]          = DEF_TCD_IP;
    char pwrMst[2]          = MS(DEF_PWR_MST);
    char playALsnd[2]       = MS(DEF_PLAY_ALM_SND);
    char refBut[2]          = MS(DEF_REF_BUT);

    char CfgOnSD[2]         = MS(DEF_CFG_ON_SD);

    char oorst[2]           = MS(DEF_OORST);
    char ooTT[2]            = MS(DEF_OO_TT);
    char resAT[2]           = MS(DEF_RES_AT);

#ifdef ALLOW_DIS_UB
    char disBPack[2]        = MS(DEF_DIS_BPACK);
#endif

    char bPbMaint[8][2]     = { MS(DEF_BPMAINT), MS(DEF_BPMAINT), MS(DEF_BPMAINT), MS(DEF_BPMAINT),
                                MS(DEF_BPMAINT), MS(DEF_BPMAINT), MS(DEF_BPMAINT), MS(DEF_BPMAINT) };

    char bPbMtO[8][2]       = { MS(DEF_BPMTOO), MS(DEF_BPMTOO), MS(DEF_BPMTOO), MS(DEF_BPMTOO),
                                MS(DEF_BPMTOO), MS(DEF_BPMTOO), MS(DEF_BPMTOO), MS(DEF_BPMTOO) };

    char usePwrLED[2]       = MS(DEF_USE_PLED);
    char pwrLEDonFP[2]      = MS(DEF_PLEDFP);
    char useLvlMtr[2]       = MS(DEF_USE_LVLMTR);
    char LvLMtronFP[2]      = MS(DEF_LVLFP);

#ifdef HAVE_PM
    char usePwrMon[2]       = MS(DEF_USE_PWRMON);
    char batType[4]         = MS(DEF_BAT_TYPE);
    char batCap[6]          = MS(DEF_BAT_CAP);
#endif

    // Kludges for CP
    char movieMode[2]       = MS(DEF_MOV_MD);
    char dtcds[2]           = MS(DEF_DISP_TCDS);
    char upd[2]             = "1";
    char musicFolder[2];
    char ecmKludge[2]       = "0";  // MUST BE 0
};

#ifdef HAVE_MQTT
struct MQTTSettings {
    char useMQTT[2]         = "0";
    char mqttVers[2]        = "0"; // 0 = 3.1.1, 1 = 5.0
    char mqttServer[80];           // ip or domain [:port]  
    char mqttUser[128];            // user[:pass] (UTF8)
    #ifdef HAVE_MQTT_MP
    char pubMP[2]           = "0"; // 1:Publish music player status to bttf/remote/mpstatus, 0: Don't
    #endif
    char mqttbt[8][128];           // buttons topics (UTF8)
    char mqttbo[8][64];            // buttons on message (UTF8)
    char mqttbf[8][64];            // buttons off message (UTF8)
    char mqsa_t_tt[128]     = "bttf/remote/pub";
    char mqsa_m_tt[64]      = "TIMETRAVEL";
    char mqsa_m_re[64]      = "REENTRY";
};    
#endif

struct IPSettings {
    char ip[20]       = "";
    char gateway[20]  = "";
    char netmask[20]  = "";
    char dns[20]      = "";
};

extern struct Settings settings;
extern struct IPSettings ipsettings;
#ifdef HAVE_MQTT
extern struct MQTTSettings mqttsettings;
#endif

extern bool   haveFS;
extern bool   haveSD;
extern bool   FlashROMode;
extern const char rspv[];

extern bool   haveSoundPack;

extern uint8_t musFolderNum;

#endif
