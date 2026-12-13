"""Small independent trees exercise the production parser and graph without editing the checkout."""

from contextlib import redirect_stdout, redirect_stderr
from io import StringIO
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import validate as v

POLICY_IDS = v.EXPECTED["013.1"]
ENFORCEMENT_IDS = v.EXPECTED["013.2"]
AUDIT_IDS = v.EXPECTED["013.3"]
SECURITY_IDS = v.EXPECTED["DD006"]


class MeasurementTests(unittest.TestCase):
    @staticmethod
    def rules(path, *rows):
        with TemporaryDirectory() as temp:
            file = Path(temp) / path
            file.parent.mkdir(parents=True)
            file.write_text("\n".join(rows), encoding="utf-8")
            audit = v.Audit(Path(temp))
            audit.scan()
            return {d["rule"] for d in audit.diagnostics}

    def test_empty_and_malformed(self):
        for path, header in v.MEASUREMENTS.items():
            with self.subTest(path=path):
                self.assertIn("csv-header", self.rules(path, ""))
                self.assertIn("csv-header", self.rules(path, header + ",extra"))
                self.assertIn("csv-empty", self.rules(path, header))
                self.assertIn("csv-width", self.rules(path, header, "short,row"))
                self.assertIn("csv-format", self.rules(path, header, '"unterminated'))

    def test_historical_keys(self):
        for path, stage, names, values in [
            (v.NATIVE, "010", "read_os read_cpu read_memory read_uptime read_hostname read_info",
             "1,0.5"),
            (v.SIZES, "009", "OsInfo CpuInfo MemoryInfo SystemInfo Result<SystemInfo>", "24"),
        ]:
            with self.subTest(path=path):
                header = v.MEASUREMENTS[path]
                rows = [f"{stage},{os},{mode},{name},{values}"
                        for os in ("windows", "fedora") for mode in ("Debug", "Release")
                        for name in names.split()]
                future = rows[0].replace(stage, "future", 1)
                self.assertFalse(self.rules(path, header, *rows, future))
                self.assertEqual(self.rules(path, header, *rows[:-1]), {"csv-coverage"})
                rows[-1] = rows[0].rsplit(",", 1)[0] + ",42"
                self.assertEqual(self.rules(path, header, *rows), {"csv-coverage", "csv-duplicate"})

    def test_invalid_values(self):
        for path, row in [
            (v.SIZES, "new,windows,Debug,OsInfo,0"),
            (v.NATIVE, "new,fedora,Debug,read_cpu,-1,1.5"),
            (v.NATIVE, "new,fedora,Debug,read_cpu,1,nan"),
            (v.REGISTRY, "new,windows,Debug,1,warm,0,1.5,0"),
            (v.REGISTRY, "new,windows,Debug,1,warm,1,-1,0"),
            (v.REGISTRY, "new,windows,Debug,1,warm,1,inf,0"),
            (v.REGISTRY, "new,windows,Debug,,warm,1,0,0"),
            (v.REGISTRY, "new,windows,Debug,1,warm,1,0,-1"),
        ]:
            with self.subTest(row=row):
                self.assertIn("csv-value", self.rules(path, v.MEASUREMENTS[path], row))

    def test_registry_counts_and_scale(self):
        rows = [v.MEASUREMENTS[v.REGISTRY], "new,fedora,Release,,control,10,0,1",
                "new,fedora,Release,0,construct,50,1.0,0",
                "new,fedora,Release,4096,construct,5,1.38e+06,35"]
        self.assertFalse(self.rules(v.REGISTRY, *rows))
        self.assertEqual(self.rules(v.REGISTRY, *rows, "new,fedora,Release,4096,construct,6,2,0"),
                         {"csv-duplicate"})


