/*
 * Legacy fingerprint HAL module (FINGERPRINT_MODULE_API_VERSION_2_1) for the
 * ChipSailing REE fingerprint stack of the MSM8917 W2019 clone.
 *
 * Stock (6.0.1) stack: fingerprintd -> fingerprint.default.so -> libcs_fp_binder.so
 * -> cs_fp daemon -> libfp_hal.so (bio_* API) -> libCSAlgDll.so. No TEE is involved:
 * libfp_hal.so talks to /dev/cs_spi (spidev-like ioctls, SIGIO on IRQ) and matches in
 * userspace. This module replaces the first three blobs and calls libfp_hal.so directly.
 * It loads with hw_get_module("fingerprint") when ro.hardware.fingerprint=chipsailing,
 * from the 2.1 HIDL default service or Lineage's AIDL legacy wrapper.
 *
 * The bio_* API was recovered from cs_fp and libfp_hal.so:
 *  - qdev is opaque, and its first field is the notify callback.
 *  - Messages use the fingerprint_msg_t layout. Type 6 is ChipSailing's factory-test
 *    message, not TEMPLATE_ENUMERATING, so it is dropped here.
 *  - bio_enumerate only logs, so enumerate() reads the exported g_fingerid[5] instead.
 *  - Templates live in <store_path>/fingerprint_<gid>.bin.
 */
#define LOG_TAG "fingerprint.chipsailing"

#include <dlfcn.h>
#include <endian.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <hardware/fingerprint.h>
#include <hardware/hardware.h>
#include <log/log.h>

#define FP_HAL_LIB "libfp_hal.so"
#define CS_MAX_FINGERS 5
#define CS_MSG_TEST 6 /* ChipSailing factory-test callbacks; collides with TEMPLATE_ENUMERATING */

struct cs_api {
    void* handle;
    int (*init)(void** qdev);
    int (*deinit)(void* qdev);
    int (*set_notify_callback)(void* qdev, fingerprint_notify_t notify);
    uint64_t (*pre_enroll)(void* qdev);
    int (*enroll)(void* qdev, const hw_auth_token_t* hat, uint32_t gid, uint32_t timeout_sec);
    int (*post_enroll)(void* qdev);
    uint64_t (*get_auth_id)(void* qdev);
    int (*cancel)(void* qdev);
    int (*remove)(void* qdev, uint32_t gid, uint32_t fid);
    int (*set_active_group)(void* qdev, uint32_t gid, const char* store_path);
    int (*authenticate)(void* qdev, uint64_t operation_id, uint32_t gid);
    const uint32_t* fingerid; /* g_fingerid[CS_MAX_FINGERS], 0 = empty slot */
};

struct cs_device {
    fingerprint_device_t base; /* must be first */
    struct cs_api api;
    void* qdev;
    pthread_mutex_t lock;
    uint32_t gid;
    uint64_t operation_id;
    uint64_t auth_id;      /* constant in libfp_hal; cached so notify never re-enters it */
    int removing_all;      /* remove(gid, 0) in progress */
    uint32_t remove_left;  /* templates still to be reported during remove-all */
};

/* libfp_hal calls notify without a context pointer; only one device can be open. */
static struct cs_device* g_dev;

static int load_api(struct cs_api* api) {
    api->handle = dlopen(FP_HAL_LIB, RTLD_NOW);
    if (!api->handle) {
        ALOGE("dlopen %s: %s", FP_HAL_LIB, dlerror());
        return -ENOENT;
    }
#define SYM(field, name)                                       \
    do {                                                       \
        *(void**)&api->field = dlsym(api->handle, name);       \
        if (!api->field) {                                     \
            ALOGE("%s: missing %s", FP_HAL_LIB, name);         \
            goto fail;                                         \
        }                                                      \
    } while (0)
    SYM(init, "bio_init");
    SYM(deinit, "bio_deinit");
    SYM(set_notify_callback, "bio_set_notify_callback");
    SYM(pre_enroll, "bio_pre_enroll");
    SYM(enroll, "bio_enroll");
    SYM(post_enroll, "bio_post_enroll");
    SYM(get_auth_id, "bio_get_auth_id");
    SYM(cancel, "bio_cancel");
    SYM(remove, "bio_remove");
    SYM(set_active_group, "bio_set_active_group");
    SYM(authenticate, "bio_authenticate");
    SYM(fingerid, "g_fingerid");
#undef SYM
    return 0;
fail:
    dlclose(api->handle);
    api->handle = NULL;
    return -ENOENT;
}

