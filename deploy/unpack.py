"""Extract exactly the three CI-built game files, never archive paths or permissions."""
import gzip
import sys
import tarfile
from pathlib import Path

LIMITS = {"index.html": 12 << 20, "index.html.gz": 9 << 20, "server.cjs": 2 << 20}


def extract(archive, directory):
    files = {}
    with tarfile.open(archive, "r:") as bundle:
        for entry in bundle:
            if (entry.name not in LIMITS or entry.name in files or
                    entry.type not in (tarfile.REGTYPE, tarfile.AREGTYPE) or
                    entry.issparse() or not 0 < entry.size <= LIMITS[entry.name]):
                raise ValueError("Unexpected release entry")
            files[entry.name] = bundle.extractfile(entry).read(entry.size)
    if files.keys() != LIMITS.keys():
        raise ValueError("Incomplete release")
    for name, data in files.items():
        path = Path(directory) / name
        with path.open("xb") as dest:
            dest.write(data)
        path.chmod(0o644)
    with gzip.open(Path(directory) / "index.html.gz", "rb") as packed:
        if packed.read(len(files["index.html"]) + 1) != files["index.html"]:
            raise ValueError("Compressed game does not match the HTML")


if __name__ == "__main__":
    extract(sys.argv[1], sys.argv[2])
