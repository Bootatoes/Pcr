TARGET = pixeldrag
OBJS = main.o
CFLAGS = -O2 -G0 -Wall
LIBS = -lpspgu -lpsppower -lpspaudio
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Pixel Drag Demake
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
