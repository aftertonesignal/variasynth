#!/usr/bin/env bash

set -euo pipefail

usage()
{
    cat >&2 <<'USAGE'
Usage:
  scripts/run-captured-midi-fixture.sh \
    --run RELATIVE_ARTIFACT_DIRECTORY \
    --midi-device NAME --midi-occurrence N \
    --diagnostic-device NAME --diagnostic-occurrence N \
    --audio-device NAME --capture-seconds N --minimum-reports N \
    CONFIRM_CAPTURED_MIDI -- <midi_probe arguments>

The runner starts analog diagnostics and CoreAudio capture, proves both are
live through exclusive readiness files, and only then starts midi_probe.
Output is written beneath artifacts/ unless VARIASYNTH_CAPTURE_ROOT is set by
the host-only self-test.
USAGE
}

require_value()
{
    if [[ "$#" -lt 2 || -z "$2" ]]; then
        usage
        exit 2
    fi
}

is_positive_integer()
{
    [[ "$1" =~ ^[1-9][0-9]*$ ]]
}

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "${script_dir}/.." && pwd)"
capture_root="${VARIASYNTH_CAPTURE_ROOT:-${project_dir}/artifacts}"
diagnostic_probe="${DIAGNOSTIC_PROBE:-${project_dir}/build/host/diagnostic_probe}"
coreaudio_capture="${COREAUDIO_CAPTURE:-${project_dir}/build/host/coreaudio_capture}"
midi_probe="${MIDI_PROBE:-${project_dir}/build/host/midi_probe}"
startup_timeout="${VARIASYNTH_CAPTURE_STARTUP_TIMEOUT_SECONDS:-10}"

run_name=""
midi_device=""
midi_occurrence=""
diagnostic_device=""
diagnostic_occurrence=""
audio_device=""
capture_seconds=""
minimum_reports=""
midi_arguments=()

while [[ "$#" -gt 0 ]]; do
    case "$1" in
        --run)
            require_value "$@"
            run_name="$2"
            shift 2
            ;;
        --midi-device)
            require_value "$@"
            midi_device="$2"
            shift 2
            ;;
        --midi-occurrence)
            require_value "$@"
            midi_occurrence="$2"
            shift 2
            ;;
        --diagnostic-device)
            require_value "$@"
            diagnostic_device="$2"
            shift 2
            ;;
        --diagnostic-occurrence)
            require_value "$@"
            diagnostic_occurrence="$2"
            shift 2
            ;;
        --audio-device)
            require_value "$@"
            audio_device="$2"
            shift 2
            ;;
        --capture-seconds)
            require_value "$@"
            capture_seconds="$2"
            shift 2
            ;;
        --minimum-reports)
            require_value "$@"
            minimum_reports="$2"
            shift 2
            ;;
        CONFIRM_CAPTURED_MIDI)
            shift
            if [[ "${1:-}" != "--" ]]; then
                echo "CONFIRM_CAPTURED_MIDI must be followed by --." >&2
                exit 2
            fi
            shift
            midi_arguments=("$@")
            break
            ;;
        *)
            usage
            exit 2
            ;;
    esac
done

if [[ -z "${run_name}" || -z "${midi_device}"
      || -z "${midi_occurrence}" || -z "${diagnostic_device}"
      || -z "${diagnostic_occurrence}" || -z "${audio_device}"
      || -z "${capture_seconds}" || -z "${minimum_reports}"
      || "${#midi_arguments[@]}" -eq 0 ]]; then
    usage
    exit 2
fi
if [[ ! "${run_name}" =~ ^[A-Za-z0-9][A-Za-z0-9._/-]*$
      || "${run_name}" == *"//"* || "${run_name}" == *"/./"*
      || "${run_name}" == *"/../"* || "${run_name}" == */.
      || "${run_name}" == */.. || "${run_name}" == .* ]]; then
    echo "Run directory must be a safe relative path below the capture root." >&2
    exit 2
fi
if ! is_positive_integer "${midi_occurrence}" \
   || (( midi_occurrence > 32 )) \
   || ! is_positive_integer "${diagnostic_occurrence}" \
   || (( diagnostic_occurrence > 32 )) \
   || ! is_positive_integer "${capture_seconds}" \
   || (( capture_seconds > 3600 )) \
   || ! is_positive_integer "${minimum_reports}" \
   || (( minimum_reports > capture_seconds )) \
   || ! is_positive_integer "${startup_timeout}" \
   || (( startup_timeout > 60 )); then
    echo "Occurrences must be 1..32, capture 1..3600 seconds, minimum reports"
    echo "must not exceed capture seconds, and startup timeout must be 1..60." >&2
    exit 2
