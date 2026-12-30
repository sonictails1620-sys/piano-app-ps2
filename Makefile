EE_BIN = PIANO_APP_PS2.ELF
EE_OBJS = main.o audsrv_irx.o freesio2_irx.o freepad_irx.o
EE_INCS += -I$(PS2DEV)/gsKit/include
EE_LDFLAGS += -L$(PS2DEV)/gsKit/lib
EE_LIBS = -lgskit -ldmakit -laudsrv -lpad -lm -lpatches

all: $(EE_BIN)

audsrv_irx.c:
	bin2c $(PS2SDK)/iop/irx/audsrv.irx audsrv_irx.c audsrv_irx

freesio2_irx.c:
	bin2c $(PS2SDK)/iop/irx/freesio2.irx freesio2_irx.c freesio2_irx

freepad_irx.c:
	bin2c $(PS2SDK)/iop/irx/freepad.irx freepad_irx.c freepad_irx

clean:
	rm -f $(EE_BIN) $(EE_OBJS) audsrv_irx.c freesio2_irx.c freepad_irx.c

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
