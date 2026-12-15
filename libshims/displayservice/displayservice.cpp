/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The 12 symbols camera.msm8937.so (Q BSP) imports from
 * android.frameworks.displayservice@1.0. QCameraDisplay asks IDisplayService
 * for vsync events (HAL1 preview frame pacing); getService() returning null
 * makes it run without them. The IEventCallback methods only fill the vtable
 * of the HAL's callback class and are never called, as no service exists.
 *
 * LineageOS 24 ships the same interface as lineage.frameworks.displayservice,
 * but the package name is part of the mangled C++ names, so the HAL can't
 * be pointed at it.
 */

#include <android/hidl/base/1.0/IBase.h>
#include <hidl/HidlSupport.h>
#include <hidl/Status.h>
#include <utils/StrongPointer.h>

#include <string>

namespace android::hidl::manager::V1_0 {
struct IServiceNotification;
}  // namespace android::hidl::manager::V1_0

namespace android::frameworks::displayservice::V1_0 {

using ::android::sp;
using ::android::hardware::hidl_death_recipient;
using ::android::hardware::hidl_handle;
using ::android::hardware::hidl_string;
using ::android::hardware::hidl_vec;
using ::android::hardware::Return;
using ::android::hardware::Void;
using ::android::hidl::base::V1_0::IBase;

struct IDisplayService : public IBase {
    static sp<IDisplayService> getService(const std::string& serviceName, bool getStub);
    static bool registerForNotifications(
            const std::string& serviceName,
            const sp<::android::hidl::manager::V1_0::IServiceNotification>& notification);
};

sp<IDisplayService> IDisplayService::getService(const std::string&, bool) {
    return nullptr;
}

bool IDisplayService::registerForNotifications(
        const std::string&, const sp<::android::hidl::manager::V1_0::IServiceNotification>&) {
    return false;
}

struct IEventCallback : public IBase {
    Return<void> interfaceChain(interfaceChain_cb _hidl_cb) override;
    Return<void> debug(const hidl_handle& fd, const hidl_vec<hidl_string>& options) override;
    Return<void> interfaceDescriptor(interfaceDescriptor_cb _hidl_cb) override;
    Return<void> getHashChain(getHashChain_cb _hidl_cb) override;
    Return<void> setHALInstrumentation() override;
    Return<bool> linkToDeath(const sp<hidl_death_recipient>& recipient, uint64_t cookie) override;
    Return<void> ping() override;
    Return<void> getDebugInfo(getDebugInfo_cb _hidl_cb) override;
    Return<void> notifySyspropsChanged() override;
    Return<bool> unlinkToDeath(const sp<hidl_death_recipient>& recipient) override;
};

static constexpr const char* kEventCallbackDescriptor =
        "android.frameworks.displayservice@1.0::IEventCallback";

Return<void> IEventCallback::interfaceChain(interfaceChain_cb _hidl_cb) {
    _hidl_cb({kEventCallbackDescriptor, IBase::descriptor});
    return Void();
}

Return<void> IEventCallback::debug(const hidl_handle&, const hidl_vec<hidl_string>&) {
    return Void();
}

Return<void> IEventCallback::interfaceDescriptor(interfaceDescriptor_cb _hidl_cb) {
    _hidl_cb(kEventCallbackDescriptor);
    return Void();
}

Return<void> IEventCallback::getHashChain(getHashChain_cb _hidl_cb) {
    _hidl_cb({});
    return Void();
}

Return<void> IEventCallback::setHALInstrumentation() {
    return Void();
}

Return<bool> IEventCallback::linkToDeath(const sp<hidl_death_recipient>&, uint64_t) {
    return true;
}

Return<void> IEventCallback::ping() {
    return Void();
}

Return<void> IEventCallback::getDebugInfo(getDebugInfo_cb _hidl_cb) {
    return IBase::getDebugInfo(_hidl_cb);
}

Return<void> IEventCallback::notifySyspropsChanged() {
    return Void();
}

Return<bool> IEventCallback::unlinkToDeath(const sp<hidl_death_recipient>&) {
    return true;
}

}  // namespace android::frameworks::displayservice::V1_0
