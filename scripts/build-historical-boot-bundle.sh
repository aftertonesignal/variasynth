#!/usr/bin/env bash

set -euo pipefail

if [[ "$#" -ne 6 ]]; then
    echo "Usage: $0 <sram|qspi> <analog|machine2> <recovery|machine2> <product|legacy-two-structure|machine2> <firmware-source-commit> <expected-image-sha256>" >&2
    exit 2
fi

layout="$1"
firmware_mode="$2"
application_class="$3"
build_profile="$4"
source_commit_input="$5"
expected_sha256="$(printf '%s' "$6" | tr '[:upper:]' '[:lower:]')"

case "${layout}" in sram|qspi) ;; *) echo "Layout must be sram or qspi: ${layout}" >&2; exit 2 ;; esac
case "${firmware_mode}" in analog|machine2) ;; *) echo "Firmware mode must be analog or machine2: ${firmware_mode}" >&2; exit 2 ;; esac
case "${application_class}" in recovery|machine2) ;; *) echo "Historical bundle class must be recovery or machine2." >&2; exit 2 ;; esac
case "${build_profile}" in product|legacy-two-structure|machine2) ;; *) echo "Historical build profile is invalid: ${build_profile}" >&2; exit 2 ;; esac
if [[ "${application_class}" == "recovery" && "${firmware_mode}" != "analog" ]]; then
    echo "Recovery bundles require analog firmware." >&2
    exit 2
fi
if [[ "${application_class}" == "machine2" \
      && ("${firmware_mode}" != "machine2" || "${layout}" != "sram" \
          || "${build_profile}" != "machine2") ]]; then
    echo "Historical Machine 2 bundles require machine2 BOOT_SRAM firmware." >&2
    exit 2
fi
if [[ "${application_class}" == "recovery" \
      && "${build_profile}" == "machine2" ]]; then
    echo "Analog recovery cannot use the Machine 2 build profile." >&2
    exit 2
fi
if [[ ! "${expected_sha256}" =~ ^[0-9a-f]{64}$ ]]; then
    echo "Expected image SHA-256 must contain exactly 64 hexadecimal digits." >&2
    exit 2
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "${script_dir}/.." && pwd)"
source_commit="$(git -C "${project_dir}" rev-parse --verify "${source_commit_input}^{commit}")"

gitlink_commit()
{
    local path="$1"
    git -C "${project_dir}" ls-tree "${source_commit}" -- "${path}" \
        | awk '$1 == "160000" && $2 == "commit" { print $3; exit }'
}

libdaisy_expected="$(gitlink_commit third_party/libDaisy)"
tinyusb_expected="$(gitlink_commit third_party/tinyusb)"
libdaisy_current="$(git -C "${project_dir}/third_party/libDaisy" rev-parse HEAD)"
tinyusb_current="$(git -C "${project_dir}/third_party/tinyusb" rev-parse HEAD)"
if [[ "${libdaisy_expected}" != "${libdaisy_current}" \
      || "${tinyusb_expected}" != "${tinyusb_current}" ]]; then
    echo "Checked-out submodules do not match historical source ${source_commit}." >&2
    echo "libDaisy expected/current: ${libdaisy_expected} / ${libdaisy_current}" >&2
    echo "TinyUSB expected/current: ${tinyusb_expected} / ${tinyusb_current}" >&2
    exit 1
fi

arm_toolchain_bin="${project_dir}/.toolchains/arm-gnu-15.2.rel1/bin"
arm_gcc="${arm_toolchain_bin}/arm-none-eabi-gcc"
arm_gxx="${arm_toolchain_bin}/arm-none-eabi-g++"
if [[ ! -x "${arm_gcc}" || ! -x "${arm_gxx}" ]]; then
    echo "Project-local Arm GNU 15.2 toolchain is missing." >&2
    exit 1
fi

cmake -S "${project_dir}" -B "${project_dir}/build/host" \
    -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "${project_dir}/build/host" --parallel \
    --target qspi_crc32 >/dev/null

work_parent="${project_dir}/build/historical-boot-work"
workspace_key="${source_commit}-${build_profile}-${firmware_mode}-${layout}"
temporary_root="${work_parent}/${workspace_key}"
cmake -E make_directory "${work_parent}"
cmake -E remove_directory "${temporary_root}"
cmake -E make_directory "${temporary_root}"
cleanup()
{
    cmake -E remove_directory "${temporary_root}"
}
trap cleanup EXIT
source_dir="${temporary_root}/source"
build_dir="${temporary_root}/build"
cmake -E make_directory "${source_dir}"
git -C "${project_dir}" archive --format=tar "${source_commit}" \
    | tar -xf - -C "${source_dir}"
cmake -E make_directory "${source_dir}/third_party"
cmake -E remove_directory "${source_dir}/third_party/libDaisy"
cmake -E remove_directory "${source_dir}/third_party/tinyusb"
ln -s "${project_dir}/third_party/libDaisy" \
    "${source_dir}/third_party/libDaisy"
ln -s "${project_dir}/third_party/tinyusb" \
    "${source_dir}/third_party/tinyusb"

qspi_attestation=OFF
if [[ "${firmware_mode}" == "analog" ]]; then
    qspi_attestation=ON
fi
extra_cmake_options=()
if [[ "${build_profile}" == "legacy-two-structure" ]]; then
    extra_cmake_options+=("-DVARIASYNTH_TWO_STRUCTURE_ANALOG=ON")
fi

cmake -S "${source_dir}/firmware" -B "${build_dir}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="${arm_gcc}" \
    -DCMAKE_CXX_COMPILER="${arm_gxx}" \
    -DVARIASYNTH_CPU_BOOST=ON \
    -DVARIASYNTH_FIRMWARE_MODE="${firmware_mode}" \
    -DVARIASYNTH_ANALOG_FIXTURE=engine \
    -DVARIASYNTH_QSPI_ATTESTATION="${qspi_attestation}" \
    -DDAISY_STORAGE="${layout}" \
    ${extra_cmake_options[@]+"${extra_cmake_options[@]}"}
cmake --build "${build_dir}" --parallel

"${script_dir}/package-boot-application.sh" \
    "${layout}" "${firmware_mode}" "${application_class}" "${build_profile}" \
    "${build_dir}" "${source_commit}" "${expected_sha256}"
