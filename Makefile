HOST_BUILD := build/host
CONTROLLER_BUILD := build/controller
USB_DIRECT_BUILD := build/firmware
USB_BOOT_SRAM_BUILD := build/firmware-usb-boot-sram
STANDALONE_FIRMWARE_BUILD := build/firmware-standalone
ANALOG_BOOT_SRAM_BUILD := build/firmware-analog-boot-sram
ANALOG_BOOT_QSPI_BUILD := build/firmware-analog-boot-qspi
MACHINE2_BOOT_SRAM_BUILD := build/firmware-machine2-boot-sram
BOOT_BUNDLE_ROOT ?= build/boot-bundles
ARTIFACTS := artifacts
ARM_TOOLCHAIN_BIN := $(CURDIR)/.toolchains/arm-gnu-15.2.rel1/bin
ARM_GCC := $(ARM_TOOLCHAIN_BIN)/arm-none-eabi-gcc
ARM_GXX := $(ARM_TOOLCHAIN_BIN)/arm-none-eabi-g++
ANALOG_FIXTURE ?= engine
FLASH_VARIANT ?= usb-direct
JUCE_SOURCE_DIR ?=
# CMake keeps cache entries between runs, so a recipe that leaves one of
# these unstated silently inherits whatever the build directory last used.
# Every firmware recipe states all of them.
DIRECT_USB_IDENTITY := -DVARIASYNTH_FIRMWARE_MODE=usb \
	-DVARIASYNTH_ANALOG_FIXTURE=engine \
	-DVARIASYNTH_QSPI_ATTESTATION=OFF \
	-DDAISY_STORAGE=flash
CONTROLLER_JUCE_ARG := $(if $(strip $(JUCE_SOURCE_DIR)),-DFETCHCONTENT_SOURCE_DIR_JUCE=$(JUCE_SOURCE_DIR),)

ifeq ($(FLASH_VARIANT),usb-direct)
FLASH_BUILD_TARGET := firmware-usb-direct
override FLASH_IMAGE := $(USB_DIRECT_BUILD)/variasynth_seed3.bin
else ifeq ($(FLASH_VARIANT),usb)
$(warning FLASH_VARIANT=usb is a legacy alias; use FLASH_VARIANT=usb-direct)
FLASH_BUILD_TARGET := firmware-usb-direct
override FLASH_IMAGE := $(USB_DIRECT_BUILD)/variasynth_seed3.bin
else ifeq ($(FLASH_VARIANT),analog)
$(error FLASH_VARIANT=analog is boot-managed; use the guarded program-boot-sram target)
else ifeq ($(FLASH_VARIANT),standalone)
FLASH_BUILD_TARGET := firmware-standalone
override FLASH_IMAGE := $(STANDALONE_FIRMWARE_BUILD)/variasynth_seed3.bin
else ifeq ($(FLASH_VARIANT),external)
FLASH_BUILD_TARGET :=
ifeq ($(strip $(FLASH_IMAGE)),)
$(error FLASH_VARIANT=external requires an explicit FLASH_IMAGE)
endif
else
$(error FLASH_VARIANT must be usb-direct, analog, standalone, or external)
endif

.PHONY: toolchain test controller-configure controller-test controller \
	render-demo firmware firmware-usb-direct firmware-analog \
	firmware-standalone firmware-boost firmware-usb-boot-sram \
	firmware-analog-boot-sram \
	firmware-analog-boot-qspi firmware-machine2-boot-sram \
	qspi-attestation-tools package-usb-boot-sram package-boot-sram package-boot-qspi \
	package-machine2-boot-sram package-historical-boot-sram \
	verify-boot-bundle usb-boot-pipeline-self-test boot-pipeline-self-test \
	program-daisy-bootloader program-boot-sram program-boot-qspi \
	program-usb-boot-sram program-catalog-boot-sram program-boot-bundle \
	program-machine2-boot-sram \
	flash-internal clean distclean

toolchain:
	./scripts/bootstrap-toolchain.sh

test:
	cmake -S . -B $(HOST_BUILD) -DCMAKE_BUILD_TYPE=Release
	cmake --build $(HOST_BUILD) --parallel
	ctest --test-dir $(HOST_BUILD) --output-on-failure

controller-configure:
	cmake -S controller -B $(CONTROLLER_BUILD) \
		-DCMAKE_BUILD_TYPE=Release \
		$(CONTROLLER_JUCE_ARG)

