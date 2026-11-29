#!/usr/bin/env bash

set -euo pipefail

if [[ "$#" -ne 7 ]]; then
    echo "Usage: $0 <sram|qspi> <analog|machine2|usb> <product|recovery|machine2> <product|legacy-two-structure|machine2> <build-directory> <firmware-source-commit> <expected-image-sha256>" >&2
    exit 2
fi

layout="$1"
firmware_mode="$2"
application_class="$3"
build_profile="$4"
build_dir="$5"
source_commit_input="$6"
expected_sha256="$(printf '%s' "$7" | tr '[:upper:]' '[:lower:]')"

case "${layout}" in
    sram|qspi)
        ;;
    *)
        echo "Layout must be sram or qspi: ${layout}" >&2
        exit 2
        ;;
esac

case "${build_profile}" in
    product)
        if [[ "${firmware_mode}" != "analog" \
              && "${firmware_mode}" != "usb" ]]; then
            echo "The product build profile requires analog or USB firmware." >&2
            exit 2
        fi
        if [[ "${firmware_mode}" == "usb" && "${layout}" != "sram" ]]; then
            echo "The USB product build profile is declared only for BOOT_SRAM." >&2
            exit 2
        fi
        ;;
    legacy-two-structure)
        if [[ "${firmware_mode}" != "analog" ]]; then
            echo "The legacy two-Structure profile requires analog firmware." >&2
            exit 2
        fi
        ;;
    machine2)
        if [[ "${firmware_mode}" != "machine2" || "${layout}" != "sram" ]]; then
            echo "The Machine 2 build profile requires machine2 BOOT_SRAM firmware." >&2
            exit 2
        fi
        ;;
    *)
        echo "Build profile must be product, legacy-two-structure, or machine2: ${build_profile}" >&2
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

case "${application_class}" in
    product)
        if [[ "${firmware_mode}" != "analog" \
              && "${firmware_mode}" != "usb" ]]; then
            echo "Product bundles require analog or USB firmware." >&2
            exit 2
        fi
        if [[ "${firmware_mode}" == "usb" && "${layout}" != "sram" ]]; then
            echo "USB product bundles are declared only for BOOT_SRAM." >&2
            exit 2
        fi
        ;;
    recovery)
        if [[ "${firmware_mode}" != "analog" ]]; then
            echo "Recovery bundles require analog firmware." >&2
            exit 2
        fi
        ;;
    machine2)
        if [[ "${firmware_mode}" != "machine2" || "${layout}" != "sram" ]]; then
            echo "Machine 2 bundles require machine2 BOOT_SRAM firmware." >&2
            exit 2
        fi
        ;;
    *)
        echo "Application class must be product, recovery, or machine2: ${application_class}" >&2
        exit 2
        ;;
esac
if [[ "${application_class}" == "product" \
      && "${build_profile}" != "product" ]]; then
    echo "Product bundles require the product build profile." >&2
    exit 2
fi

if [[ ! "${expected_sha256}" =~ ^[0-9a-f]{64}$ ]]; then
    echo "Expected image SHA-256 must contain exactly 64 hexadecimal digits." >&2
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

source_commit="$(git -C "${project_dir}" rev-parse --verify "${source_commit_input}^{commit}")"
if [[ ! "${source_commit}" =~ ^[0-9a-f]{40}$ ]]; then
    echo "Firmware source commit did not resolve exactly: ${source_commit_input}" >&2
    exit 1
fi

gitlink_commit()
{
    local path="$1"
    git -C "${project_dir}" ls-tree "${source_commit}" -- "${path}" \
        | awk '$1 == "160000" && $2 == "commit" { print $3; exit }'
}

libdaisy_commit="$(gitlink_commit third_party/libDaisy)"
tinyusb_commit="$(gitlink_commit third_party/tinyusb)"
if [[ ! "${libdaisy_commit}" =~ ^[0-9a-f]{40}$ \
      || ! "${tinyusb_commit}" =~ ^[0-9a-f]{40}$ ]]; then
    echo "Pinned submodule commits are missing from ${source_commit}." >&2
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
if [[ "${firmware_mode}" != "machine2" && ! -x "${crc_tool}" ]]; then
    echo "QSPI CRC utility is missing: ${crc_tool}" >&2
    exit 1
fi

"${script_dir}/verify-boot-layout.sh" \
    "${layout}" "${build_dir}" "${firmware_mode}"

image="${build_dir}/variasynth_seed3.bin"
elf="${build_dir}/variasynth_seed3.elf"
map="${build_dir}/variasynth_seed3.map"
cache="${build_dir}/CMakeCache.txt"
link_command="${build_dir}/CMakeFiles/variasynth_seed3.dir/link.txt"
daisy_flags="${build_dir}/libDaisy/CMakeFiles/daisy.dir/flags.make"

