#
# SPDX-FileCopyrightText: 2026 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

# Kernel
TARGET_USES_MITHORIUM_KERNEL := true

# Partitions
# Before the common config: device/lineage/sepolicy/qcom/sepolicy.mk takes an unset
# vendor filesystem type for a prebuilt vendor and moves vendor rules to system_ext.
BOARD_VENDORIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_VENDORIMAGE_EXTFS_INODE_COUNT := 4096
BOARD_VENDORIMAGE_PARTITION_RESERVED_SIZE := 41943040

# Inherit from common mithorium-common
include device/xiaomi/mithorium-common/BoardConfigCommon.mk

DEVICE_PATH := device/noname/h982

# Asserts
TARGET_OTA_ASSERT_DEVICE := h982,H982

# Display
TARGET_SCREEN_DENSITY := 320

# Filesystem
BOARD_EROFS_PCLUSTER_SIZE := 262144

# Kernel
BOARD_KERNEL_CMDLINE += androidboot.boot_devices=soc/7824900.sdhci
BOARD_KERNEL_CMDLINE += cgroup.memory=nokmem,nosocket
# TODO: bring-up only, drop once the sepolicy is in shape
BOARD_KERNEL_CMDLINE += androidboot.selinux=permissive
BOARD_RAMDISK_USE_XZ := true

# Board code lives in the kernel tree under module/bootleg-w2019 and
# dts/bootleg-w2019; vendor/bootleg is a symlink to its configs dir.
TARGET_KERNEL_CONFIG += \
    vendor/msm8937-legacy.config \
    vendor/bootleg/w2019.config

TARGET_KERNEL_RECOVERY_CONFIG += \
    vendor/msm8937-legacy.config \
    vendor/feature/no-audio-stack.config \
    vendor/bootleg/w2019.config

# Partitions (stock GPT, see README.md)
BOARD_BOOTIMAGE_PARTITION_SIZE := 67108864
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 67108864
BOARD_SYSTEMIMAGE_FILE_SYSTEM_TYPE := erofs
BOARD_USES_METADATA_PARTITION := true
BOARD_CACHEIMAGE_PARTITION_SIZE := 268435456
BOARD_CACHEIMAGE_FILE_SYSTEM_TYPE := ext4

# userdata after the first 2.25 GiB moved to super_ud (LBA 11797520..61071326)
BOARD_USERDATAIMAGE_PARTITION_SIZE := 25228189184

# Dynamic partitions on the stock system partition plus super_ud,
# a new partition cut from the start of userdata. The build passes
# androidboot.super_partition=system on the kernel command line.
BOARD_SUPER_PARTITION_BLOCK_DEVICES := system super_ud
BOARD_SUPER_PARTITION_METADATA_DEVICE := system
BOARD_SUPER_PARTITION_SYSTEM_DEVICE_SIZE := 2226319360
BOARD_SUPER_PARTITION_SUPER_UD_DEVICE_SIZE := 2415919104
BOARD_SUPER_PARTITION_SIZE := $(shell expr $(BOARD_SUPER_PARTITION_SYSTEM_DEVICE_SIZE) + $(BOARD_SUPER_PARTITION_SUPER_UD_DEVICE_SIZE) )

BOARD_SUPER_PARTITION_GROUPS := h982_dynpart
BOARD_H982_DYNPART_SIZE := $(shell expr $(BOARD_SUPER_PARTITION_SIZE) - 4194304 )
BOARD_H982_DYNPART_PARTITION_LIST := system vendor

# Manifest
DEVICE_MANIFEST_FILE += $(DEVICE_PATH)/manifest.xml

# Properties
TARGET_VENDOR_PROP += $(DEVICE_PATH)/vendor.prop

# Recovery
TARGET_RECOVERY_FSTAB := $(DEVICE_PATH)/rootdir/etc/fstab.qcom

# Security patch level (the Q BSP the vendor blobs were built from)
VENDOR_SECURITY_PATCH := 2020-01-01

# SELinux
BOARD_VENDOR_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/vendor

# Inherit from the proprietary version
include vendor/noname/h982/BoardConfigVendor.mk
