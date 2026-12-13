# syntax=docker/dockerfile:1
FROM --platform=$BUILDPLATFORM debian:bookworm-slim AS builder
ARG TARGETARCH
RUN test "$TARGETARCH" = amd64 || (echo "ViewPower requires linux/amd64. On ARM64, build with --platform linux/amd64 and use AMD64 emulation." >&2 && exit 1)

WORKDIR /build
ADD --checksum=sha256:834f0987ab6dbf7584f30099dc388034ecf9bfee3bcc3bd5dc5b484b37bd09f9 \
    https://www.power-software-download.com/viewpower/ViewPower_linux_x64_text.tar.gz \
    /build/ViewPower_linux_x64_text.tar.gz
RUN tar -xzf ViewPower_linux_x64_text.tar.gz

FROM debian:bookworm-slim AS runtime

WORKDIR /install
COPY --from=builder /build/ViewPower_linux_x64_text.sh /install/
RUN apt-get update && apt-get install -y sudo lib32z1 curl && rm -rf /var/lib/apt/lists/* \
    && printf 'o\n/opt/ViewPower\nn\nn\n' | ./ViewPower_linux_x64_text.sh \
    && rm ViewPower_linux_x64_text.sh

WORKDIR /opt/ViewPower
# The bundled JDK 17.0.4 can crash while reading cgroup v2 metrics.
ENV JAVA_TOOL_OPTIONS="-XX:-UseContainerSupport"

COPY --chmod=0755 healthcheck /usr/local/bin/viewpower-healthcheck
RUN ./upsMonitor run >/tmp/viewpower-init.log 2>&1 & \
    monitor=$!; \
    ready=0; \
    for attempt in $(seq 1 60); do \
        if viewpower-healthcheck; then ready=1; break; fi; \
        if ! kill -0 "$monitor" 2>/dev/null; then break; fi; \
        sleep 2; \
    done; \
    if [ "$ready" -ne 1 ]; then cat /tmp/viewpower-init.log >&2; exit 1; fi; \
    kill -TERM "$monitor" && { wait "$monitor" || test "$?" -eq 143; } \
    && rm /tmp/viewpower-init.log

RUN mkdir -p default_data && cp -a config datas datalog log default_data/

COPY --chmod=0755 shutdown.sh /usr/local/bin/shutdown.sh
VOLUME ["/ups-events"]

COPY --chmod=0755 entrypoint /opt/ViewPower/entrypoint
ENTRYPOINT ["./entrypoint"]

HEALTHCHECK --interval=30s --timeout=10s --start-period=30s --retries=3 \
    CMD ["/usr/local/bin/viewpower-healthcheck"]