controller-test: controller-configure
	cmake --build $(CONTROLLER_BUILD) --parallel \
		--target VariasynthLibraryArtifactTests \
		VariasynthPatchLibraryTests \
		VariasynthProtocolSessionTests \
		VariasynthControllerPluginTests
	ctest --test-dir $(CONTROLLER_BUILD) --output-on-failure

controller: controller-test
	cmake --build $(CONTROLLER_BUILD) --parallel \
		--target VariasynthControl_VST3 VariasynthControl_Standalone

render-demo: test
	mkdir -p $(ARTIFACTS)
	$(HOST_BUILD)/render_demo $(ARTIFACTS)/variasynth-demo.wav

# The direct internal-flash targets are compatibility checks, not the product
# build, and the common image has outgrown their 128 KiB region. Say so rather
# than leave a bare linker error as the last thing a newcomer reads.
define DIRECT_BUILD_FAILED
( echo ""; \
  echo "The direct internal-flash build failed. If the linker reported that"; \
  echo "region FLASH overflowed, this is the known state of that 128 KiB"; \
  echo "compatibility layout and not a broken checkout: the product builds"; \
  echo "are 'make firmware-usb-boot-sram' and 'make firmware-analog'."; \
  exit 1 )
endef

firmware: firmware-usb-direct

firmware-usb-direct:
	@test -x $(ARM_GCC) || \
		( echo "Project-local Arm GNU 15.2 toolchain is missing; see docs/bring-up.md."; exit 1 )
	cmake -S firmware -B $(USB_DIRECT_BUILD) \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_C_COMPILER=$(ARM_GCC) \
		-DCMAKE_CXX_COMPILER=$(ARM_GXX) \
		-DVARIASYNTH_CPU_BOOST=OFF \
		$(DIRECT_USB_IDENTITY)
	cmake --build $(USB_DIRECT_BUILD) --parallel || $(DIRECT_BUILD_FAILED)

firmware-analog: firmware-analog-boot-sram

firmware-standalone:
	@test -x $(ARM_GCC) || \
		( echo "Project-local Arm GNU 15.2 toolchain is missing; see docs/bring-up.md."; exit 1 )
	cmake -S firmware -B $(STANDALONE_FIRMWARE_BUILD) \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_C_COMPILER=$(ARM_GCC) \
		-DCMAKE_CXX_COMPILER=$(ARM_GXX) \
		-DVARIASYNTH_CPU_BOOST=OFF \
		-DVARIASYNTH_FIRMWARE_MODE=standalone \
		-DVARIASYNTH_ANALOG_FIXTURE=engine \
		-DVARIASYNTH_QSPI_ATTESTATION=OFF \
		-DDAISY_STORAGE=flash
	cmake --build $(STANDALONE_FIRMWARE_BUILD) --parallel || $(DIRECT_BUILD_FAILED)

firmware-boost:
	@test -x $(ARM_GCC) || \
		( echo "Project-local Arm GNU 15.2 toolchain is missing; see docs/bring-up.md."; exit 1 )
	cmake -S firmware -B $(USB_DIRECT_BUILD)-boost \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_C_COMPILER=$(ARM_GCC) \
		-DCMAKE_CXX_COMPILER=$(ARM_GXX) \
		-DVARIASYNTH_CPU_BOOST=ON \
		$(DIRECT_USB_IDENTITY)
	cmake --build $(USB_DIRECT_BUILD)-boost --parallel || $(DIRECT_BUILD_FAILED)

firmware-usb-boot-sram:
	@test -x $(ARM_GCC) || \
		( echo "Project-local Arm GNU 15.2 toolchain is missing; see docs/bring-up.md."; exit 1 )
	cmake -S firmware -B $(USB_BOOT_SRAM_BUILD) \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_C_COMPILER=$(ARM_GCC) \
		-DCMAKE_CXX_COMPILER=$(ARM_GXX) \
		-DVARIASYNTH_CPU_BOOST=OFF \
		-DVARIASYNTH_FIRMWARE_MODE=usb \
		-DVARIASYNTH_ANALOG_FIXTURE=engine \
		-DVARIASYNTH_QSPI_ATTESTATION=ON \
		-DDAISY_STORAGE=sram
	cmake --build $(USB_BOOT_SRAM_BUILD) --parallel
	./scripts/verify-boot-layout.sh sram $(USB_BOOT_SRAM_BUILD) usb

