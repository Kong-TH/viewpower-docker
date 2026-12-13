# ViewPower Docker

## Overview
**ViewPowerHTML 1.04-25300** is an advanced UPS management software. It allows remote monitoring and management of multiple UPS devices over a **LAN or INTERNET** connection. It prevents data loss during power outages, enables safe system shutdown, and provides scheduling and analysis features.

## Access
After successful installation, access the ViewPower web interface at: http://YOUR_SERVER_IP:15178/ViewPower/

## Features
- Monitor and control **multiple UPS devices** over LAN/Internet
- Supports **auto/manual online updates**
- Real-time **UPS status graphs** (voltage, frequency, load, battery level)
- **Safe OS shutdown** to prevent data loss during power failure
- **Alerts & notifications** via alarms, broadcast, email, and mobile messenger
- **Scheduled UPS actions** (power on/off, battery tests, outlet control)
- **Secure remote access** with password protection
- Multi-language support: English, Chinese, French, German, Spanish, Russian, Portuguese, Ukrainian, Italian, Polish, Czech, Turkish

## Screenshot

![01](https://raw.githubusercontent.com/Kong-TH/viewpower-docker/refs/heads/main/images/ViewPower-01.png)
![02](https://raw.githubusercontent.com/Kong-TH/viewpower-docker/refs/heads/main/images/ViewPower-02.png)
![03](https://raw.githubusercontent.com/Kong-TH/viewpower-docker/refs/heads/main/images/ViewPower-03.png)

## Ports
- `15178` – Web service port
- `8005` – Web service shutdown port

## Installation
### CPU architectures

There are two planned builds for users running ViewPower on an ARM64 host:

| Build for an ARM64 host | Image platform | USB library |
| --- | --- | --- |
| Emulation (original ViewPower runtime) | `linux/amd64`, executed through AMD64 emulation on the ARM64 host | The vendor's original x86-64 `libUSBDevice.so` as shipped with ViewPower |
| Native (replacement USB library) | `linux/arm64`, executed with an ARM64 JVM | The project's independently written AArch64 `libUSBDevice.so`, packaged into the native image |

The Emulation build uses the vendor's bundled AMD64 JVM and USB library.
The replacement USB library is only for the Native build. The Emulation build
is available from the current Dockerfile. The Native library prototype builds
for AArch64, and packaging it into a complete ARM64 image remains pending.

The native prototype currently reads `QGS` status from a Cleanline T-1000
(`0665:5161`). The original ViewPower JAR loaded the replacement on Java 17
and read status on AMD64. Cross-compilation verified the AArch64 ELF.

[Build the native library prototype](native/usbdevice/README.md) with
`make -C native/usbdevice` on an ARM64 Linux toolchain, or set an AArch64
cross-compiler with `CC=aarch64-linux-gnu-gcc`. This builds the library and
probe. The Dockerfile still builds the AMD64 variant.

On an ARM64 Linux Docker host, register the AMD64 emulator before building or
starting the image. This privileged helper changes the host's `binfmt_misc`
configuration and exits after registration.

```bash
docker run --privileged --rm tonistiigi/binfmt --install amd64
docker buildx build --platform linux/amd64 --load -t viewpower:local .
docker run -d --name viewpower --platform linux/amd64 \
  -p 15178:15178 -p 8005:8005 viewpower:local
```

This command starts the web application without USB passthrough. For persistent
data and USB operation, apply the volume and device options below to the
`viewpower:local` image. The repository's Compose file also selects AMD64
explicitly. Set its host-side data paths before running
`docker compose up -d --build`.

### Using Docker CLI
```bash
docker run -d --name viewpower --platform linux/amd64 \
  --privileged \
  -p 15178:15178 \
  -p 8005:8005 \
  -v /path/to/config:/opt/ViewPower/config \
  -v /path/to/datas:/opt/ViewPower/datas \
  -v /path/to/datalog:/opt/ViewPower/datalog \
  -v /path/to/log:/opt/ViewPower/log \
  -v /dev/bus/usb:/dev/bus/usb \
  ggong5/viewpower:latest
```

### Using Docker Compose
Create a `docker-compose.yml` file:
```yaml
services:
  viewpower:
    image: ggong5/viewpower:latest
    platform: linux/amd64
    ports:
      - "15178:15178"
      - "8005:8005"
    volumes:
      - /path/to/config:/opt/ViewPower/config
      - /path/to/datas:/opt/ViewPower/datas
      - /path/to/datalog:/opt/ViewPower/datalog
      - /path/to/log:/opt/ViewPower/log
      - /dev/bus/usb:/dev/bus/usb
    privileged: true
    restart: unless-stopped
```

Then start the container:
```bash
docker-compose up -d
```


### Health check troubleshooting

Images built from this source check `/ViewPower/` locally and require a
successful HTTP response. A disconnected UPS can still leave the web
application healthy. Check the container's startup output and probe results:

```bash
docker logs --tail 100 viewpower
docker inspect --format '{{json .State.Health}}' viewpower
```

The bundled Java 17.0.4 can fail before Tomcat starts when reading cgroup v2
metrics. The Dockerfile supplies `-XX:-UseContainerSupport` for this bundled
JVM. Retain that flag if you supply your own `JAVA_TOOL_OPTIONS`. Java then
sees host CPU and memory information, so set JVM resource limits explicitly
if you size the service for a constrained container.

### **Local Host Shutdown Integration**
The container cannot directly shut down the host because Docker containers are isolated from the host system. Instead, the shutdown mechanism works using a flag file:

**File Placement**

**1. Shutdown script in container**
- Path: /usr/local/bin/shutdown.sh
- Purpose: Writes a flag file when ViewPower triggers a shutdown

---
**shutdown.sh**
### ⚠️ Note
The shutdown script is already included in this repository! You do **not need** to create it manually unless you want to customize it.

```bash
#!/bin/bash
echo "shutdown=1" > /ups-events/shutdown.flag
```
- Make executable:
```bash
chmod +x /usr/local/bin/shutdown.sh
```
---
**2. Shared volume for host interaction**
- Example host folder: /opt/ups-events

- Mount it to container:

```yaml
volumes:
  - /opt/ups-events:/ups-events
```

**3. Host shutdown checker script**
- Path: /usr/local/bin/check-ups.sh on host

- Purpose: Monitors the flag file and executes shutdown on host and optionally other machines
---
**check-ups.sh**
```bash
#!/bin/bash
FLAG_FILE="/opt/ups-events/shutdown.flag"

if [ -f "$FLAG_FILE" ]; then
    STATUS=$(grep "shutdown=1" "$FLAG_FILE")
    if [ ! -z "$STATUS" ]; then
        echo "$(date): UPS trigger shutdown" >> /var/log/ups-shutdown.log
        echo "shutdown=0" > "$FLAG_FILE"
        /sbin/shutdown -h now
    fi
fi
```

- Make executable:
```bash
chmod +x /usr/local/bin/check-ups.sh
```
---
### **ViewPower Configuration**
1. Open ViewPower > (🔧) Set Control Param > Local shutdown > Linux system local shutdown settings

2. Set Linux system shutdown command to the container shutdown script path:

```bash
/usr/local/bin/shutdown.sh
```

### **Host Automation**
**Option A – Cron**

- Run the host checker every minute:
```bash
sudo crontab -e
```
Add:
```bash
* * * * * /bin/bash /usr/local/bin/check-ups.sh >> /var/log/ups-shutdown.log 2>&1
```

**Option B – Systemd Timer (Recommended)**
1. Create service /etc/systemd/system/ups-check.service:
```ini
[Unit]
Description=Check UPS shutdown flag

[Service]
Type=oneshot
ExecStart=/usr/local/bin/check-ups.sh
User=root
```

2. Create timer /etc/systemd/system/ups-check.timer:
```ini
[Unit]
Description=Run UPS check every 30 seconds

[Timer]
OnBootSec=1min
OnUnitActiveSec=30s
Unit=ups-check.service

[Install]
WantedBy=timers.target
```

**3. Enable and start:**
```bash
sudo systemctl daemon-reload
sudo systemctl enable --now ups-check.timer
```

### Host shutdown validation

The shutdown scripts and systemd timer were tested in x86-64 QEMU VMs
running Ubuntu 24.04.5 LTS with AppArmor enabled and openSUSE Leap 16.1 with
SELinux enforcing. Both guests stayed running with `shutdown=0`. After the
shutdown script wrote `shutdown=1` through a bind mount, the timer ran the
checker, reset the flag, and powered off the guest.

The `build/arm64` branch uses the same AMD64 image and shutdown scripts on
x86-64 and on ARM64 hosts with AMD64 emulation. The ARM64 host, physical UPS
event, and Docker bind mount under SELinux still need separate validation.
The VM test invoked the script directly from an isolated mount namespace.

## Source Code
[📂 ViewPower Docker GitLab Repository](https://git.kohtnas.com/publicgroup/viewpower-docker)
```bash
   git clone --branch build/arm64 https://git.kohtnas.com/publicgroup/viewpower-docker.git
```
## Credit
This Dockerfile is based on the original work from **[Michuu/viewpower-docker](https://github.com/Michuu/viewpower-docker)**, with modifications and improvements for better health checking and performance.

Let me know if you need any modifications! 🚀

