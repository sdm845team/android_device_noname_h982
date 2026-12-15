#
# SPDX-FileCopyrightText: 2026 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

# Inherit from those products. Most specific first.
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/product_launched_with_m.mk)

# TODO: Remove after bring-up, disables ADB authentication
WITH_ADB_INSECURE := true

# Inherit some common LineageOS stuff.
$(call inherit-product, vendor/lineage/config/common_full_phone.mk)

# Kernel
TARGET_KERNEL_VERSION := 4.19

# Inherit from h982 device
$(call inherit-product, device/noname/h982/device.mk)

# Device identifier. This must come after all inclusions.
# The stock firmware calls itself samsung SM-W2019; it is an unbranded
# MSM8917 QRD SKU5 board, project H982 (ro.saletrack.project).
PRODUCT_DEVICE := h982
PRODUCT_NAME := lineage_h982
BOARD_VENDOR := noname
PRODUCT_BRAND := noname
PRODUCT_MODEL := H982
PRODUCT_MANUFACTURER := noname

PRODUCT_BUILD_PROP_OVERRIDES += \
    BuildDesc="msm8937_64-user 6.0.1 MMB29M eng.root.20190422.122616 test-keys" \
    BuildFingerprint=Android/msm8937_64/msm8937_64:6.0.1/MMB29M/root04221227:user/test-keys \
    DeviceProduct=h982
