- The CI now runs the whole test suite under AddressSanitizer and UBSan,
  and a fuzzing job mutates the seed corpora for two minutes per harness on
  every change and half an hour every night. A sanitizer finding fails the
  job. Only private repositories retain raw fuzz diagnostics. The
  open harness now also runs info, dump, first, last, lastupdate and update
  on every file that opens. @somethingwithproof
- Coverage uploads keep uncovered lines in files measured only by LLVM.
  For files also measured by GCC, LLVM contributes additional hits.
  @somethingwithproof
