# Flash Layout, Bootloader and OTA Updates

Author: Hao Tran

## Bootloader and app

The project uses the **ESP-IDF second-stage bootloader** without changes; it
is set up only through `sdkconfig.defaults`. There is no custom bootloader
code. The bootloader **cannot be updated over the air**, so its settings
(rollback on) must be right before a device ships; changing them later needs a
USB flash.

```
ROM bootloader (in chip)
   └─► 2nd-stage bootloader (0x1000, ESP-IDF, fixed)
          └─► reads otadata ─► starts the app in ota_0 or ota_1
                                   └─► main.c: app_main()
```

## Flash layout (4 MB, `partitions.csv`)

| Offset | Name | Size | What |
|---|---|---|---|
| 0x1000 | bootloader | < 28 KB | ESP-IDF, placed by the build |
| 0x8000 | partition table | 4 KB | built from `partitions.csv` |
| 0x9000 | nvs | 16 KB | WiFi data, settings |
| 0xD000 | otadata | 8 KB | which app slot boots next, slot state |
| 0xF000 | phy_init | 4 KB | radio calibration |
| 0x10000 | ota_0 | 1920 KB | app slot A |
| 0x1F0000 | ota_1 | 1920 KB | app slot B |
| 0x3D0000 | coredump | 64 KB | last crash (`idf.py coredump-info`) |
| 0x3E0000 | free | 128 KB | spare |

Limits to watch (from `idf.py build`):
- **App**: about 1.04 MB debug / 0.94 MB release in a 1.92 MB slot.
- **Bootloader**: only about 6% free in debug (14% release). Adding
  bootloader features (factory-reset pin, secure boot) may need
  `CONFIG_PARTITION_TABLE_OFFSET` moved up; every offset in
  `partitions.csv` must then move too.

## Update and rollback flow

```
MQTT msg on CONFIG_USER_MQTT_OTA_TOPIC  (payload = https://.../fall_detector.bin)
   └─► ota_update_start(): download into the free slot
          version not newer? ─► stop, report {"ota":"failed",...}
          ok ─► set as next boot slot ─► reboot
                    │
   new app, first boot (state PENDING_VERIFY)
   ├─ app_system_init() fails ────────────────► reject ─► previous app
   ├─ MPU6050 read fails ─────────────────────► reject ─► previous app
   └─ self-test task: 4G module answers AT
      and MQTT connects within
      CONFIG_APP_SELF_TEST_TIMEOUT_MS?
         yes ─► confirm, report {"ota":"running","version":"x.y.z"}
         no  ─► reject ─► previous app
   reset or crash before confirm ─────────────► bootloader goes back by itself
```

| Part | File |
|---|---|
| Download, confirm, reject | `components/ota_update/ota_update.c` |
| OTA topic subscribe | `components/user_mqtt/user_mqtt.c` |
| Self-test, wiring | `main/app_main.c` |
| Reject on init failure | `main/main.c` |

The firmware server must use HTTPS with a certificate from a public CA (the
ESP-IDF certificate bundle is used). For a bench test with plain HTTP, turn on
`CONFIG_ESP_HTTPS_OTA_ALLOW_HTTP` in menuconfig, never in a release.

## Versions and releases

- The version is in `version.txt` (`major.minor.patch`). ESP-IDF builds it
  into the image.
- **Raise it for every release.** The device only installs a newer version,
  so a repeated or retained MQTT message does not flash it again.
- Release build (smaller, fewer logs):
  ```bash
  idf.py -B build_release -D SDKCONFIG=build_release/sdkconfig \
         -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.release" build
  ```
- Tag the commit `v<version>`. CI checks that the tag matches `version.txt`.
- Keep the bootloader binary of every shipped release: OTA tests for devices
  in the field must use the bootloader they actually have.

CI (`.github/workflows/build.yml`) builds debug and release on every push. Its
images are for checking only: WiFi/MQTT credentials come from Kconfig, so
field images are built locally with the real `sdkconfig`.

## First flash and tests (bench)

| Test | How | Expect |
|---|---|---|
| First flash | `idf.py erase-flash flash monitor` | Boots from `ota_0`, log shows `App version: 1.0.0` |
| Update | raise version, put `.bin` on HTTPS server, send URL on OTA topic | Reboots into `ota_1`, confirms, reports version |
| Old version | send the same URL again | `{"ota":"failed","reason":"ESP_ERR_INVALID_VERSION"}` |
| Rollback | build with `APP_SELF_TEST_FORCE_FAIL=y` and a higher version, send it | New app rejects itself, previous version runs |
| Power cut | unplug during download | Old version still boots |
| Slot state | `otatool.py -p <port> read_otadata` | Shows the active slot |

The first flash after this change must be by USB with `erase-flash`: older
devices have the single-app partition table.
