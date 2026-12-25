# 3Dash DS - build:  make -j$(nproc)
# Chaque niveau Levels/*.c est compile dans son propre .o : modifier un niveau ne recompile que lui.
CC=arm-none-eabi-gcc
OC=arm-none-eabi-objcopy
INC=-Isource -ILevels -IAudio -Ibuild -IModels/Ds
CF9=-mcpu=arm946e-s -marm -O2 -ffreestanding -fno-builtin -nostdlib -fno-stack-protector -Wall -Wno-unused-function $(INC)
CF7=-mcpu=arm7tdmi -marm -O2 -ffreestanding -fno-builtin -nostdlib -Wall -Isource
LEVELS=$(wildcard Levels/*.c)
# if Models/Ds is missing/incomplete (e.g. models.h deleted by mistake) the converted models are regenerated from Models/Glbs
$(if $(wildcard Models/Ds/models.h),,$(shell python3 -I tools/mkmodels.py . Models/Ds))
MODELS=$(filter-out Models/Ds/models.c,$(wildcard Models/Ds/*.c))   # models.c = old single-file version, ignored
MOBJ=$(patsubst Models/Ds/%.c,build/obj/mdl_%.o,$(MODELS))
LOBJ=$(patsubst Levels/%.c,build/obj/lvl_%.o,$(LEVELS))
OBJ9=build/obj/crt0_9.o build/obj/arm9.o build/obj/audio.o build/obj/tex.o build/obj/texdec.o build/obj/levelconv.o build/obj/level_registry.o build/obj/assets.o $(MOBJ) $(LOBJ)
HDRS=$(wildcard source/*.h) Levels/LevelFormat.h Audio/AudioDatabase.h
all: check 3Dash.nds
.PHONY: models
check:
	@command -v $(CC) >/dev/null || { echo "arm-none-eabi-gcc not found: run ./build.sh (or build-docker.sh)"; exit 1; }
	@python3 -c "import PIL" 2>/dev/null || { echo "python3-pil missing: pip install pillow"; exit 1; }
	@test -d Audio/MainLevels || { echo "Audio/ folder (the WAV files) is missing: copy it from the repo"; exit 1; }
build/obj:
	mkdir -p build/obj
build/assets.c build/assets.h: tools/convert.py tools/nftr.py Graphics/Menu/LeagueSpartanBold.nftr
	python3 tools/convert.py
# Models/Ds/*.c|h (one pair per model: saw.c, ship.c, cube.c ...) = the PC models (Models/Glbs/*.glb) converted for the DS. They are committed in the repo;
# run "make models" after changing a .glb to regenerate them.
models:
	python3 -I tools/mkmodels.py . Models/Ds
build/obj/mdl_%.o: Models/Ds/%.c Models/Ds/models.h | build/obj
	$(CC) $(CF9) -c $< -o $@
build/level_registry.c: $(LEVELS) Levels tools/mkregistry.py
	python3 tools/mkregistry.py
build/obj/crt0_9.o: source/crt0_9.s | build/obj
	$(CC) $(CF9) -c $< -o $@
build/obj/lvl_%.o: Levels/%.c Levels/LevelFormat.h Audio/AudioDatabase.h | build/obj
	$(CC) $(CF9) -c $< -o $@
build/obj/level_registry.o: build/level_registry.c Levels/LevelFormat.h | build/obj
	$(CC) $(CF9) -c $< -o $@
build/obj/assets.o: build/assets.c build/assets.h | build/obj
	$(CC) $(CF9) -c $< -o $@
build/obj/%.o: source/%.c $(HDRS) build/assets.h Models/Ds/models.h | build/obj
	$(CC) $(CF9) -c $< -o $@
build/arm9.elf: $(OBJ9) source/arm9.ld
	$(CC) $(CF9) -Tsource/arm9.ld -o $@ $(OBJ9) -lgcc
build/arm7.elf: source/arm7.c source/crt0_7.s source/arm7.ld source/hw.h
	$(CC) $(CF7) -Tsource/arm7.ld -o $@ source/crt0_7.s source/arm7.c
build/%.bin: build/%.elf
	$(OC) -O binary $< $@
3Dash.nds: build/arm9.bin build/arm7.bin tools/mkrom.py banner.bin
	python3 tools/mkrom.py $@
verify:
	python3 tools/mkregistry.py
	gcc -O2 -DVERIFY_REGISTRY -o build/verify_all tools/verify.c source/levelconv.c build/level_registry.c $(LEVELS) $(INC) && build/verify_all --all
clean:
	rm -rf build/obj build/arm9.* build/arm7.* 3Dash.nds
.PHONY: all check clean verify
