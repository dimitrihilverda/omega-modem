# the compiler of the same generation as the one of TheA1200's kernel (4.9.3)
FROM ubuntu:16.04
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends gcc-4.9-aarch64-linux-gnu binutils-aarch64-linux-gnu gcc libc6-dev make bc perl python kmod xz-utils ca-certificates >/dev/null && ln -s aarch64-linux-gnu-gcc-4.9 /usr/bin/aarch64-linux-gnu-gcc && apt-get clean
