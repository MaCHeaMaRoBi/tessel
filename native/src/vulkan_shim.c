/* Minimal libvulkan.so.1 loader entry point for LWJGL's Vulkan bindings.
 * Mesa RADV on Orbis is linked as an ICD and exports vk_icdGetInstanceProcAddr;
 * LWJGL loads libvulkan.so.1 and looks up vkGetInstanceProcAddr.  RADV's
 * vk_icdGetInstanceProcAddr already implements the loader-style NULL-instance
 * queries for vkCreateInstance/vkEnumerateInstance* and returns device
 * entry points for a real VkInstance.  The one ICD-vs-loader difference is
 * vkEnumerateInstanceLayerProperties: an ICD has no layers and returns
 * VK_ERROR_LAYER_NOT_PRESENT when pProperties is non-null, while applications
 * expect a loader-style VK_SUCCESS with zero layers.
 *
 * This shim also enables Mesa logging inside this PRX (the PRX has its own
 * static libc environment, separate from SDL's) and traces a few Vulkan
 * results while native Vulkan bring-up is being debugged. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void (*PFN_vkVoidFunction)(void);

extern PFN_vkVoidFunction vk_icdGetInstanceProcAddr(void *instance, const char *pName);

static FILE *g_log;
static uint64_t g_present_calls;
static int g_init_done;
static int g_diag_verbose = -1;

/* Optional verbose native logging, controlled by /data/tessel/diagnostics.cfg
 * (launcher Settings -> Diagnostic logging). Off by default for normal play. */
static int diag_verbose_enabled(void) {
    if (g_diag_verbose >= 0) return g_diag_verbose;
    g_diag_verbose = 0;
    FILE *f = fopen("/data/tessel/diagnostics.cfg", "r");
    if (!f) return 0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (strncmp(p, "verbose_logs", 12) == 0) {
            char *q = p + 12;
            while (*q == ' ' || *q == '\t') q++;
            if (*q == '=') {
                q++;
                while (*q == ' ' || *q == '\t') q++;
                if (*q == '1' || *q == 'o' || *q == 'O' || *q == 't' ||
                    *q == 'T' || *q == 'y' || *q == 'Y')
                    g_diag_verbose = 1;
            }
            break;
        }
    }
    fclose(f);
    return g_diag_verbose;
}

static void vklog(const char *fmt, ...) {
    if (!diag_verbose_enabled()) return;
    if (!g_log) g_log = fopen("/data/tessel/vk_shim.log", "a");
    if (!g_log) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}

static void shim_init_once(void) {
    if (__atomic_exchange_n(&g_init_done, 1, __ATOMIC_ACQ_REL)) return;
    if (diag_verbose_enabled()) {
        setenv("MESA_LOG_FILE", "/data/tessel/mesa.log", 1);
        setenv("MESA_LOG_LEVEL", "info", 0);
        vklog("[shim] init: MESA_LOG_FILE=/data/tessel/mesa.log");
    } else {
        setenv("MESA_LOG", "null", 1);
        setenv("MESA_LOG_LEVEL", "error", 1);
        setenv("MESA_LOG_FILE", "/dev/null", 1);
    }
}

__attribute__((visibility("default")))
int32_t vkEnumerateInstanceLayerProperties(uint32_t *pPropertyCount, void *pProperties) {
    (void)pProperties;
    if (pPropertyCount) *pPropertyCount = 0;
    return 0; /* VK_SUCCESS */
}

typedef int32_t (*PFN_QueuePresent)(void *, const void *);
typedef int32_t (*PFN_QueueSubmit)(void *, uint32_t, const void *, void *);
typedef int32_t (*PFN_WaitFences)(void *, uint32_t, const void *, uint32_t, uint64_t);
typedef int32_t (*PFN_GetFenceStatus)(void *, void *);
typedef int32_t (*PFN_DeviceWaitIdle)(void *);

static PFN_QueuePresent g_real_present;
static PFN_QueueSubmit g_real_submit2;
static PFN_QueueSubmit g_real_submit;
static PFN_WaitFences g_real_wait_fences;
static PFN_GetFenceStatus g_real_get_fence_status;
static PFN_DeviceWaitIdle g_real_device_wait_idle;

