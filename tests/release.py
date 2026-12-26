"""Prove the actual CI archive unpacks and that extra files and links cannot be shipped."""
import gzip
import io
import runpy
import tarfile
import tempfile
from pathlib import Path

extract = runpy.run_path("deploy/unpack.py")["extract"]

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    extract("release.tar", root)
    for name in ("index.html", "index.html.gz", "server.cjs"):
        assert (root / name).read_bytes() == (Path("dist") / name).read_bytes()
    for bad in (".env", "../escape", "/escape", "index.html", "symlink", "mismatch", "missing"):
        bundle = root / "bad.tar"
        with tarfile.open(bundle, "w") as archive:
            for item, content in (("index.html", b"x"), ("index.html.gz", gzip.compress(b"x")), ("server.cjs", b"y")):
                if bad == "missing" and item == "server.cjs":
                    continue
                entry = tarfile.TarInfo(item)
                if bad == "mismatch" and item == "index.html":
                    content = b"z"
                if bad == "symlink" and item == "server.cjs":
                    entry.type = tarfile.SYMTYPE
                    entry.linkname = "index.html"
                    content = b""
                entry.size = len(content)
                archive.addfile(entry, io.BytesIO(content))
            if bad not in ("symlink", "mismatch", "missing"):
                entry = tarfile.TarInfo(bad)
                entry.size = 1
                archive.addfile(entry, io.BytesIO(b"x"))
        with tempfile.TemporaryDirectory(dir=root) as sub:
            try:
                extract(bundle, sub)
            except ValueError:
                pass
            else:
                raise AssertionError(f"Accepted {bad}")
print("CI archive verified. Unexpected content and incomplete or mismatched files are rejected.")
