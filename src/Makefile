TARGET = ProfeLite
OBJS   = main.o player.o enemy.o npc.o map.o gfx.o textures.o audio.o quiz.o menu.o

CFLAGS    = -O2 -G0 -Wall -std=gnu99
ASFLAGS   = $(CFLAGS)
LIBS      = -lpspgum -lpspgu -lpspaudio -lpspdebug -lpspdisplay -lpspge -lpspctrl -lm

EXTRA_TARGETS   = EBOOT.PBP
PSP_EBOOT_TITLE = Profe Lite v5.1 - Sprites

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
