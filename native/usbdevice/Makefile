JAVA_HOME ?= $(shell dirname "$$(dirname "$$(readlink -f "$$(command -v javac)")")")
BUILD_DIR ?= build
CPPFLAGS += -I$(JAVA_HOME)/include -I$(JAVA_HOME)/include/linux
CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -Werror -pedantic

.PHONY: all
all: $(BUILD_DIR)/libUSBDevice.so $(BUILD_DIR)/cleanline-probe

$(BUILD_DIR)/libUSBDevice.so: usbdevice-jni.c cleanline-hid.c cleanline-hid.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared -pthread $(LDFLAGS) -o $@ usbdevice-jni.c cleanline-hid.c $(LDLIBS)

$(BUILD_DIR)/cleanline-probe: cleanline-probe.c cleanline-hid.c cleanline-hid.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ cleanline-probe.c cleanline-hid.c $(LDLIBS)