firmware-analog-boot-sram:
	@test -x $(ARM_GCC) || \
		( echo "Project-local Arm GNU 15.2 toolchain is missing; see docs/bring-up.md."; exit 1 )
	cmake -S firmware -B $(ANALOG_BOOT_SRAM_BUILD) \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_C_COMPILER=$(ARM_GCC) \
		-DCMAKE_CXX_COMPILER=$(ARM_GXX) \
		-DVARIASYNTH_CPU_BOOST=ON \
		-DVARIASYNTH_FIRMWARE_MODE=analog \
		-DVARIASYNTH_ANALOG_FIXTURE=$(ANALOG_FIXTURE) \
		-DVARIASYNTH_QSPI_ATTESTATION=ON \
		-DDAISY_STORAGE=sram
	cmake --build $(ANALOG_BOOT_SRAM_BUILD) --parallel
	./scripts/verify-boot-layout.sh sram $(ANALOG_BOOT_SRAM_BUILD)

firmware-analog-boot-qspi:
	@test -x $(ARM_GCC) || \
		( echo "Project-local Arm GNU 15.2 toolchain is missing; see docs/bring-up.md."; exit 1 )
	cmake -S firmware -B $(ANALOG_BOOT_QSPI_BUILD) \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_C_COMPILER=$(ARM_GCC) \
		-DCMAKE_CXX_COMPILER=$(ARM_GXX) \
		-DVARIASYNTH_CPU_BOOST=ON \
		-DVARIASYNTH_FIRMWARE_MODE=analog \
		-DVARIASYNTH_ANALOG_FIXTURE=engine \
		-DVARIASYNTH_QSPI_ATTESTATION=ON \
		-DDAISY_STORAGE=qspi
	cmake --build $(ANALOG_BOOT_QSPI_BUILD) --parallel
	./scripts/verify-boot-layout.sh qspi $(ANALOG_BOOT_QSPI_BUILD)

firmware-machine2-boot-sram:
	@test -x $(ARM_GCC) || \
		( echo "Project-local Arm GNU 15.2 toolchain is missing; see docs/bring-up.md."; exit 1 )
	cmake -S firmware -B $(MACHINE2_BOOT_SRAM_BUILD) \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_C_COMPILER=$(ARM_GCC) \
		-DCMAKE_CXX_COMPILER=$(ARM_GXX) \
		-DVARIASYNTH_CPU_BOOST=ON \
		-DVARIASYNTH_FIRMWARE_MODE=machine2 \
		-DVARIASYNTH_ANALOG_FIXTURE=engine \
		-DVARIASYNTH_QSPI_ATTESTATION=OFF \
		-DDAISY_STORAGE=sram
	cmake --build $(MACHINE2_BOOT_SRAM_BUILD) --parallel
	./scripts/verify-boot-layout.sh sram $(MACHINE2_BOOT_SRAM_BUILD) machine2

qspi-attestation-tools:
	cmake -S . -B $(HOST_BUILD) -DCMAKE_BUILD_TYPE=Release
	cmake --build $(HOST_BUILD) --parallel \
		--target qspi_crc32 qspi_attestation_probe \
		diagnostic_probe

package-usb-boot-sram: firmware-usb-boot-sram qspi-attestation-tools
	@test -n "$(APPLICATION_SHA256)" || \
		( echo "APPLICATION_SHA256 must bind the exact USB BOOT_SRAM payload."; exit 1 )
	VARIASYNTH_BOOT_BUNDLE_ROOT="$(BOOT_BUNDLE_ROOT)" \
	./scripts/package-boot-application.sh \
		sram usb product product "$(USB_BOOT_SRAM_BUILD)" \
		"$$(git log -1 --format=%H -- Makefile firmware scripts/verify-boot-layout.sh scripts/package-boot-application.sh scripts/program-boot-application.sh third_party/libDaisy third_party/tinyusb)" \
		"$(APPLICATION_SHA256)"

package-boot-sram: ANALOG_FIXTURE := engine
package-boot-sram: firmware-analog-boot-sram qspi-attestation-tools
	@test -n "$(APPLICATION_SHA256)" || \
		( echo "APPLICATION_SHA256 must bind the exact BOOT_SRAM payload."; exit 1 )
	VARIASYNTH_BOOT_BUNDLE_ROOT="$(BOOT_BUNDLE_ROOT)" \
	./scripts/package-boot-application.sh \
		sram analog product product "$(ANALOG_BOOT_SRAM_BUILD)" \
		"$$(git log -1 --format=%H -- Makefile firmware scripts/verify-boot-layout.sh scripts/package-boot-application.sh scripts/program-boot-application.sh third_party/libDaisy third_party/tinyusb)" \
		"$(APPLICATION_SHA256)"

