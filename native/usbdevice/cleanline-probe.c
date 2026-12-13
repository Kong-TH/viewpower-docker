#define _POSIX_C_SOURCE 200809L
#include "cleanline-hid.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s /dev/hidrawN\n", argv[0]);
        return EXIT_FAILURE;
    }
    int fd = open(argv[1], O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        perror("open HID interface");
        return EXIT_FAILURE;
    }

    int result = EXIT_FAILURE;
    char reply[CLEANLINE_REPLY_LIMIT + 1];
    if (cleanline_verify(fd) < 0) {
        perror("verify HID interface");
    } else if (cleanline_status(fd, reply) < 0) {
        perror("read UPS status");
    } else {
        puts(reply);
        result = EXIT_SUCCESS;
    }
    close(fd);
    return result;
}