class AggregateTests(unittest.TestCase):
    def setUp(self):
        self.rows = json.loads((v.ROOT / v.HISTORY).read_text(encoding="utf-8"))

    def issues(self, rows, wrong_revision=None):
        audit = v.Audit(v.ROOT)
        for row in self.rows:
            key = "M0" if row["pr"] == 13 else "task-" + row["task"]
            audit.nodes[key] = dict(
                revision="invalid" if wrong_revision == row["pr"] else row["sha"])
        with patch.object(audit, "data", return_value=rows):
            audit.history()
        return [item["rule"] for item in audit.diagnostics]

    def test_summaries(self):
        self.assertEqual(self.issues(self.rows), ["history-gap"])
        for pr in (9, 10, 11, 12, 13):
            row = next(r for r in self.rows if r["pr"] == pr)
            rest = [r for r in self.rows if r is not row]
            self.assertIn("history", self.issues(rest))
            self.assertIn("history", self.issues(self.rows + [row]))
            self.assertIn("history", self.issues(rest + [dict(row, documentation={})]))
            self.assertIn("revision", self.issues(self.rows, pr))

    def test_repeated_job(self):
        for row in self.rows:
            if row["pr"] not in (9, 10, 11, 12, 13):
                continue
            for job in (row["documentation"], row["jobs"][0]):
                duplicate = dict(self.rows[0]["jobs"][0], id=job["id"])
                extra = dict(self.rows[0], pr=14, jobs=[duplicate])
                self.assertIn("history", self.issues(self.rows + [extra]))


class DocumentationTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / "tree"
        self.root.mkdir()
        self.path = "docs/nested/design.md"
        self.page = """# C++ API!
## Retry?
## Retry?
<a id="dd001-a1"></a>
### DD001-A1 · First
[exercise](../../suite.cpp) · `exercise`
[proof](../../README.md)

[again](#dd001-a1) [repeated](#dd001-a1) [second](#retry-1)
[heading](#c-api) ![fixture](../asset%20name.svg)
`[fake](missing.md)`
~~~~md
[not a link](bad)
### DD001-A2 · Sample
~~~~
<a id="dd001-a2"></a>
### DD001-A2 · Second
[exercise](../../suite.cpp) · `exercise`
[proof](../../README.md) [first](#dd001-a1)
"""
        self.put(self.path, self.page)
        self.put("docs/asset name.svg", "<svg/>")
        self.put("suite.cpp", "void exercise() {}")
        self.put("README.md", "[Design](" + self.path + ")")
        self.put(v.SCHEMA, (v.ROOT / v.SCHEMA).read_text(encoding="utf-8"))
        self.nodes = [
            dict(id="DD001", title="Example", kind="design", target=self.path,
                 provenance="fixture", scope="test", introduced_in=["task"], depends_on=["root"]),
            dict(id="task", title="Task", kind="task", target="README.md"),
            dict(id="root", title="Home", kind="document", target="README.md"),
            dict(id="proof", title="Observation", kind="evidence", target="README.md"),
            dict(id="suite", title="Suite", kind="test", target="suite.cpp"),
        ]
        for key in ["DD001-A1", "DD001-A2"]:
            self.nodes.append(dict(id=key, title="Example", target=self.path + "#" + key.lower(),
                                   kind="decision", cycle="DD001", decision="accepted",
                                   defined_by=["DD001"], related_to=["root"],
                                   evidence=["proof"], cases={"suite": ["exercise"]}))
        self.first, self.second = self.nodes[-2:]
        for mock in (patch.object(v, "REQUIRED", {"root"}),
                     patch.object(v, "EXPECTED", {"DD001": {"DD001-A1", "DD001-A2"}}),
                     patch.object(v.Audit, "history", lambda self: None)):
            mock.start()
            self.addCleanup(mock.stop)

    def put(self, path, text):
        file = self.root / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(text, encoding="utf-8")

    def audit(self, lookup=None):
        self.put(v.INDEX, json.dumps(dict(version=1, nodes=self.nodes)))
        return v.Audit(self.root).run(lookup)

    def expect(self, rule):
        self.assertIn(rule, [d["rule"] for d in self.audit()["diagnostics"]])

    def security_cycle(self):
        keys = [f"DD006-{group}{n}"
                for group, count in zip("ABCDEFGH", (8, 11, 12, 12, 16, 16, 16, 18))
                for n in range(1, count + 1)]
        path = "docs/design/DD006.md"
        self.nodes.append(dict(self.nodes[0], id="DD006", target=path))
        entries = []
        for key in keys:
            self.nodes.append(dict(self.first, id=key, cycle="DD006", defined_by=["DD006"],
                                   target=path + "#" + key.lower()))
            entries.append(f'<a id="{key.lower()}"></a>\n### {key} · Test\n'
                           '[proof](../../README.md) [exercise](../../suite.cpp) `exercise`')
        self.put(path, "\n".join(entries))
        self.put("README.md", "[Design](" + self.path + ") [Security](" + path + ")")
        v.EXPECTED["DD006"] = SECURITY_IDS

    def policy_cycle(self, cycle="013.1", count_b=8, expected=POLICY_IDS, count_a=10):
        path = f"docs/design/{cycle}.md"
        self.nodes.append(dict(self.nodes[0], id=cycle, target=path))
        entries = []
        for group, count in (("A", count_a), ("B", count_b)):
            for n in range(1, count + 1):
                key = f"{cycle}-{group}{n}"
                self.nodes.append(dict(self.first, id=key, cycle=cycle, defined_by=[cycle],
                                       target=path + "#" + key.lower()))
                entries.append(f'<a id="{key.lower()}"></a>\n### {key} · Policy\n'
                               '[proof](../../README.md) [exercise](../../suite.cpp) `exercise`')
        self.put(path, "\n".join(entries))
        self.put("README.md", "[Design](" + self.path + ") [Policy](" + path + ")")
        v.EXPECTED[cycle] = expected
        return path, entries

    def test_audit_manifest(self):
        path, entries = self.policy_cycle("013.3", 12, AUDIT_IDS, 12)
        report = self.audit("013.3-B12")
        self.assertEqual(report["totals"]["errors"], 0, report)
        self.assertEqual(report["cycles"]["013.3"]["defined"], 24)
        self.put(path, "\n".join(entries[1:]))
        self.expect("manifest")

    def test_enforcement_manifest(self):
        path, entries = self.policy_cycle("013.2", 7, ENFORCEMENT_IDS)
        report = self.audit("013.2-B7")
        self.assertEqual(report["totals"]["errors"], 0, report)
        self.assertEqual(report["cycles"]["013.2"]["defined"], 17)
        self.put(path, "\n".join(entries[:-1]))
        self.expect("manifest")
        self.put(path, "\n".join(entries + [entries[-1].replace("B7", "B8")]))
        self.expect("manifest")
        self.put(path, "\n".join(entries + [entries[-1]]))
        self.expect("multiplicity")

    def test_enforcement_trace(self):
        path, entries = self.policy_cycle("013.2", 7, ENFORCEMENT_IDS)
        self.put(path, "\n".join(entries).replace("013.2-b7", "013.2-b8"))
        self.expect("identity")
        self.put(path, "\n".join(entries))
        self.nodes[-1]["related_to"] = ["DD001-A1"]
        self.expect("trace")

    def test_policy_definitions(self):
        path, entries = self.policy_cycle()
        report = self.audit("013.1-B8")
        self.assertEqual(report["totals"]["errors"], 0, report)
        self.assertEqual(report["cycles"]["013.1"]["defined"], 18)
        self.put(path, "\n".join(entries[:-1]))
        self.expect("manifest")
        self.put(path, "\n".join(entries + [entries[-1].replace("B8", "B9")]))
        self.expect("manifest")
        self.put(path, "\n".join(entries + [entries[-1]]))
        self.expect("multiplicity")

    def test_policy_index(self):
        self.policy_cycle()
        last = self.nodes.pop()
        self.expect("manifest")
        self.nodes.extend([last, dict(last, id="013.1-A11")])
        self.expect("manifest")
        self.nodes[-1] = last
        self.expect("duplicate-id")
        self.nodes.pop()
        last["related_to"] = ["DD001-A1"]
        self.expect("trace")

    def test_security_trace(self):
        self.security_cycle()
        report = self.audit("DD006-H18")
        self.assertEqual(report["totals"]["errors"], 0, report)
        self.assertEqual(report["cycles"]["DD006"]["defined"], 109)
        self.assertIn("proof", [edge["id"] for edge in report["lookup"]["forward"]])

    def test_security_missing_trace(self):
        self.security_cycle()
        self.nodes[-1]["related_to"] = ["DD001-A1"]
        self.expect("trace")

    def test_security_missing(self):
        self.security_cycle()
        self.nodes.pop()
        self.expect("manifest")

    def test_security_extra(self):
        self.security_cycle()
        self.nodes.append(dict(self.nodes[-1], id="DD006-A9"))
        self.expect("manifest")

    def test_security_duplicate(self):
        self.security_cycle()
        self.nodes.append(self.nodes[-1].copy())
        self.expect("duplicate-id")

    def test_round_trip(self):
        report = self.audit("DD001-A1")
        self.assertEqual(report["totals"]["errors"], 0, report)
        self.assertIn("suite", [r["id"] for r in report["lookup"]["forward"]])
        reverse = self.audit("suite")["lookup"]["reverse"]
        self.assertIn("DD001-A1", [r["id"] for r in reverse])

    def test_broken_inverse(self):
        original = v.parse_graph

        def broken(nodes):
            forward, reverse = original(nodes)
            reverse["suite"].clear()
            return forward, reverse

        with patch.object(v, "parse_graph", broken):
            self.expect("inverse")

    def test_manifest_constant_count(self):
        self.second.update(id="DD001-A3", target=self.path + "#dd001-a3")
        self.put(self.path, self.page.replace("A2", "A3").replace("a2", "a3"))
        self.expect("manifest")

    def test_duplicate_and_case(self):
        self.put(self.path, self.page + "### DD001-A2 · Duplicate\n")
        self.expect("multiplicity")
        self.put(self.path, self.page.replace("DD001-A2", "dd001-A2"))
        self.expect("manifest")
        self.nodes.append(self.first)
        self.expect("duplicate-id")

    def test_swapped(self):
        self.first["target"], self.second["target"] = self.second["target"], self.first["target"]
        self.expect("identity")

    def test_valid_but_wrong_case(self):
        self.put("suite.cpp", "void exercise() {}\nvoid unrelated() {}")
        self.first["cases"]["suite"] = ["unrelated"]
        self.expect("trace")

    def test_wrong_cycle(self):
        self.first.pop("cycle")
        self.expect("identity")
        self.first["cycle"] = "DD002"
        self.expect("identity")

    def test_status(self):
        self.first.update(implementation="planned", availability="supported")
        self.expect("status")
        self.first["decision"] = "maybe"
        self.expect("schema")

    def test_orphan_evidence(self):
        self.nodes.append(dict(id="lost", kind="evidence", title="Lost", target="README.md"))
        self.expect("evidence")
        self.first.pop("evidence")
        self.expect("dimensions")

    def test_cases_and_references(self):
        self.first["cases"] = {"suite": ["missing_case"]}
        self.expect("case")
        self.first["evidence"] = ["suite"]
        self.expect("reference")
        self.first["depends_on"] = ["absent"]
        self.expect("reference")

    def test_cycle_and_deferral(self):
        self.first.pop("cases")
        self.first.update(gap="No client yet", implementation="planned")
        self.second["refines"] = ["DD001-A1"]
        self.assertEqual(self.audit()["totals"]["errors"], 0)
        self.first["supersedes"] = ["DD001-A2"]
        self.second["supersedes"] = ["DD001-A1"]
        self.expect("cycle")

    def test_move_and_alias(self):
        self.first["aliases"] = ["legacy"]
        new = "docs/nested/moved.md"
        (self.root / self.path).rename(self.root / new)
        self.expect("missing-path")
        self.put("README.md", "[Design](" + new + ")")
        for node in self.nodes:
            node["target"] = node["target"].replace(self.path, new)
        report = self.audit("legacy")
        self.assertEqual(report["totals"]["errors"], 0, report)
        self.assertEqual(report["lookup"]["node"]["target"], new + "#dd001-a1")
        self.second["aliases"] = ["legacy"]
        self.expect("duplicate-id")

    def test_bad_paths(self):
        for path in ["../../../outside", "%2e%2e/../../outside", "/absolute",
                     "file:///local", "C:/file", "//share/path", r"..\outside", "%FF", "%00"]:
            with self.subTest(path=path):
                self.put(self.path, self.page + "[bad](" + path + ")")
                self.expect("unsafe-path")
        for target in ["../Asset%20name.svg", "missing.md"]:
            self.put(self.path, self.page + "[bad](" + target + ")")
            self.expect("missing-path")
        self.put(self.path, self.page + "[bad](#retry-2)")
        self.expect("anchor")

    def test_symlink(self):
        outside = self.root.parent / "outside"
        outside.write_text("test", encoding="utf-8")
        try:
            (self.root / "escape").symlink_to(outside)
        except (OSError, NotImplementedError):
            self.skipTest("Symlink creation unavailable")
        self.put("README.md", "[bad](escape)")
        self.expect("unsafe-path")

    def test_fence_and_accessibility(self):
        self.put(self.path, self.page + "```mermaid\nflowchart LR\n```\n![](../asset%20name.svg)")
        self.expect("mermaid")
        self.expect("image")
        self.put(self.path, self.page + "```cpp\n")
        self.expect("fence")

    def test_history_shape(self):
        row = dict(task="future", pr=12, run=555, number=40, sha="a" * 40,
                   tests=["example"], jobs=[dict(id=20, os="linux", preset="debug",
                                                 passed=1, seconds=0.1, times=[0.0])])
        self.assertTrue(v.Audit.valid_run(row))
        row["jobs"][0]["passed"] = 2
        self.assertFalse(v.Audit.valid_run(row))

    def test_missing_file(self):
        self.put(v.INDEX, '{"version": "1", "nodes": []}')
        self.assertIn("schema", [d["rule"] for d in v.Audit(self.root).run()["diagnostics"]])
        self.first.update(target="../outside")
        self.expect("unsafe-path")
        self.nodes[4]["target"] = "missing.cpp"
        self.expect("missing-path")

    def test_encoding_and_missing_index(self):
        (self.root / self.path).write_bytes(b"\xff")
        self.expect("read")
        self.nodes.pop(2)
        self.expect("required")

    def test_duplicate_key(self):
        self.put(v.INDEX, '{"version":1,"version":1,"nodes":[]}')
        self.assertIn("json", [d["rule"] for d in v.Audit(self.root).run()["diagnostics"]])

    def cli(self, *args):
        buf = StringIO()
        with redirect_stdout(buf):
            code = v.main(list(args), self.root)
        return code, buf.getvalue()

    def test_cli_and_warnings(self):
        self.put("README.md", "# Home")
        self.audit()
        code, raw = self.cli("--format", "json")
        self.assertEqual(code, 0)
        self.assertEqual(json.loads(raw)["totals"]["warnings"], 1)
        self.put("README.md", "[missing](bad)")
        code, raw = self.cli("--format", "json")
        human_code, human = self.cli()
        self.assertEqual((code, human_code), (1, 1))
        for d in json.loads(raw)["diagnostics"]:
            self.assertIn("{severity} {rule} {message}".format(**d), human)
        with redirect_stderr(StringIO()), self.assertRaises(SystemExit) as exc:
            self.cli("--format", "unknown")
        self.assertEqual(exc.exception.code, 2)


if __name__ == "__main__":
    unittest.main()
