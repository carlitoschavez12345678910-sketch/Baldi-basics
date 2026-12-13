
TARGET = EBOOT
OBJS = src/main.o

PSPSDK = /usr/local/pspdev/psp/sdk

CFLAGS = -O2 -G0 -Wall
CXXFLAGS = $(CFLAGS)
ASFLAGS = $(CFLAGS)

LIBS = -lpspdebug -lpspdisplay -lpspctrl -lpspkernel

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Baldi's Basics PSP

include $(PSPSDK)/lib/build.mak
