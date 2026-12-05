import sys
import xml.etree.ElementTree as ET
from html import escape
from pathlib import Path


def render_summary(reports):
    counts = dict.fromkeys(("passed", "failed", "skipped"), 0)
    icons = {"passed": "✅", "failed": "❌", "skipped": "⏭️"}
    results = []
    for report in reports:
        for case in ET.parse(report).iter("testcase"):
            if case.find("failure") is not None or case.find("error") is not None:
                status = "failed"
            elif case.find("skipped") is not None:
                status = "skipped"
            else:
                status = "passed"
            counts[status] += 1
            label = escape(
                f"{icons[status]} {case.get('name', 'Unnamed test')} · "
                f"{float(case.get('time', '0')):.3g} s"
            )
            details = []
            for node in case:
                if node.tag in ("failure", "error", "skipped", "system-out", "system-err"):
                    for text in (node.get("message", ""), node.text or ""):
                        if text.strip():
                            details.append(text.strip())
            if details:
                output = escape("\n\n".join(details), quote=False)
                results.append(
                    f"<details>\n<summary>{label}</summary>\n\n"
                    f"<pre>{output}</pre>\n\n</details>"
                )
            else:
                results.append(f"<p>{label}</p>")
    totals = " · ".join(f"{icons[status]} **{count} {status}**" for status, count in counts.items())
    return "\n\n".join(("### Test results", totals, *results)) + "\n"


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    print(render_summary(sorted(Path(sys.argv[1]).rglob("junit.xml"))), end="")
