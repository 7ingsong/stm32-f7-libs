OUTPUT_DIR ?= build
TOOLCHAIN_FILE := $(CURDIR)/cubeide-gcc.cmake   # absolute: a relative -DCMAKE_TOOLCHAIN_FILE makes cmake warn "unused-cli" on re-runs

# builds the libraries (and the examples in example/, example_usb_cdc/) with the toolchain from cubeide-gcc.cmake
compile: release

release:
	cmake -DCMAKE_TOOLCHAIN_FILE=$(TOOLCHAIN_FILE) -DCMAKE_BUILD_TYPE=Release -S . -B $(OUTPUT_DIR)
	cmake --build $(OUTPUT_DIR)

debug:
	cmake -DCMAKE_TOOLCHAIN_FILE=$(TOOLCHAIN_FILE) -DCMAKE_BUILD_TYPE=Debug -S . -B $(OUTPUT_DIR)
	cmake --build $(OUTPUT_DIR)

# blinky example, built the way a real project consumes the libs (example/libs -> ..)
example:
	$(MAKE) -C example compile

example_usb_cdc:
	$(MAKE) -C example_usb_cdc compile

clean:
	rm -rf $(OUTPUT_DIR)

.PHONY: compile release debug example example_usb_cdc clean
