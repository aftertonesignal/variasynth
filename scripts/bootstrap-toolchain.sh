#!/bin/sh

set -eu

version="15.2.rel1"
archive_name="arm-gnu-toolchain-${version}-darwin-arm64-arm-none-eabi.tar.xz"
archive_url="https://developer.arm.com/-/media/Files/downloads/gnu/${version}/binrel/${archive_name}"
archive_sha256="1938a84b7105c192e3fb4fa5e893ba25f425f7ddab40515ae608cd40f68669a8"

script_directory=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
project_root=$(CDPATH= cd -- "${script_directory}/.." && pwd)
toolchain_root="${project_root}/.toolchains"
destination="${toolchain_root}/arm-gnu-${version}"
compiler="${destination}/bin/arm-none-eabi-gcc"

# A pipeline reports only its last command, so a compiler that cannot run
# would otherwise be announced as installed.
report_compiler()
{
    if ! compiler_version=$("${compiler}" --version 2>&1); then
        echo "The toolchain at ${destination} cannot run on this machine:" >&2
        printf '%s\n' "${compiler_version}" >&2
        exit 1
    fi
    printf '%s\n' "${compiler_version}" | sed -n '1p'
}

if [ -x "${compiler}" ]; then
    report_compiler
    exit 0
fi

host_system=$(uname -s)
host_machine=$(uname -m)
if [ "${host_system}" != "Darwin" ] || [ "${host_machine}" != "arm64" ]; then
    echo "This script pins the macOS arm64 build of Arm GNU Toolchain ${version}." >&2
    echo "On ${host_system} ${host_machine}, download the ${version} arm-none-eabi" >&2
    echo "release for your host from developer.arm.com, verify it against the" >&2
    echo "published checksum, and unpack it so that this file exists:" >&2
    echo "  ${compiler}" >&2
    exit 1
fi

if [ -e "${destination}" ]; then
    echo "Refusing to replace incomplete toolchain path: ${destination}" >&2
    exit 1
fi

temporary_root=$(mktemp -d "${TMPDIR:-/tmp}/variasynth-toolchain.XXXXXX")
cleanup()
{
    rm -rf -- "${temporary_root}"
}
trap cleanup EXIT HUP INT TERM

archive_path="${temporary_root}/${archive_name}"
echo "Downloading the official Arm GNU Toolchain ${version} archive..."
curl --fail --location --retry 3 --output "${archive_path}" "${archive_url}"

printf '%s  %s\n' "${archive_sha256}" "${archive_path}" \
    | shasum -a 256 --check -

tar -xJf "${archive_path}" -C "${temporary_root}"
extracted="${temporary_root}/arm-gnu-toolchain-${version}-darwin-arm64-arm-none-eabi"
if [ ! -x "${extracted}/bin/arm-none-eabi-gcc" ]; then
    echo "The verified archive did not contain the expected compiler." >&2
    exit 1
fi

mkdir -p "${toolchain_root}"
mv "${extracted}" "${destination}"
report_compiler