static uint32_t count_fingers(const struct cs_device* dev, uint32_t* fids) {
    uint32_t n = 0;
    for (int i = 0; i < CS_MAX_FINGERS; i++) {
        uint32_t fid = dev->api.fingerid[i];
        if (fid != 0) {
            if (fids) fids[n] = fid;
            n++;
        }
    }
    return n;
}

static void cs_notify(const fingerprint_msg_t* in) {
    struct cs_device* dev = g_dev;
    if (!dev || !dev->base.notify) return;

    fingerprint_msg_t msg = *in;
    pthread_mutex_lock(&dev->lock);
    switch (msg.type) {
        case CS_MSG_TEST:
            pthread_mutex_unlock(&dev->lock);
            return;
        case FINGERPRINT_TEMPLATE_ENROLLING:
            msg.data.enroll.finger.gid = dev->gid;
            break;
        case FINGERPRINT_TEMPLATE_REMOVED:
            /* libfp_hal reports gid 0 and no remaining count. */
            msg.data.removed.finger.gid = dev->gid;
            if (dev->removing_all) {
                if (msg.data.removed.finger.fid == 0) { /* empty slot */
                    pthread_mutex_unlock(&dev->lock);
                    return;
                }
                if (dev->remove_left) dev->remove_left--;
                msg.data.removed.remaining_templates = dev->remove_left;
            } else {
                msg.data.removed.remaining_templates = 0;
            }
            break;
        case FINGERPRINT_AUTHENTICATED:
            msg.data.authenticated.finger.gid = dev->gid;
            if (msg.data.authenticated.finger.fid != 0) {
                /* No TEE, so no HMAC: fill in the fields the framework reads. */
                hw_auth_token_t* hat = &msg.data.authenticated.hat;
                struct timespec ts;
                clock_gettime(CLOCK_BOOTTIME, &ts);
                hat->version = HW_AUTH_TOKEN_VERSION;
                hat->challenge = dev->operation_id;
                hat->authenticator_id = dev->auth_id;
                hat->authenticator_type = htobe32(HW_AUTH_FINGERPRINT);
                hat->timestamp = htobe64((uint64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
            }
            break;
        default:
            break;
    }
    fingerprint_notify_t notify = dev->base.notify;
    pthread_mutex_unlock(&dev->lock);
    notify(&msg);
}

static fingerprint_device_t* to_base(struct cs_device* d) { return &d->base; }
static struct cs_device* to_cs(struct fingerprint_device* d) { return (struct cs_device*)d; }

static int fp_set_notify(struct fingerprint_device* d, fingerprint_notify_t notify) {
    pthread_mutex_lock(&to_cs(d)->lock);
    d->notify = notify;
    pthread_mutex_unlock(&to_cs(d)->lock);
    return 0;
}

static uint64_t fp_pre_enroll(struct fingerprint_device* d) {
    return to_cs(d)->api.pre_enroll(to_cs(d)->qdev);
}

static int fp_enroll(struct fingerprint_device* d, const hw_auth_token_t* hat, uint32_t gid,
                     uint32_t timeout_sec) {
    struct cs_device* dev = to_cs(d);
    return dev->api.enroll(dev->qdev, hat, gid, timeout_sec);
}

static int fp_post_enroll(struct fingerprint_device* d) {
    return to_cs(d)->api.post_enroll(to_cs(d)->qdev);
}

static uint64_t fp_get_authenticator_id(struct fingerprint_device* d) {
    return to_cs(d)->api.get_auth_id(to_cs(d)->qdev);
}

static int fp_cancel(struct fingerprint_device* d) {
    return to_cs(d)->api.cancel(to_cs(d)->qdev);
}

static int fp_enumerate(struct fingerprint_device* d) {
    struct cs_device* dev = to_cs(d);
    uint32_t fids[CS_MAX_FINGERS];
    uint32_t n = count_fingers(dev, fids);
    fingerprint_msg_t msg;

    if (!d->notify) return -EINVAL;
    memset(&msg, 0, sizeof(msg));
    msg.type = FINGERPRINT_TEMPLATE_ENUMERATING;
    msg.data.enumerated.finger.gid = dev->gid;
    if (n == 0) {
        d->notify(&msg); /* fid 0, remaining 0: no templates */
        return 0;
    }
    for (uint32_t i = 0; i < n; i++) {
        msg.data.enumerated.finger.fid = fids[i];
        msg.data.enumerated.remaining_templates = n - i - 1;
        d->notify(&msg);
    }
    return 0;
}

static int fp_remove(struct fingerprint_device* d, uint32_t gid, uint32_t fid) {
    struct cs_device* dev = to_cs(d);
    int ret;

    if (fid != 0) return dev->api.remove(dev->qdev, gid, fid);

    /* Remove all: libfp_hal walks every slot; report only real templates, counting down. */
    uint32_t n = count_fingers(dev, NULL);
    if (n == 0) {
        fingerprint_msg_t msg;
        if (!d->notify) return -EINVAL;
        memset(&msg, 0, sizeof(msg));
        msg.type = FINGERPRINT_TEMPLATE_REMOVED;
        msg.data.removed.finger.gid = gid;
        d->notify(&msg);
        return 0;
    }
    pthread_mutex_lock(&dev->lock);
    dev->removing_all = 1;
    dev->remove_left = n;
    pthread_mutex_unlock(&dev->lock);
    ret = dev->api.remove(dev->qdev, gid, 0);
    pthread_mutex_lock(&dev->lock);
    dev->removing_all = 0;
    pthread_mutex_unlock(&dev->lock);
    return ret;
}

static int fp_set_active_group(struct fingerprint_device* d, uint32_t gid, const char* store_path) {
    struct cs_device* dev = to_cs(d);
    pthread_mutex_lock(&dev->lock);
    dev->gid = gid;
    pthread_mutex_unlock(&dev->lock);
    return dev->api.set_active_group(dev->qdev, gid, store_path);
}

static int fp_authenticate(struct fingerprint_device* d, uint64_t operation_id, uint32_t gid) {
    struct cs_device* dev = to_cs(d);
    pthread_mutex_lock(&dev->lock);
    dev->operation_id = operation_id;
    pthread_mutex_unlock(&dev->lock);
    return dev->api.authenticate(dev->qdev, operation_id, gid);
}

static int fp_close(hw_device_t* hw) {
    struct cs_device* dev = (struct cs_device*)hw;
    if (!dev) return -EINVAL;
    dev->api.deinit(dev->qdev); /* frees qdev, joins the worker threads */
    g_dev = NULL;
    /* Keep libfp_hal mapped: its SIGIO handler stays installed process-wide. */
    pthread_mutex_destroy(&dev->lock);
    free(dev);
    return 0;
}

static int fp_open(const hw_module_t* module, const char* id __unused, hw_device_t** device) {
    struct cs_device* dev;
    int ret;

    if (!device) return -EINVAL;
    if (g_dev) {
        ALOGE("device already open");
        return -EBUSY;
    }
    dev = calloc(1, sizeof(*dev));
    if (!dev) return -ENOMEM;
    if ((ret = load_api(&dev->api)) != 0) {
        free(dev);
        return ret;
    }
    pthread_mutex_init(&dev->lock, NULL);

    if (dev->api.init(&dev->qdev) != 0 || !dev->qdev) {
        ALOGE("bio_init failed");
        pthread_mutex_destroy(&dev->lock);
        free(dev);
        return -EIO;
    }
    dev->auth_id = dev->api.get_auth_id(dev->qdev);
    g_dev = dev;
    if (dev->api.set_notify_callback(dev->qdev, cs_notify) != 0) {
        ALOGE("bio_set_notify_callback failed");
        dev->api.deinit(dev->qdev);
        g_dev = NULL;
        pthread_mutex_destroy(&dev->lock);
        free(dev);
        return -EIO;
    }

    fingerprint_device_t* fp = to_base(dev);
    fp->common.tag = HARDWARE_DEVICE_TAG;
    fp->common.version = FINGERPRINT_MODULE_API_VERSION_2_1;
    fp->common.module = (struct hw_module_t*)module;
    fp->common.close = fp_close;
    fp->set_notify = fp_set_notify;
    fp->pre_enroll = fp_pre_enroll;
    fp->enroll = fp_enroll;
    fp->post_enroll = fp_post_enroll;
    fp->get_authenticator_id = fp_get_authenticator_id;
    fp->cancel = fp_cancel;
    fp->enumerate = fp_enumerate;
    fp->remove = fp_remove;
    fp->set_active_group = fp_set_active_group;
    fp->authenticate = fp_authenticate;

    *device = &fp->common;
    return 0;
}

static struct hw_module_methods_t fingerprint_module_methods = {
    .open = fp_open,
};

fingerprint_module_t HAL_MODULE_INFO_SYM = {
    .common = {
        .tag = HARDWARE_MODULE_TAG,
        .module_api_version = FINGERPRINT_MODULE_API_VERSION_2_1,
        .hal_api_version = HARDWARE_HAL_API_VERSION,
        .id = FINGERPRINT_HARDWARE_MODULE_ID,
        .name = "ChipSailing fingerprint HAL",
        .author = "W2019 clone port",
        .methods = &fingerprint_module_methods,
    },
};
