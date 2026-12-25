#!/bin/bash
# confwin.sh: maak de Windows-bouwmap bw/ opnieuw aan
cd /home/claude/pup; rm -rf bw
VULKAN_SDK=/home/claude/win/VulkanSDK cmake -S proj -B bw -G Ninja -DCMAKE_TOOLCHAIN_FILE=/home/claude/pup/mingw.cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE="-O1 -w" -DCMAKE_CXX_FLAGS_RELEASE="-O1 -w" -DPS3RECOMP_DIR=/home/claude/pup/ce -DRECOMP_DIR=/home/claude/pup/proj/recompiled -DPS3RECOMP_BUILD_TESTS=OFF "$@" 2>&1 | tail -2
