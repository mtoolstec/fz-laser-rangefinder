# FZLRF — Laser Rangefinder for Flipper Zero

**Measure distance, estimate height, and check level with your Flipper Zero.**

## Screenshots

Actual device captures. Readings reflect the conditions at capture time.

<table>
  <tr>
    <th>Main menu</th>
    <th>Single measurement</th>
    <th>Height: align baseline</th>
  </tr>
  <tr>
    <td align="center"><img src="docs/images/screen-menu.png" alt="Main menu" width="160"></td>
    <td align="center"><img src="docs/images/screen-single.png" alt="Single distance measurement" width="160"></td>
    <td align="center"><img src="docs/images/screen-height-baseline.png" alt="Height baseline with Level OK guidance" width="160"></td>
  </tr>
  <tr>
    <th>Height: result</th>
    <th>Level: flat</th>
    <th>Level: edge</th>
  </tr>
  <tr>
    <td align="center"><img src="docs/images/screen-height-result.png" alt="Height result with relative angle and slope distance" width="160"></td>
    <td align="center"><img src="docs/images/screen-level-flat.png" alt="Two-axis bubble level" width="160"></td>
    <td align="center"><img src="docs/images/screen-level-edge.png" alt="Edge level rotated to portrait orientation" width="160"></td>
  </tr>
</table>

## Controls

| Mode | Controls |
| --- | --- |
| **Single** | OK: measure/stop. Hold OK: toggle aiming laser. |
| **Scan** | OK: start/stop. Choose a 0.5, 1, 2, or 5-second interval in Setup. |
| **Height** | Align the baseline and press OK; aim at the target and press OK again. Repeat the second reading with OK. Back returns to the baseline step. |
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

Version 1.0 was built and launched on **f7 / API 87.1**. Build outputs are not tracked in Git.

## Wiring

| Flipper Zero | ZB-LM1A | Signal |
| --- | --- | --- |
| 9 / 3V3 | 6, 7 / VCC | Power |
| 11 or 18 / GND | 4, 5 / GND | Ground |
| 13 / TX | 2 / RXD | Flipper → module |
| 14 / RX | 3 / TXD | Module → Flipper |
| 17 / 1W | 1 / PWREN | Wake/sleep |

Disconnect power before wiring. Verify the module's pin markings and remove the PWREN–VCC jumper when using PWREN control. Use **3.3 V TTL**, not 5 V or RS-232. Never point the laser at eyes.

**Optional LIS3DH:** VDD/VDD_IO/CS → 3V3; GND/SA0 → GND; SDA → 15/C1; SCL → 16/C0. Pull SDA and SCL up to 3V3 through **4.7 kΩ** resistors. I²C address: `0x18`. QMI8658C is not supported.

## Development

Run the eight host regression suites from the repository root:

```sh
bash tests/run.sh
SANITIZE=1 bash tests/run.sh
```

See [architecture](docs/architecture.md) for the code structure and development guidelines. Physical accuracy, power consumption, and phone NFC reception require hardware testing.

## Author

Designed by **MTCK**.

## License

Copyright © 2026 MTCK. Original application code and tests are licensed under [GPL-3.0-only](LICENSE). Imported artwork retains its original terms; see [third-party notices](firmware/assets/third_party/NOTICE.txt).
