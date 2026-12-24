# Running and replaying fuzzers

Build with Clang and `./configure --enable-fuzzing --disable-shared` (plus
the optional-feature switches needed on your system), then `make`.
From the build root, run:

```sh
bash fuzz/run.sh fuzz/rrd_open_fuzzer fuzz-state/rrd_open_fuzzer -max_total_time=120
bash fuzz/run.sh fuzz/rrd_restore_fuzzer fuzz-state/rrd_restore_fuzzer -max_total_time=120
```

The runner enables leak detection and aborts on sanitizer errors. Each state
directory holds `run.log` (revision, command, sanitizer options and engine
output), `reproducers/`, and the growing `corpus/`. Existing corpus inputs
survive later runs. Run `bash fuzz/test-run.sh` to check success, sanitizer
failure propagation, reproducer creation and corpus preservation. The leak
probe requires Linux.

The mutation workflow caches the corpus separately for each harness after
successful runs. Checked-in seeds remain the fallback. CI reports failures
without printing the engine output. Raw logs, inputs and profiles can
contain sensitive data. Only private repositories upload these diagnostic
artifacts, with seven days of retention. Keep investigation details in a
private channel. The coverage workflow publishes coverage reports separately.

For a private run, download and extract the matching harness artifact.
Build the recorded revision with the same sanitizer configuration, then
replay an individual input:

```sh
ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:abort_on_error=1:print_stacktrace=1 \
  fuzz/rrd_open_fuzzer -runs=1 path/to/reproducers/crash-HASH
```

Use `rrd_restore_fuzzer` for its artifacts. Engine logs record the random seed
and mutation limits. A failed fuzz run is an outstanding finding even if
other coverage or regression jobs pass.
