FROM debian:trixie-slim
RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends icecast2 ffmpeg python3 media-types \
    && rm -rf /var/lib/apt/lists/*
COPY receiver.py icecast.sh icecast.xml.in /opt/relay/
COPY web /opt/relay/web
USER nobody
