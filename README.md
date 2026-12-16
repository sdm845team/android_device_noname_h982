# device/noname/h982 — bootleg SM-W2019 (MSM8917 QRD SKU5) for LineageOS 24

The stock firmware has no ODM name, only the project code `H982` (`ro.saletrack.project=H982`,
`ro.fota.device=QRD8937_1030007_H982_...`). That is why the vendor is `noname` and the device `h982`.
The kernel side keeps its `bootleg-w2019` names (`MACH_BOOTLEG_W2019`, `vendor/bootleg/w2019.config`).
For hardware notes, see `/8953-BSP/1_LOS/CONTEXT.md`.

Status (2026-12-15): boots. Working: both screens and the flip, touch, keys, audio, mic, calls, VoLTE, SMS, LTE, both SIM
slots (no hot swap), camera, fingerprint. SELinux enforcing and FBE + metadata encryption are enabled since 2026-12-16
(verified on the device: camera, fingerprint, sensors, Wi-Fi, BT, audio; calls not retested).
Build with `OUT_DIR=out-bootleg`; plain `out/` belongs to lykanlte.

## Source tree setup
Copied from `/8953-BSP/1_LOS`: `{device,vendor}/{noname,xiaomi}`, `kernel/xiaomi/mithorium-4.19`, `hardware/mithorium`.
`hardware/mithorium` also needs what Mi-Thorium's `local_manifests` (lineage-23.2.xml) adds around the clones:
- the `hardware/mithorium/common` linkfiles: `Android.mk`, `mithorium_qcom_hals.mk`, and the namespace guards in the
  `audio/` and `display/` variant dirs. Without `mithorium_qcom_hals.mk` the build silently uses the msm8953 CAF HALs;
- `display/LA.UM.9.6.4.r2-04300-89xx.QSSI13r2.0/display`: LineageOS `display-commonsys-intf`, same revision as
  `vendor/qcom/opensource/commonsys-intf/display`.

LOS 24 changes to the Mi-Thorium repos (branch `h982/a17`):
- `hardware/mithorium/{audio,media,display/LA.UM.9.6.4*}`: `KERNEL_OBJ/usr` replaced by the `generated_kernel_headers`
  header library, because LOS 24 dropped the `build/make` hook that did it. The 8.6.2 display variant is not converted.
- `vendor/lineage/config/BoardConfigKernel.mk`: accepts any relative `OUT_DIR`, not only `out`. Local only, builds in
  plain `out` do not need it.
- `module/audio-legacy/Android.mk`: no `audio_kernel_headers`; `hardware/qcom-caf/common` defines it now.
- `kernel`: the legacy ION ABI also takes `ION_IOC_CUSTOM` cache maintenance, which the 32-bit camera blobs use.

## Layout
- Base: `device/xiaomi/mithorium-common` (a17) with `TARGET_USES_MITHORIUM_KERNEL`, kernel 4.19. The structure follows
  Tiare (msm8917, retrofit super), and the blob choices follow Mi8937.
- `extract-files.py`, `setup-makefiles.py` and `proprietary-files.txt`: LOS-24 python extract-utils.
- `prepare-blob-source.sh`: blobs come from three origins instead of one dump. Each section header in
  `proprietary-files.txt` ends with `- from BSP|Mi8937|stock`. The script symlinks every listed file from its origin into
  one directory, and `extract-files.py` reads that directory.
- `fingerprint/`: `fingerprint.chipsailing`, the legacy HAL module over the stock `libfp_hal.so`. LOS's
  `android.hardware.biometrics.fingerprint-service.lineage` loads it through `ro.hardware.fingerprint=chipsailing`.
- `libshims/displayservice/`: stubs `android::frameworks::displayservice::V1_0`. The Q camera HAL links it, and LOS 24
  no longer ships `android.frameworks.displayservice@1.0`. The HAL only uses it for an optional display-event callback,
  so `getService()` returns nullptr.

## Blob provenance (`vendor/noname/h982`, 172 files)
| Origin | What |
|---|---|
| Q BSP out (`/8953-BSP/out/target/product/msm8937_64`) | mm-camera2 stack and camera HAL (32-bit, in-process, no daemon), our RE'd sensor/eeprom/actuator/chromatix libs, camera XMLs, SKU5 ACDB, `sensors.ssc` + `libsensor_reg` |
| Mi-Thorium `Mi8937` | a300 GPU fw, gatekeeper/keystore `.msm8937`, perf configs, netmgr config, `sensors.qti` + `libsensor1` |
| Stock M `/system` | `libfp_hal.so` and `libCSAlgDll.so` (moved to `vendor/lib64`) |

