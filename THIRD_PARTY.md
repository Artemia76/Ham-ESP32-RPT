# Third-party components

Ham-ESP32-RPT is distributed under the GNU General Public License, version 3 or later, see [LICENSE.txt](LICENSE.txt).
It uses the components below, under their own licenses.

## Included in the firmware

| Component | License |
|---|---|
| [arduino-audio-tools](https://github.com/pschatzmann/arduino-audio-tools) 1.3.0, Phil Schatzmann | GPL-3.0 |
| FFTReal (in arduino-audio-tools), Laurent de Soras | WTFPL 2 |
| [ESPAsyncWebServer](https://github.com/ESP32Async/ESPAsyncWebServer) 3.12.1 | [LGPL-3.0](https://www.gnu.org/licenses/lgpl-3.0.html) |
| [AsyncTCP](https://github.com/ESP32Async/AsyncTCP) 3.6.1 | [LGPL-3.0](https://www.gnu.org/licenses/lgpl-3.0.html) |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) 7, Benoit Blanchon | MIT, text below |
| [INA219](https://github.com/RobTillaart/INA219) 0.4.2, Rob Tillaart | MIT, text below |
| [Arduino core for the ESP32](https://github.com/espressif/arduino-esp32) 4.0.0 | [LGPL-2.1 or later](https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html) |
| [ESP-IDF](https://github.com/espressif/esp-idf) 6.1.1, Espressif Systems | [Apache-2.0](https://www.apache.org/licenses/LICENSE-2.0), and [others for its components](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/COPYRIGHT.html) |

## Included in the web files

| Component | License |
|---|---|
| [W3.CSS](https://www.w3schools.com/w3css/) 4.15 (`data/web/w3.css`), Jan Egil and Borge Refsnes | Free to use, no license needed according to its authors |
| normalize.css (extract in W3.CSS), Nicolas Gallagher and Jonathan Neal | MIT |

## Used by the streaming relay, not distributed here

Icecast (GPL-2.0), FFmpeg (LGPL-2.1 or later, GPL for some parts), Caddy (Apache-2.0), installed when the images are built.

## Documents

The documents of the manufacturers are not distributed here:

- [ESP32-S3 data sheet](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf)
- [ESP32-S3-DevKitC-1 board and pinout](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)
- [CS4344 data sheet](https://statics.cirrus.com/pubs/proDatasheet/CS4344-45-48_F2.pdf) (audio output)
- [CS5343 data sheet](https://statics.cirrus.com/pubs/proDatasheet/CS5343-44_F5.pdf) (audio input)
- [Pmod I2S2 reference and schematic](https://digilent.com/reference/pmod/pmodi2s2/start)

## Sounds

The sounds in `data/wav/` were made with sound synthesis for this project.

## License texts

### ArduinoJson

    The MIT License (MIT)
    ---------------------

    Copyright © 2014-2026, Benoit BLANCHON

    Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

    The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

    THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

### INA219

    MIT License

    Copyright (c) 2021-2026 Rob Tillaart

    Permission is hereby granted, free of charge, to any person obtaining a copy
    of this software and associated documentation files (the "Software"), to deal
    in the Software without restriction, including without limitation the rights
    to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
    copies of the Software, and to permit persons to whom the Software is
    furnished to do so, subject to the following conditions:

    The above copyright notice and this permission notice shall be included in all
    copies or substantial portions of the Software.

    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
    OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
    SOFTWARE.
