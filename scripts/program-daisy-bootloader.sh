#!/usr/bin/env bash

set -euo pipefail

if [[ "$#" -ne 4 || "$4" != "INSTALL_DAISY_BOOTLOADER" ]]; then
    echo "Usage: $0 <spare-rom-dfu-path> <spare-rom-dfu-serial> <protected-normal-usb-serial> INSTALL_DAISY_BOOTLOADER" >&2
    exit 2
fi

path="$1"
serial="$2"
protected_normal_serial="$3"
flash_origin="0x08000000"
expected_size=130188
expected_sha256="76296b6bd625e5e5dbeba2431619a0ed90ae2c0a3a99258df00a64a0b8b9ec35"

if [[ ! "${path}" =~ ^[0-9]+-[0-9]+(\.[0-9]+)*$ ]]; then
    echo "DFU path must have dfu-util's bus-port form: ${path}" >&2
    exit 1
fi
if [[ ! "${serial}" =~ ^[[:alnum:]]+$ ]]; then
    echo "DFU serial must contain only letters and digits: ${serial}" >&2
    exit 1
fi
if [[ ! "${protected_normal_serial}" =~ ^[[:alnum:]]+$ ]]; then
    echo "Protected normal-mode serial must contain only letters and digits: ${protected_normal_serial}" >&2
    exit 1
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "${script_dir}/.." && pwd)"
image="${project_dir}/third_party/libDaisy/core/dsy_bootloader_v6_4-intdfu-2000ms.bin"
dfu_util="${DFU_UTIL:-dfu-util}"
ioreg_tool="${IOREG:-ioreg}"

if ! command -v "${dfu_util}" >/dev/null 2>&1; then
    echo "dfu-util is required but was not found: ${dfu_util}" >&2
    exit 1
fi
if ! command -v "${ioreg_tool}" >/dev/null 2>&1; then
    echo "ioreg is required to prove the accepted Seed3 remains in normal mode: ${ioreg_tool}" >&2
    exit 1
fi
if [[ ! -f "${image}" ]]; then
    echo "Pinned Daisy bootloader image not found: ${image}" >&2
    exit 1
fi

image_size="$(wc -c < "${image}" | tr -d '[:space:]')"
actual_sha256="$(shasum -a 256 "${image}" | awk '{ print $1 }')"
if [[ "${image_size}" -ne "${expected_size}" ]]; then
    echo "Pinned bootloader size mismatch: ${image_size} != ${expected_size}" >&2
    exit 1
fi
if [[ "${actual_sha256}" != "${expected_sha256}" ]]; then
    echo "Pinned bootloader SHA-256 mismatch." >&2
    echo "Expected: ${expected_sha256}" >&2
    echo "Actual:   ${actual_sha256}" >&2
    exit 1
fi

usb_listing="$(${ioreg_tool} -p IOUSB -l -w 0 2>&1)"
protected_count="$(printf '%s\n' "${usb_listing}" \
    | awk -v serial="${protected_normal_serial}" '
        index($0, "\"USB Serial Number\" = \"" serial "\"") { count++ }
        END { print count + 0 }
    ')"
if [[ "${protected_count}" -ne 1 ]]; then
    echo "Accepted Seed3 normal-mode witness is absent or ambiguous: ${protected_normal_serial}." >&2
    exit 1
fi

dfu_listing="$(${dfu_util} -l 2>&1)"
found_count="$(printf '%s\n' "${dfu_listing}" \
    | awk '/Found DFU:/ { count++ } END { print count + 0 }')"
path_line_count="$(printf '%s\n' "${dfu_listing}" \
    | awk '/Found DFU:/ && match($0, /path="[^"]+"/) { count++ } END { print count + 0 }')"
device_count="$(printf '%s\n' "${dfu_listing}" \
    | awk '/Found DFU:/ && match($0, /path="[^"]+"/) {
        value = substr($0, RSTART + 6, RLENGTH - 7)
        paths[value] = 1
      }
      END { for (path in paths) count++; print count + 0 }
    ')"
target_lines="$(printf '%s\n' "${dfu_listing}" \
    | awk -v path_field="path=\"${path}\"" -v serial_field="serial=\"${serial}\"" '
        index($0, "Found DFU:") &&
        index($0, "[0483:df11]") &&
        index($0, path_field) &&
        index($0, "alt=0") &&
        index($0, "name=\"@Internal Flash") &&
        index($0, "0x08000000") &&
        index($0, serial_field) { print }
    ')"
target_count="$(printf '%s\n' "${target_lines}" \
    | sed '/^$/d' | wc -l | tr -d '[:space:]')"

if [[ "${found_count}" -eq 0 || "${path_line_count}" -ne "${found_count}" || \
      "${device_count}" -ne 1 || "${target_count}" -ne 1 ]]; then
    echo "Expected exactly one physical STM32 ROM-DFU device and one internal-flash target at ${path}." >&2
    printf '%s\n' "${dfu_listing}" >&2
    exit 1
fi

verify_dir="$(mktemp -d /tmp/variasynth-bootloader-verify.XXXXXX)"
readback="${verify_dir}/readback.bin"

cleanup()
{
    rm -f "${readback}"
    rmdir "${verify_dir}" 2>/dev/null || true
}
trap cleanup EXIT

echo "Payload class: Daisy bootloader v6.4 internal-DFU 2000ms."
echo "Target: spare Seed3 ROM-DFU path ${path}, serial ${serial}."
echo "Protected board witness: normal-mode USB serial ${protected_normal_serial}."
echo "Destination: ${flash_origin}, ${image_size} bytes."
echo "SHA-256: ${actual_sha256}"

if [[ "${VARIASYNTH_DFU_PREFLIGHT_ONLY:-NO}" == "YES" ]]; then
    echo "Preflight-only mode passed; no device write or readback was attempted."
    exit 0
fi

"${dfu_util}" \
    -p "${path}" \
    -S "${serial}" \
    -d 0483:df11 \
    -a 0 \
    -s "${flash_origin}" \
    -D "${image}"

"${dfu_util}" \
    -p "${path}" \
    -S "${serial}" \
    -d 0483:df11 \
    -a 0 \
    -s "${flash_origin}:${image_size}" \
    -U "${readback}"

if ! cmp -s "${image}" "${readback}"; then
    echo "Daisy bootloader readback differs from the exact payload." >&2
    shasum -a 256 "${image}" "${readback}" >&2
    exit 1
fi

echo "Daisy bootloader byte-for-byte readback passed."
echo "The spare remains in STM32 ROM DFU; reset only under the experiment sequence."
