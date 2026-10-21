"""Package only deliverable source, documentation and merged firmware."""
from pathlib import Path
import hashlib
import zipfile

root = Path(__file__).resolve().parents[1]
dist = root / "dist"
firmware = [dist / "cardputer-adv-v2.9.1.bin", dist / "cams3-5mp-v2.9.1.bin", dist / "PocketCamera-V2.9.1-ADV-app.bin", dist / "cams3-5mp-v2.9.1-app.bin"]
for path in firmware:
    if not path.is_file() or path.stat().st_size < 65536:
        raise SystemExit(f"Missing merged firmware: {path}")
    if path.read_bytes()[0] != 0xE9:
        raise SystemExit(f"Invalid ESP32 image: {path}")

checksums = dist / "SHA256SUMS-v2.9.1.txt"
checksums.write_text("".join(
    f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n" for path in firmware
), encoding="ascii")
output = dist / "pocket-camera-v2.9.1.zip"
items = ["README.md", "LICENSE", "THIRD_PARTY.md", "platformio.ini",
         "partitions.csv", "camera_partitions.csv", "build.ps1",
         "firmware", "shared", "tests", "lib", "docs", "tools", "third_party"]
with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
    for item in items:
        base = root / item
        for path in sorted(base.rglob("*")) if base.is_dir() else [base]:
            if path.is_file() and "__pycache__" not in path.parts and path.relative_to(root).as_posix() not in {"tools/install_adv_v291.py", "tools/install_background_release.py", "docs/verification-v2.md"}:
                archive.write(path, "pocket-camera-v2.9.1/" + path.relative_to(root).as_posix())
    for path in firmware + [checksums]:
        archive.write(path, "pocket-camera-v2.9.1/dist/" + path.name)
with zipfile.ZipFile(output) as archive:
    if archive.testzip():
        raise SystemExit("Archive integrity check failed")
    print(f"Verified {len(archive.infolist())} archive entries")
print(f"Created {output} ({output.stat().st_size:,} bytes)")

