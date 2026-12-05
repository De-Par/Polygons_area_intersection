import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from summarize_tests import render_summary


class TestSummary(unittest.TestCase):
    def render(self, *reports):
        with tempfile.TemporaryDirectory() as directory:
            paths = []
            for index, xml in enumerate(reports):
                report = Path(directory) / f"{index}.xml"
                report.write_text(xml, encoding="utf-8")
                paths.append(report)
            return render_summary(paths)

    def test_passed_ctest_suite_displays_full_output_without_duplicate_name(self):
        output = "PASS GeometryTests::проверка()\n" * 100
        summary = self.render(
            '<testsuite><testcase name="core.geometry" classname="core.geometry" time="0.125">'
            f"<system-out>{output}</system-out></testcase></testsuite>"
        )
        self.assertIn("✅ **1 passed**", summary)
        self.assertIn("<summary>✅ core.geometry · 0.125 s</summary>", summary)
        self.assertIn(f"<pre>{output.strip()}</pre>", summary)
        self.assertEqual(summary.count("core.geometry"), 1)

    def test_failure_and_error_include_diagnostics_and_captured_streams(self):
        for tag in ("failure", "error"):
            with self.subTest(tag=tag):
                summary = self.render(
                    '<testsuite><testcase name="app.layout">'
                    f'<{tag} message="Failed">Expected 42</{tag}>'
                    "<system-out>FAIL! LayoutTests::allTextFits()</system-out>"
                    "<system-err>font warning</system-err></testcase></testsuite>"
                )
                self.assertIn("❌ **1 failed**", summary)
                for text in ("Failed", "Expected 42", "FAIL! LayoutTests", "font warning"):
                    self.assertIn(text, summary)

    def test_skipped_test_displays_reason(self):
        summary = self.render(
            '<testsuite><testcase name="skip"><skipped message="No display"/>'
            "</testcase></testsuite>"
        )
        self.assertIn("⏭️ **1 skipped**", summary)
        self.assertIn("<pre>No display</pre>", summary)

    def test_test_without_output_has_no_empty_foldout(self):
        summary = self.render(
            '<testsuite><testcase name="quiet"><system-out>  </system-out></testcase></testsuite>'
        )
        self.assertIn("<p>✅ quiet · 0 s</p>", summary)
        self.assertNotIn("<details>", summary)

    def test_names_and_logs_cannot_inject_html(self):
        summary = self.render(
            '<testsuite><testcase name="&lt;b&gt;&amp;name&lt;/b&gt;">'
            "<system-out>&lt;/pre&gt;&lt;script&gt;alert(1)&lt;/script&gt;&amp;"
            "</system-out></testcase></testsuite>"
        )
        self.assertIn("&lt;b&gt;&amp;name&lt;/b&gt;", summary)
        self.assertIn("&lt;/pre&gt;&lt;script&gt;alert(1)&lt;/script&gt;&amp;", summary)
        self.assertNotIn("<script>", summary)

    def test_multiple_reports_and_nested_suites_contribute_to_totals(self):
        summary = self.render(
            '<testsuites><testsuite><testcase name="pass"/></testsuite></testsuites>',
            '<testsuite><testcase name="fail"><failure/></testcase>'
            '<testcase name="skip"><skipped/></testcase></testsuite>',
        )
        for status in ("passed", "failed", "skipped"):
            self.assertIn(f"**1 {status}**", summary)

    def test_empty_report_has_no_foldouts(self):
        summary = self.render("<testsuite/>")
        self.assertIn("**0 passed**", summary)
        self.assertNotIn("<details>", summary)

    def test_cli_writes_utf8_summary_from_nested_artifact_directories(self):
        with tempfile.TemporaryDirectory() as directory:
            report = Path(directory) / "windows-x64" / "tests" / "Debug" / "junit.xml"
            report.parent.mkdir(parents=True)
            report.write_text(
                '<testsuite><testcase name="проверка"><system-out>PASS ✓</system-out>'
                "</testcase></testsuite>",
                encoding="utf-8",
            )
            result = subprocess.run(
                [sys.executable, str(Path(__file__).with_name("summarize_tests.py")), directory],
                env={**os.environ, "PYTHONIOENCODING": "ascii"},
                capture_output=True,
                check=True,
            )
            summary = result.stdout.decode("utf-8")
            self.assertIn("✅ проверка", summary)
            self.assertIn("<pre>PASS ✓</pre>", summary)


if __name__ == "__main__":
    unittest.main()
