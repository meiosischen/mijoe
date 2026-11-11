#!/usr/bin/env python3
"""Run a content-safe large-paste test through the native AppKit session."""
from pathlib import Path
import argparse
import os
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("source",type=Path,help="UTF-8 source payload; contents are never printed")
parser.add_argument("--report",type=Path,default=root/"build/native-gui-tests/large-paste.json")
args=parser.parse_args()
objects=root/"build/macos/app-objects"
output=root/"build/native-gui-tests";output.mkdir(parents=True,exist_ok=True)
sdk=subprocess.check_output(["xcrun","--show-sdk-path"],text=True).strip()
compiler=subprocess.check_output(["xcrun","--find","clang"],text=True).strip()
binary=output/"macos_large_paste_test"
subprocess.run([compiler,"-isysroot",sdk,"-mmacosx-version-min=11.0","-fobjc-arc","-fblocks",
                "-I"+str(root/"macos/gui"),"-I"+str(root/"macos/vendor/libvterm/include"),
                str(root/"tests/macos_large_paste_test.m"),str(objects/"MJEditorSession.o"),
                *map(str,sorted(objects.glob("vterm-*.o"))),"-framework","Cocoa","-o",str(binary)],check=True)
with tempfile.TemporaryDirectory(prefix="large-paste-",dir=output) as directory:
    subprocess.run([str(binary),str(root/"build/macos/MiJoe.app/Contents/Resources/editor/bin/joe"),
                    str(args.source.resolve()),directory,str(args.report.resolve())],check=True,timeout=210,
                   env=dict(os.environ,HOME=directory,MIJOE_CONFIG_HOME=str(Path(directory)/".mj")))
