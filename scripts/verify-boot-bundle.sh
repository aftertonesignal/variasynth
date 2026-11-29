#!/usr/bin/env bash

set -euo pipefail

if [[ "$#" -ne 1 ]]; then
    echo "Usage: $0 <boot-bundle-directory>" >&2
    exit 2
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "${script_dir}/.." && pwd)"
bundle_dir="$1"
if [[ "${bundle_dir}" != /* ]]; then
    bundle_dir="${project_dir}/${bundle_dir}"
fi
if [[ ! -d "${bundle_dir}" ]]; then
    echo "Boot bundle directory not found: ${bundle_dir}" >&2
    exit 1
fi
bundle_dir="$(cd "${bundle_dir}" && pwd -P)"
case "${bundle_dir}" in
    "${project_dir}"/build/*)
        ;;
    *)
        echo "Boot bundle is outside the project build tree: ${bundle_dir}" >&2
        exit 1
        ;;
esac

manifest="${bundle_dir}/manifest.txt"
image="${bundle_dir}/variasynth_seed3.bin"
elf="${bundle_dir}/variasynth_seed3.elf"
map="${bundle_dir}/variasynth_seed3.map"
cache="${bundle_dir}/CMakeCache.txt"
link_command="${bundle_dir}/CMakeFiles/variasynth_seed3.dir/link.txt"
daisy_flags="${bundle_dir}/libDaisy/CMakeFiles/daisy.dir/flags.make"
for path in "${manifest}" "${image}" "${elf}" "${map}" "${cache}" \
    "${link_command}" "${daisy_flags}"; do
    if [[ ! -f "${path}" || -L "${path}" || ! -s "${path}" ]]; then
        echo "Required regular nonempty bundle file not found: ${path}" >&2
        exit 1
    fi
done

expected_keys="format layout firmware_mode application_class build_profile firmware_source_commit libdaisy_commit tinyusb_commit toolchain_id compiler_sha256 image_bytes image_sha256 elf_sha256 map_sha256 normalized_map_sha256 cmake_cache_sha256 link_command_sha256 daisy_flags_sha256 attested_bytes crc32"
actual_keys="$(awk -F= '{ print $1 }' "${manifest}" | paste -sd ' ' -)"
if [[ "${actual_keys}" != "${expected_keys}" ]]; then
    echo "Boot bundle manifest keys or order are invalid." >&2
    exit 1
fi

manifest_value()
{
    local key="$1"
    awk -F= -v wanted="${key}" '
        $1 == wanted {
            if(found) exit 2
            print substr($0, length(wanted) + 2)
            found = 1
        }
        END { if(!found) exit 1 }
    ' "${manifest}"
}

format="$(manifest_value format)"
layout="$(manifest_value layout)"
firmware_mode="$(manifest_value firmware_mode)"
application_class="$(manifest_value application_class)"
build_profile="$(manifest_value build_profile)"
source_commit="$(manifest_value firmware_source_commit)"
libdaisy_commit="$(manifest_value libdaisy_commit)"
tinyusb_commit="$(manifest_value tinyusb_commit)"
toolchain_id="$(manifest_value toolchain_id)"
compiler_sha256="$(manifest_value compiler_sha256)"
image_bytes="$(manifest_value image_bytes)"
image_sha256="$(manifest_value image_sha256)"
elf_sha256="$(manifest_value elf_sha256)"
map_sha256="$(manifest_value map_sha256)"
normalized_map_sha256="$(manifest_value normalized_map_sha256)"
cache_sha256="$(manifest_value cmake_cache_sha256)"
link_command_sha256="$(manifest_value link_command_sha256)"
daisy_flags_sha256="$(manifest_value daisy_flags_sha256)"
attested_bytes="$(manifest_value attested_bytes)"
crc32="$(manifest_value crc32)"

if [[ "${format}" != "variasynth-boot-bundle-v1" ]]; then
    echo "Unsupported boot bundle format: ${format}" >&2
    exit 1
fi
case "${layout}" in sram|qspi) ;; *) echo "Invalid bundle layout: ${layout}" >&2; exit 1 ;; esac
case "${firmware_mode}" in analog|machine2|usb) ;; *) echo "Invalid bundle firmware mode: ${firmware_mode}" >&2; exit 1 ;; esac
case "${application_class}" in product|recovery|machine2) ;; *) echo "Invalid bundle application class: ${application_class}" >&2; exit 1 ;; esac
case "${build_profile}" in product|legacy-two-structure|machine2) ;; *) echo "Invalid bundle build profile: ${build_profile}" >&2; exit 1 ;; esac
if [[ "${application_class}" == "machine2" ]]; then
    if [[ "${firmware_mode}" != "machine2" || "${layout}" != "sram" \
          || "${build_profile}" != "machine2" ]]; then
        echo "Machine 2 bundle mode/layout mismatch." >&2
        exit 1
    fi
elif [[ "${application_class}" == "recovery" ]]; then
    if [[ "${firmware_mode}" != "analog" \
          || "${build_profile}" == "machine2" ]]; then
        echo "Recovery bundles require analog firmware." >&2
        exit 1
    fi
else
    if [[ "${firmware_mode}" != "analog" \
          && "${firmware_mode}" != "usb" ]]; then
        echo "Product bundles require analog or USB firmware." >&2
        exit 1
    fi
    if [[ "${firmware_mode}" == "usb" && "${layout}" != "sram" ]]; then
        echo "USB product bundles are declared only for BOOT_SRAM." >&2
        exit 1
    fi
fi
if [[ "${application_class}" == "product" \
      && "${build_profile}" != "product" ]]; then
    echo "Product bundles require the product build profile." >&2
    exit 1
fi

cache_value()
{
    local key="$1"
    sed -n "s/^${key}:[^=]*=//p" "${cache}" | tail -1
}
legacy_two_structure="$(cache_value VARIASYNTH_TWO_STRUCTURE_ANALOG)"
if [[ "${build_profile}" == "legacy-two-structure" ]]; then
    if [[ "${legacy_two_structure}" != "ON" ]]; then
        echo "Bundle build profile claims legacy two-Structure without the matching CMake option." >&2
        exit 1
    fi
elif [[ "${legacy_two_structure}" == "ON" ]]; then
    echo "Bundle CMake metadata enables legacy two-Structure under the wrong profile." >&2
    exit 1
fi

for value in "${source_commit}" "${libdaisy_commit}" "${tinyusb_commit}"; do
    if [[ ! "${value}" =~ ^[0-9a-f]{40}$ ]]; then
        echo "Bundle Git identity is malformed: ${value}" >&2
        exit 1
    fi
done
for value in "${compiler_sha256}" "${image_sha256}" "${elf_sha256}" \
    "${map_sha256}" "${normalized_map_sha256}" "${cache_sha256}" \
    "${link_command_sha256}" "${daisy_flags_sha256}"; do
    if [[ ! "${value}" =~ ^[0-9a-f]{64}$ ]]; then
        echo "Bundle SHA-256 identity is malformed: ${value}" >&2
        exit 1
    fi
done
if [[ "${toolchain_id}" != "arm-gnu-15.2.rel1" \
      || ! "${image_bytes}" =~ ^[0-9]+$ ]]; then
    echo "Bundle toolchain or image size is invalid." >&2
    exit 1
fi
if [[ "$(basename "${bundle_dir}")" != "${image_sha256}" ]]; then
    echo "Bundle directory name does not match its image SHA-256." >&2
    exit 1
fi

if ! git -C "${project_dir}" cat-file -e "${source_commit}^{commit}"; then
    echo "Bundle source commit is absent from this repository: ${source_commit}" >&2
    exit 1
fi
gitlink_commit()
{
    local path="$1"
    git -C "${project_dir}" ls-tree "${source_commit}" -- "${path}" \
        | awk '$1 == "160000" && $2 == "commit" { print $3; exit }'
}
if [[ "$(gitlink_commit third_party/libDaisy)" != "${libdaisy_commit}" \
      || "$(gitlink_commit third_party/tinyusb)" != "${tinyusb_commit}" ]]; then
    echo "Bundle submodule identities do not match its source commit." >&2
    exit 1
fi

toolchain_bin="${project_dir}/.toolchains/arm-gnu-15.2.rel1/bin"
objcopy="${toolchain_bin}/arm-none-eabi-objcopy"
compiler="${toolchain_bin}/arm-none-eabi-g++"
crc_tool="${project_dir}/build/host/qspi_crc32"
for tool in "${objcopy}" "${compiler}"; do
    if [[ ! -x "${tool}" ]]; then
        echo "Required project toolchain program not found: ${tool}" >&2
        exit 1
    fi
done

sha256_file()
{
    shasum -a 256 "$1" | awk '{ print $1 }'
}
require_sha256()
{
    local path="$1"
    local expected="$2"
    local actual
    actual="$(sha256_file "${path}")"
    if [[ "${actual}" != "${expected}" ]]; then
        echo "Bundle file SHA-256 mismatch: ${path}" >&2
        echo "Expected: ${expected}" >&2
        echo "Actual:   ${actual}" >&2
        exit 1
    fi
}

require_sha256 "${image}" "${image_sha256}"
require_sha256 "${elf}" "${elf_sha256}"
require_sha256 "${map}" "${map_sha256}"
require_sha256 "${cache}" "${cache_sha256}"
require_sha256 "${link_command}" "${link_command_sha256}"
require_sha256 "${daisy_flags}" "${daisy_flags_sha256}"
require_sha256 "${compiler}" "${compiler_sha256}"

actual_bytes="$(wc -c < "${image}" | tr -d '[:space:]')"
if [[ "${actual_bytes}" != "${image_bytes}" ]]; then
    echo "Bundle image byte count does not match its manifest." >&2
    exit 1
fi

actual_normalized_map_sha256="$(
    sed -E \
        's#[^[:space:]]*/cc[A-Za-z0-9]+\.ltrans([0-9]+)\.ltrans\.o#<lto>/ltrans\1.o#g' \
        "${map}" \
        | shasum -a 256 \
        | awk '{ print $1 }'
)"
if [[ "${actual_normalized_map_sha256}" != "${normalized_map_sha256}" ]]; then
    echo "Bundle normalized map SHA-256 does not match its manifest." >&2
    exit 1
fi

"${script_dir}/verify-boot-layout.sh" \
    "${layout}" "${bundle_dir}" "${firmware_mode}" >/dev/null

recreated_bin="$(mktemp "${project_dir}/build/verified-bin.XXXXXX")"
cleanup()
{
    cmake -E remove -f "${recreated_bin}"
}
trap cleanup EXIT
"${objcopy}" -O binary -S "${elf}" "${recreated_bin}"
if ! cmp -s "${image}" "${recreated_bin}"; then
    echo "Bundle BIN does not reproduce byte-for-byte from bundled ELF." >&2
    exit 1
fi

if [[ "${firmware_mode}" != "machine2" ]]; then
    if [[ ! -x "${crc_tool}" ]]; then
        echo "QSPI CRC utility is missing: ${crc_tool}" >&2
        exit 1
    fi
    crc_output="$("${crc_tool}" "${image}")"
    actual_attested_bytes="$(printf '%s\n' "${crc_output}" \
        | awk -F= '$1 == "attested_bytes" { print $2; exit }')"
    actual_crc32="$(printf '%s\n' "${crc_output}" \
        | awk -F= '$1 == "crc32" { print $2; exit }')"
    if [[ "${attested_bytes}" != "${actual_attested_bytes}" \
          || "${crc32}" != "${actual_crc32}" ]]; then
        echo "Bundle attestation identity does not match its image." >&2
        exit 1
    fi
else
    if [[ "${attested_bytes}" != "none" || "${crc32}" != "none" ]]; then
        echo "Machine 2 bundle must not claim QSPI attestation." >&2
        exit 1
    fi
fi

printf 'Boot bundle verification passed.\n'
printf 'bundle=%s\n' "${bundle_dir}"
printf 'layout=%s\n' "${layout}"
printf 'firmware_mode=%s\n' "${firmware_mode}"
printf 'application_class=%s\n' "${application_class}"
printf 'build_profile=%s\n' "${build_profile}"
printf 'firmware_source_commit=%s\n' "${source_commit}"
printf 'image_bytes=%s\n' "${image_bytes}"
printf 'image_sha256=%s\n' "${image_sha256}"
printf 'elf_sha256=%s\n' "${elf_sha256}"
printf 'normalized_map_sha256=%s\n' "${normalized_map_sha256}"
printf 'attested_bytes=%s\n' "${attested_bytes}"
printf 'crc32=%s\n' "${crc32}"