package-boot-qspi: firmware-analog-boot-qspi qspi-attestation-tools
	@test -n "$(APPLICATION_SHA256)" || \
		( echo "APPLICATION_SHA256 must bind the exact BOOT_QSPI payload."; exit 1 )
	VARIASYNTH_BOOT_BUNDLE_ROOT="$(BOOT_BUNDLE_ROOT)" \
	./scripts/package-boot-application.sh \
		qspi analog product product "$(ANALOG_BOOT_QSPI_BUILD)" \
		"$$(git log -1 --format=%H -- Makefile firmware scripts/verify-boot-layout.sh scripts/package-boot-application.sh scripts/program-boot-application.sh third_party/libDaisy third_party/tinyusb)" \
		"$(APPLICATION_SHA256)"

package-machine2-boot-sram: firmware-machine2-boot-sram qspi-attestation-tools
	@test -n "$(APPLICATION_SHA256)" || \
		( echo "APPLICATION_SHA256 must bind the exact Machine 2 payload."; exit 1 )
	VARIASYNTH_BOOT_BUNDLE_ROOT="$(BOOT_BUNDLE_ROOT)" \
	./scripts/package-boot-application.sh \
		sram machine2 machine2 machine2 "$(MACHINE2_BOOT_SRAM_BUILD)" \
		"$$(git log -1 --format=%H -- Makefile firmware scripts/verify-boot-layout.sh scripts/package-boot-application.sh scripts/program-boot-application.sh third_party/libDaisy third_party/tinyusb)" \
		"$(APPLICATION_SHA256)"

package-historical-boot-sram: qspi-attestation-tools
	@test -n "$(HISTORICAL_SOURCE_COMMIT)" || \
		( echo "HISTORICAL_SOURCE_COMMIT must identify the recorded recovery source."; exit 1 )
	@test -n "$(HISTORICAL_BUILD_PROFILE)" || \
		( echo "HISTORICAL_BUILD_PROFILE must identify the recorded build variant."; exit 1 )
	@test -n "$(APPLICATION_SHA256)" || \
		( echo "APPLICATION_SHA256 must bind the exact historical payload."; exit 1 )
	VARIASYNTH_BOOT_BUNDLE_ROOT="$(BOOT_BUNDLE_ROOT)" \
	./scripts/build-historical-boot-bundle.sh \
		sram analog recovery "$(HISTORICAL_BUILD_PROFILE)" \
		"$(HISTORICAL_SOURCE_COMMIT)" \
		"$(APPLICATION_SHA256)"

verify-boot-bundle: qspi-attestation-tools
	@test -n "$(BOOT_BUNDLE)" || \
		( echo "BOOT_BUNDLE must identify a content-addressed bundle directory."; exit 1 )
	./scripts/verify-boot-bundle.sh "$(BOOT_BUNDLE)"

boot-pipeline-self-test: package-boot-sram
	./scripts/test-boot-pipeline.sh \
		"$(BOOT_BUNDLE_ROOT)/$(APPLICATION_SHA256)" \
		"$(APPLICATION_SHA256)"

usb-boot-pipeline-self-test: package-usb-boot-sram
	./scripts/test-boot-pipeline.sh \
		"$(BOOT_BUNDLE_ROOT)/$(APPLICATION_SHA256)" \
		"$(APPLICATION_SHA256)"

program-daisy-bootloader:
	@test -n "$(SEED_DFU_PATH)" || \
		( echo "SEED_DFU_PATH must bind the predeclared spare Seed3 USB path."; exit 1 )
	@test -n "$(SEED_DFU_SERIAL)" || \
		( echo "SEED_DFU_SERIAL must identify the predeclared spare Seed3."; exit 1 )
	@test -n "$(PROTECTED_SEED_USB_SERIAL)" || \
		( echo "PROTECTED_SEED_USB_SERIAL must witness the accepted Seed3 in normal mode."; exit 1 )
	@test "$(CONFIRM_BOOTLOADER_INSTALL)" = "YES" || \
		( echo "Set CONFIRM_BOOTLOADER_INSTALL=YES after reviewing the exact target."; exit 1 )
	./scripts/program-daisy-bootloader.sh \
		"$(SEED_DFU_PATH)" "$(SEED_DFU_SERIAL)" \
		"$(PROTECTED_SEED_USB_SERIAL)" INSTALL_DAISY_BOOTLOADER