fi
for tool in "${diagnostic_probe}" "${coreaudio_capture}" "${midi_probe}"; do
    if [[ ! -x "${tool}" ]]; then
        echo "Required host tool is not executable: ${tool}" >&2
        exit 2
    fi
done

mkdir -p "${capture_root}"
capture_root="$(cd "${capture_root}" && pwd -P)"
output_dir="${capture_root}/${run_name}"
if [[ -e "${output_dir}" ]]; then
    echo "Capture run directory already exists: ${output_dir}" >&2
    exit 2
fi
mkdir -p "${output_dir}"
mkdir -p "${project_dir}/build"
ready_dir="$(mktemp -d "${project_dir}/build/captured-midi-fixture.XXXXXX")"
diagnostic_ready="${ready_dir}/diagnostic.ready"
audio_ready="${ready_dir}/audio.ready"

diagnostic_pid=""
audio_pid=""
midi_pid=""
midi_started="no"
midi_completed="no"
run_result="failed"

terminate_child()
{
    local pid="$1"
    if [[ -n "${pid}" ]] && kill -0 "${pid}" 2>/dev/null; then
        kill "${pid}" 2>/dev/null || true
        wait "${pid}" 2>/dev/null || true
    fi
}

cleanup()
{
    terminate_child "${midi_pid}"
    if [[ "${midi_started}" == "yes" && "${midi_completed}" != "yes" ]]; then
        {
            echo "Fixture ended before MIDI completion; sending four-Part panic."
            "${midi_probe}" --device "${midi_device}" \
                --device-occurrence "${midi_occurrence}" --panic
        } >> "${output_dir}/cleanup-panic.txt" 2>&1 || true
    fi
    terminate_child "${diagnostic_pid}"
    terminate_child "${audio_pid}"
    cmake -E remove_directory "${ready_dir}" >/dev/null 2>&1 || true
    if [[ -f "${output_dir}/run.txt" ]] \
       && ! grep -Eq '^result=' "${output_dir}/run.txt"; then
        printf 'result=%s\n' "${run_result}" >> "${output_dir}/run.txt"
    fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

diagnostic_command=(
    "${diagnostic_probe}"
    --device "${diagnostic_device}"
    --backend analog
    --device-occurrence "${diagnostic_occurrence}"
    --seconds "${capture_seconds}"
    --output "${output_dir}/diagnostic-raw.log"
    --minimum-reports "${minimum_reports}"
    --ready-file "${diagnostic_ready}"
)
audio_command=(
    "${coreaudio_capture}"
    --device "${audio_device}"
    --seconds "${capture_seconds}"
    --output "${output_dir}/audio.wav"
    --ready-file "${audio_ready}"
)
midi_command=(
    "${midi_probe}"
    --device "${midi_device}"
    --device-occurrence "${midi_occurrence}"
    "${midi_arguments[@]}"
)

{
    printf 'started_utc=%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)"
    printf 'source_commit=%s\n' "$(git -C "${project_dir}" rev-parse HEAD)"
    if [[ -n "$(git -C "${project_dir}" status --porcelain)" ]]; then
        printf 'source_worktree=dirty\n'
    else
        printf 'source_worktree=clean\n'
    fi
    printf 'run=%s\n' "${run_name}"
    printf 'midi_device=%s\n' "${midi_device}"
    printf 'midi_occurrence=%s\n' "${midi_occurrence}"
    printf 'diagnostic_device=%s\n' "${diagnostic_device}"
    printf 'diagnostic_occurrence=%s\n' "${diagnostic_occurrence}"
    printf 'diagnostic_backend=analog\n'
    printf 'audio_device=%s\n' "${audio_device}"
    printf 'capture_seconds=%s\n' "${capture_seconds}"
    printf 'minimum_reports=%s\n' "${minimum_reports}"
    printf 'diagnostic_probe_sha256=%s\n' \
        "$(shasum -a 256 "${diagnostic_probe}" | awk '{print $1}')"
    printf 'coreaudio_capture_sha256=%s\n' \
        "$(shasum -a 256 "${coreaudio_capture}" | awk '{print $1}')"
    printf 'midi_probe_sha256=%s\n' \
        "$(shasum -a 256 "${midi_probe}" | awk '{print $1}')"
    printf 'diagnostic_command='
    printf '%q ' "${diagnostic_command[@]}"
    printf '\n'
    printf 'audio_command='
    printf '%q ' "${audio_command[@]}"
    printf '\n'
    printf 'midi_command='
    printf '%q ' "${midi_command[@]}"
    printf '\n'
} > "${output_dir}/run.txt"

"${diagnostic_command[@]}" \
    > "${output_dir}/diagnostic-summary.txt" 2>&1 &
diagnostic_pid=$!
"${audio_command[@]}" > "${output_dir}/audio-summary.txt" 2>&1 &
audio_pid=$!

deadline=$((SECONDS + startup_timeout))
while true; do
    diagnostic_value=""
    audio_value=""
    if [[ -f "${diagnostic_ready}" ]]; then
        diagnostic_value="$(<"${diagnostic_ready}")"
    fi
    if [[ -f "${audio_ready}" ]]; then
        audio_value="$(<"${audio_ready}")"
    fi
    if [[ "${diagnostic_value}" == "ready"
          && "${audio_value}" == "ready" ]]; then
        break
    fi
    if ! kill -0 "${diagnostic_pid}" 2>/dev/null; then
        wait "${diagnostic_pid}" || true
        diagnostic_pid=""
        echo "Diagnostic receiver exited before readiness; MIDI was not sent." >&2
        tail -40 "${output_dir}/diagnostic-summary.txt" >&2 || true
        exit 1
    fi
    if ! kill -0 "${audio_pid}" 2>/dev/null; then
        wait "${audio_pid}" || true
        audio_pid=""
        echo "Audio capture exited before readiness; MIDI was not sent." >&2
        tail -40 "${output_dir}/audio-summary.txt" >&2 || true
        exit 1
    fi
    if (( SECONDS >= deadline )); then
        echo "Capture readiness timed out; MIDI was not sent." >&2
        exit 1
    fi
    sleep 0.05
done

if ! kill -0 "${diagnostic_pid}" 2>/dev/null \
   || ! kill -0 "${audio_pid}" 2>/dev/null; then
    echo "A capture exited at the readiness boundary; MIDI was not sent." >&2
    exit 1
fi

printf 'captures_ready_utc=%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" \
    >> "${output_dir}/run.txt"
"${midi_command[@]}" > "${output_dir}/midi-summary.txt" 2>&1 &
midi_pid=$!
midi_started="yes"

while kill -0 "${midi_pid}" 2>/dev/null; do
    if ! kill -0 "${diagnostic_pid}" 2>/dev/null; then
        echo "Diagnostic capture ended before the MIDI fixture." >&2
        exit 1
    fi
    if ! kill -0 "${audio_pid}" 2>/dev/null; then
        echo "Audio capture ended before the MIDI fixture." >&2
        exit 1
    fi
    sleep 0.05
done

if wait "${midi_pid}"; then
    midi_status=0
else
    midi_status=$?
fi
midi_pid=""
if (( midi_status != 0 )); then
    echo "MIDI fixture failed with status ${midi_status}." >&2
    tail -40 "${output_dir}/midi-summary.txt" >&2 || true
    exit 1
fi
midi_completed="yes"

if wait "${diagnostic_pid}"; then
    diagnostic_status=0
else
    diagnostic_status=$?
fi
diagnostic_pid=""
if (( diagnostic_status != 0 )); then
    echo "Diagnostic capture failed with status ${diagnostic_status}." >&2
    tail -40 "${output_dir}/diagnostic-summary.txt" >&2 || true
    exit 1
fi

if wait "${audio_pid}"; then
    audio_status=0
else
    audio_status=$?
fi
audio_pid=""
if (( audio_status != 0 )); then
    echo "Audio capture failed with status ${audio_status}." >&2
    tail -40 "${output_dir}/audio-summary.txt" >&2 || true
    exit 1
fi

required_outputs=(
    audio.wav
    audio.wav.callbacks.csv
    audio-summary.txt
    diagnostic-raw.log
    diagnostic-summary.txt
    midi-summary.txt
    run.txt
)
for output in "${required_outputs[@]}"; do
    if [[ ! -s "${output_dir}/${output}" ]]; then
        echo "Successful tools did not produce required output: ${output}" >&2
        exit 1
    fi
done

printf 'completed_utc=%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" \
    >> "${output_dir}/run.txt"
run_result="passed"
printf 'result=%s\n' "${run_result}" >> "${output_dir}/run.txt"
(
    cd "${output_dir}"
    shasum -a 256 "${required_outputs[@]}"
) > "${output_dir}/sha256.txt"
echo "Captured MIDI fixture passed: ${output_dir}"
