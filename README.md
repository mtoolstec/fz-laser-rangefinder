# FZLRF — Laser Rangefinder for Flipper Zero

![3D render of a white Flipper Zero with the orange and white FZLRF module attached](https://cdn.jsdelivr.net/gh/mtoolstec/fz-laser-rangefinder@0fd4ab7/docs/images/assembly.png)

**FZLRF 1.0** measures distance, estimates height and checks level with a Flipper Zero and an external laser module.

## 3D printable enclosure

| Part | Preview | Download |
| --- | --- | --- |
| Upper cover | [View in 3D](enclosure/FZLRF-Upper.stl) | [Upper STL](https://raw.githubusercontent.com/mtoolstec/fz-laser-rangefinder/main/enclosure/FZLRF-Upper.stl) |
| Lower cover | [View in 3D](enclosure/FZLRF-Lower.stl) | [Lower STL](https://raw.githubusercontent.com/mtoolstec/fz-laser-rangefinder/main/enclosure/FZLRF-Lower.stl) |

Import each part separately in millimetres at 100% scale. The files retain their assembly coordinates. Orient each cover on the print bed before slicing.

## Screenshots

Actual device captures. Readings reflect the conditions at capture time.

<table>
  <tr>
    <th>Main menu</th>
    <th>Single measurement</th>
    <th>Height: align baseline</th>
  </tr>
  <tr>
    <td align="center"><img src="https://cdn.jsdelivr.net/gh/mtoolstec/fz-laser-rangefinder@0fd4ab7/docs/images/screen-menu.png" alt="Main menu" width="160"></td>
    <td align="center"><img src="https://cdn.jsdelivr.net/gh/mtoolstec/fz-laser-rangefinder@0fd4ab7/docs/images/screen-single.png" alt="Single distance measurement" width="160"></td>
    <td align="center"><img src="https://cdn.jsdelivr.net/gh/mtoolstec/fz-laser-rangefinder@0fd4ab7/docs/images/screen-height-baseline.png" alt="Height baseline with Level OK guidance" width="160"></td>
  </tr>
  <tr>
    <th>Height: result</th>
    <th>Level: flat</th>
    <th>Level: edge</th>
  </tr>
  <tr>
    <td align="center"><img src="https://cdn.jsdelivr.net/gh/mtoolstec/fz-laser-rangefinder@0fd4ab7/docs/images/screen-height-result.png" alt="Height result with relative angle and slope distance" width="160"></td>
    <td align="center"><img src="https://cdn.jsdelivr.net/gh/mtoolstec/fz-laser-rangefinder@0fd4ab7/docs/images/screen-level-flat.png" alt="Two-axis bubble level" width="160"></td>
    <td align="center"><img src="https://cdn.jsdelivr.net/gh/mtoolstec/fz-laser-rangefinder@0fd4ab7/docs/images/screen-level-edge.png" alt="Edge level rotated to portrait orientation" width="160"></td>
  </tr>
</table>

## Controls

| Mode | Controls |
| --- | --- |
| **Single** | OK: measure/stop. Hold OK: toggle aiming laser. |
| **Scan** | OK: start/stop. Choose a 0.5, 1, 2, or 5-second interval in Setup. |
| **Height** | The laser starts automatically. Hold level for the baseline, then aim at the target and press OK. Down stops the laser. Back from a result returns to the baseline step. |
| **3D Dist** | With a QMI8658C, keep still during gyro calibration. Press OK at A, then at B to estimate the distance between points. Down stops the laser. |
| **Level** | Lay flat for a two-axis bubble or stand on edge for a level ruler. Hold OK while still to calibrate; short OK retries sensor detection. |
| **About** | Right: open the shop URL/NFC page. Left or Up: return. Tap a phone to read the NFC link. |
| **Setup** | Up/Down: select. Left/Right or OK: change mode, units, interval, sound, or vibration. Settings save automatically. |

Back returns to the menu; hold Back to exit. In Height, a centered baseline turns the LED green and triggers one short tone when sound is enabled.

Height reports a reference height difference (`H = slope distance × sin(relative angle)`), not total height above ground. Sensor mounting affects orientation and calibration.

## Build and install

Install [ufbt](https://github.com/flipperdevices/flipperzero-ufbt) and select an SDK compatible with your device firmware:

```sh
git clone https://github.com/mtoolstec/fz-laser-rangefinder.git
cd fz-laser-rangefinder/firmware
ufbt
ufbt launch
```

Alternatively, copy the generated `firmware/dist/flipper_lrf.fap` to `apps/GPIO/` on the SD card. Open **Apps → GPIO → Laser Rangefinder**.

CI builds with the release SDK and archives the FAP. See the [Catalog release guide](.github/RELEASING.md).

## Wiring

| Flipper Zero | ZB-LM1A | Signal |
| --- | --- | --- |
| 9 / 3V3 | 6, 7 / VCC | Power |
| 11 or 18 / GND | 4, 5 / GND | Ground |
| 13 / TX | 2 / RXD | Flipper → module |
| 14 / RX | 3 / TXD | Module → Flipper |
| 17 / 1W | 1 / PWREN | Wake/sleep |

Disconnect power before wiring. Verify the module's pin markings and remove the PWREN–VCC jumper when using PWREN control. Use **3.3 V TTL**, not 5 V or RS-232. Never point the laser at eyes.

**Optional tilt sensor** — LIS3DH at `0x18` or QMI8658C at `0x6A`. Connect SDA to 15/C1 and SCL to 16/C0 with 4.7 kΩ pull-ups to 3V3. For LIS3DH connect VDD/VDD_IO/CS to 3V3 and GND/SA0 to GND. The 3D Dist menu appears only when the app detects a QMI8658C.

## Development

Run the host regression suites from the repository root.

```sh
bash tests/run.sh
SANITIZE=1 bash tests/run.sh
```

See [architecture](docs/architecture.md) for the code structure and development guidelines. Physical accuracy, power consumption, and phone NFC reception require hardware testing.

## Author

Designed by **MTCK**.

## License

Copyright © 2026 MTCK. Original application code and tests are licensed under [GPL-3.0-only](LICENSE). Imported artwork retains its original terms; see [third-party notices](firmware/assets/third_party/NOTICE.txt).
