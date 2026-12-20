<!-- Improved compatibility of back to top link: See: https://github.com/Artemia76/Ham-ESP32-RPT/pull/73 -->
<a id="readme-top"></a>
<!--
*** Thanks for checking out the Best-README-Template. If you have a suggestion
*** that would make this better, please fork the repo and create a pull request
*** or simply open an issue with the tag "enhancement".
*** Don't forget to give the project a star!
*** Thanks again! Now go create something AMAZING! :D
-->



<!-- PROJECT SHIELDS -->
<!--
*** I'm using markdown "reference style" links for readability.
*** Reference links are enclosed in brackets [ ] instead of parentheses ( ).
*** See the bottom of this document for the declaration of the reference variables
*** for contributors-url, forks-url, etc. This is an optional, concise syntax you may use.
*** https://www.markdownguide.org/basic-syntax/#reference-style-links
-->
[![Contributors][contributors-shield]][contributors-url]
[![Forks][forks-shield]][forks-url]
[![Stargazers][stars-shield]][stars-url]
[![Issues][issues-shield]][issues-url]
[![GPL v3][license-shield]][license-url]



<!-- PROJECT LOGO -->
<br />
<div align="center">
  <a href="https://github.com/Artemia76/Ham-ESP32-RPT">
    <img src="images/logo.png" alt="Logo" width="80" height="80">
  </a>

<h3 align="center">HAM-ESP32-RPT</h3>

  <p align="center">
    An ESP32 Based repeater
    <br />
    <a href="https://github.com/Artemia76/Ham-ESP32-RPT"><strong>Explore the docs »</strong></a>
    <br />
    <br />
    <a href="https://github.com/Artemia76/Ham-ESP32-RPT">View Demo</a>
    &middot;
    <a href="https://github.com/Artemia76/Ham-ESP32-RPT/issues/new?labels=bug&template=bug-report---.md">Report Bug</a>
    &middot;
    <a href="https://github.com/Artemia76/Ham-ESP32-RPT/issues/new?labels=enhancement&template=feature-request---.md">Request Feature</a>
  </p>
</div>



<!-- TABLE OF CONTENTS -->
<details>
  <summary>Table of Contents</summary>
  <ol>
    <li>
      <a href="#about-the-project">About The Project</a>
      <ul>
        <li><a href="#built-with">Built With</a></li>
      </ul>
    </li>
    <li>
      <a href="#getting-started">Getting Started</a>
      <ul>
        <li><a href="#prerequisites">Prerequisites</a></li>
        <li><a href="#installation">Installation</a></li>
      </ul>
    </li>
    <li><a href="#usage">Usage</a></li>
    <li><a href="#roadmap">Roadmap</a></li>
    <li><a href="#contributing">Contributing</a></li>
    <li><a href="#license">License</a></li>
    <li><a href="#contact">Contact</a></li>
    <li><a href="#acknowledgments">Acknowledgments</a></li>
  </ol>
</details>



<!-- ABOUT THE PROJECT -->
## About The Project

