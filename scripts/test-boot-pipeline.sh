#!/usr/bin/env bash

set -euo pipefail

if [[ "$#" -ne 2 ]]; then
    echo "Usage: $0 <boot-bundle-directory> <expected-image-sha256>" >&2
    exit 2
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "${script_dir}/.." && pwd)"
bundle_dir="$1"
expected_sha256="$(printf '%s' "$2" | tr '[:upper:]' '[:lower:]')"
if [[ "${bundle_dir}" != /* ]]; then
    bundle_dir="${project_dir}/${bundle_dir}"
fi
bundle_dir="$(cd "${bundle_dir}" && pwd -P)"
if [[ ! "${expected_sha256}" =~ ^[0-9a-f]{64}$ ]]; then
    echo "Expected image SHA-256 must contain exactly 64 hexadecimal digits." >&2
    exit 2
fi

"${script_dir}/verify-boot-bundle.sh" "${bundle_dir}" >/dev/null
firmware_mode="$(sed -n 's/^firmware_mode=//p' "${bundle_dir}/manifest.txt")"
application_class="$(sed -n 's/^application_class=//p' "${bundle_dir}/manifest.txt")"
if [[ "${application_class}" != "product" \
      || ("${firmware_mode}" != "analog" \
          && "${firmware_mode}" != "usb") ]]; then
    echo "Boot pipeline self-test requires an analog or USB product bundle." >&2
    exit 2
fi

temporary_root="$(mktemp -d "${project_dir}/build/boot-pipeline-test.XXXXXX")"
dirty_source_marker=""
cleanup()
{
    if [[ -n "${dirty_source_marker}" ]]; then
        cmake -E remove -f "${dirty_source_marker}"
    fi
    cmake -E remove_directory "${temporary_root}"
}
trap cleanup EXIT

expect_failure()
{
    local output="$1"
    shift
    if "$@" >"${output}" 2>&1; then
        echo "Expected command to fail: $*" >&2
        exit 1
    fi
}

replace_manifest_value()
{
    local manifest="$1"
    local key="$2"
    local value="$3"
    local rewritten="${manifest}.rewritten"
    awk -F= -v wanted="${key}" -v replacement="${value}" '
        $1 == wanted { print wanted "=" replacement; next }
        { print }
    ' "${manifest}" > "${rewritten}"
    mv "${rewritten}" "${manifest}"
}

layout="$(sed -n 's/^layout=//p' "${bundle_dir}/manifest.txt")"
build_profile="$(sed -n 's/^build_profile=//p' "${bundle_dir}/manifest.txt")"
source_commit="$(sed -n 's/^firmware_source_commit=//p' "${bundle_dir}/manifest.txt")"
case "${firmware_mode}:${layout}" in
    analog:sram)
        current_build_dir="${project_dir}/build/firmware-analog-boot-sram"
        ;;
    usb:sram)
        current_build_dir="${project_dir}/build/firmware-usb-boot-sram"
        ;;
    *)
        echo "No current-workspace provenance fixture for ${firmware_mode}:${layout}." >&2
        exit 2
        ;;
esac

# A content-addressed payload is still falsely labelled if it was built from
# uncommitted source. Prove that the packager refuses even a harmless untracked
# file within the declared firmware inputs.
dirty_source_marker="$(mktemp "${project_dir}/firmware/.boot-source-dirty.XXXXXX")"
dirty_source_output="${temporary_root}/dirty-source.out"
expect_failure "${dirty_source_output}" \
    "${script_dir}/package-boot-application.sh" \
    "${layout}" "${firmware_mode}" "${application_class}" "${build_profile}" \
    "${current_build_dir}" "${source_commit}" "${expected_sha256}"
if ! grep -Fq "Current firmware build inputs contain uncommitted changes:" \
    "${dirty_source_output}"; then
    echo "Dirty-source bundle failed for the wrong reason." >&2
    sed -n '1,160p' "${dirty_source_output}" >&2
    exit 1
fi
cmake -E remove -f "${dirty_source_marker}"
dirty_source_marker=""

# A payload whose manifest hashes were recomputed still fails because the BIN
# no longer reproduces from the bundled ELF. This is the stale/replaced-BIN
# hazard the bundle boundary exists to close.
mutated_staging="${temporary_root}/mutated-staging"
cmake -E copy_directory "${bundle_dir}" "${mutated_staging}"
chmod -R u+w "${mutated_staging}"
printf '\0' >> "${mutated_staging}/variasynth_seed3.bin"
mutated_image="${mutated_staging}/variasynth_seed3.bin"
mutated_sha256="$(shasum -a 256 "${mutated_image}" | awk '{ print $1 }')"
mutated_bytes="$(wc -c < "${mutated_image}" | tr -d '[:space:]')"
crc_output="$("${project_dir}/build/host/qspi_crc32" "${mutated_image}")"
mutated_attested_bytes="$(printf '%s\n' "${crc_output}" \
    | awk -F= '$1 == "attested_bytes" { print $2; exit }')"
mutated_crc32="$(printf '%s\n' "${crc_output}" \
    | awk -F= '$1 == "crc32" { print $2; exit }')"
replace_manifest_value "${mutated_staging}/manifest.txt" image_bytes "${mutated_bytes}"
replace_manifest_value "${mutated_staging}/manifest.txt" image_sha256 "${mutated_sha256}"
replace_manifest_value "${mutated_staging}/manifest.txt" attested_bytes "${mutated_attested_bytes}"
replace_manifest_value "${mutated_staging}/manifest.txt" crc32 "${mutated_crc32}"
mutated_bundle="${temporary_root}/${mutated_sha256}"
mv "${mutated_staging}" "${mutated_bundle}"
mutated_output="${temporary_root}/mutated.out"
expect_failure "${mutated_output}" \
    "${script_dir}/verify-boot-bundle.sh" "${mutated_bundle}"
if ! grep -Fq "Bundle BIN does not reproduce byte-for-byte from bundled ELF." \
    "${mutated_output}"; then
    echo "Mutated bundle failed for the wrong reason." >&2
    sed -n '1,160p' "${mutated_output}" >&2
    exit 1
fi

fake_dfu="${temporary_root}/fake-dfu-util"
fake_ioreg="${temporary_root}/fake-ioreg"
printf '%s\n' \
    '#!/usr/bin/env bash' \
    'set -euo pipefail' \
    'if [[ "${1:-}" == "-l" ]]; then' \
    '  printf '\''%s\n'\'' '\''Found DFU: [0483:df11] ver=0200, devnum=1, cfg=1, intf=0, path="3-1.1.3", alt=0, name="@Flash /0x90000000/04*064Kg,0x90040000/01*7936Kg", serial="AAAAAAAA0001"'\''' \
    '  if [[ "${FAKE_DFU_MODE:-single}" == "duplicate" ]]; then' \
    '    printf '\''%s\n'\'' '\''Found DFU: [0483:df11] ver=0200, devnum=2, cfg=1, intf=0, path="3-1.1.4", alt=0, name="@Flash /0x90000000/04*064Kg,0x90040000/01*7936Kg", serial="BBBBBBBB0002"'\''' \
    '  fi' \
    '  exit 0' \
    'fi' \
    'printf '\''%s\n'\'' "$*" >> "${FAKE_DFU_LOG:?}"' \
    > "${fake_dfu}"
printf '%s\n' \
    '#!/usr/bin/env bash' \
    'set -euo pipefail' \
    'if [[ "${FAKE_IOREG_MODE:-present}" == "present" ]]; then' \
    '  printf '\''%s\n'\'' '\''    "USB Serial Number" = "00BB00BB00BB00BB00BB0002"'\''' \
    'fi' \
    'if [[ "${FAKE_DAISY_MODE:-present}" == "present" ]]; then' \
    '  printf '\''%s\n'\'' "    +-o Daisy Bootloader@${FAKE_DAISY_LOCATION:-03113000}  <class IOUSBHostDevice>"' \
    '  printf '\''%s\n'\'' '\''        "USB Serial Number" = "AAAAAAAA0001"'\''' \
    'fi' \
    > "${fake_ioreg}"
chmod +x "${fake_dfu}" "${fake_ioreg}"

fake_log="${temporary_root}/dfu-write.log"
common_program=(
    "${script_dir}/program-boot-application.sh"
    "${bundle_dir}"
    3-1.1.3
    AAAAAAAA0001
    00BB00BB00BB00BB00BB0002
    "${expected_sha256}"
    PROGRAM_BOOT_APPLICATION
)

DFU_UTIL="${fake_dfu}" IOREG="${fake_ioreg}" \
VARIASYNTH_DFU_PREFLIGHT_ONLY=YES FAKE_DFU_LOG="${fake_log}" \
    "${common_program[@]}" >"${temporary_root}/preflight.out"
if [[ -e "${fake_log}" ]]; then
    echo "Preflight-only mode invoked the fake DFU writer." >&2
    exit 1
fi

DFU_UTIL="${fake_dfu}" IOREG="${fake_ioreg}" \
FAKE_DFU_LOG="${fake_log}" \
    "${common_program[@]}" >"${temporary_root}/write.out"
if [[ "$(wc -l < "${fake_log}" | tr -d '[:space:]')" -ne 1 ]] \
    || ! grep -Fq -- "-s 0x90040000" "${fake_log}" \
    || ! grep -Fq -- "-D ${bundle_dir}/variasynth_seed3.bin" "${fake_log}"; then
    echo "Fake write did not receive the exact verified bundle and QSPI origin." >&2
    sed -n '1,20p' "${fake_log}" >&2
    exit 1
fi

common_single_program=(
    "${script_dir}/program-boot-application.sh"
    "${bundle_dir}"
    3-1.1.3
    AAAAAAAA0001
    SINGLE_SEED
    "${expected_sha256}"
    PROGRAM_BOOT_APPLICATION
)
DFU_UTIL="${fake_dfu}" IOREG="${fake_ioreg}" \
VARIASYNTH_SINGLE_SEED_USB_LOCATION=0x03113000 \
VARIASYNTH_TARGET_NORMAL_USB_SERIAL=00AA00AA00AA00AA00AA0001 \
VARIASYNTH_CONFIRM_SINGLE_SEED=YES \
FAKE_IOREG_MODE=missing FAKE_DFU_LOG="${fake_log}" \
    "${common_single_program[@]}" >"${temporary_root}/single-write.out"
if [[ "$(wc -l < "${fake_log}" | tr -d '[:space:]')" -ne 2 ]]; then
    echo "Single-Seed guard did not reach the exact fake writer once." >&2
    exit 1
fi

wrong_location_output="${temporary_root}/wrong-location.out"
expect_failure "${wrong_location_output}" env \
    DFU_UTIL="${fake_dfu}" IOREG="${fake_ioreg}" \
    VARIASYNTH_SINGLE_SEED_USB_LOCATION=0x03113001 \
    VARIASYNTH_TARGET_NORMAL_USB_SERIAL=00AA00AA00AA00AA00AA0001 \
    VARIASYNTH_CONFIRM_SINGLE_SEED=YES \
    FAKE_IOREG_MODE=missing FAKE_DFU_LOG="${fake_log}" \
    "${common_single_program[@]}"

wrong_sha256="0${expected_sha256:1}"
if [[ "${wrong_sha256}" == "${expected_sha256}" ]]; then
    wrong_sha256="1${expected_sha256:1}"
fi
wrong_hash_output="${temporary_root}/wrong-hash.out"
expect_failure "${wrong_hash_output}" env \
    DFU_UTIL="${fake_dfu}" IOREG="${fake_ioreg}" \
    FAKE_DFU_LOG="${fake_log}" \
    "${script_dir}/program-boot-application.sh" \
    "${bundle_dir}" 3-1.1.3 AAAAAAAA0001 \
    00BB00BB00BB00BB00BB0002 "${wrong_sha256}" \
    PROGRAM_BOOT_APPLICATION

duplicate_output="${temporary_root}/duplicate.out"
expect_failure "${duplicate_output}" env \
    DFU_UTIL="${fake_dfu}" IOREG="${fake_ioreg}" \
    FAKE_DFU_MODE=duplicate FAKE_DFU_LOG="${fake_log}" \
    "${common_program[@]}"

wrong_target_output="${temporary_root}/wrong-target.out"
expect_failure "${wrong_target_output}" env \
    DFU_UTIL="${fake_dfu}" IOREG="${fake_ioreg}" \
    FAKE_DFU_LOG="${fake_log}" \
    "${script_dir}/program-boot-application.sh" \
    "${bundle_dir}" 3-1.1.3 000000000000 \
    00BB00BB00BB00BB00BB0002 "${expected_sha256}" \
    PROGRAM_BOOT_APPLICATION

missing_witness_output="${temporary_root}/missing-witness.out"
expect_failure "${missing_witness_output}" env \
    DFU_UTIL="${fake_dfu}" IOREG="${fake_ioreg}" \
    FAKE_IOREG_MODE=missing FAKE_DFU_LOG="${fake_log}" \
    "${common_program[@]}"

if [[ "$(wc -l < "${fake_log}" | tr -d '[:space:]')" -ne 2 ]]; then
    echo "A refusal path reached the fake DFU writer." >&2
    exit 1
fi

"${script_dir}/verify-boot-bundle.sh" "${bundle_dir}" >/dev/null
echo "Boot pipeline self-test passed: bundle integrity, ELF/BIN binding, preflight, exact target guard, and refusal paths."
