# Cleanline T-1000 USB JNI prototype

Build on Linux with a C compiler, Linux userspace headers, make, and JDK headers.

```bash
make
file build/libUSBDevice.so
```

The prototype is separate from the ViewPower image. Set
`VIEWPOWER_USB_HIDRAW` to the hidraw node for the Cleanline T-1000, or leave
it unset to test discovery without hardware. The node must be accessible
to the JVM. The implementation checks VID:PID `0665:5161` and the exact HID
report descriptor captured on this device. It currently supports one device
and exposes `usbdev3`, the identifier observed in the reference run.

`cleanline-probe /dev/hidrawN` sends one read-only `QGS` status query. The
JNI library accepts `sendCommand("usbdev3", "QGS\\r")` and returns the raw
status bytes through the terminating CR. Missing devices, failed transactions,
and queries outside this scope return an empty byte array. CRC mode is
unsupported, and the OS power methods return an unsupported-operation error.

Compile the smoke harness with an existing authorized copy of the ViewPower
monitor JAR. Run it on a Java installation that does not already include
the vendor USB library.

```bash
javac --release 17 -cp "$VIEWPOWER_MONITOR_JAR" -d build Smoke.java
env -u VIEWPOWER_USB_HIDRAW java -Xcheck:jni -Djava.library.path="$PWD/build" \\
  -cp "build:$VIEWPOWER_MONITOR_JAR" Smoke
```

For a hardware run, pass `--hardware` to `Smoke` and set
`VIEWPOWER_USB_HIDRAW` to the verified node. Run one USB owner at a time.
For a disposable container built from the existing ViewPower image, an
explicit read-only bind mount of this prototype over the vendor library
path selects the prototype for that container. The vendor image and its JAR
remain available for reproducible baseline tests.

The public [Voltronic protocol notes](https://networkupstools.org/protocols/voltronic.html)
describe the status query. The [NUT Cypress notes](https://networkupstools.org/docs/man/nutdrv_qx.html)
document the risk of stale reports. The C implementation uses Linux hidraw
and the device's report descriptor.

## VM regression test

Use `VmSmoke.java` in a disposable VM with no USB passthrough. Compile it
against the same ViewPower monitor JAR as `Smoke.java`. Start Java with a
runtime that does not bundle the vendor USB library and point
`java.library.path` to the replacement build. Run once with no HID node and
once with `VIEWPOWER_USB_HIDRAW=/dev/null` to cover invalid device handling.

```bash
javac --release 17 -cp "$VIEWPOWER_MONITOR_JAR" -d build VmSmoke.java
env -u VIEWPOWER_USB_HIDRAW java -Xcheck:jni -Djava.library.path="$PWD/build" \\
  -cp "build:$VIEWPOWER_MONITOR_JAR" VmSmoke "$PWD/build/libUSBDevice.so"
VIEWPOWER_USB_HIDRAW=/dev/null java -Xcheck:jni -Djava.library.path="$PWD/build" \\
  -cp "build:$VIEWPOWER_MONITOR_JAR" VmSmoke "$PWD/build/libUSBDevice.so"
```

The test checks which library is mapped into the JVM before calling the
prototype's OS-operation methods. Those methods must raise
`UnsupportedOperationException`. The fixture also checks CRC rejection and
empty responses for missing devices and unsupported queries.
