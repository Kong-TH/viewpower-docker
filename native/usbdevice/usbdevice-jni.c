#define _POSIX_C_SOURCE 200809L
#include "cleanline-hid.h"

#include <fcntl.h>
#include <jni.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char device_id[] = "usbdev3";
static atomic_bool registered;
static pthread_mutex_t transaction = PTHREAD_MUTEX_INITIALIZER;

static bool supported(jint vid, jint pid)
{
    return vid == 0x0665 && pid == 0x5161;
}

static int open_device(void)
{
    const char *path = getenv("VIEWPOWER_USB_HIDRAW");
    if (!path || !*path)
        return -1;
    int fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd >= 0 && cleanline_verify(fd) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static jstring discover(JNIEnv *env)
{
    int fd = open_device();
    if (fd < 0)
        return (*env)->NewStringUTF(env, "");
    close(fd);
    return (*env)->NewStringUTF(env, device_id);
}

static bool equals(JNIEnv *env, jstring value, const char *expected)
{
    if (!value)
        return false;
    const char *text = (*env)->GetStringUTFChars(env, value, NULL);
    if (!text)
        return false;
    bool match = strcmp(text, expected) == 0;
    (*env)->ReleaseStringUTFChars(env, value, text);
    return match;
}

JNIEXPORT jstring JNICALL Java_usb_USBComm_findUSBDevices(
    JNIEnv *env, jobject self, jint vid, jint pid)
{
    (void)self;
    if (!supported(vid, pid))
        return (*env)->NewStringUTF(env, "");
    return discover(env);
}

JNIEXPORT jboolean JNICALL Java_usb_USBComm_addVidPid(
    JNIEnv *env, jobject self, jint vid, jint pid)
{
    (void)env;
    (void)self;
    if (!supported(vid, pid))
        return JNI_FALSE;
    atomic_store(&registered, true);
    return JNI_TRUE;
}

JNIEXPORT jstring JNICALL Java_usb_USBComm_findAllUSBs(JNIEnv *env, jobject self)
{
    (void)self;
    return atomic_load(&registered) ? discover(env) : (*env)->NewStringUTF(env, "");
}

JNIEXPORT jbyteArray JNICALL Java_usb_USBComm_sendCommand(
    JNIEnv *env, jobject self, jstring port, jstring command)
{
    (void)self;
    char reply[CLEANLINE_REPLY_LIMIT + 1];
    jsize length = 0;

    if (equals(env, port, device_id) && equals(env, command, "QGS\r") &&
        pthread_mutex_trylock(&transaction) == 0) {
        int fd = open_device();
        if (fd >= 0) {
            if (cleanline_status(fd, reply) == 0) {
                length = (jsize)strlen(reply);
                reply[length++] = '\r';
            }
            close(fd);
        }
        pthread_mutex_unlock(&transaction);
    }
    if ((*env)->ExceptionCheck(env))
        return NULL;
    jbyteArray result = (*env)->NewByteArray(env, length);
    if (result && length)
        (*env)->SetByteArrayRegion(env, result, 0, length, (const jbyte *)reply);
    return result;
}

JNIEXPORT void JNICALL Java_usb_USBComm_closeUSBPort(
    JNIEnv *env, jobject self, jstring port)
{
    /* Each query owns and closes its descriptor, including error paths. */
    (void)env;
    (void)self;
    (void)port;
}

JNIEXPORT jboolean JNICALL Java_usb_USBComm_setUseCRC(
    JNIEnv *env, jobject self, jint enabled)
{
    (void)env;
    (void)self;
    return enabled == 0 ? JNI_TRUE : JNI_FALSE;
}

static void reject_os_operation(JNIEnv *env)
{
    jclass error = (*env)->FindClass(env, "java/lang/UnsupportedOperationException");
    if (error)
        (*env)->ThrowNew(env, error, "OS power operations are unavailable in the read-only prototype");
}

JNIEXPORT void JNICALL Java_usb_USBComm_poweroffOS(JNIEnv *env, jobject self)
{
    (void)self;
    reject_os_operation(env);
}

JNIEXPORT void JNICALL Java_usb_USBComm_suspendOS(JNIEnv *env, jobject self)
{
    (void)self;
    reject_os_operation(env);
}
