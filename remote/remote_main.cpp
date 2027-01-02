/*
 * -------------------------------------------------------------------
 * Remote Control
 * (C) 2024-2027 Thomas Winischhofer (A10001986)
 * https://github.com/realA10001986/Remote
 * https://remote.out-a-ti.me
 * This code was written without the use of artificial intelligence.
 *
 * Main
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

#include <Arduino.h>
#include <WiFi.h>
#include "display.h"
#include "input.h"
#ifdef REMOTE_HAVETEMP
#include "sensors.h"
#endif

#include "remote_main.h"
#include "remote_config.h"
#include "remote_audio.h"
#include "remote_wifi.h"

// i2c slave addresses

#define DISPLAY_ADDR   0x70 // LED segment display

                            // rotary encoders / ADC
#define ADDA4991_ADDR  0x36 // [default]
#define DUPPAV2_ADDR   0x01 // [user configured: A0 closed]
#define DFRGR360_ADDR  0x54 // [default; SW1=0, SW2=0]
#define ADS1X15_ADDR   0x48 // Addr->GND

                            // rotary encoders for volume
#define ADDA4991V_ADDR 0x37 // [non-default: A0 closed]
#define DUPPAV2V_ADDR  0x03 // [user configured: A0+A1 closed]
#define DFRGR360V_ADDR 0x55 // [SW1=0, SW2=1]

#define PCA9554_ADDR   0x20 // all Ax -> GND
#define PCA9554A_ADDR  0x38 // all Ax -> GND
#define PCA8574_ADDR   0x21 // non-default
#define PCA8574A_ADDR  0x39 // non-default

#define LC709204F_ADDR 0x0b

unsigned long powerupMillis = 0;

uint32_t csf = 0;

// The segment display object
remDisplay remdisplay(DISPLAY_ADDR);

// The LED objects
remLED remledStop;
remLED pwrled;
remLED bLvLMeter;

#ifdef HAVE_PM
remPowMon pwrMon(LC709204F_ADDR);
#endif

// The rotary encoder/ADC object
static const uint8_t rotEncAddr[4*2] = { 
    ADDA4991_ADDR, REM_RE_TYPE_ADA4991,
    DUPPAV2_ADDR,  REM_RE_TYPE_DUPPAV2,
    DFRGR360_ADDR, REM_RE_TYPE_DFRGR360,
    ADS1X15_ADDR,  REM_RE_TYPE_ADS1X15
};
REMRotEnc rotEnc(4, rotEncAddr);
#ifdef HAVE_VOL_ROTENC
static const uint8_t rotEncVAddr[3*2] = { 
    ADDA4991V_ADDR, REM_RE_TYPE_ADA4991,
    DUPPAV2V_ADDR,  REM_RE_TYPE_DUPPAV2,
    DFRGR360V_ADDR, REM_RE_TYPE_DFRGR360
};
static REMRotEnc rotEncV(3, rotEncVAddr); 
static REMRotEnc *rotEncVol;
#endif
bool   haveNewBoard        = false;
static int adcchannels     = 0;    // bitfield 0=ch0, 1=ch1, 2=ch2. ch3 is always used
static int numadcchannels  = 0;    // Number of channels used (1-4)
static int calibChannelIdx = 0;
static int adcChlIdx[4];           // Indices in order for calibration. Contains 0=propthrottle, 1-3 hw channels 0-2
static int8_t adcChlVert[4];
static int8_t gimbals[3] = { -128, -128, -128 }; //rh_gimbal = -128, lv_gimbal = -128, lh_gimbal = -128; // current percentages (-128 = unavailable)

// The Button / Switch objects
static RemButton powerswitch;
static RemButton brake;
static RemButton calib;

static RemButton buttonA;
static RemButton buttonB;

// The ButtonPack object
static const uint8_t butPackAddr[4*2] = { 
    PCA9554_ADDR,  REM_BP_TYPE_PCA9554,
    PCA9554A_ADDR, REM_BP_TYPE_PCA9554,
    PCA8574_ADDR,  REM_BP_TYPE_PCA8574,
    PCA8574A_ADDR, REM_BP_TYPE_PCA8574
};
static ButtonPack butPack(4, butPackAddr);
                          
bool useRotEnc = false;
static bool useBPack = true;
static bool useRotEncVol = false;

bool showUpdAvail = true;

bool        remoteAllowed = false;
uint32_t    myRemID = 0x12345678;

static bool pwrLEDonFP = true;
static bool LvLMtronFP = true;
static bool usePwrLED = false;
static bool useLvlMtr = false;

// Battery monitor
static bool usePwrMon = false;
bool        havePwrMon = false;
static int  battWarn = 0;
static int  oldBattWarn = 0;
static unsigned long battWarnBlinkNow = 0;
static bool battWarnDispBlink = false;

#ifdef HAVE_PM
static int  dispSOC = 0;
static bool battWarnSnd = false;
#endif

static bool powerState = false;
static bool brakeState = false;
bool        powerMaster;
static bool triggerCompleteUpdate = false;
static bool cancelBrakeWarning = false;
static unsigned long brakeWarningNow = 0;
static bool brakeWarning = false;

int32_t        throttlePos = 0;
static int32_t oldThrottlePos = 0;
static int     currSpeedF = 0;
static int     currSpeed = 0;
static unsigned long lastSpeedUpd = 0;
static bool    lockThrottle = false;
bool           doCoast = false;
bool           autoThrottle = false;
static int     throttleUpSoundThreshold = 0;

static int     calibState = 0;
enum {
  CALIB_CENTER = 1,
  CALIB_UP,
  CALIB_DOWN
};
static const char * const calibPrompts[4] = {
    "  V",
    "  H",
    "V",
    "H",
};

static bool calibIP = true;

int         remBusy = 0;
int         blockScan = 0;

static unsigned long brichgtimer = 0;
static unsigned long volchgtimer = 0;

static bool          offDisplayTimer = false;
static unsigned long offDisplayNow = 0;

#define  VISB_MOV_MD 0    // No longer part of visMode (transitional)
#define  VISB_DTCDS  1    // No longer part of visMode (transitional)
#define  VISB_AT     2
#define  VISB_COAST  3
#define  VISB_PWRM   7
uint16_t visMode   = (DEF_AT<<VISB_AT)|(DEF_COAST<<VISB_COAST)|(DEF_PWR_MST<<VISB_PWRM);
bool     movieMode = DEF_MOV_MD;

static bool          etmr = false;
static unsigned long enow = 0;

static bool ooTT = true;
static bool resAT = false;

static int  triggerTTonThrottle = 0;
static int  triggerIntTTonThrottle = 0;
static unsigned long triggerTTonThrottleNow = 0;

static int refillButton = 0;

bool ooresBri = true;

// Durations of tt phases as defined by TCD
#define TT_P1_TOTAL     8000
#define TT_P1_DELAY_P1  1400  
#define TT_P1_POINT88   1400
#define TT_P1_EXT       TT_P1_TOTAL - TT_P1_DELAY_P1
#define P0_DUR          TT_P1_POINT88   // acceleration phase (stand-alone)
#define P1_DUR          6600            // time tunnel phase (synced; overruled by TCD network commands)
#define P2_ALARM_DELAY  6400            // Delay for "beep" after reentry (sync'd)
#define P2_ALARM_DLY_SA 6400            // Delay for "beep" after reentry (stand-alone)

static unsigned long accelDelay = 1000/10;
static int32_t       accelStep = 1;

// Linear mode
static const unsigned long accelDelays[5] = { 50, 42, 35, 28, 20 };  // 1-100%
static const int32_t       accelSteps[5]  = {  1,  1,  1,  1,  1 };  // 1-100%
static const int32_t       decelSteps[5]  = {  1,  1,  1,  2,  2 };  // 1-100%

/* movie mode
 *       0- 7:  90ms/mph
 *      20-24: 197ms/mph
 *      32-39: 200ms/mph
 *      55-59: 220ms/mph
 *      77-81: 300ms/mph
*/
static const unsigned long strictAccelFacts[5] = { 25, 21, 17, 14, 10 };
static const unsigned long strictAccelDelays[89] =
{
      0,  90,  90,  90,  90,  90,  90,  95,  95, 100,  // m0 - 9  10mph  0- 9: 0.83s  (m=measured, i=interpolated)
    105, 110, 115, 120, 125, 130, 135, 140, 145, 150,  // i10-19  20mph 10-19: 1.27s
    155, 160, 165, 170, 175, 180, 185, 190, 195, 200,  // i20-29  30mph 20-29: 1.77s
    200, 200, 202, 203, 204, 205, 206, 207, 208, 209,  // m30-39  40mph 30-39: 2s
    210, 211, 212, 213, 214, 215, 216, 217, 218, 219,  // i40-49  50mph 40-49: 2.1s
    220, 221, 222, 223, 224, 225, 226, 227, 228, 229,  // m50-59  60mph 50-59: 2.24s
    230, 233, 236, 240, 243, 246, 250, 253, 256, 260,  // i60-69  70mph 60-69: 2.47s
    263, 266, 270, 273, 276, 280, 283, 286, 290, 293,  // m70-79  80mph 70-79: 2.78s
    296, 300, 300, 303, 303, 306, 310, 310,   0        // i80-88  90mph 80-88: 2.4s   total 17.6 secs
};
static const int32_t  strictdecelSteps[5]  = {  2,  2,  2,  2,  2 };  // 1-100%

#define P1_START_SPD_M 835
#define P1_START_SPD_L 820

