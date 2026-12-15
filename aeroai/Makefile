# AeroAI - build with the Ndless SDK (nspire-gcc, genzehn, make-prg on PATH)
#   make            -> aeroai.tns  (send to calculator, run with Ndless)
#   make host       -> ./aeroai_host  (PC test build)
#   make model      -> retrain classifier & regenerate src/kb_data.h + src/model_weights.h
EXE  = aeroai
SRCS = src/main.c src/platform.c src/solver.c src/parse.c src/vars.c src/nlp.c src/textproc.c
GCC  = nspire-gcc
LD   = nspire-ld
GENZEHN = genzehn
GCCFLAGS = -Wall -W -marm -Os -std=gnu99 -Wno-unused-parameter -D_TINSPIRE
LDFLAGS  = -lnspireio -lm
ZEHNFLAGS = --name "AeroAI" --author "AeroAI" --version 10 --240x320-support true

all: $(EXE).tns

$(EXE).elf: $(SRCS) src/*.h
	$(GCC) $(GCCFLAGS) $(SRCS) -o $@ $(LDFLAGS)

$(EXE).tns: $(EXE).elf
	$(GENZEHN) --input $< --output $@.zehn $(ZEHNFLAGS)
	make-prg $@.zehn $@
	rm -f $@.zehn

host: $(SRCS) src/*.h
	gcc -O2 -std=gnu99 -Wall -Wextra -Wno-unused-parameter $(SRCS) -o $(EXE)_host -lm

model:
	python3 tools/train.py

clean:
	rm -f $(EXE).elf $(EXE).tns $(EXE)_host *.zehn

.PHONY: all host model clean