[![Product Name Screen Shot][product-screenshot]](https://example.com)

This project aim to purpose universal HAM Radio Analog Repeater based on ESP32 MCU.

It based on :
  * ESP32-S3 DevKit Wroom board
  * PmodI2S2 ADC + DAC I2S moodule
  * INA 219 I2C Voltage measurement chip

In addition (optional) we add :
  * Audio monitoring amplifier
  * Test button
  * Red an Green LED state indication

The Repeater feature are :
  * Stream in the RX audio
  * Stream out the TX audio
  * Play start and end announce
  * Detect 1750 Hz tone to engage
  * Read RSSI value by using voltage reading through _ina219 chip
  * TOT ( time out timer) management
  * Web management through WiFi
  * 

<p align="right">(<a href="#readme-top">back to top</a>)</p>



### Built With


* [![PIO Arduino][PIO.js]][PIO-url]

KiCAD for PCB design

Audacity for wav design

<p align="right">(<a href="#readme-top">back to top</a>)</p>



<!-- GETTING STARTED -->
## Getting Started

This is an example of how you may give instructions on setting up your project locally.
To get a local copy up and running follow these simple example steps.

### Prerequisites

**VS Code**
This project need Microsoft [VS Code IDE](https://code.visualstudio.com)

**PIO Arduino**
Search for `pioarduino` on the [Visual Studio Code Marketplace](https://marketplace.visualstudio.com/search?term=pioarduino&target=VSCode&category=All%20categories&sortBy=Relevance) and follow the documentation [PlatformIO IDE for VSCode](http://docs.platformio.org/page/ide/vscode.html) how to install.

### Installation

_Below is an example of how you can instruct your audience on installing and setting up your app. This template doesn't rely on any external dependencies or services._

1. Clone the repo
   ```sh
   git clone https://github.com/Artemia76/Ham-ESP32-RPT.git
   ```
3. Open folder in VS Code
   
4. Build and send the firmware **and** the web files: `Upload` and `Upload Filesystem Image` in PlatformIO, on the USB
   connector labelled `TTL` (or `UART`)

There is nothing to edit before building: the same firmware suits every device, its network is set up afterwards.

`pio run -t factory` builds `ham-esp32-rpt-factory.bin`, a single image with everything for a new device. It can be sent
without PlatformIO. It erases the settings and accounts of a device already in use:
```sh
esptool --chip esp32s3 write-flash 0 ham-esp32-rpt-factory.bin
```

The images of each version are on the [releases page](https://github.com/Artemia76/Ham-ESP32-RPT/releases).

### Network setup

Without network settings, the device opens its own WiFi network, called the setup portal:

1. Connect a phone or a computer to the network `HAM-RPT-XXXX`, password `ham-esp32-rpt`
2. The setup page opens by itself on most phones, otherwise go to `http://192.168.4.1`
3. Choose the WiFi network (2.4 GHz), enter its password and the name of the repeater, then save
4. The device restarts. The web interface is available at `http://<name>.local` on the local network (mDNS)

The new settings are on trial: without connection after 2 minutes, the device goes back to the previous ones, or to the
portal. They can be changed later in the `Système` tab, with the same trial.

To open the portal again, hold the announce button (GPIO 11) while powering the device, until both LEDs light up, about
5 seconds. It closes after 10 minutes if it is not used. The password of the portal is public: anyone within range can
use it while it is open.

### USB connectors

| Connector | Use |
|---|---|
| `TTL` / `UART` | Upload and logs, 115200 bauds |
| `OTG` / `USB` | Setup console, no logs. Upload is also possible |

The console offers the same settings as the portal, in a serial terminal: `help`, `show`, `ssid <name>`,
`pass <password>`, `host <name>`, `save`, `reset`. `save` stores the settings without trial, to prepare a device away from
its future network. `reset` erases the network settings only.

With both connectors plugged in, PlatformIO may choose the wrong one. Give the port to use:
`pio run -t upload --upload-port <port>`, `pio device monitor --port <port>`.

### Debug messages

`pio run -e debug -t upload` builds and sends the same firmware with the debug messages. They are not compiled otherwise.

### Coming from a firmware with `env.hpp`

The WiFi network and its password are kept by the update. The name of the repeater goes back to `ham-esp32-rpt`: the
address changes, set the name again in the `Système` tab. `include/env.hpp` is no longer used and can be deleted.

<p align="right">(<a href="#readme-top">back to top</a>)</p>



### Update through the web interface

The first installation is done with USB. The next ones can be done from the web interface, `Système` tab, with an administrator account:

* `firmware.bin` and `littlefs.bin` are in `.pio/build/esp32-s3-devkitc-1/` after `Build` and `Build Filesystem Image`
* The repeater is stopped during the update and restarts by itself. It is refused while transmitting
* A new firmware is confirmed once audio, WiFi and web server work. Otherwise the previous one comes back within 5 minutes
* If the web files are lost, the recovery page `http://<address>/recovery` is still available
* The announces loaded by the user are kept, unless the power is lost while `littlefs.bin` is being sent

The default account is `admin` / `admin`, its password must be changed at the first connection. The web interface uses plain
HTTP: keep it on a local network or behind a VPN, never open it to the Internet.

### Announces

The `Annonces` tab chooses the start announce, the roger beep and the end announce, or none of them. Moderators and
administrators can load their own files, rename and remove them. Every account can play and download them.

* 10 seconds at most for each file, about 3 MB in total
* The browser converts the sound (wav, or any format it can read) to 22050 Hz, mono, 16 bits. The repeater refuses the others
* The browser also plays the files: nothing is transmitted, and the volume set for the repeater is not applied
* Changes wait for the end of the transmission. The repeater does not answer calls while a file is written, a few seconds
* The files delivered with the firmware cannot be changed. One of them is used if the chosen file is missing
* The factory image erases the loaded files. `Télécharger` gives a copy of each one

### Public audio streaming

See [relay/README.md](relay/README.md).

### Tests

`test/host/run.sh` runs the hardware independent tests on a PC.

### Releases

GitHub runs these tests and builds the firmware for each pull request, the files are attached to the run. To release a version:

1. Push a tag on `main`: `git tag v1.0.0 && git push origin v1.0.0`
2. GitHub builds the files and makes a **draft** release
3. Try the factory image on a blank board, then publish the draft

<!-- USAGE EXAMPLES -->
## Usage

Use this space to show useful examples of how a project can be used. Additional screenshots, code examples and demos work well in this space. You may also link to more resources.

_For more examples, please refer to the [Documentation](https://example.com)_

<p align="right">(<a href="#readme-top">back to top</a>)</p>



<!-- ROADMAP -->
## Roadmap

- [x] Audio 1750 Hz FFT Detection
- [x] Repeater Sequence
- [X] Web Management
- [X] Permanent Memory
- [ ] PCB Design

See the [open issues](https://github.com/Artemia76/Ham-ESP32-RPT/issues) for a full list of proposed features (and known issues).

<p align="right">(<a href="#readme-top">back to top</a>)</p>



<!-- CONTRIBUTING -->
## Contributing

Contributions are what make the open source community such an amazing place to learn, inspire, and create. Any contributions you make are **greatly appreciated**.

If you have a suggestion that would make this better, please fork the repo and create a pull request. You can also simply open an issue with the tag "enhancement".
Don't forget to give the project a star! Thanks again!

1. Fork the Project
2. Create your Feature Branch (`git checkout -b feature/AmazingFeature`)
3. Commit your Changes (`git commit -m 'Add some AmazingFeature'`)
4. Push to the Branch (`git push origin feature/AmazingFeature`)
5. Open a Pull Request

### Top contributors:

<a href="https://github.com/Artemia76/Ham-ESP32-RPT/graphs/contributors">
  <img src="https://contrib.rocks/image?repo=Artemia76/Ham-ESP32-RPT" alt="contrib.rocks image" />
</a>

<p align="right">(<a href="#readme-top">back to top</a>)</p>



<!-- LICENSE -->
## License

Copyright (c) 2024-2026 Gianni Peschiutta (F4IKZ) and contributors.

Distributed under the GNU General Public License, version 3 or later. See [LICENSE.txt](LICENSE.txt) for the whole text, and
[THIRD_PARTY.md](THIRD_PARTY.md) for the libraries and documents under other licenses.

Every source file starts with its copyright and license, `scripts/check_license.py` checks it.

<p align="right">(<a href="#readme-top">back to top</a>)</p>



<!-- CONTACT -->
## Contact

F4IKZ - [@Neophile76](https://twitter.com/artemia76) - neophile76@gmail.com

Project Link: [https://github.com/Artemia76/Ham-ESP32-RPT](https://github.com/Artemia76/Ham-ESP32-RPT)

<p align="right">(<a href="#readme-top">back to top</a>)</p>



<!-- ACKNOWLEDGMENTS -->
## Acknowledgments

Use this space to list resources you find helpful and would like to give credit to. I've included a few of my favorites to kick things off!

* [Choose an Open Source License](https://choosealicense.com)
* [GitHub Emoji Cheat Sheet](https://www.webpagefx.com/tools/emoji-cheat-sheet)
* [Malven's Flexbox Cheatsheet](https://flexbox.malven.co/)
* [Malven's Grid Cheatsheet](https://grid.malven.co/)
* [Img Shields](https://shields.io)
* [GitHub Pages](https://pages.github.com)
* [Font Awesome](https://fontawesome.com)
* [React Icons](https://react-icons.github.io/react-icons/search)

<p align="right">(<a href="#readme-top">back to top</a>)</p>



<!-- MARKDOWN LINKS & IMAGES -->
<!-- https://www.markdownguide.org/basic-syntax/#reference-style-links -->
[contributors-shield]: https://img.shields.io/github/contributors/Artemia76/Ham-ESP32-RPT.svg?style=for-the-badge
[contributors-url]: https://github.com/Artemia76/Ham-ESP32-RPT/graphs/contributors
[forks-shield]: https://img.shields.io/github/forks/Artemia76/Ham-ESP32-RPT.svg?style=for-the-badge
[forks-url]: https://github.com/Artemia76/Ham-ESP32-RPT/network/members
[stars-shield]: https://img.shields.io/github/stars/Artemia76/Ham-ESP32-RPT.svg?style=for-the-badge
[stars-url]: https://github.com/Artemia76/Ham-ESP32-RPT/stargazers
[issues-shield]: https://img.shields.io/github/issues/Artemia76/Ham-ESP32-RPT.svg?style=for-the-badge
[issues-url]: https://github.com/Artemia76/Ham-ESP32-RPT/issues
[license-shield]: https://img.shields.io/github/license/Artemia76/Ham-ESP32-RPT.svg?style=for-the-badge
[license-url]: https://github.com/Artemia76/Ham-ESP32-RPT/blob/main/LICENSE.txt
[product-screenshot]: images/screenshot.jpg
[PIO.js]: https://img.shields.io/badge/pioarduino-000000?style=for-the-badge&logo=pioarduino&logoColor=white
[PIO-url]: https://github.com/pioarduino
