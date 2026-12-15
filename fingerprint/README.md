# ChipSailing fingerprint (W2019 MSM8917 clone)

## Stock stack (6.0.1)

    fingerprintd → fingerprint.default.so → libcs_fp_binder.so → cs_fp (binder daemon,
    "chipsailing.fingerprint.IChipsailFingerprintDaemon") → libfp_hal.so (bio_* API)
    → libCSAlgDll.so (ChipSailing_* matcher)

There is no TEE in this stack. `libfp_hal.so` handles the sensor directly through `/dev/cs_spi`:
- it runs the SPI register protocol and reads the MTP calibration;
- it captures images and matches them in userspace;
- it stores templates in `<store_path>/fingerprint_<gid>.bin`, with at most 5 fingers (`g_fingerid[5]`).

`fingerprint.chipsailing` (this directory) replaces the first three blobs and the `cs_fp` daemon. It is a
v2.1 legacy HAL module that `dlopen`s `libfp_hal.so`. Load it from:
- the 2.1 HIDL default service, or
- `android.hardware.biometrics.fingerprint-service.lineage`,

with `ro.hardware.fingerprint=chipsailing`.

The module fixes these problems in what `libfp_hal.so` returns:
- **Factory-test messages:** they use message type 6, which collides with `TEMPLATE_ENUMERATING`. The module drops them.
- **`bio_enumerate` does nothing useful** (it only logs). `enumerate()` reads the exported `g_fingerid` instead.
- **REMOVED messages** carry gid 0 and no remaining count. Remove-all reports every slot, including empty ones. The module fills in gid and remaining, and skips empty slots.
- **The HAT is not signed.** There is no HMAC key without a TEE. The module fills in challenge (the operation id), authenticator id/type and timestamp. Keystore keys bound to biometrics cannot be unlocked by these tokens. Expose the sensor as weak (`persist.vendor.fingerprint.sensor_strength`) unless something better comes along.
- **Notify has no context pointer**, so only one device can be open at a time.

## Blobs still needed (stock `system/lib64`, install to vendor)

- `libfp_hal.so`: needs only libc, libm, libdl, liblog, libcutils (`property_get`), libc++ (no C++ ABI used) and `libCSAlgDll.so`.
- `libCSAlgDll.so`: the matcher.

## Properties (`load_persist_cfg`, read once in `bio_init`)

In this device tree, `extract-files.py` patches `libfp_hal.so` to read `ro.vendor.csf.*` instead of `persist.cs.fp.*`
(the prefixes have the same length). The values are set in `vendor.prop`. The names below are the stock ones.

Stock values: `persist.cs.fp.chips=1175`, `cover=0`, `scan_bit=16`, `enroll_count=12`, `fb_notify_signal=true`,
`finger_up_time=80`, `open_error_tag=true`, `mtp_data=false`, `navigation=false`, `key_support=false`,
`singleclick/doubleclick/longtouch/down_up_click=false`, `doubleclick.time=300`, `longtouch.time=500`,
`nav.angle=0`, `nav.threshold=180`, `repeat_enroll=false`, `samespace_enroll=false`, `aliyunos=false`,
plus the `key.*` codes. Two of them need attention:
- **`save_sample`:** set it to `false`. Stock has `true`, which dumps raw finger images to storage.
- **`persist.cs.fp.android.version`:** leave it unset. The value 7 makes cancel and remove send extra `ERROR_CANCELED`.

`set_active_group(gid, path)` derives `<path minus last 7 chars>/settings_fingerprint.xml` from the store path. This assumes
the M layout `/data/system/users/N/fpdata/`. A missing file only logs.

## Kernel interface (`/dev/cs_spi`, ioctl magic `'k'`)

| nr | dir/size | use |
|----|----------|-----|
| 7  | W 8   | key event `{int code; int value;}` reported on the driver's input device |
| 8  | W 1   | reset GPIO level |
| 9  | WR 24 | SPI transfer `{u8 cmd; u16 addr; u8 *buf; u16 actual_len;}` |
| 10 | W 1   | single-byte SPI command |
| 11 / 12 | none | enable / disable IRQ |
| 17 | R 8   | driver version string (stock kernel); the MTK source in `kernel_with_chipsailing` has a 4-byte autotest result here instead |

The IRQ is delivered as SIGIO via `fasync`. `libfp_hal` installs a process-wide SIGIO handler and calls `F_SETOWN getpid` and `O_ASYNC`.

The driver source in `2_BOOTLEG_STOCK/kernel_with_chipsailing/drivers/input/fingerprint/chipsailing_driver_tee`
is the MTK flavour (`mediatek,cs_finger`, MTK pinctrl). The stock 8917 kernel binds `qcom,cs_finger` instead, under
`spi@7af7000` (QUP, 4.8 MHz, reg 0). Its pins are:
- `cs,gpio-reset` = GPIO 133
- `cs,gpio-irq` = GPIO 45 (falling edge)
- `cs,gpio-pwr` = GPIO 87
- clocks `iface_clk` and `core_clk`

`chips_platform.c` needs a qcom variant that reads these properties.

## SELinux

The HAL domain needs:
- read/write and ioctl on `/dev/cs_spi`
- read/write on the fpdata dir
- reading the `persist.cs.fp.*` properties
