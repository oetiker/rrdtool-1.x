"""Run rrdtool verify on valid and on damaged RRD files."""
import ctypes
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import unittest


class Header(ctypes.Structure):
    _fields_ = [("cookie", ctypes.c_char * 4),
                ("version", ctypes.c_char * 5),
                ("float_cookie", ctypes.c_double),
                ("ds_cnt", ctypes.c_ulong), ("rra_cnt", ctypes.c_ulong),
                ("pdp_step", ctypes.c_ulong), ("par", ctypes.c_double * 10)]


class Source(ctypes.Structure):
    _fields_ = [("name", ctypes.c_char * 20), ("type", ctypes.c_char * 20),
                ("par", ctypes.c_double * 10)]


class Archive(ctypes.Structure):
    _fields_ = [("cf", ctypes.c_char * 20), ("rows", ctypes.c_ulong),
                ("pdps", ctypes.c_ulong), ("par", ctypes.c_double * 10)]


LP64 = ctypes.sizeof(ctypes.c_ulong) == 8 and not os.environ.get("MSYSTEM")


class VerifyTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.directory = Path(self.tmp.name)
        self.binary = os.environ["RRDTOOL_BIN"]
        self.env = dict(os.environ)
        self.env.pop("RRDCACHED_ADDRESS", None)
        self.env["LC_ALL"] = "C"
        self.run_cli("create", "data.rrd", "--start", "1000000000",
                     "--step", "60", "DS:a:GAUGE:120:U:U",
                     "DS:b:GAUGE:120:U:U", "RRA:AVERAGE:0.5:1:8")
        self.run_cli("update", "data.rrd", "1000000060:12:U",
                     "1000000120:24:6", "1000000180:36:9")

    def run_raw(self, *args, stdin=b""):
        return subprocess.run([self.binary, *args], cwd=self.directory,
                              env=self.env, input=stdin,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    def run_cli(self, *args):
        result = self.run_raw(*args)
        self.assertEqual(result.returncode, 0,
                         (args, result.stdout, result.stderr))
        return result.stdout.decode()

    def header_size(self, name):
        return int(re.search(r"header_size = (\d+)",
                             self.run_cli("info", name)).group(1))

    def codes(self, name):
        """The problem codes verify prints for name, which is not valid."""
        result = self.run_raw("verify", "--diagnose-unknown", name)
        self.assertEqual(result.returncode, 1, result.stdout)
        lines = result.stdout.decode().splitlines()
        errors = result.stderr.decode().splitlines()
        self.assertEqual(len(errors), 1)
        if not lines:
            # rrd_open refused the file; info has to give the same reason
            info = self.run_raw("info", name)
            self.assertEqual(info.returncode, 1)
            self.assertEqual(info.stderr, result.stderr)
            return ["open"]
        prefix = "'%s': " % name
        for line in lines:
            self.assertTrue(line.startswith(prefix), line)
        self.assertEqual(errors[0], "ERROR: '%s' is not a valid RRD: %d problem%s found"
                         % (name, len(lines), "" if len(lines) == 1 else "s"))
        return [line[len(prefix):].split(":")[0] for line in lines]

    def damage(self, original, offset, value):
        damaged = bytearray(original)
        damaged[offset:offset + len(value)] = value
        (self.directory / "bad.rrd").write_bytes(damaged)
        return self.codes("bad.rrd")

    def test_valid_file_is_only_read(self):
        path = self.directory / "data.rrd"
        before = (hashlib.sha256(path.read_bytes()).digest(), path.stat().st_mtime_ns)
        self.env["RRDCACHED_ADDRESS"] = "unix:/nonexistent/rrdcached.sock"
        self.assertEqual(self.run_cli("verify", "data.rrd"), "'data.rrd': OK\n")
        self.assertEqual(self.run_cli("verify", "--", "data.rrd"), "'data.rrd': OK\n")
        self.assertIn("historical causes",
                      self.run_cli("verify", "--diagnose-unknown", "data.rrd"))
        self.assertEqual(before, (hashlib.sha256(path.read_bytes()).digest(),
                                  path.stat().st_mtime_ns))

    def test_help(self):
        self.assertIn("--diagnose-unknown", self.run_cli("help", "verify"))
        self.assertIn("verify", self.run_cli("help"))

    def test_unknown_counts(self):
        header = self.header_size("data.rrd")
        path = self.directory / "data.rrd"
        content = bytearray(path.read_bytes())
        values = [float("nan"), float("inf"), 3.5, float("-inf")] * 4
        content[header:] = struct.pack("=16d", *values)
        path.write_bytes(content)
        output = self.run_cli("verify", "--diagnose-unknown", "data.rrd")
        self.assertIn("DS a: last input '36', current PDP unknown seconds 0, "
                      "heartbeat 120, minimum NaN, maximum NaN\n", output)
        self.assertIn("RRA 0 (AVERAGE), DS a: 4 known, 4 UNKNOWN, 0 infinite, "
                      "current CDP unknown PDPs 0, xff 5.0000000000e-01\n", output)
        self.assertIn("RRA 0 (AVERAGE), DS b: 0 known, 0 UNKNOWN, 8 infinite", output)
        self.assertTrue(output.endswith("'data.rrd': OK\n"))

    def test_chunk_boundaries(self):
        self.run_cli("create", "wide.rrd", "--start", "1000000000", "--step", "60",
                     "DS:a:GAUGE:120:U:U", "DS:b:GAUGE:120:U:U", "DS:c:GAUGE:120:U:U",
                     "RRA:AVERAGE:0.5:1:1000", "RRA:MAX:0.5:2:600")
        header = self.header_size("wide.rrd")
        path = self.directory / "wide.rrd"
        content = bytearray(path.read_bytes())
        content[header:] = struct.pack("=4800d", *([3.5, float("nan"), float("inf")] * 1600))
        path.write_bytes(content)
        output = self.run_cli("verify", "--diagnose-unknown", "wide.rrd")
        for name, rows in (("RRA 0 (AVERAGE)", 1000), ("RRA 1 (MAX)", 600)):
            self.assertIn("%s, DS a: %d known, 0 UNKNOWN, 0 infinite" % (name, rows), output)
            self.assertIn("%s, DS b: 0 known, %d UNKNOWN, 0 infinite" % (name, rows), output)
            self.assertIn("%s, DS c: 0 known, 0 UNKNOWN, %d infinite" % (name, rows), output)

    def test_usage_and_open_errors(self):
        for args in (("--bad", "data.rrd"), ("data.rrd", "extra.rrd"), ("--",),
                     ("data.rrd", "--bad"), ("--json", "data.rrd")):
            result = self.run_raw("verify", *args)
            self.assertEqual((result.returncode, result.stdout), (1, b""), args)
            self.assertTrue(result.stderr.startswith(b"ERROR: usage: rrdtool verify"),
                            result.stderr)
        for name in ("missing.rrd", "%s%n.rrd"):
            result = self.run_raw("verify", name)
            self.assertEqual((result.returncode, result.stdout), (1, b""))
            self.assertTrue(result.stderr.startswith(b"ERROR: "), result.stderr)
            self.assertIn(name.encode(), result.stderr)

    def test_remote_protocol(self):
        # every command ends with one OK or ERROR line and no other line
        # may look like one
        names = ["OK.rrd", "ERROR.rrd", "bad.rrd"]
        good = (self.directory / "data.rrd").read_bytes()
        for name in names:
            (self.directory / name).write_bytes(good)
        (self.directory / "bad.rrd").write_bytes(good + b"trailer")
        commands = ["verify OK.rrd", "verify --diagnose-unknown ERROR.rrd",
                    "verify bad.rrd", "verify missing.rrd", "verify --bad data.rrd",
                    "last data.rrd"]
        result = self.run_raw("-", stdin="".join(c + "\n" for c in commands).encode())
        self.assertEqual((result.returncode, result.stderr), (0, b""))
        ends = [line.split(":")[0].split(" ")[0]
                for line in result.stdout.decode().splitlines()
                if re.match("OK|ERROR", line)]
        self.assertEqual(ends, ["OK", "OK", "ERROR", "ERROR", "ERROR", "OK"])

    @unittest.skipUnless(LP64, "LP64 header mutations")
    def test_file_text_cannot_fake_a_protocol_line(self):
        original = (self.directory / "data.rrd").read_bytes()
        live = (ctypes.sizeof(Header) + 2 * ctypes.sizeof(Source)
                + ctypes.sizeof(Archive))
        damaged = bytearray(original)
        damaged[live + 16:live + 26] = b"1\nERROR: x"
        (self.directory / "text.rrd").write_bytes(damaged)
        output = self.run_cli("verify", "--diagnose-unknown", "text.rrd")
        self.assertIn(r"last input '1\x0aERROR: x", output)
        self.assertNotIn("\nERROR", output)

    def test_every_kind_of_rrd_is_valid(self):
        self.run_cli("create", "compute.rrd", "--start", "1000000000", "--step", "60",
                     "DS:a:GAUGE:120:U:U", "DS:b:COMPUTE:a,2,*", "DS:c:DCOUNTER:120:0:U",
                     "RRA:AVERAGE:0.5:1:8", "RRA:LAST:0:2:8")
        self.run_cli("verify", "--diagnose-unknown", "compute.rrd")
        for cf in ("HWPREDICT", "MHWPREDICT"):
            self.run_cli("create", "hw.rrd", "--start", "1000000000", "--step", "60",
                         "DS:a:GAUGE:120:U:U", "RRA:AVERAGE:0.5:1:8",
                         "RRA:%s:20:0.1:0.0035:10" % cf)
            self.run_cli("verify", "--diagnose-unknown", "hw.rrd")
        # an explicit smoothing window makes this a version 4 file
        self.run_cli("create", "hw4.rrd", "--start", "1000000000", "--step", "60",
                     "DS:a:GAUGE:120:U:U", "RRA:HWPREDICT:20:0.1:0.0035:10:2",
                     "RRA:SEASONAL:10:0.1:1:smoothing-window=0.1",
                     "RRA:DEVSEASONAL:10:0.1:1", "RRA:DEVPREDICT:20:3",
                     "RRA:FAILURES:20:7:9:3")
        self.run_cli("verify", "--diagnose-unknown", "hw4.rrd")

    @unittest.skipUnless(LP64, "LP64 header mutations")
    def test_compute_damage(self):
        self.run_cli("create", "compute.rrd", "--start", "1000000000", "--step", "60",
                     "DS:a:GAUGE:120:U:U", "DS:b:COMPUTE:a,2,*", "RRA:AVERAGE:0.5:1:8")
        original = (self.directory / "compute.rrd").read_bytes()
        program = ctypes.sizeof(Header) + ctypes.sizeof(Source) + Source.par.offset
        # Compact RPN nodes contain a signed char operator and a short operand.
        for node, code in ((struct.pack("=bxh", 32, 0), "compute_program"),   # empty
                           (struct.pack("=bxh", 127, 0), "compute_program"),  # unknown
                           (struct.pack("=bxh", -1, 0), "compute_program"),
                           (struct.pack("=bxh", 7, 0), "compute_program"),    # TIME
                           (struct.pack("=bxh", 1, 9), "compute_reference"),
                           (struct.pack("=bxh", 1, 1), "compute_reference"),  # itself
                           (struct.pack("=bxh", 1, -1), "compute_reference"),
                           (struct.pack("=bxh", 0, 1) * 20, "compute_program")):  # no end
            with self.subTest(node=node):
                # a later rrd_open may refuse the program itself
                self.assertIn(self.damage(original, program, node), ([code], ["open"]))

    @unittest.skipUnless(LP64, "LP64 header mutations")
    def test_holt_winters_damage(self):
        self.run_cli("create", "hw.rrd", "--start", "1000000000", "--step", "60",
                     "DS:a:GAUGE:120:U:U", "RRA:MHWPREDICT:20:0.1:0.0035:10")
        original = (self.directory / "hw.rrd").read_bytes()
        first = ctypes.sizeof(Header) + ctypes.sizeof(Source) + Archive.par.offset
        second = first + ctypes.sizeof(Archive)
        for offset, value, code in (
                (first + 8, struct.pack("=d", -1), "hw_parameters"),
                (first + 16, struct.pack("=d", 2), "hw_parameters"),
                (first + 24, struct.pack("=Q", 999), "hw_dependency"),
                (first + 24, struct.pack("=Q", 0), "hw_dependency"),
                (second + 8, struct.pack("=d", -1), "hw_parameters")):
            with self.subTest(offset=offset, value=value):
                self.assertEqual(self.damage(original, offset, value), [code])

    @unittest.skipUnless(LP64, "LP64 header mutations")
    def test_damaged_headers(self):
        original = (self.directory / "data.rrd").read_bytes()
        ds = ctypes.sizeof(Header)
        rra = ds + 2 * ctypes.sizeof(Source)
        header_size = self.header_size("data.rrd")
        live = rra + ctypes.sizeof(Archive)
        prep = live + 16
        cases = [
            (0, b"BAD!", "open"),
            (Header.version.offset, b"12345", "open"),
            (Header.version.offset, b"9999\0", "open"),
            (Header.version.offset, b"%s%n\0", "version"),
            (Header.version.offset, b"000x\0", "version"),
            (Header.version.offset, b"0003x", "version"),
            (Header.pdp_step.offset, struct.pack("=Q", 0), "open"),
            (Header.ds_cnt.offset, struct.pack("=Q", 2**63), "open"),
            (ds, b"x" * 20, "ds_name"), (ds, b"?\0", "ds_name"), (ds, b"\0", "ds_name"),
            (ds + Source.type.offset, b"X\0", "ds_type"),
            (ds + Source.type.offset, b"X" * 20, "ds_type"),
            (ds + ctypes.sizeof(Source), b"a\0", "duplicate_ds"),
            (ds + Source.par.offset + 8, struct.pack("=2d", 10, 1), "ds_range"),
            (live, struct.pack("=q", -1), "last_update"),
            (live + 8, struct.pack("=q", 1000000), "last_update"),
            (live + 8, struct.pack("=q", -1), "last_update"),
            (prep, b"X" * 30, "last_input"),
            (prep + 32, struct.pack("=Q", 61), "unknown_seconds"),
            (header_size - 8, struct.pack("=Q", 8), "rra_pointer"),
            (rra, b"INVALID\0", "rra_type"), (rra, b"X" * 20, "rra_type"),
            (rra + Archive.rows.offset, struct.pack("=Q", 0), "open"),
            (rra + Archive.pdps.offset, struct.pack("=Q", 0), "open"),
            (rra + Archive.pdps.offset, struct.pack("=Q", 2**63), "rra_span"),
            (rra + Archive.pdps.offset, struct.pack("=Q", (2**63 - 1) // 60), "rra_span"),
            (rra + Archive.par.offset, struct.pack("=d", 1.0), "rra_xff"),
            (rra + Archive.par.offset, struct.pack("=d", float("nan")), "rra_xff")]
        for offset, value, code in cases:
            with self.subTest(offset=offset, value=value):
                codes = self.damage(original, offset, value)
                # a later rrd_open may refuse more than it does now
                self.assertTrue(codes == ["open"] or code in codes, (codes, code))
        for damaged, code in ((original[:20], "open"), (original[:-8], "open"),
                              (original + b"trailer", "file_size")):
            (self.directory / "bad.rrd").write_bytes(damaged)
            self.assertEqual(self.codes("bad.rrd"), [code])
        # all problems are reported, not only the first
        damaged = bytearray(original)
        damaged[ds:ds + 2] = b"?\0"
        damaged[rra + Archive.par.offset:rra + Archive.par.offset + 8] = struct.pack("=d", 1)
        (self.directory / "bad.rrd").write_bytes(damaged)
        self.assertEqual(self.codes("bad.rrd"), ["ds_name", "rra_xff"])


if __name__ == "__main__":
    unittest.main()
