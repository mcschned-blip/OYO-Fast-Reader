#!/bin/sh
set -eu
clang --target=armv5te-linux-gnueabi -march=armv5te -mfloat-abi=soft \
  -fuse-ld=lld -fno-builtin -fno-stack-protector -ffreestanding \
  -nostdlib -static -Os -Wl,-e,_start -o oyo-fastreader-arm-v7_6 \
  fastreader.c epub_core.c
