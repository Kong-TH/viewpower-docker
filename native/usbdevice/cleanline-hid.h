#ifndef CLEANLINE_HID_H
#define CLEANLINE_HID_H

enum { CLEANLINE_REPLY_LIMIT = 128 };

int cleanline_verify(int fd);
int cleanline_status(int fd, char reply[CLEANLINE_REPLY_LIMIT + 1]);

#endif
