import java.nio.file.Files;
import java.nio.file.Path;
import usb.USBComm;

/** Run with the replacement library in an isolated VM without USB passthrough. */
public final class VmSmoke {
    public static void main(String[] args) throws Exception {
        if (args.length != 1) {
            throw new IllegalArgumentException("usage: VmSmoke /absolute/path/libUSBDevice.so");
        }
        Path library = Path.of(args[0]).toRealPath();
        System.load(library.toString());
        USBComm ups = new USBComm();
        if (!ups.addVidPid(0x0665, 0x5161) || ups.addVidPid(0xffff, 0xffff)) {
            throw new AssertionError("unexpected VID/PID registration result");
        }
        if (!ups.findUSBDevices(0x0665, 0x5161).isEmpty() || !ups.findAllUSBs().isEmpty()) {
            throw new AssertionError("an absent or invalid HID interface was detected");
        }
        if (!ups.setUseCRC(0) || ups.setUseCRC(1)) {
            throw new AssertionError("unexpected CRC mode result");
        }
        expectEmpty(ups.sendCommand(null, null));
        expectEmpty(ups.sendCommand("missing", "QGS\r"));
        expectEmpty(ups.sendCommand("usbdev3", "QGS\r"));
        expectEmpty(ups.sendCommand("usbdev3", "Q1\r"));
        ups.closeUSBPort("usbdev3");
        String maps = Files.readString(Path.of("/proc/self/maps"));
        if (!maps.lines().filter(line -> line.endsWith("/libUSBDevice.so"))
                .allMatch(line -> line.endsWith(library.toString()))
                || !maps.contains(library.toString())) {
            throw new AssertionError("unexpected JNI library in process maps");
        }
        requireUnsupported(ups::suspendOS);
        requireUnsupported(ups::poweroffOS);
        System.out.println("VM_JNI_PASS arch=" + System.getProperty("os.arch")
                + " hidraw=" + System.getenv("VIEWPOWER_USB_HIDRAW"));
    }

    private static void expectEmpty(byte[] result) {
        if (result == null || result.length != 0) {
            throw new AssertionError("expected an empty byte array");
        }
    }

    private static void requireUnsupported(Runnable operation) {
        try {
            operation.run();
            throw new AssertionError("OS power operation returned normally");
        } catch (UnsupportedOperationException expected) {
            // The read-only prototype must reject OS power operations.
        }
    }
}