program-boot-sram: package-boot-sram
	@test -n "$(SEED_DFU_PATH)" || \
		( echo "SEED_DFU_PATH must bind the predeclared Seed3 USB path."; exit 1 )
	@test -n "$(SEED_DFU_SERIAL)" || \
		( echo "SEED_DFU_SERIAL must identify the predeclared Seed3."; exit 1 )
	@test -n "$(PROTECTED_SEED_USB_SERIAL)" || \
		( echo "PROTECTED_SEED_USB_SERIAL must witness the protected Seed3 in normal mode."; exit 1 )
	@test "$(CONFIRM_BOOT_APPLICATION)" = "YES" || \
		( echo "Set CONFIRM_BOOT_APPLICATION=YES after reviewing the exact target."; exit 1 )
	./scripts/program-boot-application.sh \
		"$(BOOT_BUNDLE_ROOT)/$(APPLICATION_SHA256)" \
		"$(SEED_DFU_PATH)" "$(SEED_DFU_SERIAL)" \
		"$(PROTECTED_SEED_USB_SERIAL)" "$(APPLICATION_SHA256)" \
		PROGRAM_BOOT_APPLICATION

program-usb-boot-sram: package-usb-boot-sram
	@test -n "$(SEED_DFU_PATH)" || \
		( echo "SEED_DFU_PATH must bind the predeclared Seed3 USB path."; exit 1 )
	@test -n "$(SEED_DFU_SERIAL)" || \
		( echo "SEED_DFU_SERIAL must identify the predeclared Seed3."; exit 1 )
	@test -n "$(PROTECTED_SEED_USB_SERIAL)" || \
		( echo "PROTECTED_SEED_USB_SERIAL must witness the protected Seed3 in normal mode."; exit 1 )
	@test "$(CONFIRM_BOOT_APPLICATION)" = "YES" || \
		( echo "Set CONFIRM_BOOT_APPLICATION=YES after reviewing the exact target."; exit 1 )
	./scripts/program-boot-application.sh \
		"$(BOOT_BUNDLE_ROOT)/$(APPLICATION_SHA256)" \
		"$(SEED_DFU_PATH)" "$(SEED_DFU_SERIAL)" \
		"$(PROTECTED_SEED_USB_SERIAL)" "$(APPLICATION_SHA256)" \
		PROGRAM_BOOT_APPLICATION

program-catalog-boot-sram: program-boot-sram

program-boot-qspi: package-boot-qspi
	@test -n "$(SEED_DFU_PATH)" || \
		( echo "SEED_DFU_PATH must bind the predeclared Seed3 USB path."; exit 1 )
	@test -n "$(SEED_DFU_SERIAL)" || \
		( echo "SEED_DFU_SERIAL must identify the predeclared Seed3."; exit 1 )
	@test -n "$(PROTECTED_SEED_USB_SERIAL)" || \
		( echo "PROTECTED_SEED_USB_SERIAL must witness the protected Seed3 in normal mode."; exit 1 )
	@test "$(CONFIRM_BOOT_APPLICATION)" = "YES" || \
		( echo "Set CONFIRM_BOOT_APPLICATION=YES after reviewing the exact target."; exit 1 )
	./scripts/program-boot-application.sh \
		"$(BOOT_BUNDLE_ROOT)/$(APPLICATION_SHA256)" \
		"$(SEED_DFU_PATH)" "$(SEED_DFU_SERIAL)" \
		"$(PROTECTED_SEED_USB_SERIAL)" "$(APPLICATION_SHA256)" \
		PROGRAM_BOOT_APPLICATION

program-machine2-boot-sram: package-machine2-boot-sram
	@test -n "$(SEED_DFU_PATH)" || \
		( echo "SEED_DFU_PATH must bind the predeclared Seed3 USB path."; exit 1 )
	@test -n "$(SEED_DFU_SERIAL)" || \
		( echo "SEED_DFU_SERIAL must identify the predeclared Seed3."; exit 1 )
	@test -n "$(PROTECTED_SEED_USB_SERIAL)" || \
		( echo "PROTECTED_SEED_USB_SERIAL must witness the protected Seed3 in normal mode."; exit 1 )
	@test "$(CONFIRM_BOOT_APPLICATION)" = "YES" || \
		( echo "Set CONFIRM_BOOT_APPLICATION=YES after reviewing the exact target."; exit 1 )
	./scripts/program-boot-application.sh \
		"$(BOOT_BUNDLE_ROOT)/$(APPLICATION_SHA256)" \
		"$(SEED_DFU_PATH)" "$(SEED_DFU_SERIAL)" \
		"$(PROTECTED_SEED_USB_SERIAL)" "$(APPLICATION_SHA256)" \
		PROGRAM_BOOT_APPLICATION

