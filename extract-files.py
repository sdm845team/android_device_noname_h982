#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
#
# SPDX-FileCopyrightText: 2026 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#
# The blobs come from three places, not from one stock dump; see the
# section headers in proprietary-files.txt. prepare-blob-source.sh merges
# them into one directory to run this script on:
#   ./prepare-blob-source.sh /tmp/h982-src && ./extract-files.py /tmp/h982-src
#

from extract_utils.fixups_blob import (
    blob_fixup,
    blob_fixups_user_type,
)
from extract_utils.fixups_lib import (
    lib_fixups,
)
from extract_utils.main import (
    ExtractUtils,
    ExtractUtilsModule,
)

namespace_imports = [
    'device/noname/h982',
    'device/xiaomi/mithorium-common',
    'hardware/mithorium/display/LA.UM.9.6.4.r2-04300-89xx.QSSI13r2.0',
    'vendor/qcom/opensource/commonsys-intf/display',
    'vendor/qcom/opensource/display',
    'vendor/xiaomi/mithorium-common-4.19',
]

blob_fixups: blob_fixups_user_type = {
    # android.frameworks.displayservice@1.0 is gone; the shim exports the
    # 12 symbols the HAL imports and makes getService() return null.
    'vendor/lib/hw/camera.msm8937.so': blob_fixup()
        .replace_needed(
            'android.frameworks.displayservice@1.0.so',
            'libshim_displayservice.so',
        ),
    # The runtime libc still exports these as LIBC_PRIVATE, the link stub doesn't.
    'vendor/lib/libmmcamera_faceproc.so': blob_fixup()
        .clear_symbol_version('__aeabi_memcpy')
        .clear_symbol_version('__aeabi_memset')
        .clear_symbol_version('__gnu_Unwind_Find_exidx'),
    'vendor/lib/libmmcamera_faceproc2.so': blob_fixup()
        .fix_soname()
        .clear_symbol_version('__aeabi_memcpy')
        .clear_symbol_version('__aeabi_memset')
        .clear_symbol_version('__gnu_Unwind_Find_exidx'),
    'vendor/lib64/libCSAlgDll.so': blob_fixup()
        .replace_needed('libstdc++.so', 'libstdc++_vendor.so'),
    # Vendor code may only use vendor-prefixed properties. Same-length
    # rename of the config prefix; vendor.prop sets ro.vendor.csf.*.
    'vendor/lib64/libfp_hal.so': blob_fixup()
        .binary_regex_replace(rb'persist\.cs\.fp\.', b'ro.vendor.csf.'),
}  # fmt: skip

module = ExtractUtilsModule(
    'h982',
    'noname',
    blob_fixups=blob_fixups,
    lib_fixups=lib_fixups,
    namespace_imports=namespace_imports,
)

if __name__ == '__main__':
    utils = ExtractUtils.device(module)
    utils.run()
