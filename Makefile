TARGET = EstradaAberta
OBJS = main.o

BUILD_PRX = 1
EXTRA_TARGETS = EBOOT.PBP
PSP_FW_VERSION = 371
PSP_EBOOT_TITLE = Mini GTA

CFLAGS = -O2 -G0 -Wall
LIBS = -lpspgum -lpspgu -lpspctrl -lm

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