program-boot-bundle: qspi-attestation-tools
	@test -n "$(BOOT_BUNDLE)" || \
		( echo "BOOT_BUNDLE must identify a verified content-addressed bundle."; exit 1 )
	@test -n "$(SEED_DFU_PATH)" || \
		( echo "SEED_DFU_PATH must bind the predeclared Seed3 USB path."; exit 1 )
	@test -n "$(SEED_DFU_SERIAL)" || \
		( echo "SEED_DFU_SERIAL must identify the predeclared Seed3."; exit 1 )
	@if [ -z "$(PROTECTED_SEED_USB_SERIAL)" ]; then \
		test -n "$(SINGLE_SEED_USB_LOCATION)" || \
			{ echo "Set PROTECTED_SEED_USB_SERIAL, or select single-Seed mode with SINGLE_SEED_USB_LOCATION."; exit 1; }; \
		test -n "$(TARGET_NORMAL_USB_SERIAL)" || \
			{ echo "TARGET_NORMAL_USB_SERIAL must bind the target's prior normal-mode identity."; exit 1; }; \
		test "$(CONFIRM_SINGLE_SEED_PROGRAM)" = "YES" || \
			{ echo "Set CONFIRM_SINGLE_SEED_PROGRAM=YES for the declared single-Seed target."; exit 1; }; \
	fi
	@test -n "$(APPLICATION_SHA256)" || \
		( echo "APPLICATION_SHA256 must bind the exact bundle payload."; exit 1 )
	@test "$(CONFIRM_BOOT_APPLICATION)" = "YES" || \
		( echo "Set CONFIRM_BOOT_APPLICATION=YES after reviewing the exact target."; exit 1 )
	@identity_guard="$(PROTECTED_SEED_USB_SERIAL)"; \
	if [ -z "$$identity_guard" ]; then identity_guard=SINGLE_SEED; fi; \
	VARIASYNTH_SINGLE_SEED_USB_LOCATION="$(SINGLE_SEED_USB_LOCATION)" \
	VARIASYNTH_TARGET_NORMAL_USB_SERIAL="$(TARGET_NORMAL_USB_SERIAL)" \
	VARIASYNTH_CONFIRM_SINGLE_SEED="$(CONFIRM_SINGLE_SEED_PROGRAM)" \
	./scripts/program-boot-application.sh \
		"$(BOOT_BUNDLE)" "$(SEED_DFU_PATH)" "$(SEED_DFU_SERIAL)" \
		"$$identity_guard" "$(APPLICATION_SHA256)" \
		PROGRAM_BOOT_APPLICATION

flash-internal: $(FLASH_BUILD_TARGET)
	./scripts/flash-internal.sh "$(FLASH_IMAGE)"

# Raw captures in $(ARTIFACTS) are measured evidence that Git deliberately
# does not hold, and packaged boot bundles are content-addressed recovery
# images. `clean` removes only what a rebuild reproduces.
clean:
	cmake -E remove_directory $(HOST_BUILD)
	cmake -E remove_directory $(HOST_BUILD)-sanitize
	cmake -E remove_directory $(CONTROLLER_BUILD)
	cmake -E remove_directory $(USB_DIRECT_BUILD)
	cmake -E remove_directory $(USB_DIRECT_BUILD)-boost
	cmake -E remove_directory $(USB_BOOT_SRAM_BUILD)
	cmake -E remove_directory $(STANDALONE_FIRMWARE_BUILD)
	cmake -E remove_directory $(ANALOG_BOOT_SRAM_BUILD)
	cmake -E remove_directory $(ANALOG_BOOT_QSPI_BUILD)
	cmake -E remove_directory $(MACHINE2_BOOT_SRAM_BUILD)

distclean:
	@test "$(CONFIRM_DELETE_CAPTURES)" = "YES" || \
		( echo "distclean also deletes build/ (including packaged boot bundles) and every raw capture in $(ARTIFACTS)/. Set CONFIRM_DELETE_CAPTURES=YES to proceed."; exit 1 )
	cmake -E remove_directory build
	cmake -E remove_directory $(ARTIFACTS)
