# Remote Control (Delorean Time Machine)

This [repository](https://remote.out-a-ti.me) holds the firmware for CircuitSetup's [Futaba remote control kit](https://circuitsetup.us/product/futaba-remote-stanley-display-wireless-control-kit/), meant mainly for use in combination with a CircuitSetup [Time Circuits Display](https://circuitsetup.us/product/complete-time-circuits-display-kit/) with a speedo connected to it. Of course, the Remote can also be used stand-alone.

See [here](FUTABA.md) for information on the hardware (parts, disassembly & building instructions).

![My Futaba1](img/myfutaba1.jpg)
![My Futaba2](img/myfutaba2.jpg)

| [![Watch the video](https://img.youtube.com/vi/ADWcsmJ4gok/0.jpg)](https://youtu.be/ADWcsmJ4gok) |
|:--:|
| Click to watch the video |

| [![Watch the video](https://img.youtube.com/vi/vgmrB-Drxjg/0.jpg)](https://youtu.be/vgmrB-Drxjg) |
|:--:|
| Click to watch the video |

See it controlling the lights and blinds through Home Assistant:

| [![Watch the video](https://img.youtube.com/vi/SbuL2Bv5uqA/0.jpg)](https://youtu.be/SbuL2Bv5uqA) |
|:--:|
| Click to watch the video |

A video of an early proof-of-concept is [here](https://www.facebook.com/61553801874212/videos/1047035620236271/) (The hardware shown isn't even in prototype stage).

Firmware features:
- [Wireless communication](#connecting-a-time-circuits-display) with [Time Circuits Display](https://circuitsetup.us/product/complete-time-circuits-display-kit/); when (fake) powered up by "ON/OFF" switch, the Remote will take over speed control on the TCD-connected speedo. 
- Elevator stick on actual Futaba remote control used for throttle control, like in the movie. The throttle can increase or decrease speed, in five steps towards each direction. When the speed on the TCD's speedo reaches 88mph, a time travel is triggered.
- Optional [coasting](#-coasting-when-throttle-in-neutral), optional [auto-throttle](#-auto-throttle)
- controlling the Futaba's power LED and battery level meter (static display only, no actual battery level display)
- Movie-accurate "Stop" light and stop switch behavior
- Movie-accurate sound effects
- Eight optional [Futaba Switches](#futaba-switches) for playback of user-provided sound effects and/or sending user-configurable [Home Assistant/MQTT](#home-assistant--mqtt) messages
- [Music player](#the-music-player): Play mp3 files located on an SD card, controlled by the _O.O_/_RESET_ buttons or [Time Circuits Display](https://circuitsetup.us/product/complete-time-circuits-display-kit/) keypad via BTTFN
- Advanced network-accessible [Web Portal](#the-web-portal) for <!--remote control and-->setup (http://dtmremote.local)
- [Home Assistant](#home-assistant--mqtt) (MQTT) support
- Smart battery monitoring for certain LiPo batteries (requires Control Board 1.6M or >= 1.7)
- Built-in OTA installer for firmware updates and custom audio files
- &#128007; &#129370;

>The firmware in [this repository](https://remote.out-a-ti.me) is the upstream source of all forks, but is a __pure movie-prop firmware__ and does not support ExpressLRS/CRSF. For ELRS/CRSF support, please see CircuitSetup's fork.

For information on updating the firmware of your Remote, see [here](#firmware-installation--firmware-update).

#### What's new in version 2.01?

Version 2.01 will be released in the first week of January 2027.
<!--
- A new feature of the Web Portal named "[Dash Board](#the-dash-board)" for remote controlling the Remote is introduced.
- Support for TCD "Dialogs" was added.
- The [calibration procedure](#calibration) was simplified
- In stand-alone mode (when not connected to a TCD), the Remote can now publish MQTT messages on time travel and re-entry.
- The WiFi Configuration page was re-arranged for a better user experience.
- A precedure to reset settings to [factory defaults](#factory-reset) was added.
- Future firmware updates can be done through SD card, without WiFi.
- Sound-pack uploads are done through the _top_ file selector on the "Update & Upload" page, and no longer through the bottom one. The bottom one is for custom mp3 file upload only.
- **Future firmware updates may only consist of one single file instead of "main firmware" plus "sound-pack". Firmware updates will require an SD card. In order to update to versions beyond 2.01, version 2.01 must be installed first.**
-->

## Initial Setup

**Some key features of your Remote require an SD card.** The first step is therefore to put a **good-quality** ("endurance", "industrial", "long life", ...) **microSD card into the card slot**. The SD card can, of course, carry your custom [sound](#sound-substitution) and [music](#the-music-player) files, but should otherwise be empty, and must be inserted before powering up the Remote. It is not recognized if inserted while the Remote is running. Furthermore, do not remove the SD card while the Remote is powered.

>SD/SDHC/SDXC cards up to 32GB are supported. The card needs to be FAT32-formatted (not exFAT). Transcend, Sandisk Industrial and Ultra, Verbatim Premium and Samsung Pro Endurance SDHC cards usually work fine. Some SD cards might not be recognized due to off-specs initialization quirks. SDUC cards are not supported.

The second step is to establish access to the Remote's configuration website ("Web Portal") in order to configure your device:

- Power up your Remote and wait a few seconds.
- Connect your computer or handheld device to the WiFi network "REM-AP".
- Navigate your browser to http://dtmremote.local or http://192.168.4.1 to enter the Web Portal.

<!--
#### Firmware Update

If your factory-fresh Remote came without an SD card, the next step is to update the Remote's firmware. This step is required because the firmware contains audio data that does not fit entirely into the Remote's built-in flash memory and needs to be installed on the SD card.

The firmware update process is straight forward and only consists of uploading a file through the Web Portal. Please see [here](#firmware-installation--firmware-update) for instructions.
-->

### Connecting to a WiFi network

Your Remote knows two ways of WiFi operation: Either it creates its own WiFi network or it connects to a pre-existing WiFi network.

As long as your Remote is unconfigured, it creates its own WiFi network named "REM-AP". This mode of operation is called "**Access point mode**" or **"AP-mode"**. In this mode, computers/handhelds can connect to your Remote in order to access the Web Portal, but ways of communication end right here. There is no inter-prop-communication ([BTTFN](#bttf-network-bttfn)) and no [HA/MQTT](#home-assistant--mqtt).

![APmode](img/apmode.png)

It is ok to leave it in AP-mode, predominantly if used stand-alone. To keep operating your Remote in AP-mode, simply _do not configure_ a WiFi network connection as described below.

<details>
<summary>More...</summary>

>Please do not leave computers/handhelds permanently connected to the Remote in AP-mode. These devices might think they are connected to the internet and therefore hammer your Remote with DNS and HTTP requests which might lead to disruptions.

>If you wish for your device to remain in AP-mode, please select a suitable WiFi channel on the Web Portal's "WiFi Configuration" page. See [here](#-wifi-channel).

> In AP-mode, the SID can switch off WiFi to save power. See [here](#wifi-power-saving-features).

</details>

#### Home setup with a pre-existing local WiFi network

In this case, you can connect your Remote to your home WiFi network. This allows for inter-prop-communication ([BTTFN](#bttf-network-bttfn)) and [HA/MQTT](#home-assistant--mqtt).

![STAmode-home](img/stamode-home.png)

Click on "WiFi Configuration" and either select a network from the top of the page or enter a WiFi network name (SSID), and enter your WiFi password. After saving the WiFi network settings, your Remote reboots and tries to connect to your selected WiFi network. 

<details>
<summary>More...</summary>

>If there are several APs with identical SSID nearby, you can select a specific AP by its BSSID (AP's MAC address). You can either manually find out your AP's BSSID and enter it or have it filled out automatically: Click "Scan for networks", then "Show all". If you click on an AP, its BSSID will be copied into BSSID field in the form below. To see which AP is which, hover over the name to see its BSSID as a tooltip.
  
>Your Remote requests an IP address via DHCP, unless you entered valid data in the fields for static IP addresses (IP, gateway, netmask, DNS). If the device is inaccessible as a result of incorrect static IPs, 
>- power-down the device,
>- press the _Calibration_ button and keep it pressed,
>- power-up the device,
>- wait until the displays shows an animation,
>- press button _O.O_ twice within 10 seconds<!--the display will show "RST" after the second press-->,
>- wait until the display shows "RST",
>- then release the _Calibration_ button.
>
>This procedure causes static IP data to be deleted; the device will return to DHCP.

</details>

If the Remote fails to connect, it falls back to AP-mode. You can trigger another [connection attempt](#-attempt-re-connection-on-fake-power) by fake-powering it down and up.

#### Places without a WiFi network

In this case and with no [Time Circuits Display](https://circuitsetup.us/product/complete-time-circuits-display-kit/) at hand, keep your Remote operating in AP-mode.

If you have a TCD, you can connect your Remote to the TCD's own WiFi network: 

![STAmode-car](img/stamode-car.png)

This setup is meant for cars, but suitable for any place with no WiFi network. See [here](#car-setup) for details.

After completing WiFi setup, your Remote is ready for use; you can also continue configuring it to your personal preferences through the Web Portal.

## The Web Portal

The "Web Portal" is the Remote's configuration web site. <!-- It features a Dash Board for remote control and provides pages to configure your Remote. -->

| ![The Web Portal](img/cpm.png) |
|:--:| 
| *The Web Portal's main page* |

It can be accessed as follows:

#### If Remote is in AP mode

- Connect your computer or handheld device to the WiFi network "REM-AP".
- Navigate your browser to http://dtmremote.local or http://192.168.4.1 to enter the Web Portal.
- (For proper operation, please disconnect your computer or handheld from REM-AP when you are done with configuring your Remote. These devices can cause high network traffic, resulting in severe performance penalties.)

#### If Remote is connected to a WiFi network

- Connect your handheld/computer to the same (WiFi) network to which your Remote is connected.
- Navigate your browser to http://dtmremote.local   <details><summary>More...</summary>

  >Accessing the Web Portal through this address requires the operating system of your handheld/computer to support Bonjour/mDNS: Windows 10 version TH2     (1511) [other sources say 1703] and later, Android 13 and later; MacOS and iOS since the dawn of time.

  >If connecting to http://dtmremote.local fails due to a name resolution error, you need to find out the Remote's IP address: Power up and fake-power-up the Remote and hold the _Calibration_ button for 2 seconds. The Remote will display its current IP address (a. - b. - c. - d). Then, on your handheld or computer, navigate to http://a.b.c.d (a.b.c.d being the IP address as displayed on the Remote) in order to enter the Web Portal.</details>

In the main menu, click on "Settings" to configure your Remote. 

| [<img src="img/cps-frag.png">](img/cp_setup.png) |
|:--:| 
| *Click for full screenshot* |

A full reference of the Web Portal is [here](#appendix-a-the-web-portal).

## Basic Operation

After [calibration](#calibration), your Remote is ready for use. 

If battery monitoring is available, the battery state (in percent; or "FUL") is shown briefly upon (real) power-on.

The Remote can be operated stand-alone, but is really meant to be (wirelessly) connected to a TCD.

After fake-power-on, the Remote's throttle controls the speed displayed on the TCD's Speedo.

For acceleration, there are two modes: Linear mode and "movie mode". In linear mode, acceleration is even over the entire range of 0 to 88mph. In "movie mode", the Remote (mostly) accelerates in the same pace as shown in the movie. In this mode, acceleration becomes slower at higher speeds. The mode can be selected in the Web Portal.

When the remote hits 88.0mph, the TCD triggers a BTFN-wide time travel; all connected props will play a synchronized time travel sequence. If operated stand-alone, a time travel sequence will be played on the Remote.

Auto-throttle: If enabled, acceleration will continue to run after briefly pushing up the throttle stick and releasing it into neutral. Acceleration is stopped when pulling down the throttle stick or when 88mph is reached.

Coasting: If this feature is enabled, the Remote will ever so slightly reduce the current speed when the throttle lever is in neutral. Like a car when you put the transmission in neutral or press the clutch.

All the operation modes described above can also be switched on/off through the [TCD keypad](#tcd-remote-command-reference) or [HA/MQTT](#control-the-remote-via-mqtt).

Buttons and switches:

### "ON/OFF": Fake power

The _ON/OFF_ switch turns the Remote on and off in a sense that it takes over speed control on the TCD when fake-powered on, and hands back speed control when fake-powered off.

_ON/OFF_ must be a maintained contact.

### "Stop"

The _Stop_ switch activates the brakes on your virtual Delorean; if the brakes are on, speed changes on the Remote are not followed by the TCD, instead the TCD will count speed down to 0. Upon releasing the brake, the virtual car accelerates up to the speed shown on the Remote, and will then follow its speed changes.

_Stop_ must be a maintained contact.

### Calibration

<table>
  <tr><td></td><td>Short press</td><td>Hold (2 secs)<br>(double-beep)</td><td>Hold (6 secs)<br>(triple-beep)</td></tr>
  <tr><td>Fake-power off</td><td>Calibrate, see below</td><td>Calibration, see below</td><td>Toggle <a href="#car-setup">Car mode</a></td></tr>
  <tr><td>Fake-power on</td><td>Reset speed to 0</td><td>Display IP address, battery state(*)</td><td>Toggle <a href="#car-setup">Car mode</a></td></tr>
</table>

(* Board version 1.6M or >= 1.7 required; LiPo battery must be properly connected to battery monitor input; battery charge percentage and time-to-empty shown alternately)

<!--
The throttle of the Remote needs calibration:

- Put the _ON/OFF_ switch in "OFF" position.
- Hold the _Calibration_ button for >= 2 seconds until a double-beep is emitted. Release _Calibration_ button. The display will briefly show "CAL", and then the position of the lever to calibrate.
- Put the throttle lever in neutral (center) position, press _Calibration_.
- Push the throttle to the up-most position, press _Calibration_.
- Pull the throttle lever to the bottom-most position, press _Calibration_.
-->

The throttle of the Remote needs calibration:

- Put the _ON/OFF_ switch in "OFF" position.
- Put the throttle lever in neutral (center) position, press the _Calibration_ button. The display will briefly show "CAL" to show acceptance.
- Hold the _Calibration_ button for >= 2 seconds until a double-beep is emitted, then release the button. Shortly after, "UP" will be displayed. Now push the throttle to the up-most position and press the _Calibration_ button. "DN" will be displayed.
- Pull the throttle lever to the bottom-most position and press the _Calibration_ button. The display will clear, calibration is finished.

If you change power-source (ie a new battery or power via USB to the ESP32), re-calibration is required.
 
The _Calibration_ button needs to be a momentary contact.

### Buttons "O.O" and "RESET"

When fake power is on:
<table>
  <tr><td></td><td>Short press</td><td>Long press</td></tr>
  <tr><td>Button <i>O.O</i></td><td>Prepare TT<br>or<br><a href="#the-music-player">Music Player</a>: Previous track<br>(depending on <a href="#-pressing-oo-when-fake-power-on">configuration</a>)</td><td><a href="#the-music-player">Music Player</a>: Play/Stop</td></tr>
  <tr><td>Button <i>RESET</i></td><td><a href="#the-music-player">Music Player</a>: Next track</td><td>Toggle Auto-Throttle<br>or<br><a href="#the-music-player">Music Player</a>: Toggle Shuffle<br>(depending on <a href="#-holding-reset-when-fake-power-on">configuration</a>)</td></tr>
</table>

When fake power is off, the buttons are used to set up audio volume and display brightness:
<table>
  <tr><td></td><td>Short press</td><td>Long press</td></tr>
  <tr><td>Button <i>O.O</i></td><td>Volume up</td><td>Brightness up<br>or<br>Take over TCD Fake-Power control<br>(depending on <a href="#-holding-ooreset-when-fake-power-off">configuration</a>)</td></tr>
  <tr><td>Button <i>RESET</i></td><td>Volume down</td><td>Brightness down<br>or<br>Release TCD Fake-Power control</td></tr>
</table>

[Here](https://github.com/realA10001986/Remote/blob/master/CheatSheet.pdf) is a cheat sheet for printing or screen-use.

### Futaba Switches

You can optionally use the Futaba's toggle switches to play back user-provided sound files and/or send user-configurable messages to an [MQTT](#home-assistant--mqtt) broker.

If one or more of those switches are connected to the Control Board, the firmware needs to know the type of switch connected (maintained or momentary). This is configured through the Web Portal's **_Switch x is maintained switch_** options.

If a switch is configured as a maintained switch, its behavior as regards sound playback depends on the option **_Maintained: Audio on ON only_**: If this option is unchecked, sound will be played on every flip (ON->OFF, OFF->ON). If it is checked, sound will only be played when the switch is brought into ON position. This is especially useful for three-position switches where each of the "ON" positions is wired to a different input on the Control Board. 

If the switch is flipped while audio from a previous flip of the same switch is still playing, play-back will be stopped.

Sound playback is mapped as follows:

<table>
  <tr><td></td><td>Flip</td><td>Long press</td></tr>
  <tr><td>Switch 1</td><td>Play "<a href="#additional-custom-sounds">key1.mp3</a>"</td><td>Play "<a href="#additional-custom-sounds">key1l.mp3</a>"</td></tr>
  <tr><td>Switch 2</td><td>Play "<a href="#additional-custom-sounds">key2.mp3</a>"</td><td>Play "<a href="#additional-custom-sounds">key2l.mp3</a>"</td></tr>
  <tr><td>Switch 3</td><td>Play "<a href="#additional-custom-sounds">key3.mp3</a>"</td><td>Play "<a href="#additional-custom-sounds">key3l.mp3</a>"</td></tr>
  <tr><td>Switch 4</td><td>Play "<a href="#additional-custom-sounds">key4.mp3</a>"</td><td>Play "<a href="#additional-custom-sounds">key4l.mp3</a>"</td></tr>
  <tr><td>Switch 5</td><td>Play "<a href="#additional-custom-sounds">key5.mp3</a>"</td><td>Play "<a href="#additional-custom-sounds">key5l.mp3</a>"</td></tr>
  <tr><td>Switch 6</td><td>Play "<a href="#additional-custom-sounds">key6.mp3</a>"</td><td>Play "<a href="#additional-custom-sounds">key6l.mp3</a>"</td></tr>
  <tr><td>Switch 7</td><td>Play "<a href="#additional-custom-sounds">key7.mp3</a>"</td><td>Play "<a href="#additional-custom-sounds">key7l.mp3</a>"</td></tr>
  <tr><td>Switch 8</td><td>Play "<a href="#additional-custom-sounds">key8.mp3</a>"</td><td>Play "<a href="#additional-custom-sounds">key8l.mp3</a>"</td></tr>
</table>

Note that only momentary switches can be "long pressed" and therefore trigger play-back of keyXl.
 
## Sound Customization

### Sound substitution

The Remote's built-in sound effects can be substituted by your own sound files stored on the SD card. These files will be played back directly from the SD card during operation, so the SD card has to remain in the slot.

Your replacements need to be put in the root (top-most) directory of the SD card, be in mp3 format (128kbps max) and named as follows:
- "poweron.mp3": Played when the Remote is (fake)-powered on.
- "brakeon.mp3": Played when the brake is switched on (= when the "Stop" light is switched on).
- "alarm.mp3". Played when the alarm sounds (triggered by a Time Circuits Display via BTTFN or MQTT);

### Additional Custom Sounds

The firmware supports some additional user-provided sound effects, which it will load from the SD card. If the respective file is present, it will be used. If that file is absent, no sound will be played.

- "poweroff.mp3": Played when the Remote is (fake)-powered off.
- "brakeoff.mp3": Played when the brake is switched off.
- "key1.mp3" - "key9.mp3": Will be played upon flipping the respective [Futaba Switch](#futaba-switches) (except key9), and commands from the [TCD's keypad](#tcd-remote-command-reference) or [HA/MQTT](#control-the-remote-via-mqtt)
- "key1l.mp3" - "key9l.mp3": Will be played upon holding/pressing the respective [Futaba Switch](#Futaba-switches) for >2 seconds (except key9). Naturally, this only works for momentary switches/buttons. Those sounds also play on commands from the [TCD's keypad](#tcd-remote-command-reference) or [HA/MQTT](#control-the-remote-via-mqtt).

Those files are not provided here. You can use any mp3, with a bitrate of 128kpbs or less.

### Installing Custom & Replacement Audio Files

Replacements and custom sounds can either be uploaded through the Web Portal or copied to the SD card’s root folder using a computer.

Uploading through the Web Portal works exactly like [installing the sound-pack](#sound-pack-installation); on the main menu, click "Update & Upload". Afterwards choose one or more mp3 files to upload using the bottom file selector, and click "UPLOAD". The firmware will store the uploaded mp3 files on the SD card.

To delete a file from the SD card, upload a file whose name is prefixed with "delete-". For example: To delete "key3.mp3" from the SD card, upload a file named "delete-key3.mp3"; the file's contents does not matter, so it's easiest to use a newly created empty file. The firmware detects the "delete-" part and, instead of storing the uploaded file, it throws it away and deletes "key3.mp3" from the SD card.

For technical reasons, the Remote must reboot after mp3 files are uploaded in this way.

The maximum bitrate for mp3 files is 128kbps. 

The uploaded files are stored to the root folder of the SD card, so this way of uploading cannot be used to upload music files for the Music Player. 

## The Music Player

The firmware contains a simple music player to play mp3 files located on the SD card. 

> [!NOTE]
> The maximum mp3 bitrate is __128kpbs__. The free [Adapter&#10548;](https://macroplant.com/adapter/audio-converter) tool can re-encode your mp3 files in batches.

To be recognized, your mp3 files need to be organized in music folders named *music0* through *music9*. The folder number is 0 by default, i.e. the player starts searching for music in folder *music0*. The folder number can be changed in the Web Portal ("Settings") or through the TCD keypad (```705x```) or HA/MQTT (```MP_FOLDER_x```).

The names of the audio files must only consist of three-digit numbers, starting at 000.mp3, in consecutive order. No numbers should be left out. Each folder can hold up to 1000 files (000.mp3-999.mp3). 

Since manually renaming mp3 files is somewhat cumbersome, the firmware can do this for you: Just copy your files with their original filenames to a music folder of your choice; when selecting that folder, the files will be sorted alphabetically and renamed according to the 3-digit name scheme. (If you want your tracks in a specific order, you must rename them, for instance by inserting a letter or number at the start.) The renaming process can take a while (11 minutes for 1000 files in bad cases). Mac users are advised to delete the ._ files from the SD before putting it back into the Remote as this speeds up the process. While the renaming is in progress, the Remote's display shows how many files are still left to be processed.

To add files to a music folder later, just copy them to the folder and delete the corresponding cache file "musicXc" (X being the folder number) located in the top-most folder. That way that the firmware knows that something has changed and will re-examine the folder. 

To start and stop music playback, hold _O.O_ for 2 seconds. Briefly pressing _O.O_ jumps to the previous track, pressing _RESET_ to the next one. (The same can be achieved by entering codes on the TCD's keypad: ```7002``` = previous track, ```7005``` = play/stop, ```7008``` = next track).

By default, the tracks are played in order, starting at 000.mp3, followed by 001.mp3 and so on. Holding _RESET_ toggles Shuffle mode. Shuffle mode is saved and persistent across reboots.

See [here](#buttons-oo-and-reset) and [here](#tcd-remote-command-reference) for a list of controls of the music player.

While the music player is playing music, other sound effects might be disabled/muted. The TCD-triggered alarm will, if so configured, interrupt the music player.

## Battery Monitoring

If a suitable control board is in use, and battery warnings are enabled in the Web Portal, battery state can be monitored, and a warning is issued when the battery is low.

Monitoring works through the [_Calibration_ button](#calibration) and the TCD (```7091```/```7092```).

The "low battery" warning is given as follows:

- A sound is played once
- If the Futaba's battery level meter is connected and enabled, it is switched off (= it reads 0).
- If the Futaba's original power LED is connected and enabled, it blinks.
- If the power LED is disabled, depending on fake power, either "BAT" is displayed periodically or the display blinks periodically.

<!--
## The Dash Board

The Dash Board is a page on the Web Portal that allows controlling some of the Remote's features, such as switching various display options and selecting modes of operations, controlling the music player, and more.

| [<img src="img/db.png">](img/db_full.png) |
|:--:| 
| *Click for full screenshot* |

Remarks:
- A red "X" after clicking a button means a feature is unavailable at the time or the action failed.
- If you see a padlock and a "reload" symbol, the Dash Board is locked and you need to reload the page in order to unlock it. 
-->

## Connecting a Time Circuits Display

The TCD communicates with the Remote wirelessly, via the built-in "**B**asic-**T**elematics-**T**ransmission-**F**ramework" (BTTFN) over WiFi. A wired connection is not supported.

The actual remote controlling is done wirelessly, and the TCD's keypad can be used to remote-control the Remote (to control the Music Player, for instance).

| [![Watch the video](https://img.youtube.com/vi/u9oTVXUIOXA/0.jpg)](https://youtu.be/u9oTVXUIOXA) |
|:--:|
| Click to watch the video |

BTTFN requires the props all to be connected to the same network, such as, for example, your home WiFi network, or the TCD acting as access point. BTTFN does not work over the Internet.

![STAmode-home](img/stamode-home.png)

<p>&nbsp;</p>

![STAmode-car](img/stamode-car.png)

<details>
<summary>More...</summary>

>The term "WiFi network" is used for both "WiFi network" and "ip subnet" here for simplicity reasons. However, for BTTFN communication, the devices must be on the same IP subnet, regardless of how they take part in it: They can be connected to different WiFi networks, if those WiFi networks are part of the same ip subnet.

</details>

To connect your Remote to the TCD, just enter the TCD's hostname - usually "timecircuits" - in the **_Hostname of TCD_** field in the Remote's Web Portal. On the TCD, no special configuration is required apart from permitting remote control through keypad command 993.
  
Afterwards, the Remote and the TCD can communicate wirelessly and 
- the TCD's speed control is done by the Remote,
- the Remote can switch [Fake-Power on the TCD](#controlling-tcd-fake-power),
- both play an alarm-sequence when the TCD's alarm occurs (if so configured),
- the Remote can be remote controlled through the TCD's keypad (command codes ```7xxx```; see below),
- the Remote can - while fake powered off - display the TCD's speed (eg from GPS).

### TCD remote command reference

<table>
   <tr><td align="center">Function</td><td align="center">Code on TCD</td></tr>
    <tr>
     <td align="left">Toggle "<a href="#-movie-like-acceleration">movie mode</a>"</td>
     <td align="left"<td><code>7060</code></td>
    </tr>
   <tr>
     <td align="left">Toggle <a href="#-display-tcd-speed-when-fake-off">display of TCD speed while off</a></td>
     <td align="left"<td><code>7061</code></td>
    </tr>
   <tr>
     <td align="left">Toggle <a href="#-auto-throttle">auto-throttle</a></td>
     <td align="left"<td><code>7062</code></td>
    </tr>
  <tr>
     <td align="left">Toggle <a href="#-coasting-when-throttle-in-neutral">coasting</a></td>
     <td align="left"<td><code>7063</code></td>
    </tr>
    <tr>
     <td align="left">Set volume level (00-20)</td>
     <td align="left"><code>7300</code> - <code>7320</code></td>
    </tr>
  <tr>
     <td align="left">Enable / disable click sound</td>
     <td align="left"><code>7350</code> / <code>7351</code></td>
    </tr>
    <tr>
     <td align="left">Set brightness level (00-15)</td>
     <td align="left"<td><code>7400</code> - <code>7415</code></td>
    </tr>
    <tr>
     <td align="left"><a href="#the-music-player">Music Player</a>: Play/Stop</td>
     <td align="left"><code>7005</code></td>
    </tr>
    <tr>
     <td align="left"><a href="#the-music-player">Music Player</a>: Previous track</td>
     <td align="left"><code>7002</code></td>
    </tr>
    <tr>
     <td align="left"><a href="#the-music-player">Music Player</a>: Next track</td>
     <td align="left"><code>7008</code></td>
    </tr>
    <tr>
     <td align="left"><a href="#the-music-player">Music Player</a>: Select music folder (0-9)</td>
     <td align="left"><code>7050</code> - <code>7059</code></td>
    </tr>
    <tr>
     <td align="left"><a href="#the-music-player">Music Player</a>: Shuffle off</td>
     <td align="left"><code>7222</code></td>
    </tr>
    <tr>
     <td align="left"><a href="#the-music-player">Music Player</a>: Shuffle on</td>
     <td align="left"><code>7555</code></td>
    </tr> 
    <tr>
     <td align="left"><a href="#the-music-player">Music Player</a>: Go to track 0</td>
     <td align="left"><code>7888</code></td>
    </tr>
    <tr>
     <td align="left"><a href="#the-music-player">Music Player</a>: Go to track xxx</td>
     <td align="left"><code>7888xxx</code></td>
    </tr>
    <tr>
     <td align="left">Play "<a href="#additional-custom-sounds">key1.mp3</a>"</td>
     <td align="left"><code>7501</code> / <code>7001</code></td>
    </tr>
    <tr>
     <td align="left">Play "<a href="#additional-custom-sounds">key2.mp3</a>"</td>
     <td align="left"><code>7502</code></td>
    </tr>
    <tr>
     <td align="left">Play "<a href="#additional-custom-sounds">key3.mp3</a>"</td>
     <td align="left"><code>7503</code> / <code>7003</code></td>
    </tr>
    <tr>
     <td align="left">Play "<a href="#additional-custom-sounds">key4.mp3</a>"</td>
     <td align="left"><code>7504</code> / <code>7004</code></td>
    </tr>
    <tr>
     <td align="left">Play "<a href="#additional-custom-sounds">key5.mp3</a>"</td>
     <td align="left"><code>7505</code></td>
    </tr>
    <tr>
     <td align="left">Play "<a href="#additional-custom-sounds">key6.mp3</a>"</td>
     <td align="left"><code>7506</code> / <code>7006</code></td>
    </tr>
    <tr>
     <td align="left">Play "<a href="#additional-custom-sounds">key7.mp3</a>"</td>
     <td align="left"><code>7507</code> / <code>7007</code></td>
    </tr>
    <tr>
     <td align="left">Play "<a href="#additional-custom-sounds">key8.mp3</a>"</td>
     <td align="left"><code>7508</code></td>
    </tr>
    <tr>
     <td align="left">Play "<a href="#additional-custom-sounds">key9.mp3</a>"</td>
     <td align="left"><code>7509</code> / <code>7009</code></td>
    </tr>
    <tr>
     <td align="left">Play "<a href="#additional-custom-sounds">keyXl.mp3</a>" (X=1-9)</td>
     <td align="left"><code>7511</code> - <code>7519</code></td>
    </tr>
    <tr>
     <td align="left">Display current IP address</td>
     <td align="left"><code>7090</code></td>
    </tr>   
  <tr>
     <td align="left">Display battery charge percentage<sup>1</sup></td>
     <td align="left"><code>7091</code></td>
    </tr>   
  <tr>
     <td align="left">Display battery "Time to empty"<sup>1</sup></td>
     <td align="left"><code>7092</code></td>
    </tr>   
  <tr>
     <td align="left">Display battery voltage<sup>1</sup></td>
     <td align="left"><code>7093</code></td>
    </tr> 
   <tr>
     <td align="left">Toggle <a href="#controlling-tcd-fake-power">Fake-Power control</a></td>
     <td align="left"><code>7096</code></td>
    </tr>
  <!--
   <tr>
     <td align="left">Select volume for Dialogs</td>
     <td align="left"><code>7800</code> - <code>7820</code>&#9166;</td>
    </tr>
  -->
    <tr>
     <td align="left">Disable <a href="#car-setup">Car mode</a><sup>2</sup></td>
     <td align="left"><code>7990</code></td>
    </tr>
    <tr>
     <td align="left">Enable <a href="#car-setup">Car mode</a><sup>2</sup></td>
     <td align="left"><code>7991</code></td>
    </tr>
    <tr>
     <td align="left">Reboot the device<sup>2</sup></td>
     <td align="left"><code>7064738</code></td>
    </tr>
    <tr>
     <td align="left">Toggle firmware update signals at power-up</td>
     <td align="left"><code>7053281</code></td>
    </tr>
</table>

1: Board 1.6M or >= 1.7 required; if LiPo battery is properly connected to battery monitor.<br>
2: Not supported through HA/MQTT [_INJECT_](#the-inject_x-command) command

[Here](CheatSheet.pdf) is a cheat sheet for printing or screen-use.

### Controlling TCD Fake-Power

The Remote can, if so configured, control Fake-Power of a wirelessly connected Time Circuits Display.

By holding _O.O_ when Fake-Power on the Remote is off, the Remote takes over control of Fake-Power on the TCD. The same can be achieved by entering ```7096``` on the TCD keypad.

From now on, whenever you flip the Fake-Power switch on the Remote, the TCD will follow. 

To release Fake-Power control, hold _RESET_ when Fake-Power on the Remote is off.

If the option "Fake-Power controls TCD Fake-Power" is checked in the Web Portal, the Remote will take over Fake-Power control from the TCD at its startup, ie there is no need to initially press _O.O_.

Remarks:
- Buttons _O.O_/_RESET_ need to configured for this function, see [here](#-holding-ooreset-when-fake-power-off).
- The Remote has the highest Fake-Power priority. The TCD's TFC switch and Fake-Power control through HA/MQTT have lower priority; state changes are tracked but do not become effective until the Remote releases Fake-Power control.

## Home Assistant / MQTT

By means of MQTT, the Remote can
- send pre-programmed messages to pre-programmed topics on Futaba Switch activation, and
- be remote controlled through commands sent to **bttf/remote/cmd**.

The Remote supports MQTT protocol versions 3.1.1 and 5.0.

### Send messages through Futaba Switches

In the Web Portal, you can configure MQTT topics and messages for "on" and/or "off" for each of the eight [Futaba Switches](#futaba-switches). This allows for arbitrary functions in your Home Assistant/MQTT realm. You could switch HA-integrated lights on or off, or send ```TIMETRAVEL``` to your [Time Circuits Display](https://tcd.out-a-ti.me) (bttf/tcd/cmd) or ```REFILL``` to your [Dash Gauges](https://dg.out-a-ti.me) (bttf/dg/cmd).

The "on" message will be sent when a switch is put in "on" position, the "off" message when it is returned to "off" position. 

For a video on how this works, see [here](https://youtu.be/SbuL2Bv5uqA?si=R54H7ocUr2Q1ZDAc).

### Control the Remote via MQTT

The Remote can be controlled through messages sent to topic **bttf/remote/cmd**. Supported commands are
- ```AUTOTHROTTLE_ON```, ```AUTOTHROTTLE_OFF```: Enable/disable [auto-throttle](#-auto-throttle)
- ```COASTING_ON```, ```COASTING_OFF```: Enable/disable [coasting](#-coasting-when-throttle-in-neutral)
- ```MOVIEACCEL_ON```, ```MOVIEACCEL_OFF```: Switch between movie and linear [acceleration](#-movie-like-acceleration)
- ```DISPTCDSPD_ON```, ```DISPTCDSPD_OFF```: Enable/disable [speed display while fake-off](#-display-tcd-speed-when-fake-off)
- ```MP_PLAY```: Starts the [Music Player](#the-music-player)
- ```MP_STOP```: Stops the [Music Player](#the-music-player)
- ```MP_NEXT```: Jump to next track
- ```MP_PREV```: Jump to previous track
- ```MP_SHUFFLE_ON```: Enables shuffle mode in [Music Player](#the-music-player)
- ```MP_SHUFFLE_OFF```: Disables shuffle mode in [Music Player](#the-music-player)
- ```MP_FOLDER_x```: x being 0-9, set folder number for [Music Player](#the-music-player)
- ```VOLUME_UP```, ```VOLUME_DOWN```: Increase/decrease volume by a notch
- ```VOLUME_SET_x```: Set volume to x% (x=0-100)
- ```PLAYKEY_x```: Play keyX.mp3 (from SD card), X being in the range from 1 to 9.
- ```PLAYKEY_xL```: Play keyXl.mp3 (from SD card), X being in the range from 1 to 9.
- ```STOPKEY```: Stop playback of keyX file. Does nothing if no keyX file is currently played back.
- ```INJECT_x```: See immediately below.

#### The INJECT_x command

This command allows remote control of the Remote through HA/MQTT in the same way as through the TCD keypad by injecting commands in the Remote's command queue (hence the name). Commands are listed [here](#tcd-remote-command-reference); nearly all are supported. 

To toggle movie/linear mode (```7060```), issue the following command: ```INJECT_7060```

To play "key2.mp3" (```7502```), issue ```INJECT_7502```

To select the 'music1' folder (```7051```), issue ```INJECT_7051```

### Setup

MQTT requires a "broker" such as [mosquitto](https://mosquitto.org/), [Cassandana](https://github.com/mtsoleimani/cassandana), [RabbitMQ](https://www.rabbitmq.com/), [Ejjaberd](https://www.ejabberd.im/), [HiveMQ](https://www.hivemq.com/) or [EMQX](https://www.emqx.com/), to name a few. For proper operation with low latency, running the broker on your local network is recommended.

![STAmode-mqtt](img/stamode-mqtt.png)

The broker's address needs to be configured in the Web Portal. It can be specified by either domain or IP (IP preferred). The default port is 1883. If a different port is to be used, append a ":" followed by the port number to the domain/IP, such as "192.168.1.5:1884". 

If your broker supports protocol version 3.1.1, stick with 3.1.1. Version 5.0 has no advantages, but more overhead.

If your broker does not allow anonymous logins, a username and password can be specified.

Limitations: TLS/SSL not supported; ".local" domains (MDNS, Bonjour) not supported; the machine running the broker must respond to PING (ICMP) echo requests. MQTT is disabled when the Remote is operated in AP-mode or when connected to the TCD run in AP-Mode (TCD-AP).

## Car Setup

If your [Time Circuits Display](https://tcd.out-a-ti.me/) is mounted in a car or other places without a local WiFi network, the following network configuration is recommended:

![STAmode-car](img/stamode-car2.png)

This configuration can easily be achieved by putting both the TCD and the Remote in *Car Mode*:

#### TCD

- Set **_Power save timer_** to 0 (zero) in the "AP-mode settings" section on the *WiFi Configuration* page
- Put your TCD in [*Car Mode*](https://tcd.out-a-ti.me/#car-mode) by issuing keypad command ```991```.

#### Remote

One-time configuration steps:
- Enter the Web Portal on the Remote, click on *Settings* and check that the hostname of the TCD (usually "timecircuits") is present in the  **_Hostname of TCD_** under *Wireless communication (BTTF-Network)* settings.
- Furthermore, on the *WiFi Configuration* page, check that the TCD's WiFi network name (SSID; usually "TCD-AP") and password (if the TCD is configured with a password) are present under *Car mode settings*.

If everything is in place, you can enable Car mode on the Remote by holding the _Calibration_ button for 6 seconds (until a triple-beep is emitted). The Remote will reboot and attempt to connect to the TCD's AP.

You can switch between your "normal" (home, iPhone, ..) WiFi connection and Car mode by holding the _Calibration_ button for 6 seconds. This works in both fake-power on and off states.

To access the Remote's Web Portal in Car mode, connect your handheld or computer to the TCD's WiFi network ("TCD-AP"), and direct your browser to http://dtmremote.local.

  ><details><summary>If that fails...</summary>
  >If connecting to http://dtmremote.local fails due to a name resolution error, go to the TCD's keypad menu, navigate to "BTTFN CLIENTS", and look for the Remote's IP address there; then direct your browser to that IP by using the URL http://a.b.c.d (a-d being the IP address displayed on the TCD display)</details>

## WiFi Power Saving Features

In AP-mode (ie when the device acts as an access point), WiFi can [only be used for the Web Portal](#connecting-to-a-wifi-network). Since changing settings in the Web Portal isn't something done on a regular basis, the Remote can switch off WiFi in AP-mode after a configurable period of time in order to save battery power.

To enable this power-saving feature, navigate to the "WiFi Configuration" page and enter into the field **_Power save timer_** in the "Settings for AP-mode" section the number of minutes that need to elapse from (real-)power-on until WiFi is supposed to be switched off. Anything between 10 and 99 minutes is allowed. Entering 0 disables this feature.

After WiFi has been switched off due to timer expiration, and the option **_Re-enable WiFi on Fake Power_** is checked, WiFi will be re-enabled on fake-power-up, and the timer is restarted (ie WiFi is again switched off after timer expiration).

>If the Remote ended up in AP-mode because the configured WiFi network wasn't reachable on (real-)power up, and the option **_Attempt re-connection on Fake Power_** is checked, the Remote will attempt to connect to the WiFi network on fake-power-on (and, as usual, fall back to AP-mode on failure; the timer is, of course, restarted in that case).

## Firmware Installation / Firmware Update

<!--(for 2.02) The firmware update process consists of uploading a file through the Web Portal. The following instructions apply if your Remote is running 2.01 or later. If your current firmware version is below 2.01, please see [here]() on update instructions.

First, download the firmware file. It is contained in every [Release package](https://github.com/realA10001986/Remote/releases/latest) as an "Asset" and named 
- "**remote-Vx.xxx-XXXX.bin**" for  releases, 
- "**Remote_vX.YY.bin**" for CircuitSetup releases.

> [!TIP]
> If you want to update several props at a time, you can download all current firmwares from one place: https://all.out-a-ti.me

To update the firmware of your Remote
- enter the [Web Portal](#the-web-portal),
- click on "Update & Upload",
- select the downloaded firmware file in the _top_ file selector, and
- click on *Update*.
-->
The firmware consists of two parts: The main firmware, and a sound-pack.

First, download main firmware and sound-pack. Both files are in every [Release package](https://github.com/realA10001986/Remote/releases/latest), and named
- "**remote-Vx.xx.bin**" for A10001986 releases, "**Remote_vX.YY.bin**" for CircuitSetup releases
- "**REMA-RMxx.bin**" for A10001986 releases, "**REMA.bin**" for CircuitSetup releases.

> [!TIP]
> &#127381; If you want to update several props at a time, you can download all current firmwares from one place: https://all.out-a-ti.me

### Main firmware

To update the main firmware of your Remote, 
- enter the [Web Portal](#the-web-portal),
- click on "Update & Upload",
- select the downloaded main firmware file in the _top_ file selector, and
- click on *Update*.

<!--
<details>
<summary>Firmware update without WiFi</summary>
You can also update the firmware of your Remote without using WiFi, by means of an SD card. <i>Your Remote must be running firmware 2.01 or later for this procedure.</i><br>
- Copy the firmware file to the SD card and rename it to <b>remfw.bin</b>,<br>
- put the card in the slot and power up.<br>
</details>
-->

<details>
<summary>Installing on a fresh ESP32...</summary>
If you are using a fresh ESP32, please go <a href="https://install.out-a-ti.me">here</a> and follow the instructions, or - if you are a nerd and want to deal with source code, compilers'n'stuff - see <a href="https://github.com/realA10001986/Remote/blob/master/remote/remote.ino">remote.ino</a> for detailed build and upload information.
</details>

### Sound-pack installation

After updating the main firmware, the sound-pack needs to be installed. 

_Installing the sound-pack requires an [SD card](#initial-setup)._

To update the sound-pack of your Remote, 
- (if the sound-pack is a zip file, extract it. It contains one file named REMA.bin) <!-- delete -->
- enter the [Web Portal](#the-web-portal),
- click on "Update & Upload",
- select the REMA.bin <!-- REMA-RMxx.bin --> file in the _bottom_ <!-- top -->file selector, and
- click on *Upload*. <!-- Update -->

<details>
<summary>Alternative way</summary>
<br>
Alternatively, you can install the sound-pack the following way:
<ul>
<li>Using a computer, copy "REMA.bin" to the root directory of a FAT32 formatted SD card;</li>
<!--<li>Using a computer, copy "REMA-RMxx.bin" to a FAT32 formatted SD card and rename it to "REMA.bin"</li> -->
<li>power down the Remote,</li>
<li>insert this SD card into the slot and</li>
<li>power up the Remote; the sound-pack will be installed automatically.</li>
</ul>
</details>

<!--
## Factory Reset

To reset your Remote to factory default settings, 
- power-down the device (real power, not fake power),
- press the _Calibration_ button and keep it pressed,
- power-up the device,
- wait until the display shows an animation,
- press the _RESET_ button five times within 10 seconds (the display will show "FAC" after the fifth press),
- then release the _Calibration_ button.

This clears all settings to their defaults except
- battery settings,
- Futaba switch type settings.

Since any configured WiFi connection is deleted as well, the Remote will reboot in AP-Mode.

-->


---

## Appendix A: The Web Portal

### Main page
<!--
##### &#9193; Dash Board

This enters the [Dash Board](#the-dash-board).
-->

##### &#9193; WiFi Configuration

This leads to the [WiFi configuration page](#wifi-configuration)

##### &#9193; Settings

This leads to the [Settings page](#settings).

##### &#9193; HA/MQTT Settings

This leads to the [HomeAssistant/MQTT Settings page](#hamqtt-settings).

<!--##### &#9193; ELRS/CRSF Settings

This leads to the [ELRS/CRSF Settings page](#elrscrsf-settings).
-->
##### &#9193; Update & Upload

This leads to the firmware update and audio upload page.

See [here](#firmware-installation--firmware-update) for firmware update instructions.

This page is also for uploading [custom or replacement sound files](#installing-custom--replacement-audio-files) to the SD card:
- Select one or more mp3 file(s) in the _bottom_ file selector (max 16 files at a time) and
- click *Upload*.

---

### WiFi Configuration

Through this page you can either connect your Remote to your local WiFi network or configure AP mode. 

#### <ins>Connecting to an existing WiFi network</ins>

To connect your Remote to your WiFi network, all you need to do is either to click on one of the networks listed at the top or to enter a __Network name (SSID)__, and optionally a __password__ (WPAx). If there is no list displayed, click on "Scan for Networks".

>By default, the Remote requests an IP address via DHCP. However, you can also configure a static IP for the Remote by entering the IP, netmask, gateway and DNS server. All four fields must be filled for a valid static IP configuration. If you want to stick to DHCP, leave those four fields empty.

If there are several APs with identical SSID nearby, the Remote will connect to the first one found, which might not be the one with the strongest signal. It is therefore recommended to select the nearest/strongest AP by its BSSID (AP's MAC address, a unique identifier for a specific AP). You can either manually find out your AP's BSSID and enter it or have it filled out automatically: Click "Scan for networks", then "Show all". If you click on an AP, its BSSID will be copied into BSSID field in the form below. To see which AP is which, hover over the name to see its BSSID as a tooltip.

If the WiFi network the Remote is supposed to connect to wasn't reachable when the Remote was powered up, it will run in AP mode. You can trigger a re-connection attempt by fake-powering it down and up. This technique is also used for WiFi power-saving in AP-mode, see [here](#wifi-power-saving-features).

##### &#9193; Forget Saved WiFi Network

Checking this box (and clicking SAVE) deletes the currently saved WiFi network (SSID and password as well as static IP data) and reboots the device; it will restart in "access point" (AP) mode. See [here](#connecting-to-a-wifi-network).

##### &#9193; Car mode settings

In Car mode, the device connects to the TCD-AP as configured here instead of the WiFi network configured above. 

Enter your TCD's network name (usually "TCD-AP") in **_Network name (SSID) of TCD-AP_** and the TCD's AP password (if configured on the TCD) in **_Password for TCD-AP_**. 

The **_TCD-AP BSSID_** field is optional for you to fill out. The TCD displays its BSSID (unique access point identifier) on its *WiFi Configuration* page, so you could copy it into this field on your Remote. If the _TCD-AP BSSID_ field is left empty, it will be filled out automatically upon the first successful connection to your TCD in Car Mode. This pairs your Remote to your TCD and avoids connecting to other people's TCDs at meet-ups with other cars nearby.
> If you ever need to connect your Remote to a different TCD (or, for instance, swap out your TCD's circuit board), this field needs to be cleared in order to pair your Remote to the new TCD. Note that if the Remote fails to connect to a BSSID-identified TCD, it will boot into [AP-Mode](#connecting-to-a-wifi-network) ("REM-AP").

If you want to enter Car mode immediately after saving your settings, check **_Enable car mode now_**. You can also later toggle between Car mode and normal WiFi connection by holding the _Calibration_ button for 6 seconds (until a triple-beep is emitted).

##### &#9193; Hostname

The device's hostname in the WiFi network. Defaults to 'dtmremote'. This also is the domain name at which the Web Portal is accessible from a browser in the same local network. The URL of the Web Portal then is http://<i>hostname</i>.local (the default is http://dtmremote.local)

If you have more than one Remote in your local network, please give them unique hostnames.

_This setting applies to both AP-mode and when your Remote is connected to a WiFi network._ 

##### &#9193; WiFi connection attempts

Number of times the firmware tries to reconnect to a WiFi network, before falling back to AP-mode. See [here](#connecting-to-a-wifi-network)

##### &#9193; Attempt re-connection on Fake Power

If the configured WiFi network wasn't reachable during power-up (and the Remote, as a result, fell back to AP-mode), and this option is checked, the Remote will re-try to connect to the configured WiFi network upon Fake-Power-On. If this option is unchecked, no connection attempts are made, the Remote will remain in AP-mode until (real-)powered-down.

#### <ins>Settings for AP-mode</ins>

##### &#9193; Network name (SSID) appendix

By default, when your Remote creates a WiFi network of its own ("AP-mode"), this network is named "REM-AP". In case you have multiple Remotes in your vicinity, you can have a string appended to create a unique network name. If you, for instance, enter "-ABC" here, the WiFi network name will be "REM-AP-ABC". Characters A-Z, a-z, 0-9 and - are allowed.

##### &#9193; Password

By default, and if this field is empty, the Remote's own WiFi network ("REM-AP") will be unprotected. If you want to protect your access point, enter your password here. It needs to be 8 characters in length and only characters A-Z, a-z, 0-9 and - are allowed.

If you forget this password and are thereby locked out of your Remote, 
- power-down the device,
- press the _Calibration_ button and keep it pressed,
- power-up the device,
- wait until the display shows an animation,
- press button _O.O_ twice within 10 seconds<!-- (the display will show "RST" after the second press) -->,
- wait until the display shows "RST",
- then release the _Calibration_ button.

The Remote will boot and start the access point - this once - without a password, thereby giving you an opportunity to connect without a password and to either look up or change said password. When you reboot or power-cycle the Remote, REM-AP will be password protected again.

##### &#9193; WiFi channel

Here you can select one out of 11 channels or have the Remote choose a random channel for you. The default channel is 1. Preferred are channels 1, 6 and 11.

WiFi channel selection is key for a trouble-free operation. Disturbed WiFi communication can lead to disrupted sequences, packet loss, hanging or freezing props, and other problems. A good article on WiFi channel selection is [here](https://community.ui.com/questions/Choosing-the-right-Wifi-Channel-on-2-4Ghz-Why-Conventional-Wisdom-is-Wrong/ea2ffae0-8028-45fb-8fbf-60569c6d026d).

If a WiFi Scan was done (which can be triggered by clicking "Scan for Networks"), 

- a list of networks is displayed at the top of the page; click "Show All" to list all networks including their channel;
- a "proposed channel" is displayed near the "WiFi channel" drop-down, based on a rather simple heuristic. The banner is green when a channel is excellent, grey when it is impeded by overlapping channels, and when that banner is red operation in AP mode is not recommended due to channels all being used.

The channel proposition is based on all WiFi networks found; it does not take non-WiFi equipment (baby monitors, cordless phones, Bluetooth devices, microwave ovens, etc) into account. 

##### &#9193; Power save timer

See [here](#wifi-power-saving-features).

##### &#9193; Re-enable WiFi on Fake Power

If a power save timer is configured and has expired, and this option is checked, the Remote will re-enable WiFi upon Fake-Power-On. If this option is unchecked, WiFi will **not** be re-enabled, it will stay off until (real-)power down. See also [here](#wifi-power-saving-features).

---

### Settings

#### <ins>Basic settings</ins>

##### &#9193; Auto throttle

If this is checked, acceleration is, after being started by pushing the throttle stick up, continued even if the stick is released into neutral. Acceleration is stopped when pulling down the throttle stick or when 88mph is reached.

This setting can quickly be toggled by holding the _RESET_ button, if [so configured](#-holding-reset-when-fake-power-on).

##### &#9193; Coasting when throttle in neutral

Normally, when this is unchecked, keeping the throttle in neutral (center) position holds the current speed. If this option is checked, speed will slowly decrease in neutral, just like a car when the kludge is held down or the gear is in neutral.

##### &#9193; Movie-like acceleration

The Remote knows to modes of acceleration: "Movie mode" and "linear".

In movie mode, acceleration changes with speed. At lower speeds, it is faster, and will gradually become slower as speed increases. The pace matches the movie mostly; unfortunately, the remote is only shown for a very few seconds and timing is inconsistent (to say the least), so some interpolations were required.

In linear mode, the acceleration curve is a straight line, ie the time between each mph is the same.

##### &#9193; Play throttle-up sound on throttle-up

This option selects whether the "throttle up" sound is played only at speed 0, or whenever the throttle lever is moved up from neutral, regardless of current speed.

##### &#9193; Play acceleration 'click' sound

Check this to play a click sound for each "mph" while accelerating. Uncheck to stay mute. Note that the click is only played when accelerating, not with reducing speed.

##### &#9193; Display TCD speed when fake-off

When this is checked, the Remote (when fake-powered off) shows whatever the TCD displays on its speedo. For instance, if your TCD is in a car along with a GPS-equipped speedo, the Remote can show the GPS speed.

#### <ins>Music Player settings</ins>

##### &#9193; Music folder

Selects the current music folder, can be 0 through 9. 

This can also be set/changed through a TCD keypad via BTTFN (```7050``` - ```7059```). Such a change will be saved immediately.

#### <ins>Settings for BTTFN communication</ins>

##### &#9193; Hostname of TCD

To connect your Remote to a Time Circuits Display wirelessly ("BTTF-Network"), enter the TCD's hostname - usually 'timecircuits' - here. Although specifying the TCD's IP address is supported as well, the hostname is preferred because it makes your setup independent of the network environment.

##### &#9193; Remote Fake-Power controls TCD Fake-Power

This selects the power-up behavior of Fake-Power control over the TCD.

If this option is checked, the Remote takes over Fake-Power control from the TCD when booting. If the TCD is powered-up after the Remote, it will recognize the Remote's state and stay silent and dark until the Remote is fake-powered up.

If this option is unchecked, you need to hold _O.O_ to gain Fake-Power control on the TCD, as described [here](#controlling-tcd-fake-power).

##### &#9193; Play sound on TCD alarm

If a TCD is connected via BTTFN or MQTT, the Remote visually signals when the TCD's alarm sounds. If you want to play an alarm sound, check this option.

##### &#9193; Switch to refill Plutonium

Here you can select a [Futaba Switch](#futaba-switches) which, when activated, sends a ```REFILL``` command to the [Dash Gauges](https://dg.out-a-ti.me) through the TCD. This is useful for silencing the Dash Gauges after a Time Travel.

#### <ins>Other settings</ins>

##### &#9193; Save secondary settings on SD

_Please leave this option checked. It is safe to have this option checked even with no SD card present._

If this is checked, some settings are stored on the SD card. This helps to minimize write operations to the internal flash memory and to prolong the lifetime of your Remote. Apart from Flash Wear, there is another reason for using an SD card for settings: The Remote needs to save data from time to time. Writing data to internal flash memory can cause delays of up to 1.5 seconds, which interrupt sound playback and have other undesired effects.

If you want copy settings from one SD card to another, do as follows:
- With the old SD card still in the slot, enter the Web Portal, turn off _Save secondary settings on SD_, and click "SAVE".
- After the Remote has rebooted, power down, and swap the SD card for your new one.
- Power-up the Remote, enter the Web Portal, re-enable _Save secondary settings on SD_, and click "SAVE".

#### <ins>Button assignment settings</ins>

##### &#9193; Holding O.O/RESET when Fake-Power off

This selects what happens when you hold the _O.O_ or _RESET_ button for 2 seconds when Fake-Power is off:

- _adjusts display brightness_: _O.O_ increases display brightness, _RESET_ decreases it.
- _takes/releases control of TCD Fake Power_: _O.O_ takes over [TCD Fake-Power control](#controlling-tcd-fake-power), _RESET_ releases it.

##### &#9193; Pressing O.O when Fake-Power on

This selects what happens when you (briefly) press the _O.O_ button when Fake-Power is on:

- _Plays previous track in Music Player_: As it says, as part of Music Player control, _O.O_ jumps to the previous track.
- _Makes throttle-up trigger a time travel_: Briefly pressing _O.O_ prepares a Time Travel, which is then triggered when pushing the throttle stick upward.

##### &#9193; Holding RESET when Fake-Power on

This selects what happens when you hold the _RESET_ button when Fake-Power is on:

- _toggles shuffle in Music Player_: As it says, as part of Music Player control, it toggles the shuffle setting.
- _toggles auto-throttle_: Holding _RESET_ toggles the [auto-throttle](#-auto-throttle) setting.

#### <ins>Hardware configuration settings</ins>

##### &#9193; Switch x is maintained switch

In case you connected one or more of the Futaba's toggle [switches](#futaba-switches) to the Control Board, these options let the firmware know if a switch is of "maintained" or "momentary" type.

##### &#9193; Maintained: Play audio on ON only

If this is unchecked, audio is played on every flip (OFF->ON, ON->OFF) of a maintained switch. If checked, keyX is only played when the switch is brought into "on" position. Check this if using three-position switches where the two ON positions are wired to different switches on the Control Board.

##### &#9193; Use Futaba Power LED

This setting is for using the Futaba's original power LED. If this LED isn't connected to the control board, this setting has no effect.

If unchecked, the power LED stays dark, which is the default. If checked, the power LED lights up on either real power or fake power.

##### &#9193; Power LED on fake power

If unchecked, the power LED lights up on real power. If checked, it does so on fake power.

##### &#9193; Use Futaba Battery Level Meter

This setting is for using the Futaba's original battery level meter. If this meter isn't connected to the control board, this setting has no effect.

If unchecked, the level meter stays at zero, which is the default. If checked, the level meter shows a fictitious battery level of around 75%.

Please note that the meter does not show actual battery level; the built-in battery monitor, as described below, only works through the Stanley display.

##### &#9193; Level Meter on fake power

If unchecked, the level meter comes to life on real power. If checked, it does so on fake power.

#### <ins>Battery monitoring</ins>

##### &#9193; Battery monitoring/warnings

Enable or disable battery monitoring and respective warnings. Battery monitoring requires using Control Board versions 1.6M or >= 1.7, plus a properly connected LiPo battery.

If the battery level is lower than 8 percent, a warning is issued. The way it is given depends on hardware and software settings, see [here](#battery-monitoring).

##### &#9193; Battery type

Battery monitoring only works reliably with the LiPo batteries listed. Select the type you are using.

The battery CircuitSetup supplies as part of their kit is of the 3.7/4.2V type.

##### &#9193; Capacity per cell (1000-6000)

Battery monitoring requires knowledge about the cell capacity. Note that the capacity _per cell_ is required to be entered. Most batteries consist of two or more cells; in that case divide the nominal capacity by the number of cells and enter the number here.

The battery CircuitSetup supplies as part of their kit is a dual-cell 5000mAh LiPo battery. The value to enter here is therefore 2500.

---

### HA/MQTT Settings

##### &#9193; Home Assistant support (MQTT)

If checked, the Remote will connect to the broker (if configured) and send and receive messages via [MQTT](#home-assistant--mqtt)

##### &#9193; Broker IP[:port] or domain[:port]

The broker server address. Can be a domain (eg. "myhome.me") or an IP address (eg "192.168.1.5"). The default port is 1883. If a different port is to be used, it can be specified after the domain/IP and a colon ":", for example: "192.168.1.5:1884". Specifying the IP address is preferred over a domain since the DNS call adds to the network overhead. ".local" (MDNS) domains are not supported.

##### &#9193; Protocol version

The firmware supports MQTT 3.1.1 and 5.0. There is no difference in features, so there is no advantage in selecting 5.0. This was implemented only for brokers that do not support 3.1.1.

##### &#9193; User[:Password]

The username (and optionally the password) to be used when connecting to the broker. Can be left empty if the broker accepts anonymous logins.

##### &#9193; Switch x topic

The MQTT topic for on/off messages sent upon flipping a [Futaba Switch](#futaba-switches). Nothing is published/sent if the topic is empty.

##### &#9193; Switch x message on ON/OFF

The MQTT message to publish to the switch's topic when a switch is put into "on" or "off" position (or, in case of a button: is pressed/released). If a field is empty, nothing is published/sent.

<!--
#### Events only published in stand-alone mode

##### &#9193; Topic for time travel events

In stand-alone operation, ie when not connected to a TCD, the Remote can send MQTT messages on time travel and re-entry. This field defines the MQTT _topic_ to send those messages to. If left empty, no messages are sent.

##### &#9193; Message for time travel start

This defines the MQTT _message_ to send on time travel start.

##### &#9193; Message for re-entry

This defines the MQTT _message_ to send on re-entry, ie the end of a time travel sequence.
-->

---

<!--
## Appendix B: Firmware Updates for Old Versions

Prior to version 2.01, the firmware consisted of two parts: The main firmware and a sound-pack.

In order to update a Remote with a firmware version below 2.01, these two files are provided in the install/split/ folder and named
- "**remote-FW-Vx.xxx-XXXX.bin**" and
- "**REMA-RMxx.bin**".

### Main firmware

To update the main firmware of your Remote  
- enter the [Web Portal](#the-web-portal),
- click on "Update & Upload",
- select the downloaded main firmware file in the _top_ file selector, and
- click on *Update*. 

### Sound-pack

After updating the main firmware, the sound-pack needs to be uploaded.

_Installing/updating the sound-pack requires an [SD card](#initial-setup)._

To update the sound-pack of your Remote 
- enter the [Web Portal](#the-web-portal),
- click on "Update & Upload",
- select the REMA-RMxx.bin file in the _top_ file selector, and
- click on *Update*. 
-->

## Appendix B: Display messages

- "INS" -> "SND" -> "PCK": Please install/update the [sound pack](#sound-pack-installation)
- "BAT": Battery is low
- "CAL", "UP", "DN": Shown during [calibration](#calibration)
- "ERR": Error while installing the sound-pack or during calibration. Please try again.
- "FUL": Battery is full, ie 100% charged
- "IP": IP address is going to be shown.
- "RST": WiFi password temporarily cleared; static IP permanently deleted
- "UPD": Firmware update available. Shown briefly at power-up.

---
_Text & images: (C) Thomas Winischhofer ("A10001986"). See LICENSE._ [Source](https://remote.out-a-ti.me)  
_No generative AI or automated code-completion tools were used in the development of this project. This statement does, however, not apply to the ELRS/CRFS version from CircuitSetup._   
_Other props: [Time Circuits Display](https://tcd.out-a%2dti.me) ... [Flux Capacitor](https://fc.out-a%2dti.me) ... [SID](https://sid.out-a%2dti.me) ... [Dash Gauges](https://dg.out-a%2dti.me) ... [VSR](https://vsr.out-a%2dti.me) ... [TFC](https://tfc.out-a%2dti.me) ... [Jukebox](https://jb.out-a%2dti.me)_
