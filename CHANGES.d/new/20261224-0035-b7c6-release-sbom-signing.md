- Each Windows release zip contains an SPDX SBOM, also attached to the
  release as `rrdtool-<version>-<arch>_vcpkg.spdx.json`, that lists every
  bundled DLL with its hash and the vcpkg package and version it came
  from. The source tarball and each RPM and DEB get one too
  (`<file>.spdx.json`): the tarball's lists the third-party code it
  carries, a package's lists the distribution packages its binaries load,
  at the versions the release was tested with. All release files and
  SBOMs carry GitHub build provenance, and each zip is attested together
  with its SBOM; `gh attestation verify <file> --repo oetiker/rrdtool-1.x`
  checks a download. @somethingwithproof
- The source tarball is reproducible: rebuilding a release tag the way
  the release workflow does, with the same autotools and gettext, gives
  the same bytes. The release commit and tag are signed with Sigstore
  (gitsign). @somethingwithproof