static const int16_t coastCurve[89][2] =
{
    {6, 2}, {6, 2}, {6, 2}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 4}, // 0 
    {6, 4}, {6, 4}, {6, 4}, {6, 4}, {6, 4}, {6, 4}, {6, 4}, {6, 4}, {6, 3}, {6, 3}, // 10
    {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, // 20
    {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 3}, // 30
    {6, 3}, {6, 3}, {6, 3}, {6, 3}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, // 40
    {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, // 50 
    {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, // 60 
    {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {6, 2}, {5, 1}, {5, 1}, {5, 1}, // 70
    {5, 1}, {5, 1}, {5, 1}, {5, 1}, {5, 1}, {5, 1}, {5, 1}, {5, 1}, {5, 1}          // 80
};

static unsigned long lastCommandSent = 0;

static bool doForceDispUpd = false;

static bool isFPBKeyPressed = false;
static bool isFPBKeyChange = false;
static bool isBrakeKeyPressed = false;
static bool isBrakeKeyChange = false;
static uint32_t calibKeyState = 0;
#define CK_CHG              0x0001
#define CK_PRESSED          0x0002
#define CK_LONGPRESSSTART   0x0004
#define CK_LONGPRESSEND     0x0008
#define CK_ELONGPRESSSTART  0x0010
#define CK_ELONGPRESSEND    0x0020
static bool isbuttonAKeyPressed = false;
static bool isbuttonAKeyLongPressed = false;
static bool isbuttonAKeyChange = false;
static bool isbuttonBKeyPressed = false;
static bool isbuttonBKeyLongPressed = false;
static bool isbuttonBKeyChange = false;

static bool isbutPackKeyPressed[PACK_SIZE] = { false };
static bool isbutPackKeyLongPressed[PACK_SIZE] = { false };
static bool isbutPackKeyChange[PACK_SIZE] = { false };
static bool buttonPackMomentary[PACK_SIZE] = { false };
static bool buttonPackMtOnOnly[PACK_SIZE] = { false };

static int  MQTTbuttonOnLen[PACK_SIZE]  = { 0 };
static int  MQTTbuttonOffLen[PACK_SIZE] = { 0 };

bool networkTimeTravel = false;
bool networkReentry    = false;
bool networkAbort      = false;
bool networkAlarm      = false;
uint16_t networkLead   = P0_DUR;
uint16_t networkP1     = P1_DUR;

bool doPrepareTT = false;
bool doWakeup = false;

static bool tcdIsBusy = false;

// Time travel status flags etc.
static bool          extTT = false;
static unsigned long TTstart = 0;
static unsigned long P0duration = P0_DUR;
static unsigned long P1duration = P1_DUR;
static unsigned long P1_maxtimeout = 10000;
static bool          TTP0end = false;
static bool          TTFlag = false;
static unsigned long triggerP1 = 0;
static bool          triggerP1NoLead = false;

// Volume-factor for "travelstart" sounds
#define TT_SOUND_FACT 0.60f

static unsigned long volchgnow = 0;
static unsigned long brichgnow = 0;
static unsigned long vischgnow = 0;
static unsigned long mmtcdschgnow = 0;

static unsigned long justBootedNow = 0;
static bool          bootFlag = false;
static bool          sendBootStatus = false;

unsigned long        uploadSpinner = 0;
unsigned long        lastSpinner = 0;

static unsigned long pdsNow = 0;
static int16_t       pdsSeg[3] = { 0 };

static int           brakecnt = 0;

static bool          havePOFFsnd  = false;
static bool          haveBOFFsnd  = false;
static bool          haveThUp     = false;
static const char *  powerOnSnd   = "/poweron.mp3";   // Default provided
static const char *  powerOffSnd  = "/poweroff.mp3";  // No default sound
static const char *  brakeOnSnd   = "/brakeon.mp3";   // Default provided
static const char *  brakeOffSndF = "/brakeoff.mp3";  // No default sound; user can play on on off by option
static const char *  brakeOffSnd  = brakeOffSndF;
static const char *  throttleUpSnd = "/throttleup.mp3";   // Default built-in
static char          brakeRem[]  = "/rbrake1.mp3";

// BTTF network
#define BTTFN_VERSION              1
#define BTTFN_SUP_MC            0x80
#define BTTFN_SUP_ND            0x40
#define BTTFN_SUP_DB            0x20
#define BTTF_PACKET_SIZE          48
#define BTTF_DEFAULT_LOCAL_PORT 1338
#define BTTFN_POLL_INT          1300
#define BTTFN_POLL_INT_FAST      500
#define BTTFN_RESPONSE_TO        700
#define BTTFN_DATA_TO          18600
#define BTTFN_TYPE_ANY     0    // Any, unknown or no device
#define BTTFN_TYPE_FLUX    1    // Flux Capacitor
#define BTTFN_TYPE_SID     2    // SID
#define BTTFN_TYPE_PCG     3    // Dash Gauges
#define BTTFN_TYPE_VSR     4    // VSR
#define BTTFN_TYPE_AUX     5    // Aux (user custom device, Jukebox)
#define BTTFN_TYPE_REMOTE  6    // Futaba remote control
#define BTTFN_NOT_PREPARE  1
#define BTTFN_NOT_TT       2
#define BTTFN_NOT_REENTRY  3
#define BTTFN_NOT_ABORT_TT 4
#define BTTFN_NOT_ALARM    5
#define BTTFN_NOT_REFILL   6
#define BTTFN_NOT_FLUX_CMD 7
#define BTTFN_NOT_SID_CMD  8
#define BTTFN_NOT_PCG_CMD  9
#define BTTFN_NOT_WAKEUP   10
#define BTTFN_NOT_AUX_CMD  11
#define BTTFN_NOT_VSR_CMD  12
#define BTTFN_NOT_REM_CMD  13
#define BTTFN_NOT_REM_SPD  14
#define BTTFN_NOT_SPD      15
#define BTTFN_NOT_INFO     16
#define BTTFN_NOT_PDS      17
#define BTTFN_NOT_DATA     128  // bit only, not value
#define BTTFN_REMCMD_PING       1   // Implicit "Register"/keep-alive
#define BTTFN_REMCMD_BYE        2   // Forced unregister
#define BTTFN_REMCMD_COMBINED   3   // All switches & speed combined
#define BTTFN_REM_MAX_COMMAND   BTTFN_REMCMD_COMBINED
#define BTTFN_REMCMD_KEEPALIVE 101
#define BTTFN_SSRC_NONE         0
#define BTTFN_SSRC_GPS          1
#define BTTFN_SSRC_ROTENC       2
#define BTTFN_SSRC_REM          3
#define BTTFN_SSRC_P0           4
#define BTTFN_SSRC_P1           5
#define BTTFN_SSRC_P2           6
#define BTTFN_TCDI1_NOREM   0x0001
#define BTTFN_TCDI1_NOREMKP 0x0002
#define BTTFN_TCDI1_EXT     0x0004
#define BTTFN_TCDI1_OFF     0x0008
#define BTTFN_TCDI1_NM      0x0010
#define BTTFN_TCDI2_BUSY    0x0001
uint32_t             (*t)(uint8_t *, uint32_t, uint32_t);
static const uint8_t BTTFUDPHD[4] = { 'B', 'T', 'T', 'F' };
static bool          useBTTFN = false;
static WiFiUDP       bttfUDP;
static UDP*          remUDP;
static WiFiUDP       bttfMcUDP;
static UDP*          remMcUDP;
static byte          BTTFUDPBuf[BTTF_PACKET_SIZE];
static byte          BTTFUDPTBuf[BTTF_PACKET_SIZE];
static unsigned long BTTFNUpdateNow = 0;
static unsigned long BTTFNTSRQAge = 0;
static bool          BTTFNPacketDue = false;
static bool          BTTFNWiFiUp = false;
static uint8_t       BTTFNfailCount = 0;
static uint32_t      BTTFUDPID = 0;
static unsigned long lastBTTFNpacket = 0;
static unsigned long bttfnLastNotData = 0;
static unsigned long BTTFNstartPolling = 0;
static bool          BTTFNBootTO = false;
static bool          haveTCDIP = false;
static IPAddress     bttfnTcdIP;
static uint8_t       bttfnReqStatus = 0x52; // Request capabilities, status, speed
static bool          TCDSupportsNOTData = false;
static bool          TCDSupportsSSID = false;
static bool          bttfnDataNotEnabled = false;
static bool          BTTFNstopGrowInt = false;
static uint32_t      tcdHostNameHash = 0;
static byte          BTTFMCBuf[BTTF_PACKET_SIZE];
static IPAddress     bttfnMcIP(224, 0, 0, 224);
static uint32_t      bttfnSeqCnt[BTTFN_REM_MAX_COMMAND+1] = { 1 };
static uint32_t      bttfnTCDDataSeqCnt = 0;
static uint32_t      bttfnSessionID = 0;
static unsigned long bttfnCurrLatency = 0, bttfnPacketSentNow = 0;
static int16_t       tcdCurrSpeed = -1;
int                  bttfnHaveTCDSSID = 0;
char                 TCDSSID[8] = { 0 };
uint8_t              TCDpwMarker = 0;
//static bool          tcdSpdIsRotEnc = false;
//static bool          tcdSpdIsRemote = false;
//static bool          tcdSpdIsGPS    = false;
static int16_t       currTCDSpeedOld = -2;
bool                 displayTCDSMode = DEF_DISP_TCDS;
static uint16_t      tcdSpeedP0 = 0, tcdSpeedP0Old = 1000;
static uint16_t      tcdIsInP0stalled = 0;
static unsigned long tcdInP0now = 0;
static uint32_t      bttfnTCDSeqCnt = 0;
static uint16_t      tcdSpdFake100 = 0;
static unsigned long tcdSpdChgNow = 0;
static unsigned long tcdClickNow = 0;
static uint16_t      remSpdAtP0Start = 0;
static bool          forceUpdate = false;
static bool          triggerRefill = false;
static int           throttleUpSoundThresholdP0 = 1;

static int      iCmdIdx = 0;
static int      oCmdIdx = 0;
static uint32_t commandQueue[16] = { 0 };

#ifdef ESP32
/*  "warning: taking address of packed member of 'struct <anonymous>' may 
 *  result in an unaligned pointer value"
 *  "GCC will issue this warning when accessing an unaligned member of 
 *  a packed struct due to the incurred penalty of unaligned memory 
 *  access. However, all ESP chips (on both Xtensa and RISC-V 
 *  architectures) allow for unaligned memory access and incur no extra 
 *  penalty."
 *  https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/migration-guides/release-5.x/5.0/gcc.html
 */
#define GET32(a,b)    *((uint32_t *)((a) + (b)))
#define SET32(a,b,c)  *((uint32_t *)((a) + (b))) = c
#else
#define GET32(a,b)          \
    (((a)[b])            |  \
    (((a)[(b)+1]) << 8)  |  \
    (((a)[(b)+2]) << 16) |  \
    (((a)[(b)+3]) << 24))   
#define SET32(a,b,c)                        \
    (a)[b]       = ((uint32_t)(c)) & 0xff;  \
    ((a)[(b)+1]) = ((uint32_t)(c)) >> 8;    \
    ((a)[(b)+2]) = ((uint32_t)(c)) >> 16;   \
    ((a)[(b)+3]) = ((uint32_t)(c)) >> 24; 
#endif 

static void increaseVolume();
static void decreaseVolume();
static void play_dvolchg();
static void displayVolume();

static void increaseBrightness();
static void decreaseBrightness();
static void displayBrightness();

static void disectVisMode();
static void triggerSaveVis();

static void condPLEDaBLvl(bool sLED, bool sLvl);

static void toggleCarMode();
static void cmChanged();

static void timeTravel(bool networkTriggered, uint16_t P0Dur = P0_DUR, uint16_t P1Dur = P1_DUR);
static void showDot();

static void showUpd();

static void toggleAutoThrottle();

static void execute_remote_command();

static void display_ip();
static bool display_soc_voltage(int type, bool displayAndReturn = false);

static void wifiOnFakePowerOn(bool showWait);

static void prepareTT();
static void wakeup();

static void play_startup();
static void playBrakeWarning();

static bool switchMusicFolder(uint8_t nmf, bool isSetup = false);

static void powKeyPressed();
static void powKeyLongPressStop();
static void brakeKeyPressed();
static void brakeKeyLongPressStop();
static void calibKeyPressed();
static void calibKeyPressStop();
static void calibKeyLongPressStart();
static void calibKeyLongPressEnd();
static void calibKeyELongPressStart();
static void calibKeyELongPressEnd();
static void buttonAKeyPressed();
static void buttonAKeyPressStop();
static void buttonAKeyLongPressed();
static void buttonBKeyPressed();
static void buttonBKeyPressStop();
static void buttonBKeyLongPressed();

static void butPackKeyPressed(int);
static void butPackKeyPressStop(int);
static void butPackKeyLongPressed(int);
static void butPackKeyLongPressStop(int i);
static void buttonPackActionPress(int i, bool stopOnly);
static void buttonPackActionLongPress(int i);
#ifdef HAVE_MQTT
static void mqtt_send_button_on(int i);
static void mqtt_send_button_off(int i);
static void mqtt_publish_custom(int event);
#endif

#ifdef HAVE_VOL_ROTENC
static void re_vol_reset();
#endif

static void myloop(bool withBTTFN);
static void intDelay(unsigned long mydel);

static bool bttfn_connected();
static bool bttfn_trigger_tt(bool probe);
//static void bttfn_remote_keepalive();
static void bttfn_remote_send_combined();
static void bttfn_setup();
static void bttfn_loop_quick();

void main_boot()
{
}

static void rstCheckButton(int pin, bool &state, int& count, bool& lockOnMe)
{
    bool newState;
    if(digitalRead(pin) != state) {
        delay(50);
        if((newState = digitalRead(pin)) != state) {
            count++;
            state = newState;
            lockOnMe = true;
        }
    }
}

void main_boot2()
{
    #ifdef HAVE_PM
    int batType = 0, batCap = 0;
    #endif
    static const char * const resetanim[] = {
        "-",
        " -",
        "  -",
        " -"
    };
    #define ANMXIDX ((sizeof(resetanim) / sizeof(resetanim[0])) - 1)
    
    // Init LEDs

    remledStop.begin(STOPOUT_PIN);    // "Stop" LED + Switch output

    // Init Power LED and Level Meter
    usePwrLED = evalBool(settings.usePwrLED);
    useLvlMtr = evalBool(settings.useLvlMtr);

    // Power LED
    pwrled.begin(PWRLED_PIN, usePwrLED);
    // Battery level meter (treated as LED)
    bLvLMeter.begin(LVLMETER_PIN, useLvlMtr);

    // Power LED on Fake Power (or Real Power)
    if(usePwrLED || useLvlMtr) {
        if(!(pwrLEDonFP = evalBool(settings.pwrLEDonFP))) {
            pwrled.setState(true);
        }
        if(!(LvLMtronFP = evalBool(settings.LvLMtronFP))) {
            bLvLMeter.setState(true);
        }
    } else {
        pwrLEDonFP = LvLMtronFP = false;
    }

    // Init LED segment display
    if(!remdisplay.begin()) {
        Serial.println("Display not found");
    } else {
        loadBrightness();
    }

    #ifdef HAVE_PM
    // Init power monitor (if to be used)
    usePwrMon = evalBool(settings.usePwrMon);
    batType = atoi(settings.batType);
    batCap = atoi(settings.batCap);
    if(batType < BAT_PROF_01 || batType > BAT_PROF_MAX) {
        Serial.printf("Bad battery type %d\n", batType);
        usePwrMon = false;
    } else if(batCap < 1000 || batCap > 6000) {
        Serial.printf("Bad battery capacity %d, correcting to limit\n", batCap);
        if(batCap < 1000) batCap = 1000;
        else if(batCap > 6000) batCap = 6000;
    }
    
    if(!(usePwrMon = pwrMon.begin(usePwrMon, batType, (uint16_t)batCap))) {
        Serial.println("Battery monitor hardware not found or disabled");
    }
    havePwrMon = pwrMon.havePM();
    #endif

    // Allow user to delete static IP data and temporarily disable the AP
    // password by holding Calibration button while booting and pressing 
    // Button A ("O.O") twice within 10 seconds

    // Pre-maturely init button IOs (initialized again later)
    pinMode(CALIBB_IO_PIN, INPUT_PULLUP);
    pinMode(BUTA_IO_PIN, INPUT_PULLUP);
    pinMode(BUTB_IO_PIN, INPUT_PULLUP);
    delay(50);

    // Check if user wants to clear WiFi-AP-PW and static IP, or
    // restore factory defaults.
    if(!digitalRead(CALIBB_IO_PIN)) {
        delay(50);
        if(!digitalRead(CALIBB_IO_PIN)) {
            unsigned long mnow = millis(), seqnow = 0;
            bool ssState = true, stState = true, lockOnFAC = false, lockOnRST = false;
            int ssCount = 0, tCount = 0, an = 0;
            const char *ant = resetanim[0], *antt = NULL;

            remdisplay.on();

            while(!digitalRead(BUTA_IO_PIN)) {}
            while(!digitalRead(BUTB_IO_PIN)) {}

            while(1) {
                delay(50);
                if(!lockOnFAC) {
                    rstCheckButton(BUTA_IO_PIN, ssState, ssCount, lockOnRST);
                    tCount = 4;
                }
                if(!lockOnRST) {
                    rstCheckButton(BUTB_IO_PIN, stState, ssCount, lockOnFAC);
                    tCount = 10;
                }

                if(ssCount < tCount) {
                    if(millis() - seqnow > 50) {
                        seqnow = millis();
                        if(++an > ANMXIDX) an = 0;
                        ant = resetanim[an];
                    }
                } else if(ssCount == tCount) {
                    ant = lockOnRST ? "RST" : "FAC";
                } else {
                    ant = "---";
                }
                if(antt != ant) {
                    antt = ant;
                    remdisplay.setText(ant);
                    remdisplay.show();
                }
                
                if(ssCount > tCount)            break;
                if(millis() - mnow > 10*1000)   break;
                if(digitalRead(CALIBB_IO_PIN))  break;
            }

            while(!digitalRead(CALIBB_IO_PIN)) {}

            remdisplay.clearBuf();
            remdisplay.show();

            if(ssCount == tCount) {
                if(lockOnRST) {
                    Serial.println("Booting without static IP and without WiFi AP password");
                    bootAPwithoutStaticIP = true;
                    bootAPwithoutPW = true;
                } else {
                    Serial.println("Restoring factory defaults");
                    resettofactorydefault();
                    unmount_fs();
                    delay(2000);
                    esp_restart();
                }
            }
        }
    }

    #ifdef HAVE_PM
    if(!display_soc_voltage(0, true)) {
    #endif
        showWaitSequence();
    #ifdef HAVE_PM
    }
    #endif
}

void main_setup()
{
    unsigned long now;
    bool initScanBP = false;
    
    Serial.println("DTM Remote Control version " REMOTE_VERSION " " REMOTE_VERSION_EXTRA);

    loadMovieMode();
    loaddisplayTCDSMode();
    
    // Eval from main settings
    autoThrottle = evalBool(settings.autoThrottle);
    doCoast = evalBool(settings.coast);
    powerMaster = evalBool(settings.pwrMst);
    // Overrule by terSettings if available
    // (In transition, might also overrule movieMode and TCDSmode)
    if(loadVis()) {
        disectVisMode();
    } else {
        updateVisMode();
    }
    updateConfigPortalVisValues();
    updateConfigPortalVis2Values();

    refillButton = atoi(settings.refBut);
    if(refillButton < 0) refillButton = 0;
    else if(refillButton > 8) refillButton = 8;

    ooTT = evalBool(settings.ooTT);
    resAT = evalBool(settings.resAT);
    ooresBri = !evalBool(settings.oorst);

    for(int i = 0; i < BTTFN_REM_MAX_COMMAND+1; i++) {
        bttfnSeqCnt[i] = 1;
    }

    for(int i = 0; i < 8; i++) {
        buttonPackMomentary[i] = !evalBool(settings.bPbMaint[i]);
        buttonPackMtOnOnly[i] = evalBool(settings.bPbMtO[i]);
    }
    
    #ifdef HAVE_MQTT
    for(int i = 0; i < PACK_SIZE; i++) {
        MQTTbuttonOnLen[i] = MQTTbuttonOffLen[i] = 0;
    }
    if(useMQTT) {
        for(int i = 0; i < PACK_SIZE; i++) {
            if(*mqttsettings.mqttbt[i]) {
                MQTTbuttonOnLen[i] = strlen(mqttsettings.mqttbo[i]);
                MQTTbuttonOffLen[i] = strlen(mqttsettings.mqttbf[i]);
            }
        }
    }
    #endif

    // Invoke audio file installer if SD content qualifies
    #ifdef REMOTE_DBG
    Serial.println("Probing for audio data on SD");
    #endif
    if(check_NSPA()) {
        showWaitSequence();
        remBusy = 1;  // Force MP "off" state, if state happens to be sent
        if(prepare_install_sp()) {
            int oldVol = aud_state.curVolume;
            if(!oldVol) aud_state.curVolume = DEFAULT_VOLUME;
            play_file("/_installing.mp3", PA_ALLOWSD);
            waitAudioDone(false);
            aud_state.curVolume = oldVol;
        }
        do_install_sp();
        // We never return here. The ESP is rebooted.
    }
    
    // Init music player (don't check for SD here)
    switchMusicFolder(musFolderNum, true);

    if(evalBool(settings.playTUT)) {
        throttleUpSoundThreshold = 860;
        throttleUpSoundThresholdP0 = 86;
    } else {
        throttleUpSoundThreshold = 0;
        throttleUpSoundThresholdP0 = 5;
    }
    playClicks = evalBool(settings.playClick);

    havePOFFsnd = check_file_SD(powerOffSnd);
    if(!(haveBOFFsnd = check_file_SD(brakeOffSnd))) {
        if(evalBool(settings.brakeOnOnOff)) {
            brakeOffSnd = brakeOnSnd;
            haveBOFFsnd = true;
        }
    }
    haveThUp = check_file_SD(throttleUpSnd);

    // Initialize throttle and other ADC input channels (if any)
    if(!haveNewBoard) {
        adcchannels = 0;
    }

    // Index 0 is always the prop-throttle
    numadcchannels = 1;
    adcChlVert[0] = 1;
    adcChlIdx[0] = 0;
    
    if(rotEnc.begin(true, haveNewBoard, adcchannels, intDelay)) {
        useRotEnc = true;
        if(adcchannels & 0x04) { adcChlVert[numadcchannels] = 0; adcChlIdx[numadcchannels++] = 3; } // hw chl 2 = right horiz
        if(adcchannels & 0x02) { adcChlVert[numadcchannels] = 1; adcChlIdx[numadcchannels++] = 2; } // hw chl 1 = left vertical
        if(adcchannels & 0x01) { adcChlVert[numadcchannels] = 0; adcChlIdx[numadcchannels++] = 1; } // hw chl 0 = left horiz
        loadCalib();
        // adcChlIdx is used for doing calibration in a somewhat intuitive order: r-v, r-h, l-v, l-h
        // rotenc.XXX(chnlIdx) calls: 0=ch3, 1=ch0, 2=ch1 3=ch2
    } else {
        Serial.println("ADC throttle not found");
    }

    // Check for RotEnc for volume on secondary i2c addresses
    #ifdef HAVE_VOL_ROTENC
    if(rotEncV.begin(false)) {
        useRotEncVol = true;
        rotEncVol = &rotEncV;
        re_vol_reset();
    }
    #endif

    // Initialize switches and buttons
    powerswitch.begin(FPOWER_IO_PIN, true, true);  // active low, pullup
    powerswitch.setTiming(50, 50);
    powerswitch.attachLongPress(powKeyPressed, powKeyLongPressStop);
    powerswitch.scan();

    brake.begin(STOPS_IO_PIN, false, false);       // active high, pulldown on board    
    brake.setTiming(50, 50);
    brake.attachLongPress(brakeKeyPressed, brakeKeyLongPressStop);
    brake.scan();

    calib.begin(CALIBB_IO_PIN, true, true);        // active low, pullup
    calib.setTiming(50, 2000, 6000);
    calib.attachPress(calibKeyPressed, calibKeyPressStop);
    calib.attachLongPress(calibKeyLongPressStart, calibKeyLongPressEnd);
    calib.attachELongPress(calibKeyELongPressStart, calibKeyELongPressEnd);

    // Button A ("O.O")
    buttonA.begin(BUTA_IO_PIN, true, true);        // active low, pullup
    buttonA.setTiming(50, 2000);
    buttonA.attachPress(buttonAKeyPressed, buttonAKeyPressStop);
    buttonA.attachLongPress(buttonAKeyLongPressed, buttonAKeyPressed);

    // Button B ("RESET")
    buttonB.begin(BUTB_IO_PIN, true, true);        // active low, pullup
    buttonB.setTiming(50, 2000);
    buttonB.attachPress(buttonBKeyPressed, buttonBKeyPressStop);
    buttonB.attachLongPress(buttonBKeyLongPressed, buttonBKeyPressed);

    // Futaba Switches
    #ifdef ALLOW_DIS_UB
    if(!evalBool(settings.disBPack)) {
    #endif
        if((useBPack = butPack.begin())) {
            butPack.setScanInterval(50);
            butPack.attachPress(butPackKeyPressed, butPackKeyPressStop);
            butPack.attachLongPress(butPackKeyLongPressed, butPackKeyLongPressStop);
            for(int i = 0; i < butPack.getPackSize(); i++) {
                isbutPackKeyPressed[i] = false;
                isbutPackKeyLongPressed[i] = false;
                isbutPackKeyChange[i] = false;
                if(buttonPackMomentary[i]) {
                    butPack.setTiming(i, 50, 2000);
                } else {
                    butPack.setTiming(i, 50, 50);
                    initScanBP = true;
                }
            }
            if(initScanBP) {
                butPack.scan();
            }
        } else {
            #ifdef REMOTE_DBG
            Serial.println("ButtonPack not detected");
            #endif
        }
    #ifdef ALLOW_DIS_UB    
    } else {
        useBPack = false;
        #ifdef REMOTE_DBG
        Serial.println("ButtonPack disabled");
        #endif
    }
    #endif
    
    now = millis();

    if(!haveSoundPack) {
        #ifdef REMOTE_DBG
        Serial.println("Current audio data not installed");
        #endif
        remdisplay.on();
        remdisplay.setText("INS");
        remdisplay.show();
        delay(500);
        remdisplay.setText("SND");
        remdisplay.show();
        delay(500);
        remdisplay.setText("PCK");
        remdisplay.show();
        delay(500);
        remdisplay.clearBuf();
        remdisplay.show();
    } else {
        showUpd();
    }

    // Set busy to avoid premature bttfn messages
    remBusy++;

    // Initialize BTTF network
    bttfn_setup();
    bttfn_loop();
  
    csf |= CSF_OFF;
    justBootedNow = millis();
    bootFlag = true;

    // Short delay to allow .scan(s) in loop to detect powerswitch 
    // and brake changes in first iteration, and to bridge debounce
    // time for buttons 1-8 if maintained
    now = millis() - now;
    if(now < 60) {
        mydelay(60 - now, true);
    }

    // For maintained switches, do second scan and clear Change flag 
    // so initial position does not trigger an event
    if(initScanBP) {
        butPack.scan();
        for(int i = 0; i < butPack.getPackSize(); i++) {
            if(!buttonPackMomentary[i]) {
                isbutPackKeyChange[i] = false;
            }
        }
    }

    if(useRotEnc) {
        for(int i = 0; i < numadcchannels; i++) {
            if(!rotEnc.getCalibStatus(adcChlIdx[i])) {
                remdisplay.on();
                remdisplay.setText("CAL");
                remdisplay.show();
                mydelay(1000);
                remdisplay.clearBuf();
                remdisplay.show();
                break;
            }
        }
    }

    // Unset busy
    remBusy--;
}

void main_loop()
{
    unsigned long now = millis();

    if(triggerCompleteUpdate) {
        triggerCompleteUpdate = false;
        bttfn_remote_send_combined();
    }

    #ifdef HAVE_PM
    // Scan battery monitor
    if(!(csf & (CSF_TCDINP0|CSF_TT|CSF_CALIBMD))) {
        battWarn = pwrMon.loop();
    }
    #endif
   
    /*
     * "Battery Low" warning
     * If PowerLED is used, it blinks.
     * Else: If Level Meter is used, it is reset to zero; when Fake Power
     *       is off, "BAT" is displayed every 30 seconds.
     * Else: If Fake power is off, "BAT" is displayed every 30 seconds,
     *       Else: Display blinks for 5 seconds every 30 seconds.
     */
    if(battWarn) {
        if(oldBattWarn != battWarn) {
            if(useLvlMtr) {
                bLvLMeter.setState(false);
            }
            battWarnBlinkNow = 0;
            battWarnDispBlink = false;
            battWarnSnd = true;
        }
        oldBattWarn = battWarn;
        if((!(csf & (CSF_TCDINP0|CSF_TT|CSF_CALIBMD|CSF_KEEPCOUNTING))) && !throttlePos && battWarnSnd) {
            append_file("/pwrlow.mp3", PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL, 1.0f);
            battWarnSnd = false;
        }
        if(usePwrLED) {
            if(now - battWarnBlinkNow > 1000) {
                pwrled.setState(!pwrled.getState());
                battWarnBlinkNow = now;
            }
        } else if(!useLvlMtr || (csf & CSF_OFF)) {
            if(csf & CSF_OFF) {
                if((!(csf & CSF_CALIBMD)) && (now - battWarnBlinkNow > 30000)) {
                    remdisplay.setText("BAT");
                    remdisplay.show();
                    remdisplay.on();
                    offDisplayTimer = true;
                    offDisplayNow = now;
                    battWarnBlinkNow = now;
                }
            } else {
                if(!battWarnDispBlink) {
                    if((!battWarnBlinkNow) || (now - battWarnBlinkNow > 30000)) {
                        battWarnBlinkNow = now;
                        remdisplay.blink(true);
                        battWarnDispBlink = !battWarnDispBlink;
                    }
                } else {
                    if(now - battWarnBlinkNow > 5000) {
                        battWarnBlinkNow = now;
                        remdisplay.blink(false);
                        battWarnDispBlink = !battWarnDispBlink;
                    }
                }
            }
        }
    } else if(oldBattWarn) {
        condPLEDaBLvl(!(csf & CSF_OFF), !(csf & CSF_OFF));
        remdisplay.blink(false);
        oldBattWarn = false;
    }

    // Scan power switch
    powerswitch.scan();
    if(isFPBKeyChange) {
        isFPBKeyChange = false;
        powerState = isFPBKeyPressed;
        #ifdef REMOTE_DBG
        if(bootFlag) {
            Serial.printf("Power change detected at boot\n");
        }
        #endif
        if(isFPBKeyPressed) {
            if(csf & CSF_OFF) {
                
                // Fake power on:
                csf &= ~CSF_OFF;

                // power LED and level meter
                condPLEDaBLvl(true, true);

                if(csf & CSF_CALIBMD) {
                    csf &= ~CSF_CALIBMD;    // Cancel calibration
                    loadCalib();            // Restore from storage
                }

                offDisplayTimer = false;

                enow = 0;

                // Re-connect if we're in AP mode but
                // there is a configured WiFi network
                if(!justBootedNow) {
                    wifiOnFakePowerOn(true);
                }
                justBootedNow = 0;

                currSpeedF = 0;
                currSpeed = 0;
                csf &= ~CSF_KEEPCOUNTING;
                triggerTTonThrottle = 0;

                calibIP = true;

                // Re-init brake
                remledStop.setState(true);

                // Display ON
                remdisplay.setBrightness(255);

                // Scan brake switch
                brake.scan();

                play_startup();

                // Scan brake switch again
                brake.scan();
                if(isBrakeKeyChange) {
                    isBrakeKeyChange = false;
                    brakeState = isBrakeKeyPressed;
                    // Do NOT play sound
                }

                remdisplay.blink(false);
                remdisplay.on();
                remdisplay.setSpeed(currSpeedF);
                remdisplay.show();
                doForceDispUpd = false;

                tcdSpeedP0Old = 2000;
                csf &= ~(CSF_TCDINP0|CSF_TCDINP0O|CSF_TCDINP0T);
                remSpdAtP0Start = 0;

                lockThrottle = false;

                #ifdef HAVE_MQTT_MP
                mp_sendStatus();
                #endif

                networkTimeTravel = false;
                doPrepareTT = false;
                doWakeup = false;

                bttfn_remote_send_combined();

                play_file(powerOnSnd, PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL);
            }
        } else {
            if(!(csf & CSF_OFF)) {
              
                // Fake power off:
                csf |= CSF_OFF;

                // Reset here for not using an 
                // old value if P0 starts while
                // we are off
                currSpeedF = 0;
                currSpeed = 0;
                triggerTTonThrottle = 0;

                // power LED and level meter
                condPLEDaBLvl(false, false);

                // Stop musicplayer & audio in general
                mp_stop(true);
                stopAudio();

                remledStop.setState(false);
                cancelBrakeWarning = true;

                csf &= ~(CSF_TT|CSF_INTP0|CSF_TTP0|CSF_TTP1|CSF_TTP2);
                
                offDisplayTimer = false;
                if(displayTCDSMode) {
                    currTCDSpeedOld = -2;   // Trigger speed display update
                }

                remdisplay.off();

                flushDelayedSave();

                bttfn_remote_send_combined();

                if(havePOFFsnd) {
                    play_file(powerOffSnd, PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL);
                }
            }
        }
    } else {
        if(bootFlag) {
            #ifdef REMOTE_DBG
            Serial.printf("no power change at boot detected\n");
            #endif
        
            // Send initial status to TCD
            sendBootStatus = true;
        }
    }

    // Eval flags set in handle_tcd_notification
    if(doPrepareTT) {
        doPrepareTT = false;
        if(!(csf & (CSF_OFF|CSF_TT))) {
            prepareTT();
        }
    }
    if(doWakeup) {
        doWakeup = false;
        if(!(csf & (CSF_OFF|CSF_TT))) {
            wakeup();
        }
    }

    // Scan brake switch
    if(!(csf & CSF_OFF)) {
        brake.scan();
        if(isBrakeKeyChange) {
            isBrakeKeyChange = false;
            brakeState = isBrakeKeyPressed;
            cancelBrakeWarning = !brakeState;
            brakeWarning = false;
            bttfn_remote_send_combined();
            sendBootStatus = false;

            if(!(csf & CSF_TT)) {
                if(brakeState) {
                    play_file(brakeOnSnd, PA_ALLOWSD|PA_DYNVOL);
                } else if(haveBOFFsnd) {
                    play_file(brakeOffSnd, PA_ALLOWSD|PA_DYNVOL);
                }
            }
        }
    }

    // Button A "O.O":
    //    Fake-power on:
    //        If buttonPack is enabled/present:
    //            Short press: BTTFN-wide TT -or- MusicPlayer Previous track (depending on option)
    //            Long press:  MusicPlayer Play/Stop
    //        If buttonPack is disabled/not present: 
    //            Short press: Play "key3"
    //            Long press:  MusicPlayer Play/Stop
    //    Fake-power off:
    //        Short press: Increase volume
    //        Long press: Increase brightness or take over Fake-Power control (depending on option)
    // Button B "RESET":
    //    Fake-power on: 
    //        If buttonPack is enabled/present:
    //            Short press: MusicPlayer Next track
    //            Long press:  Toggle Auto-Throttle -or- MusicPlayer: Toggle shuffle
    //        If buttonPack is disabled/not present: 
    //            Short press: Play "key6"
    //            Long press:  MusicPlayer Next track
    //    Fake-power off:
    //        Short press: Decrease volume
    //        Long press: Decrease brightness or relinquish Fake-Power control (depending on option)
    buttonA.scan();
    if(isbuttonAKeyChange) {
        isbuttonAKeyChange = false;
        if(!(csf & CSF_OFF)) {
            if(!(csf & (CSF_TCDINP0|CSF_TT))) {
                if(useBPack) {
                    if(isbuttonAKeyPressed) {
                        if(ooTT) {
                            brakeWarning = false;
                            if(!triggerTTonThrottle) {
                                // Here we only trigger a stand-alone TT
                                // if we are not connected. If the TCD is
                                // busy, we refuse. (Different to below
                                // because when hitting 88 there is no time
                                // for the TCD to change its busy status
                                // and therefore not chance for an unwanted
                                // dual-tt.)
                                triggerIntTTonThrottle = 0;
                                if(!bttfn_trigger_tt(true)) {
                                    triggerTTonThrottle = 1;
                                    triggerIntTTonThrottle = 1;
                                } else if(tcdIsBusy) {
                                    play_bad();
                                } else {
                                    triggerTTonThrottle = 1;
                                }
                                if(triggerTTonThrottle) {
                                    play_file("/rdy.mp3", PA_INTRMUS|PA_ALLOWSD);
                                }
                            } else if(triggerTTonThrottle == 1) {
                                triggerTTonThrottle = 0;
                                play_bad();
                            }
                        } else {
                            if(haveMusic) {
                                mp_prev(mpActive);
                            } else {
                                play_bad();
                            }
                        }
                    } else if(isbuttonAKeyLongPressed) {
                        if(haveMusic) {
                            if(mpActive) {
                                mp_stop();
                            } else {
                                mp_play();
                            }
                        } else {
                            play_bad();
                        }
                    }
                #ifdef ALLOW_DIS_UB
                } else {
                    if(isbuttonAKeyPressed) {
                        play_key(3);
                    } else if(isbuttonAKeyLongPressed) {
                        if(haveMusic) {
                            if(mpActive) {
                                mp_stop();
                            } else {
                                mp_play();
                            }
                        } else {
                            play_bad();
                        }
                    }
                #endif  // ALLOW_DIS_UB
                }
            }
        } else if(!(csf & CSF_CALIBMD)) {           // When off, but not in calibMode
            if(isbuttonAKeyPressed) {
                if(!useRotEncVol) {
                    // Do not change, just display on first press (within 10 seconds)
                    if(volchgtimer && (millis() - volchgtimer < 10*1000)) {
                        increaseVolume();
                    }
                    displayVolume();
                    offDisplayTimer = true;
                    offDisplayNow = volchgtimer = millisNonZero();
                    playVolChgSound();
                }
            } else if(isbuttonAKeyLongPressed) {
                if(ooresBri) {
                    // Do not change, just display on first press (within 10 seconds)
                    if(brichgtimer && (millis() - brichgtimer < 10*1000)) {
                        increaseBrightness();
                    }
                    displayBrightness();
                    offDisplayTimer = true;
                    offDisplayNow = brichgtimer = millisNonZero();
                } else {
                    powerMaster = true;
                    updateVisMode();
                    triggerSaveVis();
                    bttfn_remote_send_combined();
                    play_file("/pmon.mp3", PA_INTRMUS|PA_ALLOWSD);
                }
            }
        }
    }
    buttonB.scan();
    if(isbuttonBKeyChange) {
        isbuttonBKeyChange = false;
        if(!(csf & CSF_OFF)) {
            if(!(csf & (CSF_TCDINP0|CSF_TT))) {
                if(useBPack) {
                    if(isbuttonBKeyPressed) {
                        if(haveMusic) {
                            mp_next(mpActive);
                        } else {
                            play_bad();
                        }
                    } else if(isbuttonBKeyLongPressed) {
                        if(resAT) {
                            toggleAutoThrottle();
                            play_file(autoThrottle ? "/ok.mp3" : "/cancel.mp3", PA_INTRMUS|PA_ALLOWSD);
                        } else {
                            mp_makeShuffle(!aud_state.mpShuffle);
                            play_file(aud_state.mpShuffle ? "/shufon.mp3" : "/shufoff.mp3", PA_ALLOWSD);
                        }
                    }
                #ifdef ALLOW_DIS_UB
                } else {
                    if(isbuttonBKeyPressed) {
                        play_key(6);
                    } else if(isbuttonBKeyLongPressed) {
                        if(haveMusic) {
                            mp_next(mpActive);
                        } else {
                            play_bad();
                        }
                    }
                #endif  // ALLOW_DIS_UB
                }
            }
        } else if(!(csf & CSF_CALIBMD)) {           // When off, but not in calibMode
            if(isbuttonBKeyPressed) {
                if(!useRotEncVol) {
                    // Do not change, just display on first press (within 10 seconds)
                    if(volchgtimer && (millis() - volchgtimer < 10*1000)) {
                        decreaseVolume();
                    }
                    displayVolume();
                    offDisplayTimer = true;
                    offDisplayNow = volchgtimer = millisNonZero();
                    playVolChgSound();
                }
            } else if(isbuttonBKeyLongPressed) {
                if(ooresBri) {
                    // Do not change, just display on first press (within 10 seconds)
                    if(brichgtimer && (millis() - brichgtimer < 10*1000)) { 
                        decreaseBrightness();
                    }
                    displayBrightness();
                    offDisplayTimer = true;
                    offDisplayNow = brichgtimer = millisNonZero();
                } else {
                    powerMaster = false;
                    updateVisMode();
                    triggerSaveVis();
                    bttfn_remote_send_combined();
                    play_file("/pmoff.mp3", PA_INTRMUS|PA_ALLOWSD);
                }
            }
        }
    }

    // Calibration button:
    //    Fake-power is off: Stick calibration
    //        Long press enters calib mode: Hold until double-beep, release. Display shows "CAL".
    //          If more than one ADC channel is used, the stick and direction to calibrate next is 
    //          shown by "H" or "V"  on the left or right side of the display. Afterwards, the required
    //          stick position is indicated by either top, center or bottom bar for vertical direction, or 
    //          "0" or a bar to the left or right for horizontal.
    //          Put stick in requested position (center, top, bottom, or center, left, right), and 
    //          (briefly) press Calibration.
    //        No calibration as long as there is a battery warning.
    //    Fake-power on:
    //        Short press: Reset speed to 0
    // .      Long press:  First time: Display IP address, subsequently SOC and TTE/TTF alternately
    calib.scan();
    if(calibKeyState & CK_CHG) {
        calibKeyState &= ~CK_CHG;
        if(csf & CSF_OFF) {
            if(battWarn) {
                remdisplay.setText("BAT");
                remdisplay.show();
                remdisplay.on();
                offDisplayTimer = true;
                offDisplayNow = millis();
                calibKeyState = 0;
            } else if(calibKeyState & CK_PRESSED) {
                if(csf & CSF_CALIBMD) {
                    int err = 0;
                    switch(calibState) {
                    case CALIB_CENTER:
                        rotEnc.zeroPos(adcChlIdx[calibChannelIdx], true);
                        remdisplay.setText(adcChlVert[calibChannelIdx] ? " \1" : "I");
                        remdisplay.show();
                        calibState = CALIB_UP;
                        break;
                    case CALIB_UP:
                        if(rotEnc.setMaxStepsUp(adcChlIdx[calibChannelIdx])) {
                            remdisplay.setText(adcChlVert[calibChannelIdx] ? " \4" : "  1");
                            remdisplay.show();
                            calibState = CALIB_DOWN;
                        } else {
                            err = 1;
                        }
                        break;
                    case CALIB_DOWN:
                        if(rotEnc.setMaxStepsDown(adcChlIdx[calibChannelIdx])) {
                            rotEnc.setCalibStatus(adcChlIdx[calibChannelIdx], 1);
                            calibChannelIdx++;
                            if(calibChannelIdx >= numadcchannels) {
                                csf &= ~CSF_CALIBMD;
                                saveCalib();
                                remdisplay.clearBuf();
                                remdisplay.show();
                                remdisplay.off();
                                condPLEDaBLvl(false, false);
                                currTCDSpeedOld = -2;   // force speed display update
                            } else {
                                remdisplay.setText(calibPrompts[adcChlIdx[calibChannelIdx]]);
                                remdisplay.show();
                                delay(2000);
                                remdisplay.setText(adcChlVert[calibChannelIdx] ? " -" : " 0");
                                remdisplay.show();
                                calibState = CALIB_CENTER;
                            }
                        } else {
                            err = 1;
                        }
                        break;
                    }
                    if(err) {
                        remdisplay.setText("ERR");
                        remdisplay.show();
                        offDisplayTimer = true;
                        offDisplayNow = millis();
                        csf &= ~CSF_CALIBMD;
                        condPLEDaBLvl(false, false);
                        loadCalib();  // Restore from storage
                    }
                } else {
                    // Pressed while not in Calib Mode
                    // NIL
                }
            } else if(calibKeyState & CK_LONGPRESSSTART) {
                play_file("/buttonl.mp3", PA_INTRMUS|PA_ALLOWSD);
            } else if(calibKeyState & CK_LONGPRESSEND) {
                if(useRotEnc) {
                    if(!(csf & CSF_CALIBMD)) {
                        csf |= CSF_CALIBMD;
                        offDisplayTimer = false;
                        condPLEDaBLvl(true, true);
                        remdisplay.setText("CAL");
                        remdisplay.show();
                        remdisplay.on();
                        // Stabilize voltage after turning on display, LED, level meter
                        delay(2000);
                        calibChannelIdx = 0;
                        if(numadcchannels > 1) {
                            remdisplay.setText(calibPrompts[adcChlIdx[calibChannelIdx]]);
                            remdisplay.show();
                            delay(2000);
                        }
                        remdisplay.setText(adcChlVert[calibChannelIdx] ? " -" : " 0");
                        remdisplay.show();
                        calibState = CALIB_CENTER;
                    } else {
                        // Long press while in calib mode: Cancel Calibration
                        remdisplay.setText("CAN");
                        remdisplay.show();
                        offDisplayTimer = true;
                        offDisplayNow = millis();
                        csf &= ~CSF_CALIBMD;
                        condPLEDaBLvl(false, false);
                        loadCalib();  // Restore from storage
                    }
                } else {
                    // No rotEnc: No reactiom
                }
            } else if(calibKeyState & CK_ELONGPRESSSTART) {
                play_file("/buttonel.mp3", PA_INTRMUS|PA_ALLOWSD);
            } else if(calibKeyState & CK_ELONGPRESSEND) {
                toggleCarMode();
            }
        } else {
            if(!(csf & (CSF_TCDINP0|CSF_TT))) {
                if(calibKeyState & CK_PRESSED) {
                    if(!throttlePos) {
                        currSpeedF = 0;
                        currSpeed = 0;
                        csf &= ~CSF_KEEPCOUNTING;
                        triggerTTonThrottle = 0;
                        bttfn_remote_send_combined();
                        doForceDispUpd = true;
                    }
                } else if(calibKeyState & CK_LONGPRESSSTART) {
                    play_file("/buttonl.mp3", PA_INTRMUS|PA_ALLOWSD);
                } else if(calibKeyState & CK_LONGPRESSEND) {
                    flushDelayedSave();
                    #ifdef HAVE_PM
                    if(calibIP) {
                        display_ip();
                        if(havePwrMon) calibIP = false;
                    } else {
                        if(display_soc_voltage(dispSOC)) {
                            dispSOC++;
                            if(dispSOC > 1) dispSOC = 0;
                        } else {
                            display_ip();
                        }
                    }
                    #else
                    display_ip();
                    #endif
                    doForceDispUpd = true;
                    triggerTTonThrottle = 0;
                } else if(calibKeyState & CK_ELONGPRESSSTART) {
                    play_file("/buttonel.mp3", PA_INTRMUS|PA_ALLOWSD);
                } else if(calibKeyState & CK_ELONGPRESSEND) {
                    toggleCarMode();
                }
            }
        }
    }

    // Optional button pack: Up to 8 momentary buttons or maintained switches
    if(useBPack) {
        butPack.scan();
        for(int i = 0; i < butPack.getPackSize(); i++) {
            if(isbutPackKeyChange[i]) {
                isbutPackKeyChange[i] = false;
                if(!(csf & CSF_OFF)) {
                    if(!(csf & (CSF_TCDINP0|CSF_TT))) {
                        if(!buttonPackMomentary[i]) {
                            // Maintained: 
                            // If "audio on ON only" checked, play if switched ON, and stop
                            // on OFF if same sound triggered by ON is still playing.
                            // If "audio on ON only" unchecked: Every flip triggers keyX 
                            // playback. A second flip while the same keyX sound is still 
                            // being played, causes a stop.
                            buttonPackActionPress(i, (buttonPackMtOnOnly[i] && !isbutPackKeyPressed[i]));
                        } else {
                            // Momentary: Press triggers keyX, long press keyXl.
                            // A second press/longpress while the same keyX(l) 
                            // sound is still being played, causes a stop.
                            if(isbutPackKeyPressed[i]) {
                                buttonPackActionPress(i, false);
                            } else if(isbutPackKeyLongPressed[i]) {
                                buttonPackActionLongPress(i);
                            }
                        }
                    }
                } else {
                    flushDelayedSave();
                }
            } 
        }
    }

    // CSF_TCDINP0 is set while CSF_TT is still unset
    // CSF_INTP0 is set while CSF_TT is already set

    rotEnc.loop();

    // Scan throttle position
    if(triggerTTonThrottle) {
        throttlePos = rotEnc.updateThrottlePos();
        if(!(csf & (CSF_TCDINP0|CSF_TT|CSF_OFF))) {
            if(triggerTTonThrottle == 1 && throttlePos > 0) {
                if(brakeState) {
                    if(!brakeWarning) {
                        playBrakeWarning();
                        brakeWarning = true;
                    }
                } else {
                    triggerTTonThrottle++;
                    if(triggerIntTTonThrottle) {
                        timeTravel(false, 65535);
                        triggerTTonThrottle = 0;
                    } else {
                        bttfn_trigger_tt(false);
                        triggerTTonThrottleNow = millis();
                    }
                    brakeWarning = false;
                }
            } else if(triggerTTonThrottle > 1) {
                // If bttfn_trigger_tt() didn't lead to P0 or
                // a tt for whatever reason, reset the flag.
                // Might happen due to delay in mutual network 
                // communication on brakeState, tt phases, ...
                if(millis() - triggerTTonThrottleNow > 1000) {
                    triggerTTonThrottle = 0;
                    play_bad();
                }
            }
        }
    } else if(!(csf & (CSF_TCDINP0|CSF_CALIBMD))) {
        throttlePos = rotEnc.updateThrottlePos();
        if((!(csf & CSF_OFF)) && ((!(csf & CSF_TT)) || (csf & CSF_INTP0))) {
            int tas = 0, tidx = 0;

            // CSF_INTP0 is part of the TT sequence
            // so CSF_TT is set. (Unlike CSF_TCDINP0)
            if(csf & CSF_INTP0) {
              
                throttlePos = 100;
                lockThrottle = false;
            
            } else {
            
                if(!throttlePos) {
                    lockThrottle = false;
                }
    
                // Auto throttle
                if(csf & CSF_KEEPCOUNTING) {
                    if(throttlePos < -50) {
                        csf &= ~CSF_KEEPCOUNTING;
                    } else if(oldThrottlePos > 0) {
                        if(throttlePos < oldThrottlePos) {
                            throttlePos = oldThrottlePos;
                        }
                    }
                } else if(autoThrottle) {
                    if(throttlePos > 0 && !oldThrottlePos) csf |= CSF_KEEPCOUNTING;
                }

            }
            
            if(movieMode) {

                if((oldThrottlePos = throttlePos)) {
                    tas = sizeof(strictAccelFacts)/sizeof(strictAccelFacts[0]);
                    tidx = (abs(throttlePos)-1) * tas / 100;
                    accelDelay = strictAccelDelays[currSpeedF / 10] * strictAccelFacts[tidx] / 100;
                    if(throttlePos < 0 && accelDelay < 13) accelDelay = 13;
                    accelStep = throttlePos > 0 ? 1 : strictdecelSteps[tidx];
                } else {
                    accelDelay = doCoast ? ((esp_random() % 30) + 60) : 0;
                }

            } else {
              
                if((oldThrottlePos = throttlePos)) {
                    tas = sizeof(accelDelays)/sizeof(accelDelays[0]);
                    tidx = (abs(throttlePos)-1) * tas / 100;
                    accelDelay = accelDelays[tidx];
                    accelStep = throttlePos > 0 ? accelSteps[tidx] : decelSteps[tidx];
                } else {
                    accelDelay = doCoast ? ((esp_random() % 30) + 55)  : 0;
                }

            }

            if(tidx < tas - 1 || throttlePos >= 0 || currSpeedF) {
                enow = 0;
                etmr = false;
            } else if(!enow && !etmr) {
                enow = millisNonZero();
            }
            if(enow && (millis() - enow > 5000)) {
                enow = 0;
                etmr = true;
                play_file("/tmd.mp3", 0);
            }
           
            if(!lockThrottle) {
                if(millis() - lastSpeedUpd > accelDelay) {
                    int sbf = currSpeedF;
                    int sb  = sbf / 10;
                    if(throttlePos > 0) {
                        if(!(csf & CSF_TUFIRST)) {
                            if(currSpeedF <= throttleUpSoundThreshold) {
                                if(haveThUp) {
                                    play_file(throttleUpSnd, PA_THRUP|PA_INTRMUS|PA_ALLOWSD);
                                } else {
                                    play_throttleup();
                                }
                            }
                            csf |= CSF_TUFIRST;
                        }
                        currSpeedF += accelStep;
                        if(currSpeedF >= 880) {
                            currSpeedF = 880;
                            csf &= ~CSF_KEEPCOUNTING;
                            if(!(csf & CSF_INTP0)) {
                                // Here we trigger a stand-alone TT if the
                                // TCD is busy. See above on why this is
                                // handled differently to tt-on-throttle.
                                if(!bttfn_connected() || tcdIsBusy) {
                                    timeTravel(false, 0, P1_DUR);
                                }
                            } else {
                                TTP0end = true;
                                csf &= ~CSF_INTP0;
                            }
                        }
                    } else if(throttlePos < 0) {
                        currSpeedF -= accelStep;
                        if(currSpeedF < 0) currSpeedF = 0;
                        csf &= ~(CSF_KEEPCOUNTING|CSF_TUFIRST);
                    } else {
                        csf &= ~CSF_TUFIRST;
                        if(doCoast && currSpeedF > 0) {
                            currSpeedF -= max(0, (int)(esp_random() % coastCurve[currSpeedF/10][0]) - coastCurve[currSpeedF/10][1]);
                            if(currSpeedF < 0) currSpeedF = 0;
                        }
                    }
                    if(currSpeedF != sbf) {
                        currSpeed = currSpeedF / 10;
                        if(currSpeed != sb) {
                            bttfn_remote_send_combined();
                            if(throttlePos > 0) {
                                play_click();
                            }
                        }
                        lastSpeedUpd = millis();                
                        remdisplay.setSpeed(currSpeedF);
                        remdisplay.show();
                    }
                }
            }

            // Network-latency-depending display sync is nice'n'all but latency
            // measurement is dead as soon as audio comes into play. (1-2 vs 10-13).
            #ifdef REMOTE_DBG_LAT
            if(bttfnCurrLatency > 10) {
                Serial.printf("latency %d\n", bttfnCurrLatency);
            }
            #endif
        }
        if((csf & CSF_OFF) && (!(csf & CSF_CALIBMD)) && !offDisplayTimer) {
            if(displayTCDSMode) {
                if(tcdCurrSpeed != currTCDSpeedOld) {
                    remdisplay.on();
                    remdisplay.setSpeed(tcdCurrSpeed * 10);
                    remdisplay.show();
                    currTCDSpeedOld = tcdCurrSpeed;
                }
            } else {
                offDisplayTimer = true;
                offDisplayNow = millis() - 1001;
            }
        }
    }

    // If the TCD is in P0, we follow its speed.
    // P0 is independent of CSF_TT; CSF_TT will be set
    // when the TCD triggers a bttfn TT (which usually
    // happens at some point towards the end of P0)
    if(csf & CSF_TCDINP0) {
        unsigned long now = millis();
        if((tcdSpeedP0 != tcdSpeedP0Old) || (!(csf & CSF_TCDINP0O))) {
            if(!(csf & CSF_TCDINP0O)) {
                triggerTTonThrottle = 0;
                csf |= (CSF_TCDINP0O|CSF_TCDINP0T);
                tcdClickNow = 0;
                remSpdAtP0Start = currSpeedF / 10;
                #ifdef REMOTE_DBG
                Serial.printf("Switching to P0\n");
                #endif
            }
            tcdInP0now = now;
            if(!(csf & CSF_OFF)) {
                if(tcdSpeedP0 > remSpdAtP0Start) {  // yes, ">". First sound (tu/click) should play at first actual increase.
                    currSpeed = tcdSpeedP0;
                    currSpeedF = tcdSpeedP0 * 10;
                    if(!tcdIsInP0stalled) {
                        if((csf & CSF_TCDINP0T) && (tcdSpeedP0 <= throttleUpSoundThresholdP0)) {
                            csf &= ~CSF_TCDINP0T;
                            if(haveThUp) {
                                play_file(throttleUpSnd, PA_THRUP|PA_INTRMUS|PA_ALLOWSD);
                            } else {
                                play_throttleup();
                            }
                        } else if(!tcdClickNow || now - tcdClickNow > 25) {
                            tcdClickNow = now;
                            play_click();
                        } else {
                            csf &= ~CSF_TCDINP0T;
                        }
                    } else {
                        // During stall (TCD: timetravelP0Delay > 0, at the beginning), don't 
                        // change the displayed speed (which requires fetching the currently
                        // displayed fraction)
                        currSpeedF += remdisplay.getSpeedPostDot();
                    }
                    remdisplay.on();
                    remdisplay.setSpeed(currSpeedF);
                    remdisplay.show();
                }
                tcdSpeedP0Old = tcdSpeedP0;
                tcdSpdChgNow = now;
                tcdSpdFake100 = 0;
            }
        } else if(!(csf & CSF_OFF)) {
            // Fake .1s
            if(tcdSpeedP0 >= remSpdAtP0Start) {   // yes, ">=". Start "counting" right at the beginning.
                if(!tcdIsInP0stalled && (now - tcdSpdChgNow > accelDelays[4])) {
                    tcdSpdChgNow = now;
                    if(tcdSpdFake100 < 9) tcdSpdFake100++;
                    else                  tcdSpdFake100 = 1;
                    currSpeed = tcdSpeedP0;
                    currSpeedF = (tcdSpeedP0 * 10) + tcdSpdFake100;
                    remdisplay.on();
                    remdisplay.setSpeed(currSpeedF);
                    remdisplay.show();
                }
            }
        }
        if(now - tcdInP0now > 10*1000) {
            #ifdef REMOTE_DBG
            Serial.printf("Ending P0: delay %ums (limit 10000)\n", now - tcdInP0now);
            #endif
            csf &= ~CSF_TCDINP0;
            doForceDispUpd = true;
            triggerTTonThrottle = 0;
        }
    } else if(csf & CSF_TCDINP0O) {
        tcdSpeedP0Old = 2000;
        csf &= ~(CSF_TCDINP0O|CSF_TCDINP0T);
        doForceDispUpd = true;
        triggerTTonThrottle = 0;
        #ifdef REMOTE_DBG
        Serial.printf("P0 is off\n");
        #endif
    }
    
    if((!(csf & (CSF_TCDINP0|CSF_TT|CSF_OFF))) && doForceDispUpd) {
        doForceDispUpd = false;
        remdisplay.setSpeed(currSpeedF);
        remdisplay.show();
    }

    if(justBootedNow && (millis() - justBootedNow > 10*1000)) {
        justBootedNow = 0;
    }

    if((csf & CSF_OFF) && offDisplayTimer && (millis() - offDisplayNow > 1000)) {
        offDisplayTimer = false;
        remdisplay.off();
        currTCDSpeedOld = -2;   // force speed display update
    }

    // Execute remote commands
    // No commands in calibMode, during a TT (or P0), and when acceleration is running
    // CSF_OFF checked for each individually
    if((!(csf & (CSF_TCDINP0|CSF_TT|CSF_CALIBMD|CSF_KEEPCOUNTING))) && !throttlePos) {
        execute_remote_command();
    }

    // TT triggered?
    if(networkTimeTravel) {
        networkTimeTravel = false;
        if(!(csf & (CSF_OFF|CSF_TT))) {
            if(!networkAbort) {
                timeTravel(true, networkLead, networkP1);
            }
        }
    }

    now = millis();
    
    // TT sequence logic: TT is mutually exclusive with stuff below
    
    if(csf & CSF_TT) {

        if(csf & CSF_TTP0) {   // Acceleration - runs for P0duration ms

            if(extTT && !networkAbort && (now - TTstart < P0duration)) {

                // P0 is handled through (csf & CSF_TCDINP0) mode; this block
                // might not even be executed if the TCD calls TT() with
                // a networkLead of 0.
                
            } else if(!extTT && !TTP0end && (now - TTstart < P0duration)) {

                if(!TTFlag && !triggerP1NoLead && currSpeedF > triggerP1) {
                    play_file("/travelstart.mp3", PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL, TT_SOUND_FACT);
                    #ifdef HAVE_MQTT
                    mqtt_publish_custom(MQTT_SA_TT);
                    #endif
                    TTFlag = true;
                }

            } else {

                if(triggerP1NoLead) {
                    play_file("/travelstart2.mp3", PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL, TT_SOUND_FACT);
                    #ifdef HAVE_MQTT
                    mqtt_publish_custom(MQTT_SA_TT);
                    #endif
                }

                csf &= ~(CSF_TCDINP0|CSF_INTP0|CSF_TTP0);

                if(networkAbort) {

                    // If we were aborted during P0, we skip P1
                    csf |= CSF_TTP2;
                    P1duration = P2_ALARM_DELAY;
                    
                } else {

                    csf |= CSF_TTP1;

                    remdisplay.setText("88.0");
                    remdisplay.show();
                    remdisplay.on();
                }
                
                TTFlag = false;
                TTstart = now;

            }
        }

        if(csf & CSF_TTP1) {   // Peak/"time tunnel" 

            if(extTT) {         // external TT: ends with "REENTRY" or "ABORT" (or a long timeout)

                if(!networkReentry && !networkAbort && (now - TTstart < P1_maxtimeout)) {
                    
                    // Display "." at half of P1
            
                    if(!TTFlag && (now - TTstart > P1duration / 2)) {
    
                        showDot();
    
                        // Reset speed to 0, so TCD counts down
                        currSpeedF = 0;
                        currSpeed = 0;
                        bttfn_remote_send_combined();
                      
                        TTFlag = true;
                    }
                    
                } else {

                    // If Reentry or Abort came early, do it here:
                    if(!TTFlag) {
                        showDot();
    
                        // Reset speed to 0, so TCD counts down
                        currSpeedF = 0;
                        currSpeed = 0;
                        bttfn_remote_send_combined();
                    }

                    csf &= ~CSF_TTP1;
                    csf |= CSF_TTP2; 
    
                    TTstart = now;
                    TTFlag = false;

                    P1duration = P2_ALARM_DELAY;

                }
              
            } else {            // stand alone: runs for P1duration ms

                if(now - TTstart < P1duration) {

                    if(!TTFlag && (now - TTstart > P1duration / 2)) {
    
                        showDot();
    
                        // Reset speed to 0, so TCD counts down if it
                        // for some reason is connected despite we are
                        // running a stand-alone TT
                        currSpeedF = 0;
                        currSpeed = 0;
                        bttfn_remote_send_combined();
                      
                        TTFlag = true;
                    }
                  
                } else {

                    csf &= ~CSF_TTP1;
                    csf |= CSF_TTP2; 

                    //if(playTTsounds) {
                        play_file("/timetravel.mp3", PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL);
                    //}

                    #ifdef HAVE_MQTT
                    mqtt_publish_custom(MQTT_SA_RE);
                    #endif
    
                    TTstart = now;
                    TTFlag = false;

                    P1duration = P2_ALARM_DLY_SA;
                  
                }

            }

        }

        if(csf & CSF_TTP2) {   // Reentry - up to us

            if(TTFlag || networkAbort) {
            
                // Lock accel until stick is in zero-pos
                lockThrottle = true;

                doForceDispUpd = true;

                triggerTTonThrottle = 0;

                csf &= ~(CSF_TT|CSF_TTP2|CSF_KEEPCOUNTING);

            } else if(now - TTstart > P1duration) {
              
                play_file("/reentry.mp3", PA_INTRMUS|PA_ALLOWSD);
                TTFlag = true;

            }
            
        }

    } else {    // No TT currently

        if(networkAlarm && (!(csf & (CSF_TCDINP0|CSF_CALIBMD|CSF_KEEPCOUNTING))) && !throttlePos) {

            networkAlarm = false;

            if(evalBool(settings.playALsnd) > 0) {
                play_file("/alarm.mp3", PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL);
            }
        
        } 
        
    }

    now = millis();

    // This serves as our KEEP_ALIVE
    if((now - lastCommandSent > 10*1000) || forceUpdate) {
        bttfn_remote_send_combined();
        forceUpdate = false;
    }

    // If network is interrupted, return to stand-alone
    if(useBTTFN) {
        if( !bttfnDataNotEnabled &&
            ((lastBTTFNpacket && (now - lastBTTFNpacket > 30*1000)) ||
             (!BTTFNBootTO && !lastBTTFNpacket && (now - powerupMillis > 60*1000))) ) {
            lastBTTFNpacket = 0;
            BTTFNstartPolling = millis();
            BTTFNstopGrowInt = false;
            BTTFNBootTO = true;
            tcdCurrSpeed = -1;
            stop_seg(0); // Stop dialog segment
            pdsNow = 0;
            // P0 expires automatically
        }
    }

    if(adcchannels) {
        if(adcchannels & 4) gimbals[0] = rotEnc.getGimbalPos(1);
        if(adcchannels & 2) gimbals[1] = rotEnc.getGimbalPos(2);
        if(adcchannels & 1) gimbals[2] = rotEnc.getGimbalPos(3);
    }

    // Poll RotEnv for volume. Don't in calibmode, P0 or during acceleration
    #ifdef HAVE_VOL_ROTENC
    if((!(csf & (CSF_TCDINP0|CSF_CALIBMD|CSF_KEEPCOUNTING))) && !throttlePos && useRotEncVol) {
        int oldVol = aud_state.curVolume;
        aud_state.curVolume = rotEncVol->updateVolume(aud_state.curVolume, false);
        if(oldVol != aud_state.curVolume) {
            volchgnow = milliNonZero();
            storeCurVolume();
            playVolChgSound();
        }
    }
    #endif

    if((!(csf & (CSF_TCDINP0|CSF_TT|CSF_CALIBMD|CSF_KEEPCOUNTING))) && !throttlePos) {
        // Save on-the-fly settings 8/5 seconds after last change
        now = millis();
        if(brichgnow && (now - brichgnow > 8000)) {
            brichgnow = 0;
            saveBrightness();
        }
        if(volchgnow && (now - volchgnow > 8000)) {
            volchgnow = 0;
            saveCurVolume();
        }
        if(vischgnow && (now - vischgnow > 5000)) {
            vischgnow = 0;
            saveVis();
        }
        if(mmtcdschgnow && (now - mmtcdschgnow > 5000)) {
            mmtcdschgnow = 0;
            saveMMandTCDS();
        }
    }

    if(pdsNow) {
        pdsNow = 0;
        if((!(csf & (CSF_OFF|CSF_TCDINP0|CSF_TT|CSF_CALIBMD|CSF_KEEPCOUNTING))) && !throttlePos) {
            if(!pdsSeg[0]) {
                stop_seg(pdsSeg[1]);
            } else {
                uint32_t f = (pdsSeg[0] & 0x0100) ? PA_LOOP : 0;
                float   vf = (float)((uint16_t)pdsSeg[0] >> 9) / 100.0f;
                pdsSeg[0] &= 0x00ff;
                play_file((const char *)pdsSeg, f|PA_DCSEGS|PA_DIAGVOL|PA_INTRMUS, vf);
            }
        }
    }

    if(bootFlag) {
        bootFlag = false;
        if(sendBootStatus) {
            bttfn_remote_send_combined();
            sendBootStatus = false;
        }
    }
}

void flushDelayedSave()
{
    if(brichgnow) {
        brichgnow = 0;
        saveBrightness();
    }
    if(volchgnow) {
        volchgnow = 0;
        saveCurVolume();
    }
    if(vischgnow) {
        vischgnow = 0;
        saveVis();
    }
    if(mmtcdschgnow) {
        mmtcdschgnow = 0;
        saveMMandTCDS();
    }
}

void volWasChanged(bool actualVol)
{
    #ifdef HAVE_VOL_ROTENC
    re_vol_reset();
    #endif
    #ifdef HAVE_MQTT_MP
    if(actualVol) mp_sendStatus();
    #endif
    volchgnow = millisNonZero();
    storeCurVolume();
}

static void chgVolume(int d)
{
    int nv = aud_state.curVolume + d;

    if(nv < 0 || nv > VOL_LEVELS - 1)
        nv = aud_state.curVolume;

    if(aud_state.curVolume != nv) {
        aud_state.curVolume = nv;
        volWasChanged();
    }
}

static void increaseVolume()
{
    chgVolume(1);
}

static void decreaseVolume()
{
    chgVolume(-1);
}

void playVolChgSound()
{
    if((csf & CSF_OFF) || ((!(csf & (CSF_TT|CSF_TCDINP0|CSF_CALIBMD|CSF_KEEPCOUNTING))) && !throttlePos)) {
        if(audioFreeExpVolChg()) {
            play_file("/volchg.mp3", PA_VOLCHG|PA_ALLOWSD);
        }
    }
}

static void play_dvolchg()
{
    const int16_t segs[2] = { 1, 30 };

    mp_stop(true);
    stopAudio();
                
    play_file((const char *)segs, PA_DCSEGS|PA_DIAGVOL|PA_VOLCHG);
}

static void displayVolume()
{
    char buf[8];
    sprintf(buf, "%3d", aud_state.curVolume);
    remdisplay.setText(buf);
    remdisplay.show();
    remdisplay.on();
}

static void changeBrightness(int d)
{
    int b = (int)remdisplay.getBrightness();
    
    b += d;
    if(b < 0) b = 0;
    else if(b > 15) b = 15;
    
    remdisplay.setBrightness(b);
    brichgnow = millisNonZero();
    storeBrightness();
}

static void increaseBrightness()
{
    changeBrightness(1);
}

static void decreaseBrightness()
{
    changeBrightness(-1);
}

static void displayBrightness()
{
    char buf[8];
    sprintf(buf, "%3d", remdisplay.getBrightness());
    remdisplay.setText(buf);
    remdisplay.show();
    remdisplay.on();
}

static void disectVisMode()
{
    autoThrottle   = !!(visMode & (1<<VISB_AT));
    doCoast        = !!(visMode & (1<<VISB_COAST));
    powerMaster    = !!(visMode & (1<<VISB_PWRM));
}

void disectOldVisMode()
{
    movieMode       = !!(visMode & (1<<VISB_MOV_MD));
    displayTCDSMode = !!(visMode & (1<<VISB_DTCDS));
    disectVisMode();
}

void updateVisMode()
{
    visMode = 0;
    if(autoThrottle) visMode |= (1<<VISB_AT);
    if(doCoast)      visMode |= (1<<VISB_COAST);
    if(powerMaster)  visMode |= (1<<VISB_PWRM);
}

static void triggerSaveVis()
{
    vischgnow = millisNonZero();
    storeVis();
    updateConfigPortalVisValues();
}

void setAutoThrottle(bool isOn)
{
    autoThrottle = isOn;
    updateVisMode();
    triggerSaveVis();
}

static void toggleAutoThrottle()
{
    setAutoThrottle(!autoThrottle);
}

void setCoast(bool isOn)
{
    doCoast = isOn;
    updateVisMode();
    triggerSaveVis();
}

static void toggleCoast()
{
    setCoast(!doCoast);
}

static void togglePwrMst()
{
    powerMaster = !powerMaster;
    updateVisMode();
    triggerSaveVis();

    bttfn_remote_send_combined();
}

void setMovieMode(bool isOn)
{
    if(movieMode != isOn) {
        movieMode = isOn;
        storeMovieMode();
        mmtcdschgnow = millisNonZero();
        updateConfigPortalVis2Values();
    }
}

static void toggleMovieMode()
{
    setMovieMode(!movieMode);
}

void setDisplayTCDS(bool isOn)
{
    if(displayTCDSMode != isOn) {
        displayTCDSMode = isOn;
        storeMovieMode();
        mmtcdschgnow = millisNonZero();
        updateConfigPortalVis2Values();

        if(csf & CSF_OFF) {
            if(displayTCDSMode) {
                // force speed display update
                currTCDSpeedOld = -2;   
            }
            // Info only important for TCD while
            // we're off. Can wait otherwise.
            // (Used to determine time travel
            // sequence type [withspeedo])
            forceUpdate = true;    
        }
    }
}
static void toggleDisplayTCDS()
{
    setDisplayTCDS(!displayTCDSMode);
}

static void condPLEDaBLvl(bool sLED, bool sLvl)
{
    if(!battWarn) {
        if(pwrLEDonFP) {
            pwrled.setState(sLED);
        }
        if(LvLMtronFP) {
            bLvLMeter.setState(sLvl);
        }
    }
}

static void toggleCarMode()
{
    bool ocm = carMode;
    carMode = !carMode;
    if(!*settings.cm_ssid) carMode = false;
    if(ocm != carMode) {
        cmChanged();
    }
}

static void cmChanged()
{
    saveCarMode();
    remdisplay.setText("CAR");
    remdisplay.show();
    remdisplay.on();
    delay(500);
    remdisplay.setText(carMode ? "ON " : "OFF");
    remdisplay.show();
    delay(500);
    prepareReboot();
    delay(1000);
    esp_restart();
}

/*
 * Time travel
 * 
 */

static void timeTravel(bool networkTriggered, uint16_t P0Dur, uint16_t P1Dur)
{
    if(csf & CSF_TT)
        return;

    flushDelayedSave();
        
    csf |= (CSF_TT|CSF_TTP0); // phase 0
    csf &= ~CSF_INTP0;

    TTP0end = false;
    TTFlag = false;

    extTT = networkTriggered;
    triggerP1NoLead = false;
    
    P0duration = P0Dur;
    P1duration = P1Dur;

    // All props stop the musicplayer on TT
    // (regardless of whether they are playing sound immediately or not)
    mp_stop();

    TTstart = millis();

    if(!extTT) {

        // Stand-alone TT:
        // Either count-up (P0Dur = 65536) or triggered at 88 (P0Dur = 0)
        // Count-up: P0 ends with TTP0end flag
        // Immediate: P0 is 0, we jump over P0
      
        if(P0Dur) {
            
            csf |= CSF_INTP0;

            if(movieMode) {
                triggerP1 = P1_START_SPD_M;
                if(currSpeedF > triggerP1) {
                    triggerP1NoLead = true;
                }
            } else {
                triggerP1 = P1_START_SPD_L;
                if(currSpeedF > triggerP1) {
                    triggerP1NoLead = true;
                }
            }

        } else {

            // P0Dur is zero, play sound here (as P0 is practically jumped over)
            play_file("/travelstart2.mp3", PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL, TT_SOUND_FACT);
            #ifdef HAVE_MQTT
            mqtt_publish_custom(MQTT_SA_TT);
            #endif
            
        }
        
    }

    P1_maxtimeout = P1Dur + 3000;

    enow = 0;

    #ifdef REMOTE_DBG
    Serial.printf("P0 duration is %d, P1 %d\n", P0duration, P1duration);
    #endif
}

static void showDot()
{
    // Only for time travel sequ
    remdisplay.setText("  .");
    remdisplay.show();
    remdisplay.on();
}

/*
 * Show special signals
 */

void showWaitSequence()
{
    remdisplay.setText("\78\7");
    remdisplay.show();
}

void endWaitSequence()
{
    remdisplay.clearBuf();
    remdisplay.show();
    doForceDispUpd = true;
}

void doUploadSpinner(int doStart, int progress)
{
    unsigned long now = millis();
    char spinner[] = "\78\7";
    char prog[4];
    char *sp = spinner;

    if(doStart) {
        uploadSpinner = 0;
    } else {
        if(now - lastSpinner < 500) return;
        spinner[1] = 10 + uploadSpinner;
        uploadSpinner++; 
        uploadSpinner &= 3;
        if(progress >= 0 && progress <= 99) {
            prog[0] = (progress / 10) + '0';
            prog[1] = (progress % 10) + '0';
            prog[2] = '&';
            prog[3] = 0;
            sp = prog;
        }
    }
    lastSpinner = now;
    remdisplay.setText(sp);
    remdisplay.show();
}

void showCopyError()
{
    remdisplay.setText("ERR");
    remdisplay.show();
    doForceDispUpd = true;
}

void showNumber(int num)
{
    char buf[8];
    sprintf(buf, "%3d", num);
    remdisplay.setText(buf);
    remdisplay.show();
    doForceDispUpd = true;
}

static void showUpd()
{
    if(showUpdAvail && updateAvailable()) {
        remdisplay.on();
        remdisplay.setText("UPD");
        remdisplay.show();
        delay(500);
        remdisplay.clearBuf();
        remdisplay.show();
    }
}

static void prepareTT()
{
    // Stop dialog segment
    stop_seg(0);

    doPrepareTT = false;
}

// Wakeup: Sent by TCD upon entering dest date,
// return from tt, triggering delayed tt via ETT
// and when the Remote becomes speedmaster.
static void wakeup()
{
    // We do nothing here.
    doWakeup = false;
}

static void execute_remote_command()
{
    uint32_t command = commandQueue[oCmdIdx];
    bool     injected = false;

    // No command execution during timed sequences
    // (Checked by caller)

    if(!command)
        return;

    commandQueue[oCmdIdx] = 0;
    oCmdIdx++;
    oCmdIdx &= 0x0f;

    if(command & 0x80000000) {
        injected = true;
        command &= ~0x80000000;
        // Allow user to directly use TCD code
        if(command >= 7000 && command <= 7999) {
            command -= 7000;
        } else if(command >= 7000000 && command <= 7999999) {
            command -= 7000000;
        }
        if(!command) return;
    }

    #ifdef REMOTE_DBG
    Serial.printf("command %d\n", command);
    #endif

    if(command < 10) {                                // 700x

        // All here only when we're on
        if(csf & CSF_OFF)
            return;

        switch(command) {
        case 1:                                       // 7001: play "key1.mp3"
            play_key(1);
            break;
        case 2:                                       // 7002: Prev track
            if(haveMusic) {
                mp_prev(mpActive);                    
            }
            break;
        case 3:                                       // 7003: play "key3.mp3"
            play_key(3);
            break;
        case 4:                                       // 7004: play "key4.mp3"
            play_key(4);
            break;
        case 5:                                       // 7005: Play/stop
            if(haveMusic) {
                if(mpActive) {
                    mp_stop();
                } else {
                    mp_play();
                }
            }
            break;
        case 6:                                       // 7006: Play "key6.mp3"
            play_key(6);
            break;
        case 7:                                       // 7007: play "key7.mp3"
            play_key(7);
            break;
        case 8:                                       // 7008: Next track
            if(haveMusic) {
                mp_next(mpActive);
            }
            break;
        case 9:                                       // 7009: play "key9.mp3"
            play_key(9);
            break;
        }
      
    } else if(command < 100) {                        // 70xx

        // All here allowed when we're off

        switch(command) {
        case 60:                                      // 7060  enable/disable Movie-like accel
            toggleMovieMode();
            break;
        case 61:                                      // 7061  enable/disable "display TCD speed while fake-off"
            toggleDisplayTCDS();
            break;
        case 62:                                      // 7062  enable/disable autoThrottle
            toggleAutoThrottle();
            break;
        case 63:                                      // 7063  enable/disable coasting
            toggleCoast();
            break;
        case 90:                                      // 7090: Display IP address
            flushDelayedSave();
            remdisplay.on();
            display_ip();
            if(!(csf & CSF_OFF)) {
                doForceDispUpd = true;
            } else {
                remdisplay.off();
                // force speed display update
                currTCDSpeedOld = -2;   
            }
            break;
        case 91:                                      // 7091: Display battery SOC
        case 92:                                      // 7092: Display battery TTE
        case 93:                                      // 7093: Display battery voltage
            #ifdef HAVE_PM
            if(havePwrMon) {
                flushDelayedSave();
                if(display_soc_voltage(command - 91)) {
                    if(!(csf & CSF_OFF)) {
                        doForceDispUpd = true;
                    } else {
                        remdisplay.off();
                        // force speed display update
                        currTCDSpeedOld = -2;   
                    }
                }
            }
            #endif
            break;
        case 96:                                      // 7096: Toggle "Remote is power master"
            togglePwrMst();
            break;
        default:
            if(command >= 50 && command <= 59) {      // 7050-7059: Set music folder number
                if(haveSD) {
                    switchMusicFolder((uint8_t)command - 50);
                }
            }
            
        }
        
    } else if (command < 1000) {                      // 7xxx

        if(command >= 300 && command <= 399) {

            // Allowed while off

            command -= 300;                           // 7300-7320/7399: Set volume level
            if(command <= VOL_LEVELS - 1) {
                if(aud_state.curVolume != command) {
                    aud_state.curVolume = command;
                    volWasChanged();
                }
                playVolChgSound();
            } else if(command == 50 || command == 51) { // 7350/7351: Disable/enable acceleration click sound
                playClicks = (command == 51);
            }

        } else if(command >= 800 && command <= (800 + VOL_LEVELS - 1)) {

            // Allowed while off

            command -= 800;                             // 7800-7820: Set dialog volume level
            if(dialogVol != command) {
                dialogVol = command;
                volWasChanged(false);
            }
            if(dialogVol > 0) play_dvolchg();

        } else if(command >= 400 && command <= 415) {

            // Allowed while off
            
            command -= 400;                           // 7400-7415: Set brightness
            remdisplay.setBrightness(command);
            brichgnow = millisNonZero();
            storeBrightness();

        } else if(command >= 501 && command <= 519) {

            if(csf & CSF_OFF)
                return;

            if(command >= 501 && command <= 509) {    // 7501-7509/7511-7519 play keyX / keyXL
                play_key(command - 500, false);
            } else if(command >= 511 && command <= 519) {
                play_key(command - 510, true);
            }

        } else {

            // All here only when we're on
            if(csf & CSF_OFF)
                return;

            switch(command) {
            case 222:                                 // 7222/7555 Disable/enable shuffle
            case 555:
                mp_makeShuffle((command == 555));
                break;
            case 888:                                 // 7888 go to track #0
                if(haveMusic) {
                    mp_gotonum(0, true);
                }
                break;
            case 990:                                 // 7990/7991: Disable/enable car mode
            case 991:
                if(!injected) {
                    bool ocm = carMode;          
                    if(command == 991) {
                        if(*settings.cm_ssid) carMode = true;
                    } else {
                        carMode = false;
                    }
                    if(ocm != carMode) {
                        cmChanged();
                    }
                }
                break;
            }
        }

    } else if(command < 10000) {                      // MQTT/DB/internal commands

        if(!injected) {
        
            command -= 1000;
            
            switch(command) {
            case 1:
                if(csf & CSF_OFF) return;
                stop_key();
                break;
            case 2:
            case 3:
                setAutoThrottle((command == 2));
                break;
            case 4:
            case 5:
                setCoast((command == 4));
                break;
            case 6:
            case 7:
                setMovieMode((command == 6));
                break;
            case 8:
            case 9:
                setDisplayTCDS((command == 8));
                break;
            case 12:
                if(csf & CSF_OFF) return;
                if(haveMusic) mp_play();
                break;
            case 13:
                if(csf & CSF_OFF) return;
                if(haveMusic && mpActive) {
                    mp_stop();
                }
                break;
            case 14:
                if(csf & CSF_OFF) return;
                if(haveMusic) mp_next(mpActive);
                break;
            case 15:
                if(csf & CSF_OFF) return;
                if(haveMusic) mp_prev(mpActive);
                break;
            case 18:
                increaseVolume();
                playVolChgSound();
                break;
            case 19:
                decreaseVolume();
                playVolChgSound();
                break;
            case 22:
                #ifdef HAVE_MQTT_MP
                mp_sendStatus(1);
                #endif
                break;
            // Internal commands
            case 900:
                if((millis() - brakeWarningNow < 2000) && !cancelBrakeWarning) {
                    playBrakeWarning();
                }
                break;
            }

        }
        
    } else {

        bool temp = true;
        
        switch(command) {
        case 53280:                               // 7053280: Disable "update available" signal at boot
            temp = false;
            // fall through
        case 53281:                               // 7053281: Enable "update available" signal at boot
            showUpdAvail = temp;
            saveUpdAvail();
            updateConfigPortalUpdValues();
            break;
        case 64738:                               // 7064738: reboot
            if(!injected) {
                bttfn_remote_unregister();
                prepareReboot();
                delay(1000);
                esp_restart();
            }
            break;
        default:                                  // 7888xxx: goto track #xxx
            if((command / 1000) == 888) {
                if(!(csf & CSF_OFF)) {
                    int num = command - 888000;
                    num = mp_gotonum(num, true);
                }
            }
            break;
        }

    }
}

static void display_ip()
{
    uint8_t a[4];
    char buf[8];

    remdisplay.blink(false);
    remdisplay.setText("IP");
    remdisplay.show();

    blockScan++;

    mydelay(500, true);

    wifi_getIP(a[0], a[1], a[2], a[3]);

    for(int i = 0; i < 4; i++) {
        sprintf(buf, "%3d%s", a[i], (i < 3) ? "." : "");
        remdisplay.setText(buf);
        remdisplay.show();
        mydelay(1000, true);
    }
    
    remdisplay.clearBuf();
    remdisplay.show();
    mydelay(500, true);

    blockScan--;
}

#ifdef HAVE_PM
static bool display_soc_voltage(int type, bool displayAndReturn)
{
    char buf[8];
    uint16_t tte;
    bool blink = false;

    if(havePwrMon) {
        remdisplay.on();
        switch(type) {
        case 0:
            if(!pwrMon._haveSOC) {
                if(!pwrMon.readSOC())
                    return false;
            }
            if(pwrMon._soc >= 100) {
                buf[0] = 'F';
                buf[1] = 'U';
                buf[2] = 'L';
                buf[3] = 0;
            } else {
                sprintf(buf, "%2d&", pwrMon._soc);
            }
            break;
        case 1:
            if(!pwrMon._haveTTE) {
                if(!pwrMon.readTimeToEmpty())
                    return false;
            }
            tte = pwrMon._tte;
            if(!tte || tte == 0xffff) {
                buf[0] = '-';
                buf[1] = '-';
                buf[2] = '-';
                buf[3] = 0;
            } else {
                if(tte > 999) tte = 999;
                sprintf(buf, "%3d", tte);
            }
            if(pwrMon._haveCharging) {
                blink = pwrMon._charging;
            }
            break;
        default:
            if(!pwrMon._haveVolt) {
                if(!pwrMon.readVoltage())
                    return false;
            }
            sprintf(buf, "%4.1f", pwrMon._voltage);
            break;
        }
        #ifdef REMOTE_DBG
        Serial.printf("[%s]\n", buf);
        #endif
        remdisplay.setText(buf);
        remdisplay.show();
        remdisplay.blink(blink);
        if(displayAndReturn) return true;
        blockScan++;
        mydelay(2000, true);
        remdisplay.clearBuf();
        remdisplay.show();
        if(blink) remdisplay.blink(false);
        mydelay(500, true);
        blockScan--;
        return true;
    }
    return false;
}
#endif

static void wifiOnFakePowerOn(bool showWait)
{
    bool wifiblocks = false;

    if(wifiNeedReConnect(wifiblocks)) {
        if(wifiblocks && showWait) {
            showWaitSequence();
            remdisplay.on();
        }
        // Enable WiFi
        wifiOn(0);
        if(wifiblocks && showWait) {
            endWaitSequence();
        }
    }
}

static void play_startup()
{
    blockScan++;
    remdisplay.setSpeed(0);
    remdisplay.show();
    remdisplay.on();

    mydelay(200, true);
    
    for(int i = 10; i <= 110; i+=10) {
        remdisplay.setSpeed(i);
        remdisplay.show();
        mydelay(80, true);
    }

    remdisplay.setSpeed(0);
    remdisplay.show();
    blockScan--;
}

static void playBrakeWarning()
{
    if(brakecnt <= 3) {
        brakeRem[7] = brakecnt + '1';
        brakecnt++;
    } else {
        char t;
        do {
            t = (char)(esp_random() % 4) + '1';
        } while(t == brakeRem[7]);
        brakeRem[7] = t;
    }
    play_file(brakeRem, PA_NOINTR|PA_INTRMUS|PA_ALLOWSD|PA_DYNVOL);
}

void allOff()
{
    remdisplay.off();
    remledStop.setState(false);
}

void prepareReboot()
{
    remBusy = 1;
    mp_stop(true);
    stopAudio();

    wifiMDNSGoodBye();

    allOff();

    pwrled.setState(false);
    bLvLMeter.setState(false);
        
    flushDelayedSave();
   
    delay(500);
    unmount_fs();
    delay(100);
}

static bool switchMusicFolder(uint8_t nmf, bool isSetup)
{
    bool waitShown = false;

    if(nmf > 9) return false;

    if((musFolderNum != nmf) || isSetup) {

        remBusy++;
        blockScan++;
        
        if(!isSetup) {
            musFolderNum = nmf;
            // Initializing the MP can take a while;
            // need to stop all audio before calling
            // mp_init()
            mp_stop(true);
            stopAudio();
        }
        if(haveSD) {
            if(mp_checkForFolder(musFolderNum) == -1) {
                flushDelayedSave();
                showWaitSequence();
                waitShown = true;
                play_file("/renaming.mp3", PA_INTRMUS|PA_ALLOWSD);
                waitAudioDone(true);
            }
        }
        if(!isSetup) {
            saveMusFoldNum();
        }
        mp_init(isSetup);
        if(waitShown) {
            endWaitSequence();
        }

        remBusy--;
        blockScan--;
    }

    return waitShown;
}

void waitAudioDone(bool withBTTFN)
{
    int timeout = 400;

    while(!checkAudioDone() && timeout--) {
        mydelay(10, withBTTFN);
    }
}

static void powKeyPressed()
{
    isFPBKeyPressed = true;
    isFPBKeyChange = true;
}
static void powKeyLongPressStop()
{
    isFPBKeyPressed = false;
    isFPBKeyChange = true;
}

static void brakeKeyPressed()
{
    isBrakeKeyPressed = true;
    isBrakeKeyChange = true;
}
static void brakeKeyLongPressStop()
{
    isBrakeKeyPressed = false;
    isBrakeKeyChange = true;
}  

static void calibKeyPressed()
{
    calibKeyState = 0;
}

static void calibKeyPressStop()
{
    calibKeyState = CK_PRESSED|CK_CHG;
}

static void calibKeyLongPressStart()
{
    calibKeyState = CK_LONGPRESSSTART|CK_CHG;
}

static void calibKeyLongPressEnd()
{
    calibKeyState = CK_LONGPRESSEND|CK_CHG;
}

static void calibKeyELongPressStart()
{
    calibKeyState = CK_ELONGPRESSSTART|CK_CHG;
}

static void calibKeyELongPressEnd()
{
    calibKeyState = CK_ELONGPRESSEND|CK_CHG;
}

static void buttonAKeyPressed()
{
    isbuttonAKeyPressed = false;
    isbuttonAKeyLongPressed = false;
}

static void buttonAKeyPressStop()
{
    isbuttonAKeyPressed = true;
    isbuttonAKeyLongPressed = false;
    isbuttonAKeyChange = true;
}

static void buttonAKeyLongPressed()
{
    isbuttonAKeyPressed = false;
    isbuttonAKeyLongPressed = true;
    isbuttonAKeyChange = true;
}

static void buttonBKeyPressed()
{
    isbuttonBKeyPressed = false;
    isbuttonBKeyLongPressed = false;
}

static void buttonBKeyPressStop()
{
    isbuttonBKeyPressed = true;
    isbuttonBKeyLongPressed = false;
    isbuttonBKeyChange = true;
}

static void buttonBKeyLongPressed()
{
    isbuttonBKeyPressed = false;
    isbuttonBKeyLongPressed = true;
    isbuttonBKeyChange = true;
}

static void butPackKeyPressed(int i)
{
    if(buttonPackMomentary[i]) {
        isbutPackKeyPressed[i] = false;
        isbutPackKeyLongPressed[i] = false;

        #ifdef HAVE_MQTT
        mqtt_send_button_on(i);
        #endif
        if(refillButton == i + 1) triggerRefill = forceUpdate = true;
    }
}

static void butPackKeyPressStop(int i)
{
    if(buttonPackMomentary[i]) {
        isbutPackKeyPressed[i] = true;
        isbutPackKeyLongPressed[i] = false;
        isbutPackKeyChange[i] = true;
        
        #ifdef HAVE_MQTT
        mqtt_send_button_off(i);
        #endif
    }
}

static void butPackKeyLongPressed(int i)
{
    if(buttonPackMomentary[i]) {
        isbutPackKeyPressed[i] = false;
        isbutPackKeyLongPressed[i] = true;
    } else {
        isbutPackKeyPressed[i] = true;
        isbutPackKeyLongPressed[i] = false;
        #ifdef HAVE_MQTT
        mqtt_send_button_on(i);
        #endif
        if(refillButton == i + 1) triggerRefill = forceUpdate = true;
    }
    isbutPackKeyChange[i] = true;
}

static void butPackKeyLongPressStop(int i)
{
    isbutPackKeyPressed[i] = false;
    isbutPackKeyLongPressed[i] = false;
    isbutPackKeyChange[i] = true;
    #ifdef HAVE_MQTT
    mqtt_send_button_off(i);
    #endif
}

static void buttonPackActionPress(int i, bool stopOnly)
{
    switch(i) {
    case 0:
        play_key(1, false, stopOnly);
        break;
    case 1:
        play_key(2, false, stopOnly);
        break;
    case 2:
        play_key(3, false, stopOnly);
        break;
    case 3:
        play_key(4, false, stopOnly);
        break;
    case 4:
        play_key(5, false, stopOnly);
        break;
    case 5:
        play_key(6, false, stopOnly);
        break;
    case 6:
        play_key(7, false, stopOnly);
        break;
    case 7:
        play_key(8, false, stopOnly);
        break;
    }
}

static void buttonPackActionLongPress(int i)
{
    switch(i) {
    case 0:
        play_key(1, true);
        break;
    case 1:
        play_key(2, true);
        break;
    case 2:
        play_key(3, true);
        break;
    case 3:
        play_key(4, true);
        break;
    case 4:
        play_key(5, true);
        break;
    case 5:
        play_key(6, true);
        break;
    case 6:
        play_key(7, true);
        break;
    case 7:
        play_key(8, true);
        break;
    }
}

#ifdef HAVE_MQTT
static void mqtt_send_button_on(int i)
{
    if(!MQTTbuttonOnLen[i] || (csf & CSF_OFF))
        return;

    mqttPublish(mqttsettings.mqttbt[i], mqttsettings.mqttbo[i], MQTTbuttonOnLen[i]);
}

static void mqtt_send_button_off(int i)
{
    if(!MQTTbuttonOffLen[i] || (csf & CSF_OFF))
        return;

    mqttPublish(mqttsettings.mqttbt[i], mqttsettings.mqttbf[i], MQTTbuttonOffLen[i]);
}

static void mqtt_publish_custom(int event)
{
    char *topic = mqttsettings.mqsa_t_tt, *msg;
    switch(event) {
    case MQTT_SA_TT:
        msg = mqttsettings.mqsa_m_tt;
        break;
    case MQTT_SA_RE:
        msg = mqttsettings.mqsa_m_re;
        break;
    default:
        return;
    }

    if(!*topic || !*msg)
        return;

    mqttPublish(topic, msg, strlen(msg) + 1);
}
#endif

#ifdef HAVE_VOL_ROTENC
static void re_vol_reset()
{
    if(useRotEncVol) {
        rotEncVol->zeroPos(aud_state.curVolume);
    }
}
#endif

/*
 *  Do this whenever we are caught in a while() loop
 *  This allows other stuff to proceed
 */
static void myloop(bool withBTTFN)
{
    wifi_loop();
    audio_loop();
    if(withBTTFN) bttfn_loop_quick();
}

/*
 * MyDelay:
 * Calls myloop() periodically
 */
void mydelay(unsigned long mydel, bool withBTTFN)
{
    unsigned long startNow = millis();
    myloop(withBTTFN);
    while(millis() - startNow < mydel) {
        delay(10);
        myloop(withBTTFN);
    }
}

// Used in polling hw, for instance
static void intDelay(unsigned long mydel)
{
    mydelay(mydel, false);
}

unsigned long millisNonZero()
{
    unsigned long now = millis();
    if(!now) now--;
    return now;
}

/*
 * Basic Telematics Transmission Framework (BTTFN)
 */

static bool check_packet(uint8_t *buf)
{
    // Basic validity check
    if(memcmp(buf, BTTFUDPHD, 4))
        return false;

    uint8_t a = 0;
    for(int i = 4; i < BTTF_PACKET_SIZE - 1; i++) {
        a += buf[i] ^ 0x55;
    }

    return (buf[BTTF_PACKET_SIZE - 1] == a);
}

bool addCmdQueue(uint32_t command)
{
    if(!command) return false;

    if(commandQueue[iCmdIdx])
        return false;

    commandQueue[iCmdIdx] = command;
    iCmdIdx++;
    iCmdIdx &= 0x0f;

    if(command == 1900) { 
        brakeWarningNow = millis();
    }

    return true;
}

static void bttfn_eval_response(uint8_t *buf, bool checkCaps)
{
    if(checkCaps && (buf[5] & 0x40)) {
        bttfnReqStatus &= ~0x40;     // Do no longer poll capabilities
        if(buf[31] & 0x01) {
            bttfnReqStatus &= ~0x02; // Do no longer poll speed, comes over multicast
        }
        if(buf[31] & 0x10) {
            TCDSupportsNOTData = true;
            TCDSupportsSSID = !!(buf[31] & 0x40);
        }
    }
    
    if(buf[5] & 0x10) {
        remoteAllowed = !!(buf[26] & 0x04);
        tcdIsBusy     = !!(buf[26] & 0x10);
        if(!remoteAllowed) {
            csf &= ~CSF_TCDINP0;
        }
    } else {
        remoteAllowed = false;
        csf &= ~CSF_TCDINP0;
    }

    if(buf[5] & 0x02) {
        tcdCurrSpeed = (int16_t)(buf[18] | (buf[19] << 8));
        if(tcdCurrSpeed > 88) tcdCurrSpeed = 88;
        /*
        tcdSpdIsRemote = tcdSpdIsGPS = false;
        if(!(tcdSpdIsRotEnc = !!(buf[26] & 0x80))) {        // Speed is from RotEnc
            if(!(tcdSpdIsRemote = !!(buf[26] & 0x20))) {    // Speed is from Remote
                if((buf[31] & 0x80) && (buf[32] & 0x02)) {
                    tcdSpdIsGPS = !!(buf[34] & 0x01);
                } else {
                    tcdSpdIsGPS = true;
                }
            }
        }
        */
    }

    if(!bttfnHaveTCDSSID && !checkCaps && TCDSupportsSSID) {
        bttfnHaveTCDSSID = 1;
        memcpy((void *)TCDSSID, (void *)&buf[41], 6);
        TCDSSID[6] = buf[18];
        TCDpwMarker = buf[19] & 0x01;
    }
}

static void handle_tcd_notification(uint8_t *buf)
{
    uint32_t seqCnt;

    // Note: This might be called while we are in a
    // wait-delay-loop. Best to just set flags here
    // that are evaluated synchronously (=later).
    // Do not mess with display, input, etc.

    if(buf[5] & BTTFN_NOT_DATA) {
        if(TCDSupportsNOTData) {
            bttfnDataNotEnabled = true;
            bttfnLastNotData = millis();
            seqCnt = GET32(buf, 27);
            if(bttfnSessionID && (bttfnSessionID != seqCnt)) {
                bttfnTCDDataSeqCnt = 1;
                bttfnHaveTCDSSID = 0;
            }
            bttfnSessionID = seqCnt;
            seqCnt = GET32(buf, 6);
            if(seqCnt > bttfnTCDDataSeqCnt || seqCnt == 1) {
                #ifdef REMOTE_DBG_NET
                Serial.println("Valid NOT_DATA packet received");
                #endif
                bttfn_eval_response(buf, false);
            } else {
                #ifdef REMOTE_DBG_NET
                Serial.printf("Out-of-sequence NOT_DATA packet received %d %d\n", seqCnt, bttfnTCDDataSeqCnt);
                #endif
            }
            bttfnTCDDataSeqCnt = seqCnt;
        }
        return;
    }

    switch(buf[5]) {
    case BTTFN_NOT_SPD:       // TCD fw >= 10/26/2024 (MC)
        seqCnt = GET32(buf, 12);
        if(seqCnt > bttfnTCDSeqCnt || seqCnt == 1) {
            int t = buf[8] | (buf[9] << 8);
            tcdCurrSpeed = buf[6] | (buf[7] << 8);
            if(tcdCurrSpeed > 88) tcdCurrSpeed = 88;
            switch(t) {
            case BTTFN_SSRC_P0:
                tcdSpeedP0 = (uint16_t)tcdCurrSpeed;
                if((!(csf & (CSF_MISSEDTT|CSF_OFF|CSF_TTP1|CSF_TTP2))) && !remBusy && remoteAllowed) {
                    csf |= CSF_TCDINP0;
                } else {
                    csf &= ~CSF_TCDINP0;
                }
                tcdIsInP0stalled = buf[10] | (buf[11] << 8);  // TCD 3.9+
                break;
            default:
                csf &= ~(CSF_TCDINP0|CSF_MISSEDTT);
            }
            #ifdef REMOTE_DBG_NET
            //Serial.printf("TCD sent NOT_SPD: %d src %d (IsP0:%d)\n", tcdCurrSpeed, t, tcdIsInP0);
            #endif
        } else {
            #ifdef REMOTE_DBG_NET
            Serial.printf("Out-of-sequence packet received from TCD %d %d\n", seqCnt, bttfnTCDSeqCnt);
            #endif
        }
        bttfnTCDSeqCnt = seqCnt;
        break;
    case BTTFN_NOT_PREPARE:
        // Prepare for TT. Comes at some undefined point,
        // an undefined time before the actual tt, and
        // may not come at all.
        if(remoteAllowed) {
            doPrepareTT = true;
        }
        break;
    case BTTFN_NOT_TT:
        // Trigger Time Travel (if not running already)
        if(remoteAllowed) {
            if(!(csf & CSF_OFF) && !remBusy) {
                csf &= ~CSF_MISSEDTT;
                if(!(csf & CSF_TT)) {
                    networkTimeTravel = true;
                    networkReentry = false;
                    networkAbort = false;
                    networkLead = buf[6] | (buf[7] << 8);
                    networkP1   = buf[8] | (buf[9] << 8);
                }
            } else {
                csf |= CSF_MISSEDTT;
            }
        }
        break;
    case BTTFN_NOT_REENTRY:
        // Start re-entry (if TT currently running)
        if(csf & CSF_TT) {
            networkReentry = true;
        } else {
            networkTimeTravel = false;
        }
        csf &= ~CSF_MISSEDTT;
        break;
    case BTTFN_NOT_ABORT_TT:
        // Abort TT (if TT currently running or triggered)
        if((csf & CSF_TT) || networkTimeTravel) {
            networkAbort = true;
        }
        csf &= ~CSF_MISSEDTT;
        break;
    case BTTFN_NOT_ALARM:
        networkAlarm = true;
        break;
    case BTTFN_NOT_REM_CMD:
        if(!remBusy) {
            addCmdQueue(GET32(buf, 6));
        }
        break;
    case BTTFN_NOT_WAKEUP:
        if(remoteAllowed) {
            doWakeup = true;
        }
        break;
    case BTTFN_NOT_INFO:
        {
            uint16_t tcdi1 = buf[6] | (buf[7] << 8);
            uint16_t tcdi2 = buf[8] | (buf[9] << 8);
            if(!(remoteAllowed = !(tcdi1 & BTTFN_TCDI1_NOREM))) {
                csf &= ~CSF_TCDINP0;
            }
            tcdIsBusy = !!(tcdi2 & BTTFN_TCDI2_BUSY);
        }
        break;
    case BTTFN_NOT_PDS:
        pdsNow = millisNonZero();
        pdsSeg[0] = (int16_t)((buf[7] << 8) | buf[6]);
        pdsSeg[1] = (int16_t)((buf[9] << 8) | buf[8]);
        pdsSeg[2] = (int16_t)((buf[11] << 8) | buf[10]);
        break;
    case BTTFN_NOT_REM_SPD:     // TCD fw < 10/26/2024 (non-MC)
        Serial.printf("Unsupported packet received from TCD. Update your TCD firmware\n");
        break;
    }
}

// Check for pending MC packet and parse it
static bool bttfn_checkmc()
{
    int psize = remMcUDP->parsePacket();

    if(!psize) {
        return false;
    }

    // This returns true as long as a packet was received
    // regardless whether it was for us or not. Point is
    // to clear the receive buffer.
    
    remMcUDP->read(BTTFMCBuf, BTTF_PACKET_SIZE);

    if(haveTCDIP) {
        if(bttfnTcdIP != remMcUDP->remoteIP())
            return true;
    } else {
        // Do not use tcdHostNameHash; let DISCOVER do its work
        // and wait for a result.
        return true;
    }

    if(!check_packet(BTTFMCBuf))
        return true;

    if((BTTFMCBuf[4] & 0x4f) == (BTTFN_VERSION | 0x40)) {

        // A notification from the TCD
        handle_tcd_notification(BTTFMCBuf);
    
    }

    return true;
}

// Check for pending packet and parse it
static void BTTFNCheckPacket()
{
    unsigned long mymillis = millisNonZero();
    
    int psize = remUDP->parsePacket();
    if(!psize) {
        if(!bttfnDataNotEnabled && BTTFNPacketDue) {
            if((mymillis - BTTFNTSRQAge) > BTTFN_RESPONSE_TO) {
                // Packet timed out
                BTTFNPacketDue = false;
                // Immediately trigger new request for
                // the first 10 timeouts, after that
                // the new request is only triggered
                // in greater intervals via bttfn_loop().
                if(haveTCDIP && BTTFNfailCount < 10) {
                    BTTFNfailCount++;
                    BTTFNUpdateNow = 0;
                }
                bttfnCurrLatency = 0;
            }
        }
        return;
    }
    
    remUDP->read(BTTFUDPBuf, BTTF_PACKET_SIZE);

    if(!check_packet(BTTFUDPBuf))
        return;

    if((BTTFUDPBuf[4] & 0x4f) == (BTTFN_VERSION | 0x40)) {

        // A notification from the TCD
        handle_tcd_notification(BTTFUDPBuf);
        
    } else {

        // (Possibly) a response packet
    
        if(GET32(BTTFUDPBuf, 6) != BTTFUDPID)
            return;
    
        // Response marker missing or wrong version, bail
        if((BTTFUDPBuf[4] & 0x8f) != (BTTFN_VERSION | 0x80))
            return;

        bttfnCurrLatency = (mymillis - bttfnPacketSentNow) / 2;

        BTTFNfailCount = 0;
    
        // If it's our expected packet, no other is due for now
        BTTFNPacketDue = false;

        if(BTTFUDPBuf[5] & 0x80) {
            if(!haveTCDIP) {
                bttfnTcdIP = remUDP->remoteIP();
                haveTCDIP = true;
                #ifdef REMOTE_DBG_NET
                Serial.printf("Discovered TCD IP %d.%d.%d.%d\n", bttfnTcdIP[0], bttfnTcdIP[1], bttfnTcdIP[2], bttfnTcdIP[3]);
                #endif
            } else {
                #ifdef REMOTE_DBG_NET
                Serial.println("Internal error - received unexpected DISCOVER response");
                #endif
            }
        }

        lastBTTFNpacket = mymillis;

        bttfn_eval_response(BTTFUDPBuf, true);
    }
}

static void BTTFNPreparePacketTemplate()
{
    memset(BTTFUDPTBuf, 0, BTTF_PACKET_SIZE);

    // ID
    memcpy(BTTFUDPTBuf, BTTFUDPHD, 4);

    // Tell the TCD about our hostname
    // 13 bytes total. If hostname is longer, last in buf is '.'
    memcpy(BTTFUDPTBuf + 10, settings.hostName, 13);
    if(strlen(settings.hostName) > 13) BTTFUDPTBuf[10+12] = '.';

    BTTFUDPTBuf[10+13] = BTTFN_TYPE_REMOTE;

    // Version, MC-marker, ND-marker, DC-marker
    BTTFUDPTBuf[4] = BTTFN_VERSION | BTTFN_SUP_MC | BTTFN_SUP_ND | BTTFN_SUP_DB;
    BTTFUDPTBuf[39] = checkDC();
    
    // Remote-ID
    SET32(BTTFUDPTBuf, 35, myRemID);                 
}

static void BTTFNPreparePacket()
{
    memcpy(BTTFUDPBuf, BTTFUDPTBuf, BTTF_PACKET_SIZE);          
}

static void BTTFNDispatch()
{
    uint8_t a = 0;
    for(int i = 4; i < BTTF_PACKET_SIZE - 1; i++) {
        a += BTTFUDPBuf[i] ^ 0x55;
    }
    BTTFUDPBuf[BTTF_PACKET_SIZE - 1] = a;

    if(haveTCDIP) {
        remUDP->beginPacket(bttfnTcdIP, BTTF_DEFAULT_LOCAL_PORT);
    } else {
        remUDP->beginPacket(bttfnMcIP, BTTF_DEFAULT_LOCAL_PORT + 1);
    }
    remUDP->write(BTTFUDPBuf, BTTF_PACKET_SIZE);
    remUDP->endPacket();
}

// Send a new data request
static bool BTTFNSendRequest()
{
    BTTFNPacketDue = false;

    BTTFNUpdateNow = millisNonZero();

    if(WiFi.status() != WL_CONNECTED) {
        BTTFNWiFiUp = false;
        return false;
    }

    BTTFNWiFiUp = true;

    // Send new packet
    BTTFNPreparePacket();
    
    // Serial
    BTTFUDPID = (uint32_t)millis();
    SET32(BTTFUDPBuf, 6, BTTFUDPID);

    // Request flags
    BTTFUDPBuf[5] = bttfnReqStatus;        

    if(!haveTCDIP) {
        BTTFUDPBuf[5] |= 0x80;
        SET32(BTTFUDPBuf, 31, tcdHostNameHash);
    }

    BTTFNDispatch();

    BTTFNTSRQAge = bttfnPacketSentNow = millis();
    
    BTTFNPacketDue = true;
    
    return true;
}

static unsigned long BTTFNCalcPollInterval()
{
    if(!lastBTTFNpacket) {
        // We never received anything. Grow polling interval
        if(!BTTFNstopGrowInt) {
            unsigned long pollingTime = millis() - BTTFNstartPolling;
            if(pollingTime < 5*60*1000) {
                return BTTFN_POLL_INT;
            } else if(pollingTime < 10*60*1000) {
                return BTTFN_POLL_INT * 3;
            } else if(pollingTime < 30*60*1000) {
                return BTTFN_POLL_INT * 6;
            }
            BTTFNstopGrowInt = true;
        }
        return BTTFN_POLL_INT * 30;
    }

    return BTTFN_POLL_INT;
}

static bool bttfn_connected()
{
    if(!useBTTFN)
        return false;

    if(!haveTCDIP)
        return false;

    if(WiFi.status() != WL_CONNECTED)
        return false;

    if(!lastBTTFNpacket)
        return false;

    return true;
}

static bool bttfn_trigger_tt(bool probe)
{
    // BBTFN-wide TT can be triggered even
    // if remoteAllowed is false; Remote will,
    // however, not take part in the sequence
    // in that case.
    
    if(!bttfn_connected())
        return false;

    // "Probe" to decide between stand-alone
    // or BTTFN-wide TT. Since the flags below
    // are not 100% reliable (due to communication
    // delays), and a stand-alone TT while
    // seemingly connected to a TCD is confusing,
    // we stop the probe here, and live with
    // a TT simply not starting if the TCD refuses.
    // Still less confusing than a Remote doing
    // a TT sequence while the TCD is not.
    if(probe)
        return true;

    if((csf & CSF_TT) || tcdIsBusy)
        return false;

    BTTFNPreparePacket();

    // Trigger BTTFN-wide TT
    BTTFUDPBuf[5] = 0x80;

    BTTFNDispatch();

    return true;
}

static bool bttfn_send_command(uint8_t cmd, uint8_t *p)
{
    if(!remoteAllowed && (cmd <= BTTFN_REM_MAX_COMMAND))
        return false;
    
    if(!bttfn_connected())
        return false;

    BTTFNPreparePacket();
    
    //BTTFUDPBuf[5] = 0x00;   // already 0

    if(cmd <= BTTFN_REM_MAX_COMMAND) {
        SET32(BTTFUDPBuf, 6, bttfnSeqCnt[cmd]);
        bttfnSeqCnt[cmd]++;
        if(!bttfnSeqCnt[cmd]) bttfnSeqCnt[cmd]++;
    }

    BTTFUDPBuf[25] = cmd;
    if(p) memcpy(&BTTFUDPBuf[26], p, 5);

    BTTFNDispatch();

    lastCommandSent = millis();

    return true;
}

// Remote does not need to send KEEP_ALIVE, it
// sends combined updates on a regular basis.
/*
static void bttfn_remote_keepalive()
{
    if(!bttfn_send_command(BTTFN_REMCMD_PING, NULL)) {
        triggerCompleteUpdate = true;
    }
}
*/

void bttfn_remote_unregister()
{
    bttfn_send_command(BTTFN_REMCMD_BYE, NULL);
    // No need for "triggerCompleteUpdate" logic,
    // BYE means we reboot.
}

static void bttfn_remote_send_combined()
{
    if(!triggerCompleteUpdate) {
        uint8_t p[5] = { 0, (uint8_t)currSpeed, 0, 0, 0 };
        uint8_t p1 = 0;
        if(powerState)       p1 |= 0x01;
        if(brakeState)       p1 |= 0x02;
        if(powerMaster)      p1 |= 0x08;  // 4 tainted by buggy TCD 3.7
        if(displayTCDSMode)  p1 |= 0x10;
        if(triggerRefill)  { p1 |= 0x20; triggerRefill = false; }
        if(adcchannels)    { p1 |= 0x40; memcpy(&p[2], gimbals, 3); }
        p[0] = p1;
        if(!bttfn_send_command(BTTFN_REMCMD_COMBINED, p)) {
            triggerCompleteUpdate = true;
        }
    }
}

static void bttfn_setup()
{
    useBTTFN = false;

    // string empty? Disable BTTFN.
    if(!settings.tcdIP[0])
        return;

    haveTCDIP = isIp(settings.tcdIP);
    
    if(!haveTCDIP) {
        tcdHostNameHash = 0;
        unsigned char *s = (unsigned char *)settings.tcdIP;
        for ( ; *s; ++s) tcdHostNameHash = 37 * tcdHostNameHash + tolower(*s);
    } else {
        bttfnTcdIP.fromString(settings.tcdIP);
    }
    
    remUDP = &bttfUDP;
    remUDP->begin(BTTF_DEFAULT_LOCAL_PORT);

    remMcUDP = &bttfMcUDP;
    remMcUDP->beginMulticast(bttfnMcIP, BTTF_DEFAULT_LOCAL_PORT + 2);

    BTTFNPreparePacketTemplate();
    
    BTTFNfailCount = 0;
    useBTTFN = true;
}

void bttfn_loop()
{
    if(!useBTTFN)
        return;

    int t = 100;

    while(bttfn_checkmc() && t--) {}

    unsigned long now = millisNonZero();
        
    BTTFNCheckPacket();
    
    if(bttfnDataNotEnabled) {
        // Remote does not need to send KEEP_ALIVE, it
        // sends combined updates on a regular basis.
        if(now - bttfnLastNotData > BTTFN_DATA_TO) {
            // Return to polling if no NOT_DATA for too long
            bttfnDataNotEnabled = false;
            bttfnTCDDataSeqCnt = 1;
            // Re-do DISCOVER, TCD might have got new IP address
            if(tcdHostNameHash) haveTCDIP = false;
            // Don't assume TCD comes back with same SSID/pwMarker
            bttfnHaveTCDSSID = 0;
            // Avoid immediate return to stand-alone in main_loop()
            lastBTTFNpacket = now;
            #ifdef REMOTE_DBG_NET
            Serial.println("NOT_DATA timeout, returning to polling");
            #endif
        }
    } else if(!BTTFNPacketDue) {
        // If WiFi status changed, trigger immediately
        if(!BTTFNWiFiUp && (WiFi.status() == WL_CONNECTED)) {
            BTTFNUpdateNow = 0;
        }
        if((!BTTFNUpdateNow) || (millis() - BTTFNUpdateNow > BTTFNCalcPollInterval())) {
            BTTFNSendRequest();
        }
    }
}

static void bttfn_loop_quick()
{
    if(!useBTTFN)
        return;
    
    int t = 100;

    while(bttfn_checkmc() && t--) {}
}
