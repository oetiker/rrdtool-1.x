- The Lua binding now builds when the interpreter is named lua5.5 or its
  headers are found through pkg-config. A system include path no longer
  changes the Lua module installation directory. @somethingwithproof
- The standalone Ruby binding builds with the installed librrd headers.
  The standalone Perl binding uses the selected PKG_CONFIG executable and
  stops if either flag lookup fails. @somethingwithproof