static int32_t wrap_present(void *queue, const void *info) {
    g_present_calls++;
    int32_t rc = g_real_present ? g_real_present(queue, info) : -1000000000;
    if (rc != 0 || g_present_calls <= 2)
        vklog("[shim] vkQueuePresentKHR #%llu -> %d",
              (unsigned long long)g_present_calls, (int)rc);
    return rc;
}

static int32_t wrap_submit2(void *queue, uint32_t count, const void *submits, void *fence) {
    int32_t rc = g_real_submit2 ? g_real_submit2(queue, count, submits, fence) : -1000000000;
    if (rc != 0)
        vklog("[shim] vkQueueSubmit2 count=%u -> %d", (unsigned)count, (int)rc);
    return rc;
}

static int32_t wrap_submit(void *queue, uint32_t count, const void *submits, void *fence) {
    int32_t rc = g_real_submit ? g_real_submit(queue, count, submits, fence) : -1000000000;
    if (rc != 0)
        vklog("[shim] vkQueueSubmit count=%u -> %d", (unsigned)count, (int)rc);
    return rc;
}

static int32_t wrap_wait_fences(void *device, uint32_t count, const void *fences,
                                uint32_t wait_all, uint64_t timeout) {
    int32_t rc = g_real_wait_fences ? g_real_wait_fences(device, count, fences, wait_all, timeout)
                                    : -1000000000;
    if (rc != 0)
        vklog("[shim] vkWaitForFences count=%u waitAll=%u timeout=%llu -> %d",
              (unsigned)count, (unsigned)wait_all, (unsigned long long)timeout, (int)rc);
    return rc;
}

static int32_t wrap_get_fence_status(void *device, void *fence) {
    int32_t rc = g_real_get_fence_status ? g_real_get_fence_status(device, fence) : -1000000000;
    if (rc != 0 && rc != 1) /* VK_NOT_READY == 1 is normal */
        vklog("[shim] vkGetFenceStatus -> %d", (int)rc);
    return rc;
}

static int32_t wrap_device_wait_idle(void *device) {
    int32_t rc = g_real_device_wait_idle ? g_real_device_wait_idle(device) : -1000000000;
    if (rc != 0)
        vklog("[shim] vkDeviceWaitIdle -> %d", (int)rc);
    return rc;
}

__attribute__((visibility("default")))
PFN_vkVoidFunction vkGetInstanceProcAddr(void *instance, const char *pName) {
    shim_init_once();
    if (!pName)
        return NULL;
    if (strcmp(pName, "vkEnumerateInstanceLayerProperties") == 0)
        return (PFN_vkVoidFunction)vkEnumerateInstanceLayerProperties;

    PFN_vkVoidFunction real = vk_icdGetInstanceProcAddr(instance, pName);
    if (instance && real) {
        if (strcmp(pName, "vkQueuePresentKHR") == 0) {
            g_real_present = (PFN_QueuePresent)real;
            return (PFN_vkVoidFunction)wrap_present;
        }
        if (strcmp(pName, "vkQueueSubmit2") == 0) {
            g_real_submit2 = (PFN_QueueSubmit)real;
            return (PFN_vkVoidFunction)wrap_submit2;
        }
        if (strcmp(pName, "vkQueueSubmit") == 0) {
            g_real_submit = (PFN_QueueSubmit)real;
            return (PFN_vkVoidFunction)wrap_submit;
        }
        if (strcmp(pName, "vkWaitForFences") == 0) {
            g_real_wait_fences = (PFN_WaitFences)real;
            return (PFN_vkVoidFunction)wrap_wait_fences;
        }
        if (strcmp(pName, "vkGetFenceStatus") == 0) {
            g_real_get_fence_status = (PFN_GetFenceStatus)real;
            return (PFN_vkVoidFunction)wrap_get_fence_status;
        }
        if (strcmp(pName, "vkDeviceWaitIdle") == 0) {
            g_real_device_wait_idle = (PFN_DeviceWaitIdle)real;
            return (PFN_vkVoidFunction)wrap_device_wait_idle;
        }
    }
    return real;
}
