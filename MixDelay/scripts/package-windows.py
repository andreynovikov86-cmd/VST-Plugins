"""Package the verified x64 VST3, standalone and corresponding offline sources."""
import hashlib
import shutil
import stat
import struct
import sys
import zipfile
from pathlib import Path

project = Path(__file__).resolve().parents[1]
juce_archive, output = (Path(arg).resolve() for arg in sys.argv[1:])
version = "0.1.2"
revision = (project / "REVISION").read_text().strip()
name = f"MixDelay-{version}-{revision}-Windows-x64"
build = project / "build" / "MixDelay_artefacts" / "Release"
stage = output / name

def verify_x64(file, *, dll):
    with file.open("rb") as stream:
        assert stream.read(2) == b"MZ", file
        stream.seek(0x3c)
        pe_offset, = struct.unpack("<I", stream.read(4))
        stream.seek(pe_offset)
        assert stream.read(4) == b"PE\0\0", file
        machine, _, _, _, _, _, flags = struct.unpack("<HHIIIHH", stream.read(20))
        assert machine == 0x8664 and bool(flags & 0x2000) == dll, file

bundle = build / "VST3" / "MixDelay.vst3"
verify_x64(bundle / "Contents" / "x86_64-win" / "MixDelay.vst3", dll=True)
verify_x64(build / "Standalone" / "MixDelay.exe", dll=False)

output.mkdir(parents=True, exist_ok=True)
stage.mkdir()
shutil.copytree(bundle, stage / "VST3" / bundle.name)
(stage / "Standalone").mkdir()
shutil.copy2(build / "Standalone" / "MixDelay.exe", stage / "Standalone")
for file in ("README.md", "README_RU.md", "LICENSE.txt"):
    shutil.copy2(project / file, stage)

source = stage / "Source" / "MixDelay"
source.mkdir(parents=True)
for path in ("Source", "Tests", "ValidationHost", "cmake", "scripts", "docs", "third_party"):
    shutil.copytree(project / path, source / path, ignore=shutil.ignore_patterns("JUCE", "__pycache__"))
for file in (".gitignore", "CMakeLists.txt", "LICENSE.txt", "README.md", "README_RU.md", "REVISION"):
    shutil.copy2(project / file, source)
shutil.copy2(juce_archive, source / "third_party" / "JUCE.tar.gz")

archive = output / (name + ".zip")
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as zip_file:
    for file in sorted(stage.rglob("*")):
        if file.is_file():
            zip_file.write(file, file.relative_to(output).as_posix())
with zipfile.ZipFile(archive) as zip_file:
    assert zip_file.testzip() is None

digest = hashlib.sha256(archive.read_bytes()).hexdigest()
archive.with_suffix(".sha256").write_text(f"{digest}  {archive.name}\n", encoding="ascii", newline="\n")
print(f"{archive.name}, {archive.stat().st_size} bytes, SHA-256 {digest}")
