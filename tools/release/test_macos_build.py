"""Run the macOS build script's dependency gate without compiling or packaging."""
import os
from pathlib import Path
import shutil
import subprocess

import pytest

ROOT = Path(__file__).resolve().parents[2]
SYSTEM_DEPS = [
    "/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit",
    "/usr/lib/libc++.1.dylib",
    "/usr/lib/libSystem.B.dylib",
    "/usr/lib/libobjc.A.dylib",
]


@pytest.mark.parametrize("change", ["none", "reordered", "homebrew", "missing_objc"])
def test_build_checks_the_exact_system_dependencies_before_packaging(tmp_path, change):
    repo = tmp_path / "repo"
    script = repo / "tools/release/build_macos.sh"
    script.parent.mkdir(parents=True)
    shutil.copy2(ROOT / "tools/release/build_macos.sh", script)
    library = repo / "godot/bin/openbfme.macos.template_debug.arm64.dylib"
    library.parent.mkdir(parents=True)
    tools = tmp_path / "bin"
    tools.mkdir()
    deps = list(SYSTEM_DEPS)
    if change == "reordered":
        deps.reverse()
    elif change == "homebrew":
        deps.append("/opt/homebrew/lib/libunexpected.dylib")
    elif change == "missing_objc":
        deps.remove("/usr/lib/libobjc.A.dylib")
    inventory = tmp_path / "otool.txt"
    inventory.write_text("library:\n\t@rpath/library (compatibility version 0.0.0)\n" +
                         "".join(f"\t{dep} (compatibility version 1.0.0)\n" for dep in deps))
    marker = tmp_path / "packaged.txt"
    commands = {
        "uname": 'if [ "$1" = -s ]; then echo Darwin; else echo arm64; fi',
        "git": "exit 0",
        "ninja": "exit 0",
        "cmake": f'touch "{library}"',
        "xcrun": ('case "$1" in\n'
                  'lipo) echo arm64;;\n'
                  'nm) echo "00000000 T _openbfme_library_init";;\n'
                  f'otool) cat "{inventory}";;\nesac'),
        "python3": f'printf "%s\\n" "$@" > "{marker}"',
    }
    for name, body in commands.items():
        tool = tools / name
        tool.write_text("#!/bin/sh\n" + body + "\n")
        tool.chmod(0o755)
    result = subprocess.run(["bash", str(script)], capture_output=True, text=True,
                            env={**os.environ, "PATH": f"{tools}{os.pathsep}{os.environ['PATH']}", "JOBS": "1"})
    if change in ("none", "reordered"):
        assert result.returncode == 0, result.stdout + result.stderr
        assert marker.read_text().splitlines()[-1].endswith("/OpenBFME.app")
    else:
        assert result.returncode == 1
        assert "unexpected macOS dependencies" in result.stderr
        assert not marker.exists()