# A current-workspace build may be labelled only by the exact committed inputs
# that produced it. Historical recovery builds use an archived source tree and
# are checked independently by build-historical-boot-bundle.sh.
source_home="$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "${cache}" | tail -1)"
if [[ -z "${source_home}" || ! -d "${source_home}" ]]; then
    echo "Firmware source directory is missing from the build cache: ${cache}" >&2
    exit 1
fi
source_home="$(cd "${source_home}" && pwd -P)"
current_firmware_home="$(cd "${project_dir}/firmware" && pwd -P)"
if [[ "${source_home}" == "${current_firmware_home}" ]]; then
    firmware_source_paths=(
        Makefile
        firmware
        scripts/verify-boot-layout.sh
        scripts/package-boot-application.sh
        scripts/program-boot-application.sh
        third_party/libDaisy
        third_party/tinyusb
    )
    current_source_commit="$(
        git -C "${project_dir}" log -1 --format=%H -- \
            "${firmware_source_paths[@]}"
    )"
    if [[ "${source_commit}" != "${current_source_commit}" ]]; then
        echo "Declared firmware source is not the current committed build input." >&2
        echo "Declared: ${source_commit}" >&2
        echo "Current:  ${current_source_commit}" >&2
        exit 1
    fi

    dirty_source="$(
        git -C "${project_dir}" status --porcelain=v1 \
            --untracked-files=all --ignore-submodules=none -- \
            "${firmware_source_paths[@]}"
    )"
    if [[ -n "${dirty_source}" ]]; then
        echo "Current firmware build inputs contain uncommitted changes:" >&2
        printf '%s\n' "${dirty_source}" >&2
        echo "Commit or remove those changes before creating a boot bundle." >&2
        exit 1
    fi
fi

cache_value()
{
    local key="$1"
    sed -n "s/^${key}:[^=]*=//p" "${cache}" | tail -1
}
legacy_two_structure="$(cache_value VARIASYNTH_TWO_STRUCTURE_ANALOG)"
if [[ "${build_profile}" == "legacy-two-structure" ]]; then
    if [[ "${legacy_two_structure}" != "ON" ]]; then
        echo "Legacy two-Structure profile requires VARIASYNTH_TWO_STRUCTURE_ANALOG=ON." >&2
        exit 1
    fi
elif [[ "${legacy_two_structure}" == "ON" ]]; then
    echo "Build profile ${build_profile} cannot package a legacy two-Structure image." >&2
    exit 1
fi

recreated_bin="$(mktemp "${project_dir}/build/recreated-bin.XXXXXX")"
cleanup_recreated()
{
    cmake -E remove -f "${recreated_bin}"
}
trap cleanup_recreated EXIT
"${objcopy}" -O binary -S "${elf}" "${recreated_bin}"
if ! cmp -s "${image}" "${recreated_bin}"; then
    echo "Generated BIN does not reproduce byte-for-byte from its ELF." >&2
    exit 1
fi

sha256_file()
{
    shasum -a 256 "$1" | awk '{ print $1 }'
}

image_bytes="$(wc -c < "${image}" | tr -d '[:space:]')"
image_sha256="$(sha256_file "${image}")"
elf_sha256="$(sha256_file "${elf}")"
map_sha256="$(sha256_file "${map}")"
cache_sha256="$(sha256_file "${cache}")"
link_command_sha256="$(sha256_file "${link_command}")"
daisy_flags_sha256="$(sha256_file "${daisy_flags}")"
compiler_sha256="$(sha256_file "${compiler}")"
normalized_map_sha256="$(
    sed -E \
        's#[^[:space:]]*/cc[A-Za-z0-9]+\.ltrans([0-9]+)\.ltrans\.o#<lto>/ltrans\1.o#g' \
        "${map}" \
        | shasum -a 256 \
        | awk '{ print $1 }'
)"

if [[ "${image_sha256}" != "${expected_sha256}" ]]; then
    echo "Built image SHA-256 does not match the declared bundle payload." >&2
    echo "Expected: ${expected_sha256}" >&2
    echo "Actual:   ${image_sha256}" >&2
    exit 1
fi

if [[ "${firmware_mode}" != "machine2" ]]; then
    crc_output="$("${crc_tool}" "${image}")"
    attested_bytes="$(printf '%s\n' "${crc_output}" \
        | awk -F= '$1 == "attested_bytes" { print $2; exit }')"
    crc32="$(printf '%s\n' "${crc_output}" \
        | awk -F= '$1 == "crc32" { print $2; exit }')"
    if [[ ! "${attested_bytes}" =~ ^[0-9]+$ \
          || ! "${crc32}" =~ ^0x[0-9a-f]{8}$ ]]; then
        echo "QSPI CRC utility returned an invalid identity." >&2
        exit 1
    fi
