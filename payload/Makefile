# VIREE VI payload (prospero-clang, ps5-payload-sdk).
# patches.h is generated: python3 tools/gen_payload.py
ifeq ($(PS5_PAYLOAD_SDK),)
    ifneq ($(MAKECMDGOALS),clean)
        $(error PS5_PAYLOAD_SDK is undefined)
    endif
else
    include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
endif

ELF := VIREE_VI.elf
# Version shown in the notification and config: the release tag without "v" (set by CI).
XP_VERSION ?= dev
CFLAGS := -Wall -Wextra -Werror -Os -I. -Icore -DXP_VERSION='"$(patsubst v%,%,$(XP_VERSION))"'
LIBS := -lSceSystemService -lSceUserService -lSceAppInstUtil
SRCS := main.c core/ps5_sys.c core/ptwalk.c
OBJS := $(SRCS:.c=.o) own/driver.o own/nitro.o own/learn.o
HDRS := bends.h overhaul.h patches.h patches_b3.h fg.h radio.h station.h station_code.h web.h web_ui.h tile.h snow.h rain.h extras.h sticks.h leonida_code.h stuck.h focus.h water_sun.h update.h core/ps5_sys.h core/proc_io.h core/ptwalk.h core/logrot.h

OWN_HDRS := own.h own/race_lines.h own/course.h own/nitro.h own/gps_line.h own/pilot.h own/racecraft.h own/side_road.h own/wheels.h own/learned.h own/ghost.h own/learn.h own/stick.h

all: $(ELF)

own/%.o: own/%.cpp $(OWN_HDRS)
	$(CXX) -std=c++20 -Wall -Wextra -O2 -fno-exceptions -fno-rtti -I. -c $< -o $@

main.o: speedo.h saves.h saves_code.h own/stick.h handling.h leon.h own/nitro.h own/learn.h helps.h trip.h cine.h phone.h rubber.h calls.h eyes.h eyes_code.h flee.h give_way.h race.h own.h

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS)
	$(CXX) $(OBJS) $(LIBS) -o $@
	$(STRIP) --strip-unneeded $@ || true

# one-time helper (not released): copies the running game's code to /data/viree_vi/text-002.bin
DUMP_OBJS := dump.o core/ps5_sys.o core/ptwalk.o
dump: GTAVI_Code_Copy.elf
GTAVI_Code_Copy.elf: $(DUMP_OBJS)
	$(CC) $(CFLAGS) $(DUMP_OBJS) $(LIBS) -o $@
	$(STRIP) --strip-unneeded $@ || true

clean:
	rm -f $(OBJS) $(ELF) dump.o GTAVI_Code_Copy.elf

.PHONY: all dump clean
