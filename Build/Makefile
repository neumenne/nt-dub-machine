CROSS ?= arm-none-eabi-
CXX := $(CROSS)g++
FLAGS := -std=c++11 -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard -mthumb -fno-rtti -fno-exceptions -Os -fPIC -Wall -Wextra -Wno-missing-field-initializers
all: ../Plugin/NT_Dub_Machine.o
../Plugin/NT_Dub_Machine.o: $(wildcard ../Source/*.cpp ../Source/*.h) ../Vendor/distingnt/api.h ../Vendor/distingnt/serialisation.h
	"$(CXX)" $(FLAGS) -I../Vendor -c ../Source/Plugin.cpp -o $@
inspect: all
	"$(CROSS)readelf" -h -A ../Plugin/NT_Dub_Machine.o
	"$(CROSS)nm" -u ../Plugin/NT_Dub_Machine.o
clean:
	rm -f ../Plugin/NT_Dub_Machine.o
.PHONY: all inspect clean
