#!/usr/bin/env bash

set -euo pipefail

if [[ "$#" -ne 6 || "$6" != "PROGRAM_BOOT_APPLICATION" ]]; then
    echo "Usage: $0 <boot-bundle-directory> <daisy-dfu-path> <daisy-dfu-serial> <protected-normal-usb-serial|SINGLE_SEED> <expected-image-sha256> PROGRAM_BOOT_APPLICATION" >&2
    exit 2
fi

bundle_dir="$1"
path="$2"
serial="$3"
identity_guard="$4"
expected_sha256="$(printf '%s' "$5" | tr '[:upper:]' '[:lower:]')"
confirmation="$6"
application_origin="0x90040000"

if [[ "${confirmation}" != "PROGRAM_BOOT_APPLICATION" ]]; then
    echo "Explicit application-programming confirmation is missing." >&2
    exit 2
fi
if [[ ! "${path}" =~ ^[0-9]+-[0-9]+(\.[0-9]+)*$ ]]; then
    echo "DFU path must have dfu-util's bus-port form: ${path}" >&2
    exit 1
fi
if [[ ! "${serial}" =~ ^[[:alnum:]]+$ ]]; then
    echo "DFU serial must contain only letters and digits: ${serial}" >&2
    exit 1
fi
if [[ ! "${expected_sha256}" =~ ^[0-9a-f]{64}$ ]]; then
    echo "Expected application SHA-256 must contain exactly 64 hexadecimal digits." >&2
    exit 1