else
    attested_bytes="none"
    crc32="none"
fi

bundle_root="${VARIASYNTH_BOOT_BUNDLE_ROOT:-${project_dir}/build/boot-bundles}"
if [[ "${bundle_root}" != /* ]]; then
    bundle_root="${project_dir}/${bundle_root}"
fi
cmake -E make_directory "${bundle_root}"
bundle_root="$(cd "${bundle_root}" && pwd -P)"
case "${bundle_root}" in
    "${project_dir}"/build/*)
        ;;
    *)
        echo "Boot bundle root is outside the project build tree: ${bundle_root}" >&2
        exit 1
        ;;
esac
bundle_dir="${bundle_root}/${image_sha256}"
manifest="${bundle_dir}/manifest.txt"

if [[ -e "${bundle_dir}" ]]; then
    "${script_dir}/verify-boot-bundle.sh" "${bundle_dir}" >/dev/null
    existing_source="$(sed -n 's/^firmware_source_commit=//p' "${manifest}")"
    existing_class="$(sed -n 's/^application_class=//p' "${manifest}")"
    if [[ "${existing_source}" != "${source_commit}" \
          || "${existing_class}" != "${application_class}" \
          || "$(sed -n 's/^build_profile=//p' "${manifest}")" != "${build_profile}" ]]; then
        echo "Content-addressed bundle already exists with different provenance metadata: ${bundle_dir}" >&2
        exit 1
    fi
    printf 'Boot bundle already verified: %s\n' "${bundle_dir}"
    exit 0
fi

temporary_bundle="$(mktemp -d "${bundle_root}/.${image_sha256}.XXXXXX")"
cleanup_bundle()
{
    cleanup_recreated
    if [[ -d "${temporary_bundle}" ]]; then
        cmake -E remove_directory "${temporary_bundle}"
    fi
}
trap cleanup_bundle EXIT

cmake -E make_directory \
    "${temporary_bundle}/CMakeFiles/variasynth_seed3.dir" \
    "${temporary_bundle}/libDaisy/CMakeFiles/daisy.dir"
cmake -E copy "${image}" "${temporary_bundle}/variasynth_seed3.bin"
cmake -E copy "${elf}" "${temporary_bundle}/variasynth_seed3.elf"
cmake -E copy "${map}" "${temporary_bundle}/variasynth_seed3.map"
cmake -E copy "${cache}" "${temporary_bundle}/CMakeCache.txt"
cmake -E copy "${link_command}" \
    "${temporary_bundle}/CMakeFiles/variasynth_seed3.dir/link.txt"
cmake -E copy "${daisy_flags}" \
    "${temporary_bundle}/libDaisy/CMakeFiles/daisy.dir/flags.make"

cat > "${temporary_bundle}/manifest.txt" <<EOF
format=variasynth-boot-bundle-v1
layout=${layout}
firmware_mode=${firmware_mode}
application_class=${application_class}
build_profile=${build_profile}
firmware_source_commit=${source_commit}
libdaisy_commit=${libdaisy_commit}
tinyusb_commit=${tinyusb_commit}
toolchain_id=arm-gnu-15.2.rel1
compiler_sha256=${compiler_sha256}
image_bytes=${image_bytes}
image_sha256=${image_sha256}
elf_sha256=${elf_sha256}
map_sha256=${map_sha256}
normalized_map_sha256=${normalized_map_sha256}
cmake_cache_sha256=${cache_sha256}
link_command_sha256=${link_command_sha256}
daisy_flags_sha256=${daisy_flags_sha256}
attested_bytes=${attested_bytes}
crc32=${crc32}
EOF

chmod 0444 \
    "${temporary_bundle}/manifest.txt" \
    "${temporary_bundle}/variasynth_seed3.bin" \
    "${temporary_bundle}/variasynth_seed3.elf" \
    "${temporary_bundle}/variasynth_seed3.map" \
    "${temporary_bundle}/CMakeCache.txt" \
    "${temporary_bundle}/CMakeFiles/variasynth_seed3.dir/link.txt" \
    "${temporary_bundle}/libDaisy/CMakeFiles/daisy.dir/flags.make"
mv "${temporary_bundle}" "${bundle_dir}"

"${script_dir}/verify-boot-bundle.sh" "${bundle_dir}"
printf 'Boot bundle created: %s\n' "${bundle_dir}"
