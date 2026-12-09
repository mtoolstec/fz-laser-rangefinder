# FZLRF architecture

The [app manifest](../firmware/application.fam) and `lrf_app.c` live at the
root of the standalone `firmware/` project. uFBT discovers C files recursively.
Keep test harnesses and release scripts outside that tree.

| Directory | Contents |
| --- | --- |
| `drivers/` | Laser startup, module protocol, UART and I²C sensor drivers |
| `measurement/` | Geometry, tilt, Height and A–B state transitions |
| `views/` | Menu, drawing and embedded artwork |
| `services/` | Settings storage, notifications and NFC |
| `assets/` | App icon, artwork sources and license notices |
| `screenshots/` | Original qFlipper captures for the Catalog |

The app uses ViewDispatcher events. Add a `scenes/` directory if navigation
moves to SceneManager. See [Flipper manifests](https://github.com/flipperdevices/flipperzero-firmware/blob/dev/documentation/AppManifests.md).

## Event and rendering boundary

`lrf_app.c` owns the application context and coordinates navigation, measurement,
calibration and device lifetime on the ViewDispatcher thread. Input callbacks
publish actions; drawing callbacks do not access UART, I2C, NFC or storage.

The application copies state into locking View models before drawing. Portrait
and landscape are separate fixed-orientation views; switching them does not
change an active view's orientation or temporarily hide the dispatcher.

```text
input callbacks → dispatcher events → lrf_app controller
                                      ├─ lrf_settings → SD configuration
                                      ├─ lrf_feedback → notifications
                                      ├─ lrf_about_ndef → NFC listener
                                      ├─ lrf_laser → zb_lm1a_uart → protocol
                                      └─ accel_i2c → tilt_math / height_flow
                                              ↓
                                  locked model snapshots
                                              ↓
                              lrf_ui → icons / device art
```

## Module responsibilities

| Module | Responsibility |
| --- | --- |
| `lrf_app` | Coordinates page changes, user actions, pending measurements, calibration and teardown |
| `lrf_model` | UI snapshot types; no drawing or hardware operations |
| `lrf_menu` | Single source of menu labels, icons, target pages and page hardware needs |
| `lrf_ui` | Pure drawing from snapshots; settings uses labels supplied by configuration module |
| `lrf_icons`, `lrf_device_art`, `lrf_dolphin` | Pixel assets and reusable device drawings |
| `lrf_settings` | Defaults, value stepping, labels, version migration, validation and persistence |
| `lrf_feedback` | Immutable notification variants respecting Sound/Vibration preferences |
| `lrf_about_ndef` | NTAG213 URL payload and NFC listener lifetime; start is idempotent |
| `lrf_laser` | Nonblocking UART/PWREN startup, synchronization, readiness and probes |
| `zb_lm1a_uart` | Serial ownership, ISR byte buffering, send/poll and shutdown |
| `zb_lm1a_protocol` | Portable command packing and streaming frame parser |
| `accel_i2c` | Sensor identification, initialization, samples and power-down |
| `tilt_math`, `height_flow`, `math_pythagoras` | Portable mathematics and height state transitions |
| `lrf_config` | Build-time hardware constants and displayed specification/URL |

## Important invariants

- At most one measurement is in flight. Scan intervals are measured from request
  start; missed intervals are not replayed. Timeout stops the current scan.
- The tick processes timeout before received results and limits frame processing
  to 32 frames per tick. Do not change ordering as an incidental refactor.
- Height, Level and 3D Dist use the accelerometer. 3D Dist also uses the gyro.
  Single, Scan, Height and 3D Dist use the laser UART.
- About page 2 owns the NFC session. Return, page change and app exit stop it.
  `lrf_about_ndef_stop` must precede `deinit`.
- Notifications retain pointers asynchronously. Feedback variants are initialized
  once and remain stable. Teardown drains notifications before unloading FAP data.
- Configuration format v4 adds interval, sound and vibration. v1/v2 only migrate
  preferences, v3 also migrates valid calibration. Missing/invalid fields keep
  defaults. Updating preferences must preserve calibration.
- Save writes a temporary file and checks all writes and close before SDK rename.
  A failed preference save rolls back its in-memory change and reports failure.
  This is not a claim of filesystem power-loss atomicity.

## Extension and verification

For another setting, extend `LrfSetting`, its defaults/labels/step/load/save paths,
then update migration tests. UI scrolls using `LrfSettingCount`; avoid event IDs
per individual value. Settings input emits a setting index and direction so the
controller owns mutation and persistence.

For another page, update the menu table and hardware-use predicates, model and
renderer, then coordinate entry/exit in the controller. Keep hardware side
effects out of rendering and retain fixed-orientation views.

Run `bash tests/run.sh` from the root. `SANITIZE=1` enables ASan/UBSan on supported
host compilers. Settings mocks exercise failure behavior and migration, not real
SD latency or power failure. Validate FAP with `ufbt`, then separately verify
navigation, settings persistence, physical notifications and phone NFC on device.

This revision deliberately retains the measurement/calibration controller in one
file. A future extraction should introduce behavior tests for late UART results,
page cancellation and timeout ordering before moving that state machine.
