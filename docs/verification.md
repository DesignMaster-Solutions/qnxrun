# Verification record

What was run, where, and what came back. Every check below was seen failing before it was accepted as passing. The original target runs are from November 2–3, 2026; later regressions are dated separately below. No timing is recorded here on purpose: qnxrun publishes no measurement of QNX.

## Missing or uncompilable input in `qnxrun test` (12 December 2026)

`qnxrun test ok absent.c --junit junit.xml` exited 125, but the JUnit file it left behind was `<testsuite name="qnxrun" tests="0" failures="0" errors="0" />`. A CI job that publishes the JUnit report and does not gate on the exit code would see an empty, green suite. The same happened when `qcc` rejected a source or the target failed to boot, because those errors occur before any test case exists.

`cmd_test` now records the step that stopped the suite as a JUnit `error` (the input's file name, or `qnx target boot`) before the exit code propagates. Regression test `TestMode.test_missing_input_is_a_junit_error_not_an_empty_green_suite` failed first (`tests="0" errors="0"`) and passes after the fix: exit 125, `tests="1" errors="1"`, case `absent.c`, message `no such file`. The full stub suite passed: 60 tests, with 9 QNX e2e tests skipped by that command. This failure happens on the host before boot, so no QNX target run was needed or claimed. It supports the [Technological Implementation criterion](https://qnx.devpost.com/rules) for the [submitted qnxrun project](https://devpost.com/software/qnxrun).

## Same-named C sources (12 December 2026)

A developer testing two modules can have `first/check.c` and `second/check.c`. `resolve_binary` previously used only the filename stem for its output. Because `test` compiles the whole suite before executing it, the second compilation replaced the first. In the reproducer the first program prints `first` and exits 7; the second prints `second` and exits 0.

Run the regression, without an SDP:

```sh
python3 -m unittest tests.test_host.TestMode.test_same_named_c_sources_do_not_overwrite_each_other -v
```

Before the fix, this assertion failed (`0 != 1`), with the actual CLI output:

```text
second
PASS check rc=0
second
PASS check rc=0
2 passed, 0 failed
```

After the fix the same test passes. It requires CLI exit 1, JUnit `tests="2" failures="1" errors="0"`, a first case with exit 7 and output `first`, and a second passing case with output `second`. Both test sources are compiled by the host C compiler; only `sdp.compile_c` is replaced. The real CLI, native agent, serial transport and JUnit writer execute through the existing QEMU stand-in. A shebang launcher lets the agent execute the native compiler output on macOS as well as Linux; this does not claim that a Mach-O binary runs on QNX.

The production fix creates a distinct output directory for every source compilation inside the existing temporary workspace. Its enclosing context still removes the workspace when the run finishes. Prebuilt binaries keep their original path.

### QNX target A/B

The same collision was also reproduced on QNX 8.0.0 x86_64 in QEMU on 12 December. Both [first/check.c](evidence/same-name/first/check.c) and [second/check.c](evidence/same-name/second/check.c) were compiled with the licensed SDP's `qcc`. Each prints its target OS and exits with its own code. The old host code came from `git archive aa5f04d`; the corrected host used the same cached QNX image and compiler.

```sh
python3 qnxrun.py test docs/evidence/same-name/first/check.c \
  docs/evidence/same-name/second/check.c --timeout 15 \
  --junit /tmp/qnxrun-same-name.xml --console /tmp/qnxrun-same-name-console.log
# Expected command exit: 1, because the first fixture deliberately exits 7.
```

| Observation | Before | After |
|---|---|---|
| First program actually run | SECOND, exit 0 | FIRST, exit 7 |
| Second program actually run | SECOND, exit 0 | SECOND, exit 0 |
| Suite exit | 0 | 1 |
| JUnit | 2 tests, 0 failures | 2 tests, 1 failure |

The actual [before JUnit](evidence/same-name/before.xml) and [after JUnit](evidence/same-name/after.xml) retain the target's `QNX 8.0.0` output. The full stub suite also passed: 50 tests, with 9 QNX e2e tests skipped by that command. This scoped A/B does not claim a rerun of those nine tests or an external user trial. It supports the [Technological Implementation criterion](https://qnx.devpost.com/rules) for the [submitted qnxrun project](https://devpost.com/software/qnxrun).

## Environment

- Target: QNX OS 8.0.0 x86_64 (`uname -a`: `QNX qnxrun 8.0.0 ... x86pc x86_64`), image built by `mkqnximage --type=qemu --arch=x86_64 --ssh-ident=none` with `qnxrun-agent` compiled by `qcc -Vgcc_ntox86_64`, booted by QEMU with `-snapshot`, no network, serial console on a Unix socket.
- SDP: QNX SDP 8.0 in a Docker volume, mounted read-only, inside an Ubuntu 24.04 linux/amd64 container, on a macOS arm64 host.
- Stub suite: macOS (local, Python 3.15), Linux (`python:3.12` container, local) and GitHub Actions (`ubuntu-latest`, `macos-latest`, Python 3.12).

## End to end on QNX (`QNXRUN_E2E=1 python3 -m unittest tests.e2e.test_qnx -v`)

Final run on November 3, 2026, after the last change to the agent: 9 tests, `OK`, rc 0. The suite was red before (the host-binary case, see below) and each case was turned red by a mutant.

| Check | Host receives |
|---|---|
| `hello 7` built by `qcc` | rc 7, `hello from QNX 8.0.0` on stdout |
| arguments `0`, `a b`, `$(reboot)`, `'q'`, `d"q`, `*`, empty | each printed literally, rc 0 |
| `stream`: one line, then `pause()` forever, `--timeout 120` | the line arrives while the host process is still running, then rc 124 |
| `hang`: ignores `SIGTERM`, forks a spinning child, `--timeout 5` | rc 124; `pidin -f a \| grep -c hang` on the target prints 0 |
| `segv` | rc 139 |
| `/bin/ls` from the Mac | rc 126 |
| `victim.c` (compiled by `run`) | rc 3 |
| `victim` through a proxy that flips one base64 byte of the transfer | rc 123, `REFUSED`; `/tmp/qnxrun-victim-ran` absent on the target; nothing left in `/tmp/qnxrun`; the same file over the intact link: rc 3 |
| `qnxrun test hello victim --junit` | rc 1, 2 tests, 1 failure `exit 3 (rc 3)`, console artifact contains the boot, no `time=` in the XML |

## Mutants

Copies of the repository outside it, one change each, nothing committed (the script is not part of the repository). Each was run against the stub suite and, where the change is on the target or the exit path, the relevant e2e test on QNX.

| Mutant | Change | Stub suite | QNX e2e |
|---|---|---|---|
| exit code always 0 | `Result.rc` returns 0 for `exit` (`qnxrun/console.py`) | rc 1: 7 failures, including `test_exit_code_reaches_the_host` (`0 != 7`) | rc 1: `test_exit_code_7_reaches_the_host`, `0 != 7` |
| hash not compared | `if (strcmp(got, want) != 0)` → `if (0)` (`qnxrun-agent.c`) | rc 1: `test_adulterated_binary_is_refused_and_never_runs` | rc 1: `test_adulterated_bytes_are_refused`, `126 != 123`: the damaged file was installed and an exec was attempted |
| timeout ignored | `deadline = 0` (`qnxrun-agent.c`) | rc 1: `test_timeout_kills_on_target_with_own_rc` (`125 != 124`), `test_timeout_is_a_failure` | rc 1: `test_timeout_kills_the_hung_program_on_the_target`, `125 != 124`: only the host watchdog ended it |
| host watchdog removed (found by our R310 review) | `deadline = None` in `Serial.run` (`qnxrun/console.py`) | survived all 57 tests at first; with the new `test_frozen_agent_is_an_error_after_timeout_plus_grace` (the program sends `SIGSTOP` to its own agent): rc 1, the host hangs until the test's subprocess limit (`TimeoutExpired`); real code: OK, rc 125 with `no answer from the target` | not run: stub-only, the watchdog is host code |

## Failures found on the way (red before green)

- `qnxrun doctor` against the real SDP first reported the license as invalid: `qcc` takes a lock in `~/.qnx/license`, and the volume was read-only. Fixed by copying the license files into the throwaway container home (`PREP` in `qnxrun/sdp.py`); the volume stays read-only and the check passes.
- On QNX, a file without an ELF or `#!` header is handed to `sh` by exec: `/bin/ls` from the Mac ran as a script and returned rc 1 (`syntax error`). The agent now refuses such files with `ENOEXEC` (rc 126). Stub test `test_text_that_sh_would_run_is_still_126` and e2e `test_host_binary_is_not_executed`.
- `qnxrun build -Wall ...` was rejected by argparse. Everything after `build` is now passed through literally.
- CI on Ubuntu failed: glibc declares `posix_openpt` only with `_GNU_SOURCE` (added to the native test build; QNX uses `_QNX_SOURCE`). The stand-in for QEMU also crashed when a client closed with unread data and announced the boot before its shell was ready; both were fixed in the stub, and the Linux suite was run three times in a row.

## Install

`qnxrun install` is tested only against a stub `qnxsoftwarecenter_clt` (`tests/test_host.py`, `Install`). The stub prints the user, password and key in clear: none of them appear in qnxrun's output or in the Docker command line. A real installation through qnxrun has not been run; the same `qnxsoftwarecenter_clt` sequence (`-addLicenseKey`, then `-cleanInstall -mirrorBaseline qnx800 -installBaseline com.qnx.qnx800`) was proven by our Cold-Chain Guard project's installer script.

## Not proven

- `examples/github-actions-self-hosted.yml` on any runner.
- A Linux x86_64 host with the real SDP (only the stub suite ran on Linux).
- File ownership hand-back on Linux bind mounts (`QNXRUN_OWNER`), stubs only.