fi
# The witness exists to prove that a second, protected board is still running
# normally while the target is written. Naming the target as its own witness
# would let the target's presence satisfy that proof.
if [[ "${identity_guard}" != "SINGLE_SEED" && "${identity_guard}" == "${serial}" ]]; then
    echo "The protected-board witness must not be the DFU target itself: ${serial}" >&2
    echo "Use the declared single-Seed mode when only one board is connected." >&2
    exit 1
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "${script_dir}/.." && pwd)"
if [[ "${bundle_dir}" != /* ]]; then
    bundle_dir="${project_dir}/${bundle_dir}"
fi

"${script_dir}/verify-boot-bundle.sh" "${bundle_dir}"
bundle_dir="$(cd "${bundle_dir}" && pwd -P)"
manifest="${bundle_dir}/manifest.txt"
image="${bundle_dir}/variasynth_seed3.bin"

manifest_value()
{
    local key="$1"
    sed -n "s/^${key}=//p" "${manifest}"
}

layout="$(manifest_value layout)"
firmware_mode="$(manifest_value firmware_mode)"
application_class="$(manifest_value application_class)"
build_profile="$(manifest_value build_profile)"
image_size="$(manifest_value image_bytes)"
actual_sha256="$(manifest_value image_sha256)"
crc32="$(manifest_value crc32)"
if [[ "${actual_sha256}" != "${expected_sha256}" ]]; then
    echo "Bundle image SHA-256 does not match the predeclared payload." >&2
    echo "Expected: ${expected_sha256}" >&2
    echo "Actual:   ${actual_sha256}" >&2
    exit 1
fi

case "${application_class}" in
    product)
        case "${firmware_mode}" in
            analog) payload_label="product analog application" ;;
            usb) payload_label="product USB application" ;;
            *)
                echo "Unexpected product firmware mode: ${firmware_mode}" >&2
                exit 1
                ;;
        esac
        ;;
    recovery) payload_label="recovery analog application" ;;
    machine2) payload_label="Machine 2 alpha application" ;;
    *) echo "Unexpected verified application class: ${application_class}" >&2; exit 1 ;;
esac
if [[ "${layout}" == "sram" ]]; then
    layout_label="SRAM"
else
    layout_label="QSPI"
fi

dfu_util="${DFU_UTIL:-dfu-util}"
ioreg_tool="${IOREG:-ioreg}"
if ! command -v "${dfu_util}" >/dev/null 2>&1; then
    echo "dfu-util is required but was not found: ${dfu_util}" >&2
    exit 1
fi
if ! command -v "${ioreg_tool}" >/dev/null 2>&1; then
    echo "ioreg is required to prove the declared Seed3 identity guard: ${ioreg_tool}" >&2
    exit 1
fi

usb_listing="$(${ioreg_tool} -p IOUSB -l -w 0 2>&1)"
identity_description=""
if [[ "${identity_guard}" == "SINGLE_SEED" ]]; then
    single_location="${VARIASYNTH_SINGLE_SEED_USB_LOCATION:-}"
    target_normal_serial="${VARIASYNTH_TARGET_NORMAL_USB_SERIAL:-}"
    if [[ "${VARIASYNTH_CONFIRM_SINGLE_SEED:-NO}" != "YES" ]]; then
        echo "Single-Seed mode requires VARIASYNTH_CONFIRM_SINGLE_SEED=YES." >&2
        exit 1
    fi
    if [[ ! "${single_location}" =~ ^0x[0-9a-fA-F]{8}$ ]]; then
        echo "Single-Seed USB location must be 0x plus eight hexadecimal digits: ${single_location}" >&2
        exit 1
    fi
    if [[ ! "${target_normal_serial}" =~ ^[[:alnum:]]+$ ]]; then
        echo "Target prior normal-mode serial must contain only letters and digits: ${target_normal_serial}" >&2
        exit 1
    fi
    location_suffix="$(printf '%s' "${single_location#0x}" | tr '[:lower:]' '[:upper:]')"
    bootloader_node="Daisy Bootloader@${location_suffix}"
    node_count="$(printf '%s\n' "${usb_listing}" \
        | awk -v node="${bootloader_node}" '
            index($0, node) && index($0, "<class IOUSBHostDevice") { count++ }
            END { print count + 0 }
        ')"
    bootloader_serial_count="$(printf '%s\n' "${usb_listing}" \
        | awk -v serial="${serial}" '
            index($0, "\"USB Serial Number\" = \"" serial "\"") { count++ }
            END { print count + 0 }
        ')"
    if [[ "${node_count}" -ne 1 || "${bootloader_serial_count}" -ne 1 ]]; then
        echo "Single-Seed Daisy-bootloader identity is absent or ambiguous at ${single_location}, serial ${serial}." >&2
        exit 1
    fi
    identity_description="Single-Seed continuity: Daisy DFU at ${single_location}; prior normal-mode serial ${target_normal_serial}."
else
    protected_normal_serial="${identity_guard}"
    if [[ ! "${protected_normal_serial}" =~ ^[[:alnum:]]+$ ]]; then
        echo "Protected normal-mode serial must contain only letters and digits: ${protected_normal_serial}" >&2
        exit 1
    fi
    protected_count="$(printf '%s\n' "${usb_listing}" \
        | awk -v serial="${protected_normal_serial}" '
            index($0, "\"USB Serial Number\" = \"" serial "\"") { count++ }
            END { print count + 0 }
        ')"
    if [[ "${protected_count}" -ne 1 ]]; then
        echo "Protected Seed3 normal-mode witness is absent or ambiguous: ${protected_normal_serial}." >&2
        exit 1
    fi
    identity_description="Protected board witness: normal-mode USB serial ${protected_normal_serial}."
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
        index($0, "name=\"@Flash") &&
        index($0, "0x90000000") &&
        index($0, "0x90040000") &&
        index($0, serial_field) { print }
    ')"
target_count="$(printf '%s\n' "${target_lines}" \
    | sed '/^$/d' | wc -l | tr -d '[:space:]')"

if [[ "${found_count}" -eq 0 || "${path_line_count}" -ne "${found_count}" \
      || "${device_count}" -ne 1 || "${target_count}" -ne 1 ]]; then
    echo "Expected exactly one physical Daisy-bootloader DFU device and one QSPI target at ${path}." >&2
    printf '%s\n' "${dfu_listing}" >&2
    exit 1
fi

echo "Verified bundle: ${bundle_dir}"
echo "Payload class: BOOT_${layout_label} ${payload_label}."
echo "Firmware mode: ${firmware_mode}."
echo "Build profile: ${build_profile}."
echo "Target: Daisy-bootloader DFU path ${path}, serial ${serial}."
echo "${identity_description}"
echo "Storage destination: ${application_origin}, ${image_size} bytes."
if [[ "${layout}" == "sram" ]]; then
    echo "Execution destination after bootloader copy: SRAM at 0x24000000."
else
    echo "Execution destination: QSPI at ${application_origin}."
fi
echo "SHA-256: ${actual_sha256}"
if [[ "${crc32}" != "none" ]]; then
    echo "Cold-start QSPI attestation expected: ${crc32}"
fi

if [[ "${VARIASYNTH_DFU_PREFLIGHT_ONLY:-NO}" == "YES" ]]; then
    echo "Preflight-only mode passed; no device write was attempted."
    exit 0
fi

"${dfu_util}" \
    -p "${path}" \
    -S "${serial}" \
    -d 0483:df11 \
    -a 0 \
    -s "${application_origin}" \
    -D "${image}"

echo "Boot-managed application download command completed."
echo "DaisyBootloader v6.4.0 QSPI upload is not a valid readback path."
if [[ "${crc32}" != "none" ]]; then
    echo "Reset under the experiment sequence and require three matching cold-start QSPI attestation frames."
else
    echo "Application storage integrity remains pending under the active experiment."
fi
echo "The target remains in Daisy bootloader DFU; reset only under the experiment sequence."
