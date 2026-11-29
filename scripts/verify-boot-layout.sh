#!/usr/bin/env bash

set -euo pipefail

if [[ "$#" -lt 2 || "$#" -gt 3 ]]; then
    echo "Usage: $0 <sram|qspi> <build-directory> [analog|machine2|usb]" >&2
    exit 2
fi

layout="$1"
build_dir="$2"
firmware_mode="${3:-analog}"

case "${layout}" in
    sram|qspi)
        ;;
    *)
        echo "Layout must be sram or qspi: ${layout}" >&2
        exit 2
        ;;
esac

case "${firmware_mode}" in
    analog|machine2|usb)
        ;;
    *)
        echo "Firmware mode must be analog, machine2, or usb: ${firmware_mode}" >&2
        exit 2
        ;;
esac
if [[ "${firmware_mode}" == "usb" && "${layout}" != "sram" ]]; then
    echo "USB development firmware is declared only for BOOT_SRAM." >&2
    exit 2
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "${script_dir}/.." && pwd)"

if [[ "${build_dir}" != /* ]]; then
    build_dir="${project_dir}/${build_dir}"
fi
if [[ ! -d "${build_dir}" ]]; then
    echo "Build directory not found: ${build_dir}" >&2
    exit 1
fi
build_dir="$(cd "${build_dir}" && pwd -P)"

case "${build_dir}" in
    "${project_dir}"/build/*)
        ;;
    *)
        echo "Build directory is outside the project build tree: ${build_dir}" >&2
        exit 1
        ;;
esac

toolchain_bin="${project_dir}/.toolchains/arm-gnu-15.2.rel1/bin"
objdump="${toolchain_bin}/arm-none-eabi-objdump"
readelf="${toolchain_bin}/arm-none-eabi-readelf"
nm="${toolchain_bin}/arm-none-eabi-nm"

for tool in "${objdump}" "${readelf}" "${nm}"; do
    if [[ ! -x "${tool}" ]]; then
        echo "Required project toolchain program not found: ${tool}" >&2
        exit 1
    fi
done

elf="${build_dir}/variasynth_seed3.elf"
image="${build_dir}/variasynth_seed3.bin"
map="${build_dir}/variasynth_seed3.map"
cache="${build_dir}/CMakeCache.txt"
link_command="${build_dir}/CMakeFiles/variasynth_seed3.dir/link.txt"
daisy_flags="${build_dir}/libDaisy/CMakeFiles/daisy.dir/flags.make"

for path in "${elf}" "${image}" "${map}" "${cache}" \
    "${link_command}" "${daisy_flags}"; do
    if [[ ! -s "${path}" ]]; then
        echo "Required nonempty build artifact not found: ${path}" >&2
        exit 1
    fi
done

cache_value()
{
    local key="$1"
    sed -n "s/^${key}:[^=]*=//p" "${cache}" | tail -1
}

require_cache_value()
{
    local key="$1"
    local expected="$2"
    local actual
    actual="$(cache_value "${key}")"
    if [[ "${actual}" != "${expected}" ]]; then
        echo "Unexpected ${key}: expected ${expected}, found ${actual:-<unset>}" >&2
        exit 1
    fi
}

require_cache_value CMAKE_BUILD_TYPE Release
require_cache_value DAISY_STORAGE "${layout}"
require_cache_value VARIASYNTH_FIRMWARE_MODE "${firmware_mode}"
require_cache_value VARIASYNTH_ANALOG_FIXTURE engine
if [[ "${firmware_mode}" == "usb" ]]; then
    require_cache_value VARIASYNTH_CPU_BOOST OFF
else
    require_cache_value VARIASYNTH_CPU_BOOST ON
fi
if [[ "${firmware_mode}" == "machine2" ]]; then
    require_cache_value VARIASYNTH_QSPI_ATTESTATION OFF
else
    require_cache_value VARIASYNTH_QSPI_ATTESTATION ON
fi

expected_linker="STM32H750IB_${layout}.lds"
if ! grep -Fq "${expected_linker}" "${link_command}"; then
    echo "Link command does not use ${expected_linker}." >&2
    exit 1
fi
if ! grep -Fq "BOOT_APP" "${daisy_flags}"; then
    echo "Pinned libDaisy was not compiled with BOOT_APP." >&2
    exit 1
fi
if ! grep -Fq "Memory Configuration" "${map}"; then
    echo "Linker map lacks its memory configuration: ${map}" >&2
    exit 1
fi

section_fields()
{
    local section="$1"
    "${objdump}" -h "${elf}" \
        | awk -v wanted="${section}" '$2 == wanted { print $3, $4, $5; exit }'
}

require_section()
{
    local section="$1"
    local fields
    fields="$(section_fields "${section}")"
    if [[ -z "${fields}" ]]; then
        echo "Required ELF section is missing: ${section}" >&2
        exit 1
    fi
    printf '%s\n' "${fields}"
}

hex_value()
{
    local value="${1#0x}"
    printf '%u' "$((16#${value}))"
}

require_range()
{
    local label="$1"
    local value="$2"
    local start="$3"
    local end="$4"
    if (( value < start || value >= end )); then
        printf '%s is outside its declared range: 0x%x not in [0x%x, 0x%x)\n' \
            "${label}" "${value}" "${start}" "${end}" >&2
        exit 1
    fi
}

require_span()
{
    local label="$1"
    local start_value="$2"
    local size="$3"
    local range_start="$4"
    local range_end="$5"
    local end_value

    if (( size < 0 || start_value < range_start || start_value > range_end )); then
        printf '%s begins outside its declared range: 0x%x not in [0x%x, 0x%x).\n' \
            "${label}" "${start_value}" "${range_start}" "${range_end}" >&2
        exit 1
    fi
    end_value=$((start_value + size))
    if (( end_value < start_value || end_value > range_end )); then
        printf '%s exceeds its declared range: [0x%x, 0x%x) not within [0x%x, 0x%x).\n' \
            "${label}" "${start_value}" "${end_value}" \
            "${range_start}" "${range_end}" >&2
        exit 1
    fi
}

spans_overlap()
{
    local first_start="$1"
    local first_size="$2"
    local second_start="$3"
    local second_end="$4"
    local first_end=$((first_start + first_size))

    (( first_start < second_end && first_end > second_start ))
}

span_within()
{
    local span_start="$1"
    local span_size="$2"
    local range_start="$3"
    local range_end="$4"
    local span_end=$((span_start + span_size))

    (( span_start >= range_start && span_end >= span_start
        && span_end <= range_end ))
}

read -r isr_size_hex isr_vma_hex isr_lma_hex \
    <<< "$(require_section .isr_vector)"
read -r text_size_hex text_vma_hex text_lma_hex \
    <<< "$(require_section .text)"
read -r data_size_hex data_vma_hex data_lma_hex \
    <<< "$(require_section .data)"
read -r bss_size_hex bss_vma_hex bss_lma_hex \
    <<< "$(require_section .bss)"
read -r dtcm_bss_size_hex dtcm_bss_vma_hex dtcm_bss_lma_hex \
    <<< "$(require_section .dtcmram_bss)"
read -r dma_size_hex dma_vma_hex dma_lma_hex \
    <<< "$(require_section .sram1_bss)"
read -r backup_size_hex backup_vma_hex backup_lma_hex \
    <<< "$(require_section .backup_sram)"

isr_vma="$(hex_value "${isr_vma_hex}")"
isr_size="$(hex_value "${isr_size_hex}")"
isr_lma="$(hex_value "${isr_lma_hex}")"
text_vma="$(hex_value "${text_vma_hex}")"
text_size="$(hex_value "${text_size_hex}")"
text_lma="$(hex_value "${text_lma_hex}")"
data_vma="$(hex_value "${data_vma_hex}")"
data_size="$(hex_value "${data_size_hex}")"
data_lma="$(hex_value "${data_lma_hex}")"
bss_vma="$(hex_value "${bss_vma_hex}")"
bss_size="$(hex_value "${bss_size_hex}")"
dtcm_bss_vma="$(hex_value "${dtcm_bss_vma_hex}")"
dtcm_bss_size="$(hex_value "${dtcm_bss_size_hex}")"
dma_vma="$(hex_value "${dma_vma_hex}")"
dma_size="$(hex_value "${dma_size_hex}")"
backup_vma="$(hex_value "${backup_vma_hex}")"
backup_size="$(hex_value "${backup_size_hex}")"

internal_start=$((0x08000000))
internal_end=$((0x08020000))
dtcm_start=$((0x20000000))
dtcm_end=$((0x20020000))
sram_start=$((0x24000000))
sram_boot_end=$((0x24078000))
sram_end=$((0x24080000))
dma_start=$((0x30000000))
dma_end=$((0x30008000))
backup_start=$((0x38800000))
backup_end=$((0x38801000))
qspi_start=$((0x90040000))
qspi_end=$((0x907f0000))
persistent_control_start=$((0x907f0000))
persistent_control_end=$((0x90800000))

if [[ "${layout}" == "sram" ]]; then
    execute_start="${sram_start}"
    execute_end="${sram_boot_end}"
    writable_start="${dtcm_start}"
    writable_end="${dtcm_end}"
    image_capacity=$((480 * 1024))
else
    execute_start="${qspi_start}"
    execute_end="${qspi_end}"
    writable_start="${sram_start}"
    writable_end="${sram_end}"
    image_capacity=$((7872 * 1024))
fi

if (( isr_vma != execute_start )); then
    printf '.isr_vector begins at 0x%x, expected 0x%x.\n' \
        "${isr_vma}" "${execute_start}" >&2
    exit 1
fi
require_span ".isr_vector" "${isr_vma}" "${isr_size}" \
    "${execute_start}" "${execute_end}"
require_span ".text" "${text_vma}" "${text_size}" \
    "${execute_start}" "${execute_end}"
require_span ".isr_vector LMA" "${isr_lma}" "${isr_size}" \
    "${execute_start}" "${execute_end}"
require_span ".text LMA" "${text_lma}" "${text_size}" \
    "${execute_start}" "${execute_end}"
require_span ".data" "${data_vma}" "${data_size}" \
    "${writable_start}" "${writable_end}"
require_span ".data LMA" "${data_lma}" "${data_size}" \
    "${execute_start}" "${execute_end}"
require_span ".bss" "${bss_vma}" "${bss_size}" \
    "${writable_start}" "${writable_end}"
require_span ".dtcmram_bss" "${dtcm_bss_vma}" "${dtcm_bss_size}" \
    "${dtcm_start}" "${dtcm_end}"

if spans_overlap "${isr_vma}" "${isr_size}" \
        "${text_vma}" "$((text_vma + text_size))" \
    || spans_overlap "${data_vma}" "${data_size}" \
        "${bss_vma}" "$((bss_vma + bss_size))" \
    || spans_overlap "${data_vma}" "${data_size}" \
        "${dtcm_bss_vma}" "$((dtcm_bss_vma + dtcm_bss_size))" \
    || spans_overlap "${bss_vma}" "${bss_size}" \
        "${dtcm_bss_vma}" "$((dtcm_bss_vma + dtcm_bss_size))"; then
    echo "Named application sections overlap." >&2
    exit 1
fi

if (( dma_vma != dma_start )); then
    printf '.sram1_bss is outside RAM_D2_DMA: address 0x%x, size 0x%x.\n' \
        "${dma_vma}" "${dma_size}" >&2
    exit 1
fi
require_span ".sram1_bss" "${dma_vma}" "${dma_size}" \
    "${dma_start}" "${dma_end}"
require_span ".backup_sram" "${backup_vma}" "${backup_size}" \
    "${backup_start}" "${backup_end}"

entry_hex="$(${readelf} -h "${elf}" \
    | awk '/Entry point address:/ { print $4; exit }')"
if [[ -z "${entry_hex}" ]]; then
    echo "ELF entry point was not found." >&2
    exit 1
fi
entry="$(hex_value "${entry_hex}")"
require_range "ELF entry point" "${entry}" "${execute_start}" "${execute_end}"

estack_hex="$(${nm} -n "${elf}" \
    | awk '$3 == "_estack" { print $1; exit }')"
if [[ -z "${estack_hex}" || "$(hex_value "${estack_hex}")" -ne "${dtcm_end}" ]]; then
    echo "_estack does not resolve to the top of DTCMRAM (0x20020000)." >&2
    exit 1
fi

load_count=0
while read -r virtual_hex physical_hex file_size_hex memory_size_hex; do
    [[ -n "${virtual_hex}" ]] || continue
    load_count=$((load_count + 1))
    virtual="$(hex_value "${virtual_hex}")"
    physical="$(hex_value "${physical_hex}")"
    file_size="$(hex_value "${file_size_hex}")"
    memory_size="$(hex_value "${memory_size_hex}")"
    if ! { span_within "${virtual}" "${memory_size}" \
              "${execute_start}" "${execute_end}" \
            || span_within "${virtual}" "${memory_size}" \
              "${writable_start}" "${writable_end}" \
            || span_within "${virtual}" "${memory_size}" \
              "${dtcm_start}" "${dtcm_end}" \
            || span_within "${virtual}" "${memory_size}" \
              "${dma_start}" "${dma_end}" \
            || span_within "${virtual}" "${memory_size}" \
              "${backup_start}" "${backup_end}"; }; then
        printf 'LOAD segment VMA is outside declared regions: address 0x%x, size 0x%x.\n' \
            "${virtual}" "${memory_size}" >&2
        exit 1
    fi
    if (( file_size > 0 )) \
        && ! { span_within "${physical}" "${file_size}" \
                  "${execute_start}" "${execute_end}" \
                || span_within "${physical}" "${file_size}" \
                  "${dma_start}" "${dma_end}" \
                || span_within "${physical}" "${file_size}" \
                  "${backup_start}" "${backup_end}"; }; then
        printf 'LOAD segment LMA is outside declared storage: address 0x%x, size 0x%x.\n' \
            "${physical}" "${file_size}" >&2
        exit 1
    fi
    if spans_overlap "${virtual}" "${memory_size}" \
            "${internal_start}" "${internal_end}" \
        || spans_overlap "${physical}" "${file_size}" \
            "${internal_start}" "${internal_end}"; then
        printf 'Boot-managed LOAD segment touches internal flash: VMA 0x%x, LMA 0x%x.\n' \
            "${virtual}" "${physical}" >&2
        exit 1
    fi
done < <("${readelf}" -lW "${elf}" \
    | awk '$1 == "LOAD" { print $3, $4, $5, $6 }')

if (( load_count == 0 )); then
    echo "ELF contains no loadable segments." >&2
    exit 1
fi

image_size="$(wc -c < "${image}" | tr -d '[:space:]')"
if [[ -z "${image_size}" || "${image_size}" -le 0 ]]; then
    echo "Generated application image is empty: ${image}" >&2
    exit 1
fi
if (( image_size > image_capacity )); then
    echo "${layout} image exceeds its declared capacity: ${image_size} > ${image_capacity}" >&2
    exit 1
fi

echo "Boot layout verification passed: ${layout}."
printf '  build: %s\n' "${build_dir}"
printf '  image bytes: %s / %s\n' "${image_size}" "${image_capacity}"
printf '  .isr_vector: 0x%x\n' "${isr_vma}"
printf '  .text: 0x%x\n' "${text_vma}"
printf '  .data: 0x%x\n' "${data_vma}"
printf '  .bss: 0x%x\n' "${bss_vma}"
printf '  .dtcmram_bss: 0x%x, %s bytes\n' \
    "${dtcm_bss_vma}" "${dtcm_bss_size}"
printf '  .sram1_bss: 0x%x, %s bytes\n' "${dma_vma}" "${dma_size}"
printf '  .backup_sram: 0x%x, %s bytes\n' "${backup_vma}" "${backup_size}"
printf '  entry: 0x%x\n' "${entry}"
printf '  persistent control partition: [0x%x, 0x%x)\n' \
    "${persistent_control_start}" "${persistent_control_end}"

# GCC LTO writes a randomized temporary object path into the linker map on
# every clean link. Normalize only that volatile path and stem while retaining
# the LTRANS partition number and every address, size, symbol, and section.
normalized_map_sha256="$(
    sed -E \
        's#[^[:space:]]*/cc[A-Za-z0-9]+\.ltrans([0-9]+)\.ltrans\.o#<lto>/ltrans\1.o#g' \
        "${map}" \
        | shasum -a 256 \
        | awk '{ print $1 }'
)"

shasum -a 256 "${image}" "${elf}"
printf '%s  %s (normalized LTO temporary paths)\n' \
    "${normalized_map_sha256}" "${map}"