Everything else comes from `vendor/xiaomi/mithorium-common{,-4.19,-graphics}`. Those copies are newer than the BSP ones
(libqmi*, libdiag, libadsprpc, fastcv and others).

Fixups in `extract-files.py`:
- `camera.msm8937.so` and `libmmcamera_ppeiscore.so` must be built against LOS's `private_handle_t` (the `los24/` headers in
  the BSP's `hardware/qcom/camera/QCamera2`); the Q layout crashes on capture.
- `camera.msm8937.so`: `android.frameworks.displayservice@1.0.so` → `libshim_displayservice.so`.
- `libCSAlgDll.so`: `libstdc++.so` → `libstdc++_vendor.so`.
- `libfp_hal.so`: `persist.cs.fp.` → `ro.vendor.csf.` (same length). Its values are set in `vendor.prop`.

Regenerating: run from an LOS tree. `extract-files.py` finds `tools/extract-utils` relative to the tree root.
```
./prepare-blob-source.sh /tmp/h982-src     # H982_BSP_OUT / H982_MI8937 / H982_STOCK override the origins
./extract-files.py /tmp/h982-src
```
Outside an LOS tree (as in `1_LOS`), use a fake root: `tools/extract-utils` copied from LOS-24, `prebuilts/{extract-tools,
build-tools,clang,jdk}` symlinked, and `device/noname/h982` plus `vendor/noname` symlinked in. Then run
`PYTHONPATH=<root>/tools/extract-utils ./extract-files.py <dir>` from the device dir inside the fake root.

## Partitioning (retrofit super, needs a GPT edit before the first flash)
- Super = `system` (2226319360 bytes, also the metadata device) + `super_ud` (2415919104, the first 2.25 GiB of the
  old userdata). Group `h982_dynpart` holds `system` and `vendor`.
- AOSP adds `androidboot.super_partition=system` to the cmdline because the metadata device is not `super`.
- Flash order: edit the GPT (add `super_ud` at LBA 7078928..11797519, start `userdata` at 11797520; this
  supersedes the CONTEXT.md "Partitioning plan"), then flash `super_empty.img`. Use `fastboot flash system`/`vendor` through fastbootd,
  or flash the split super images.
- fastbootd needs `androidboot.verifiedbootstate=orange`, or it refuses to flash ("locked devices"). The patched lk1st
  passes it; the w2019-handoff release build does not.
- `/metadata` is the stock `oem` partition (fstab `formattable`). `/cache` is the stock `cache` partition.
- Userdata: FBE v2 + metadata encryption (as Mi8937 on 4.19). The CQHCI here does not set `CQHCI_CAP_CS`, so the
  sdcc1 ICE is not used and `inlinecrypt` runs on `BLK_INLINE_ENCRYPTION_FALLBACK` (software AES). Moving from an
  unencrypted build needs a userdata + metadata format.

## Open items
- Camera: the HAL is a BSP blob plus the shim. The follow-up is to build the BSP `hardware/qcom/camera` source as a
  device module so the shim and blob can go. Camera sepolicy for the in-process mm-camera (`/dev/video*`,
  `/dev/v4l-subdev*`, `/dev/media*`, ion, `/data/vendor/camera`) is not written yet. Mithorium-common may cover part of it.
- Keymaster/gatekeeper: the Mi8937 blobs talk to the riva TZ apps that the patched lk1st loads. Key operations are not
  tested on their own.
- Keypad: the side key (251) and key 227 are left unmapped.
- Fingerprint is registered as WEAK (`persist.vendor.fingerprint.sensor_strength=1`).
- Sensors: all of them run on SSC (ADSP): accel, mag, and the EPL ALS/PS. Android lists them; their readings are not
  checked. The stock kernel's epl259x driver is not used by Android.
- `init.h982.rc` only sets `/dev/cs_spi` perms. Flip/hall needs nothing from userspace (lid events come from the kernel
  driver). `config_lidControlsSleep` is false: closing moves to the outer screen.
