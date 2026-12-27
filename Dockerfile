# What ./build compiles in. Debian 12, because its Python and system libraries
# are no newer than what the Flip can run.
FROM debian:bookworm-20261218-slim@sha256:8fc23199a66929a35c183c2592c022cd5a99f07fd512fc0e1b9cee4b7329fe2c

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      ccache cmake g++ ninja-build \
      libfreetype-dev libopenal-dev libpng-dev libsdl2-dev libvorbis-dev \
      python3-dev zlib1g-dev \
 && rm -rf /var/lib/apt/lists/*
