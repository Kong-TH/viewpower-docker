#define _POSIX_C_SOURCE 200809L
#include "cleanline-hid.h"

#include <errno.h>
#include <linux/hidraw.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

enum {
    REPORT_SIZE = 8,
    QUIET_MS = 500,
    RESPONSE_MS = 2000,
    SYNC_MS = 3000,
};

static int64_t monotonic_ms(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) < 0)
        return -1;
    return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static int wait_for(int fd, short events, int64_t deadline)
{
    struct pollfd pfd = { .fd = fd, .events = events };

    for (;;) {
        int64_t now = monotonic_ms();
        if (now < 0)
            return -1;
        if (now >= deadline)
            return 0;
        int ready = poll(&pfd, 1, (int)(deadline - now));
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready <= 0)
            return ready;
        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            errno = ENODEV;
            return -1;
        }
        if (pfd.revents & events)
            return 1;
    }
}

static int read_report(int fd, uint8_t *buf, int64_t deadline)
{
    for (;;) {
        int ready = wait_for(fd, POLLIN, deadline);
        if (ready <= 0)
            return ready;
        ssize_t size = read(fd, buf, REPORT_SIZE + 1);
        if (size < 0 && (errno == EINTR || errno == EAGAIN))
            continue;
        if (size < 0)
            return -1;
        if (size != REPORT_SIZE) {
            errno = EPROTO;
            return -1;
        }
        return (int)size;
    }
}

/* Require a quiet interval before issuing a query so a stale reply cannot
 * immediately be mistaken for the new reply. Cap the time spent draining. */
static int wait_for_quiet(int fd)
{
    int64_t start = monotonic_ms();
    if (start < 0)
        return -1;
    int64_t deadline = start + SYNC_MS;
    uint8_t report[REPORT_SIZE + 1];

    for (;;) {
        int64_t now = monotonic_ms();
        if (now < 0)
            return -1;
        if (deadline - now < QUIET_MS) {
            errno = ETIMEDOUT;
            return -1;
        }
        int count = read_report(fd, report, now + QUIET_MS);
        if (count <= 0)
            return count;
    }
}

static int send_status_query(int fd, int64_t deadline)
{
    /* The first byte is hidraw's report ID. The observed interface does not
     * use numbered reports. QGS is the Voltronic general status query. */
    const uint8_t query[1 + REPORT_SIZE] = { 0, 'Q', 'G', 'S', '\r' };

    for (;;) {
        int ready = wait_for(fd, POLLOUT, deadline);
        if (ready < 0)
            return -1;
        if (!ready) {
            errno = ETIMEDOUT;
            return -1;
        }
        ssize_t size = write(fd, query, sizeof(query));
        if (size < 0 && (errno == EINTR || errno == EAGAIN))
            continue;
        if (size < 0)
            return -1;
        if ((size_t)size != sizeof(query)) {
            errno = EIO;
            return -1;
        }
        return 0;
    }
}

static int receive_status(int fd, char reply[CLEANLINE_REPLY_LIMIT + 1], int64_t deadline)
{
    size_t used = 0;
    uint8_t report[REPORT_SIZE + 1];

    for (;;) {
        int count = read_report(fd, report, deadline);
        if (count < 0)
            return -1;
        if (!count) {
            errno = ETIMEDOUT;
            return -1;
        }
        for (int i = 0; i < count; ++i) {
            uint8_t c = report[i];
            if (c == '\r' && used > 1) {
                reply[used] = '\0';
                if (reply[1] < '0' || reply[1] > '9') {
                    fprintf(stderr, "UPS did not return status: %s\n", reply);
                    errno = EPROTO;
                    return -1;
                }
                return 0;
            }
            if (used == CLEANLINE_REPLY_LIMIT || c < ' ' || c > '~' ||
                (used == 0 && c != '(')) {
                errno = EPROTO;
                return -1;
            }
            reply[used++] = (char)c;
        }
    }
}

int cleanline_verify(int fd)
{
    /* Descriptor from the Cleanline T-1000 attached during investigation. */
    static const uint8_t descriptor[] = {
        0x06, 0x00, 0xff, 0x09, 0x01, 0xa1, 0x01, 0x09, 0x02,
        0x15, 0x00, 0x26, 0xff, 0x00, 0x75, 0x08, 0x95, 0x08,
        0x81, 0x82, 0x09, 0x02, 0x95, 0x08, 0x91, 0x82, 0xc0,
    };
    struct hidraw_devinfo info;
    int size;

    if (ioctl(fd, HIDIOCGRAWINFO, &info) < 0 ||
        ioctl(fd, HIDIOCGRDESCSIZE, &size) < 0)
        return -1;
    if ((uint16_t)info.vendor != 0x0665 || (uint16_t)info.product != 0x5161 ||
        size != (int)sizeof(descriptor)) {
        errno = ENODEV;
        return -1;
    }

    struct hidraw_report_descriptor actual = { .size = sizeof(descriptor) };
    if (ioctl(fd, HIDIOCGRDESC, &actual) < 0)
        return -1;
    for (size_t i = 0; i < sizeof(descriptor); ++i) {
        if (actual.value[i] != descriptor[i]) {
            errno = ENODEV;
            return -1;
        }
    }
    return 0;
}

int cleanline_status(int fd, char reply[CLEANLINE_REPLY_LIMIT + 1])
{
    if (wait_for_quiet(fd) < 0)
        return -1;
    int64_t now = monotonic_ms();
    if (now < 0)
        return -1;
    int64_t deadline = now + RESPONSE_MS;
    if (send_status_query(fd, deadline) < 0)
        return -1;
    return receive_status(fd, reply, deadline);
}
