# Changelog entries

Describe a change in a new file here, not in `CHANGES`. Pull requests then do
not conflict with each other. The release collects the files into `CHANGES` and
deletes them.

The directory names the kind of change:

- `new/`: a new feature
- `changed/`: a change to existing behaviour
- `fixed/`: a bug fix

The file name is the UTC time, four random hex digits and a topic in lower case,
for example `20261224-0930-3fa9-graph-svg-error.md`. This creates one:

```sh
f=CHANGES.d/fixed/$(date -u +%Y%m%d-%H%M)-$(od -An -N2 -tx1 /dev/urandom | tr -d ' \n')-my-topic.md
mkdir -p "$(dirname "$f")" && ${EDITOR:-vi} "$f"
```

An entry starts with `- `; its other lines are indented by two spaces. A file can
hold several entries.

```
- `rrdtool graph` now fails with "Could not save svg to '...'" when it
  cannot write an SVG file. Before, it exited with status 0. (#123) @your-github-name
```

Write for users of RRDtool: say what they saw and what happens now, in at most
three sentences. End with the issue number, if there is one, and the GitHub name
of the author.

To check the files, run `perl conftools/finalize-changes.pl --check`.
