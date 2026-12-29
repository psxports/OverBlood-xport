PROJECT_ROOT := $(abspath ../../..)
SHORT_NAME := OB
FULL_NAME := OverBlood
CONFIG ?= Release
WEB_EXCLUDE_FILES := DATA/SLUS_004.64
WEB_PACKAGER_FLAGS := --include-str DATA/VOICEXA/*.STR
APP_SOURCES := $(wildcard $(PROJECT_ROOT)/src/*.c)
APP_DEFINES := \
    -DXPORT_NATIVE_VM=1 \
    -DXPORT_NATIVE_CD=1 \
    -DXPORT_NATIVE_VAB=1 \
    -DXPORT_NATIVE_SEQUENCE=1 \
    -DXPORT_LIBSND_GUEST_CALLBACKS=0 \
    -DWND_TITLE='"$(FULL_NAME)"' \
    -DWND_WIDTH=960 \
    -DWND_HEIGHT=720 \
    -DFIELD_RATE=60
include ../../../../xport/src/platform/web/Makefile
