# Third-party software

Variasynth's own source is under the [MIT License](LICENSE). It builds against
the software below, none of which is copied into this repository: two
dependencies are Git submodules pinned to exact commits, one is fetched at
configure time, and the compiler is downloaded by a bootstrap script. The
reasons each was adopted are in [`docs/provenance.md`](docs/provenance.md).

This page is an inventory, not legal advice.

## Linked into the firmware

| Software | Pinned at | Licence | Licence text |
| --- | --- | --- | --- |
| [libDaisy](https://github.com/electro-smith/libDaisy) | tag `v8.1.0`, commit `9498417add4a` | MIT | `third_party/libDaisy/LICENSE` |
| [TinyUSB](https://github.com/hathach/tinyusb) | tag `0.21.0`, commit `dae3f9a366bf` | MIT | `third_party/tinyusb/LICENSE` |

libDaisy carries other parties' code under their own terms, and some of it is
linked into every firmware image:

- the STM32H7 HAL driver and device headers from STMicroelectronics, under
  the BSD-style terms in `third_party/libDaisy/Drivers/STM32H7xx_HAL_Driver/LICENSE.md`
  and `third_party/libDaisy/Drivers/CMSIS-Device/ST/STM32H7xx/LICENSE.md`;
- Arm CMSIS, under Apache-2.0, in `third_party/libDaisy/Drivers/CMSIS_5/LICENSE.txt`;
- ST's USB device middleware, under ST's SLA0044 agreement in
  `third_party/libDaisy/Middlewares/ST/STM32_USB_Device_Library/LICENSE.md`,
  and FatFs under its own terms. Variasynth uses TinyUSB for USB and does not
  use a filesystem. Whether either reaches a linked image has not been
  audited.

libDaisy also ships the Daisy bootloader as prebuilt binaries in
`third_party/libDaisy/core/`. A boot-managed Variasynth installation runs that
bootloader from internal flash.

A firmware image also contains runtime code from the Arm GNU Toolchain
`15.2.Rel1` it was built with: newlib and the GCC runtime libraries, under the
terms shipped with that toolchain.

## Used by the controller

| Software | Pinned at | Licence |
| --- | --- | --- |
| [JUCE](https://github.com/juce-framework/JUCE) | tag `8.0.12`, commit `29396c22c933` | AGPLv3, or the commercial JUCE 8 licence |

JUCE is fetched by the `controller/` CMake project and is not part of this
repository. Whoever builds the controller accepts JUCE's terms. Under JUCE's
open-source option, a controller bundle that is distributed is subject to
AGPLv3, whatever licence this repository's own source carries.

## If you distribute a built image or bundle

The licences above attach conditions to binaries that they do not attach to
this source tree. Before distributing a firmware image or a controller bundle,
collect the notices those licences require, and settle the two items this
page marks as not audited or not selected: the ST middleware and the JUCE
licensing path.
