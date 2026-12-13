import java.nio.charset.StandardCharsets;
import usb.USBComm;

public final class Smoke {
    public static void main(String[] args) {
        USBComm ups = new USBComm();
        if (!ups.findUSBDevices(0xffff, 0xffff).isEmpty()) {
            throw new AssertionError("unsupported USB ID was detected");
        }
        if (!ups.addVidPid(0x0665, 0x5161)) {
            throw new AssertionError("supported USB ID was rejected");
        }
        String discovered = ups.findUSBDevices(0x0665, 0x5161);
        if (args.length == 0) {
            if (!discovered.isEmpty() || !ups.findAllUSBs().isEmpty()) {
                throw new AssertionError("unexpected hardware in offline test");
            }
            if (ups.sendCommand("missing", "QGS\r").length != 0) {
                throw new AssertionError("a missing device returned data");
            }
            System.out.println("No-device JNI checks passed");
            return;
        }

        if (!discovered.equals("usbdev3") || !discovered.equals(ups.findAllUSBs())) {
            throw new AssertionError("unexpected HID device identifier");
        }
        byte[] raw = ups.sendCommand(discovered, "QGS\r");
        String status = new String(raw, StandardCharsets.US_ASCII);
        if (!status.matches("\\([0-9][ -~]*\\r")) {
            throw new AssertionError("invalid status response");
        }
        ups.closeUSBPort(discovered);
        System.out.println(status.stripTrailing());
    }
}
