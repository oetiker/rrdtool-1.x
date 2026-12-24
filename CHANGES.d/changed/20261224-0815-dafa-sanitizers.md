- The CI now runs the whole test suite under AddressSanitizer and UBSan,
  and a fuzzing job mutates the seed corpora for two minutes per harness on
  every change and half an hour every night. A sanitizer finding fails the
  job and keeps the log and the reproducing input as a build artifact. The
  open harness now also runs info, dump, first, last, lastupdate and update
  on every file that opens. @somethingwithproof
