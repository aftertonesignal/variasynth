#!/usr/bin/env bash

# Builds the two deliberately invalid BOOT_SRAM payloads used by the
# invalid-update recovery gate. This script never contacts a device. It
# refuses to run on anything but the exact accepted BOOT_SRAM application so
# a fixture can only ever be a known perturbation of a known image.

set -euo pipefail

expected_source_sha256="85d6dd22f397fea333c75c84a3620a31ee5a2b479c27b7cf726382f0127a5a82"
expected_source_bytes=126132
attested_bytes=131072
truncated_bytes=1024
corrupt_offset=$((attested_bytes - 1))
corrupt_value_octal='\376'

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "${script_dir}/.." && pwd)"
source_image="${project_dir}/build/firmware-analog-boot-sram/variasynth_seed3.bin"
output_dir="${project_dir}/artifacts/recovery-gate"
crc_tool="${project_dir}/build/host/qspi_crc32"

if [[ "$#" -ne 0 ]]; then
    echo "Usage: $0" >&2
    exit 2
fi
if [[ ! -s "${source_image}" ]]; then
    echo "Accepted BOOT_SRAM application not found: ${source_image}" >&2
    echo "Build it with: make firmware-analog-boot-sram" >&2
    exit 1
fi
if [[ ! -x "${crc_tool}" ]]; then
    echo "QSPI attestation utility is missing: ${crc_tool}" >&2
    echo "Build it with: make qspi-attestation-tools" >&2
    exit 1
fi

source_bytes="$(wc -c < "${source_image}" | tr -d '[:space:]')"
source_sha256="$(shasum -a 256 "${source_image}" | awk '{ print $1 }')"
if [[ "${source_bytes}" -ne "${expected_source_bytes}" ]]; then
    echo "Source application size is not the accepted payload: ${source_bytes}" >&2
    exit 1
fi
if [[ "${source_sha256}" != "${expected_source_sha256}" ]]; then
    echo "Source application SHA-256 is not the accepted payload." >&2
    echo "Expected: ${expected_source_sha256}" >&2
    echo "Actual:   ${source_sha256}" >&2
    exit 1
fi

"${crc_tool}" --self-test >/dev/null

mkdir -p "${output_dir}"
corrupt_image="${output_dir}/boot-sram-corrupt-tail.bin"
truncated_image="${output_dir}/boot-sram-truncated-1024.bin"

# Phase 1. The attested region is the application plus the erased tail through
# the next 64 KiB sector boundary. Reproduce that region exactly and clear one
# bit of its final byte. The stored region then differs from the accepted state
# in exactly one byte, because three hardware boots already proved the tail
# reads as 0xff.
pad_bytes=$((attested_bytes - source_bytes - 1))
{
    cat "${source_image}"
    head -c "${pad_bytes}" /dev/zero | LC_ALL=C tr '\000' '\377'
    printf "${corrupt_value_octal}"
} > "${corrupt_image}"

# Phase 2. Retain the complete 664-byte vector table and stop far short of the
# reset handler, modelling a download that stopped early.
head -c "${truncated_bytes}" "${source_image}" > "${truncated_image}"

corrupt_bytes="$(wc -c < "${corrupt_image}" | tr -d '[:space:]')"
if [[ "${corrupt_bytes}" -ne "${attested_bytes}" ]]; then
    echo "Corrupted fixture is not the attested region size: ${corrupt_bytes}" >&2
    exit 1
fi
truncated_actual="$(wc -c < "${truncated_image}" | tr -d '[:space:]')"
if [[ "${truncated_actual}" -ne "${truncated_bytes}" ]]; then
    echo "Truncated fixture is the wrong size: ${truncated_actual}" >&2
    exit 1
fi

# Prove the perturbation is exactly one byte at exactly the declared offset.
# The application image itself must survive byte for byte.
if ! head -c "${source_bytes}" "${corrupt_image}" \
    | cmp -s - "${source_image}"; then
    echo "Corrupted fixture altered a byte inside the application image." >&2
    exit 1
fi

# Against a pristine attested region the fixture must differ at exactly one
# 1-based offset, and that offset must be the declared one. cmp reports a
# difference through its exit status, so it is read explicitly here.
pristine_region="${output_dir}/.boot-sram-pristine-region.bin"
{
    cat "${source_image}"
    head -c "$((pad_bytes + 1))" /dev/zero | LC_ALL=C tr '\000' '\377'
} > "${pristine_region}"
tail_differences="$(
    cmp -l "${pristine_region}" "${corrupt_image}" || true
)"
rm -f "${pristine_region}"
if [[ "$(printf '%s\n' "${tail_differences}" | awk 'NF { print $1 }')" \
    != "$((corrupt_offset + 1))" ]]; then
    echo "Corrupted fixture does not differ at exactly one declared offset." >&2
    printf 'cmp -l reported:\n%s\n' "${tail_differences}" >&2
    exit 1
fi

echo "Phase 1 fixture: ${corrupt_image}"
echo "  bytes: ${corrupt_bytes}"
echo "  single altered byte at 0-based offset ${corrupt_offset} (0xff -> 0xfe)"
echo "  QSPI address of that byte: 0x9005ffff"
printf '  SHA-256: %s\n' \
    "$(shasum -a 256 "${corrupt_image}" | awk '{ print $1 }')"
"${crc_tool}" "${corrupt_image}" | sed 's/^/  /'

echo "Phase 2 fixture: ${truncated_image}"
echo "  bytes: ${truncated_actual}"
echo "  retains the complete 664-byte vector table only"
printf '  SHA-256: %s\n' \
    "$(shasum -a 256 "${truncated_image}" | awk '{ print $1 }')"

echo "No device-facing command was issued."
