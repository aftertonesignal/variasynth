#!/usr/bin/env bash

set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "${script_dir}/.." && pwd)"
image="${1:-${project_dir}/build/firmware/variasynth_seed3.bin}"
flash_origin="0x08000000"
flash_capacity=131072

if ! command -v dfu-util >/dev/null 2>&1; then
    echo "dfu-util is required but was not found." >&2
    exit 1
fi

if [[ ! -f "${image}" ]]; then
    echo "Firmware image not found: ${image}" >&2
    exit 1
fi

image_size="$(wc -c < "${image}" | tr -d '[:space:]')"
if [[ -z "${image_size}" || "${image_size}" -le 0 ]]; then
    echo "Firmware image is empty: ${image}" >&2
    exit 1
fi
if [[ "${image_size}" -gt "${flash_capacity}" ]]; then
    echo "Firmware image exceeds 128 KiB internal flash: ${image_size} bytes" >&2
    exit 1
fi

# A direct image begins with its vector table: the initial stack pointer, then
# the reset handler. An image linked for the Daisy bootloader has its reset
# handler in SRAM or QSPI instead; written here it would replace the
# bootloader with something that cannot start.
vector_word()
{
    od -A n -t x1 -j "$1" -N 4 "${image}" \
        | awk '{ printf "%s%s%s%s", $4, $3, $2, $1 }'
}
if [[ "${image_size}" -lt 8 ]]; then
    echo "Firmware image is too short to hold a vector table: ${image}" >&2
    exit 1
fi
initial_stack="$(vector_word 0)"
reset_handler="$(vector_word 4)"
if [[ ! "${initial_stack}" =~ ^[0-9a-f]{8}$ || ! "${reset_handler}" =~ ^[0-9a-f]{8}$ ]]; then
    echo "Could not read the vector table of ${image}." >&2
    exit 1
fi
initial_stack_value=$((16#${initial_stack}))
reset_handler_value=$((16#${reset_handler}))
if (( initial_stack_value < 16#20000000 || initial_stack_value > 16#38010000 )); then
    echo "Refusing ${image}: initial stack pointer 0x${initial_stack} is not in STM32H750 RAM." >&2
    exit 1
fi
if (( (reset_handler_value & 1) == 0
      || reset_handler_value < flash_origin
      || reset_handler_value >= flash_origin + flash_capacity )); then
    echo "Refusing ${image}: reset handler 0x${reset_handler} is not a Thumb address in internal flash." >&2
    echo "A boot-managed image must be written through the guarded program-* targets." >&2
    exit 1
fi

# Count devices, not distinct serials: two boards in ROM DFU can report the
# same serial, and folding them would let -S select either one.
dfu_listing="$(dfu-util -l 2>&1)"
serials="$(
    printf '%s\n' "${dfu_listing}" \
        | sed -n 's/.*alt=0, name="@Internal Flash[^"]*", serial="\([^"]*\)".*/\1/p'
)"
serial_count="$(printf '%s\n' "${serials}" | sed '/^$/d' | wc -l | tr -d '[:space:]')"

if [[ "${serial_count}" -ne 1 ]]; then
    echo "Expected exactly one STM32 internal-flash DFU target; found ${serial_count}." >&2
    printf '%s\n' "${dfu_listing}" >&2
    exit 1
fi

serial="$(printf '%s\n' "${serials}" | sed -n '1p')"
verify_dir="$(mktemp -d /tmp/variasynth-flash-verify.XXXXXX)"
readback="${verify_dir}/readback.bin"

cleanup()
{
    rm -f "${readback}"
    rmdir "${verify_dir}" 2>/dev/null || true
}
trap cleanup EXIT

echo "Writing ${image_size} bytes to Seed3 ${serial} at ${flash_origin}."
dfu-util -S "${serial}" -a 0 -s "${flash_origin}" -D "${image}"

echo "Reading the programmed byte range back."
dfu-util \
    -S "${serial}" \
    -a 0 \
    -s "${flash_origin}:${image_size}" \
    -U "${readback}"

if ! cmp -s "${image}" "${readback}"; then
    echo "Flash verification failed: read-back bytes differ." >&2
    shasum -a 256 "${image}" "${readback}" >&2
    exit 1
fi

echo "Flash verification passed."
shasum -a 256 "${image}"
echo "Tap RESET without holding BOOT to run the verified image."
