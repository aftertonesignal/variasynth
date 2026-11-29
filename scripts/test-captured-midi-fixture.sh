#!/usr/bin/env bash

set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
project_dir="$(cd "${script_dir}/.." && pwd)"
mkdir -p "${project_dir}/build"
temporary_root="$(mktemp -d "${project_dir}/build/captured-midi-test.XXXXXX")"

cleanup()
{
    cmake -E remove_directory "${temporary_root}"
}
trap cleanup EXIT

fake_tool="${temporary_root}/fake-tool"
printf '%s\n' \
    '#!/usr/bin/env bash' \
    'set -euo pipefail' \
    'kind="$(basename "$0")"' \
    'all_arguments="$*"' \
    'ready_file=""' \
    'output_file=""' \
    'while [[ "$#" -gt 0 ]]; do' \
    '  case "$1" in' \
    '    --ready-file) ready_file="$2"; shift 2 ;;' \
    '    --output) output_file="$2"; shift 2 ;;' \
    '    *) shift ;;' \
    '  esac' \
    'done' \
    'if [[ "${kind}" == "fake-midi" ]]; then' \
    '  if [[ " ${all_arguments} " == *" --panic "* ]]; then' \
    '    printf "panic\n" >> "${FAKE_SEND_LOG:?}"' \
    '  else' \
    '    printf "send\n" >> "${FAKE_SEND_LOG:?}"' \
    '  fi' \
    '  printf "midi summary\n"' \
    '  sleep "${FAKE_MIDI_SLEEP:-0.10}"' \
    '  [[ "${FAKE_MIDI_MODE:-pass}" != "fail" ]]' \
    '  exit' \
    'fi' \
    'mode="ready"' \
    'if [[ "${kind}" == "fake-diagnostic" ]]; then' \
    '  mode="${FAKE_DIAGNOSTIC_MODE:-ready}"' \
    'else' \
    '  mode="${FAKE_AUDIO_MODE:-ready}"' \
    'fi' \
    'if [[ "${mode}" == "no-ready" ]]; then exit 7; fi' \
    'printf "ready\n" > "${ready_file:?}"' \
    'if [[ "${kind}" == "fake-diagnostic" ]]; then' \
    '  printf "diagnostic raw\n" > "${output_file:?}"' \
    '  printf "diagnostic summary\n"' \
    'else' \
    '  printf "fake wav\n" > "${output_file:?}"' \
    '  printf "callback csv\n" > "${output_file}.callbacks.csv"' \
    '  printf "audio summary\n"' \
    'fi' \
    'sleep "${FAKE_CAPTURE_SLEEP:-0.35}"' \
    '[[ "${mode}" != "fail-after-ready" ]]' \
    > "${fake_tool}"
chmod +x "${fake_tool}"
ln -s "${fake_tool}" "${temporary_root}/fake-diagnostic"
ln -s "${fake_tool}" "${temporary_root}/fake-audio"
ln -s "${fake_tool}" "${temporary_root}/fake-midi"

send_log="${temporary_root}/send.log"
capture_root="${temporary_root}/captures"
common=(
    "${script_dir}/run-captured-midi-fixture.sh"
    --midi-device "Fake Variasynth"
    --midi-occurrence 1
    --diagnostic-device "Fake Variasynth"
    --diagnostic-occurrence 1
    --audio-device "Fake Interface"
    --capture-seconds 2
    --minimum-reports 1
    CONFIRM_CAPTURED_MIDI -- --hold-seconds 1
)

run_fixture()
{
    local run_name="$1"
    shift
    env \
        VARIASYNTH_CAPTURE_ROOT="${capture_root}" \
        VARIASYNTH_CAPTURE_STARTUP_TIMEOUT_SECONDS=3 \
        DIAGNOSTIC_PROBE="${temporary_root}/fake-diagnostic" \
        COREAUDIO_CAPTURE="${temporary_root}/fake-audio" \
        MIDI_PROBE="${temporary_root}/fake-midi" \
        FAKE_SEND_LOG="${send_log}" \
        "$@" \
        "${common[0]}" --run "${run_name}" "${common[@]:1}"
}

expect_failure()
{
    local output="$1"
    shift
    if "$@" > "${output}" 2>&1; then
        echo "Expected captured-fixture command to fail: $*" >&2
        exit 1
    fi
}

run_fixture success > "${temporary_root}/success.out"
if [[ "$(wc -l < "${send_log}" | tr -d '[:space:]')" -ne 1 ]]; then
    echo "Successful readiness handshake did not send MIDI exactly once." >&2
    exit 1
fi
for output in audio.wav audio.wav.callbacks.csv audio-summary.txt \
              diagnostic-raw.log diagnostic-summary.txt midi-summary.txt \
              run.txt sha256.txt; do
    if [[ ! -s "${capture_root}/success/${output}" ]]; then
        echo "Successful fixture omitted ${output}." >&2
        exit 1
    fi
done
if ! grep -Fq 'result=passed' "${capture_root}/success/run.txt"; then
    echo "Successful fixture did not record its disposition." >&2
    exit 1
fi
(
    cd "${capture_root}/success"
    shasum -a 256 -c sha256.txt >/dev/null
)

expect_failure "${temporary_root}/diagnostic-not-ready.out" \
    run_fixture diagnostic-not-ready FAKE_DIAGNOSTIC_MODE=no-ready
expect_failure "${temporary_root}/audio-not-ready.out" \
    run_fixture audio-not-ready FAKE_AUDIO_MODE=no-ready
if [[ "$(wc -l < "${send_log}" | tr -d '[:space:]')" -ne 1 ]]; then
    echo "A receiver-not-ready path sent MIDI." >&2
    exit 1
fi

expect_failure "${temporary_root}/capture-readiness-boundary.out" \
    run_fixture capture-readiness-boundary \
        FAKE_AUDIO_MODE=fail-after-ready FAKE_CAPTURE_SLEEP=0
if [[ "$(wc -l < "${send_log}" | tr -d '[:space:]')" -ne 1 ]]; then
    echo "A capture that exited at readiness sent MIDI." >&2
    exit 1
fi

expect_failure "${temporary_root}/midi-failure.out" \
    run_fixture midi-failure FAKE_MIDI_MODE=fail FAKE_CAPTURE_SLEEP=5
if [[ "$(wc -l < "${send_log}" | tr -d '[:space:]')" -ne 3 ]] \
   || [[ "$(tail -2 "${send_log}" | head -1)" != "send" ]] \
   || [[ "$(tail -1 "${send_log}")" != "panic" ]]; then
    echo "The MIDI failure path did not send exactly one cleanup panic." >&2
    exit 1
fi

expect_failure "${temporary_root}/capture-ended.out" \
    run_fixture capture-ended FAKE_AUDIO_MODE=fail-after-ready \
        FAKE_CAPTURE_SLEEP=0.20 FAKE_MIDI_SLEEP=0.50
if [[ "$(wc -l < "${send_log}" | tr -d '[:space:]')" -ne 5 ]] \
   || [[ "$(tail -2 "${send_log}" | head -1)" != "send" ]] \
   || [[ "$(tail -1 "${send_log}")" != "panic" ]]; then
    echo "The early-capture failure path did not send exactly one cleanup panic." >&2
    exit 1
fi

echo "Captured MIDI fixture self-test passed: both-ready ordering, refusal paths, output set, and failure propagation."
