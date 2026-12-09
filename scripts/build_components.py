# Builds the SolidJS components (web/solid) into web/js/solid_components.js
# before EspWebUI's library script combines web/js/*.js into user.js.
# Requires Node.js 20.19+ or 22.12+ with npm. Nothing is rebuilt if unchanged.
Import("env")
from pathlib import Path
import shutil
import subprocess
import sys

project = Path(env.subst("$PROJECT_DIR"))
solid = project / "web" / "solid"
output = project / "web" / "js" / "solid_components.js"
lock = solid / "package-lock.json"
installed = solid / "node_modules" / ".package-lock.json"  # written by npm


def newest(paths):
    return max(path.stat().st_mtime for path in paths)


def npm(*args):
    executable = shutil.which("npm")
    if executable is None:
        sys.exit("npm not found: Node.js is required to build the WebUI components (web/solid), see .github/BUILDING.md")
    print("WebUI components: npm " + " ".join(args))
    if subprocess.run([executable, *args], cwd=solid).returncode:
        sys.exit("WebUI components: npm " + " ".join(args) + " failed")


if not installed.exists() or installed.stat().st_mtime < lock.stat().st_mtime:
    npm("ci", "--no-audit", "--no-fund")

sources = [solid / "package.json", lock, solid / "vite.config.js", *(solid / "src").rglob("*")]
if not output.exists() or output.stat().st_mtime < newest(sources + [installed]):
    npm("run", "build")
