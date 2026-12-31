"""Package a JC3248W535 build for the youlsa fork. This command never publishes."""
import hashlib
import json
import re
import shutil
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
build = root / "source/build_jc3248w"
version = re.search(r'PROJECT_VER "([^"]+)"', (root / "source/CMakeLists.txt").read_text())[1]
if not re.fullmatch(r"\d+\.\d+\.\d+-jc3248w535\.\d+", version):
    raise SystemExit("Use a version such as 0.2.0-jc3248w535.1 in source/CMakeLists.txt")
tag = "v" + version
out = root / "dist" / tag
site, assets = out / "site", out / "assets"
if out.exists():
    raise SystemExit(f"Output already exists: {out}. Use a fresh build folder or a new version.")
layout = {
    0: ("bootloader.bin", 0x8000),
    0x8000: ("partition-table.bin", 0x1000),
    0xd000: ("ota_data_initial.bin", 0x2000),
    0x10000: ("TonexController.bin", 0x400000),
    0x810000: ("skins.bin", 0x7d0000),
}
files = json.loads((build / "flasher_args.json").read_text())["flash_files"]
parts = {int(addr, 16): build / path for addr, path in files.items()}
if parts.keys() != layout.keys() or "CONFIG_BOARD_JC3248W535=y" not in (build / "sdkconfig").read_text().splitlines():
    raise SystemExit("Unexpected board or flash layout")
merged = (build / "first_install.bin").read_bytes()
app = parts[0x10000].read_bytes()
if app[288:320] != b"TXNKJC3248W535".ljust(32, b"\0") or app[48:80].split(b"\0")[0] != version.encode():
    raise SystemExit("Wrong firmware or version")
md5 = lambda data: hashlib.md5(data).hexdigest()
manifest = dict(version=version, board="JC3248W535", parts=[], marker=md5(app[288:320]),
                otherBoards=[md5(b"TXNK" + name.ljust(28,b"\0")) for name in
                             (b"Waveshare 4.3B", b"Waveshare 3.5B", b"Waveshare 3.49")])
for address, (name, maximum) in layout.items():
    data = parts[address].read_bytes()
    if parts[address].name != name or not 0 < len(data) <= maximum or merged[address:address+len(data)] != data:
        raise SystemExit(f"Bad part or mismatched first_install.bin: {name}")
    manifest["parts"].append(dict(path=f"{tag}/{name}", offset=address, size=len(data),
                                  md5=md5(data), sha256=hashlib.sha256(data).hexdigest()))
(site / tag).mkdir(parents=True)
assets.mkdir()
for part in manifest["parts"]:
    shutil.copyfile(parts[part["offset"]], site / part["path"])
(site / "firmware.json").write_text(json.dumps(manifest, indent=2)+"\n")
(site / ".nojekyll").touch()
for file in ("index.html", "install.css", "install.js"):
    (site / file).write_text((root / "jc3248w535" / file).read_text().replace("@VERSION@",version).replace("@TAG@",tag))
for filename in ("front.webp","back.webp","case.png"):
    photo = root / "jc3248w535" / filename
    shutil.copyfile(photo, site / photo.name)
shutil.copyfile(root / "installer/favicon.ico",site / "favicon.ico")
for lang, folder in (("ko","images"),("en","images_english")):
    shutil.copyfile(root / "manual" / folder / "main.png", site / f"home-{lang}.png")
shutil.copyfile(root / "jc3248w535/INSTALL.txt",site / "INSTALL.txt")
for name in ("LICENSE","NOTICE","THIRD_PARTY_LICENSES.txt"):
    shutil.copyfile(root/name,site/name)
base = f"ToneLauncherX1-JC3248W535-{version}"
shutil.copyfile(parts[0x10000], assets / f"{base}-update.bin")
with zipfile.ZipFile(assets / f"{base}.zip","w",zipfile.ZIP_DEFLATED) as z:
    z.writestr("first_install.bin",merged)
    z.writestr("update.bin",app)
    z.write(root/"jc3248w535/INSTALL.txt","INSTALL.txt")
    for file in ("LICENSE","NOTICE","THIRD_PARTY_LICENSES.txt","KnownIssues.md","CHANGELOG.md"):
        z.write(root/file,file)
    for file in (root / "manual").glob("*.pdf"):
        z.write(file,file.name)
    z.writestr("SHA256SUMS", "".join(f"{hashlib.sha256(data).hexdigest()}  {name}\n" for name,data in
                                  (("first_install.bin",merged),("update.bin",app))))
sums = "".join(f"{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.name}\n" for f in sorted(assets.iterdir()))
(assets / "SHA256SUMS.txt").write_text(sums)
print(out, sums, sep="\n")
