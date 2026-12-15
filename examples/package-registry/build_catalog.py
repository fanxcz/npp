"""Build the example source-package catalog as a static HTTPS-ready artifact."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"native"))
from pkg_archive import catalog, select, install


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",required=True)
    parser.add_argument("--output",type=Path,required=True)
    args=parser.parse_args()
    compiler=Path(args.compiler).resolve()
    output=args.output.resolve()
    if output.exists():
        raise ValueError("choose a new catalog output directory")
    with tempfile.TemporaryDirectory() as directory:
        root=Path(directory)
        lib=root/"library"
        app=root/"consumer"
        shutil.copytree(Path(__file__).parent/"library",lib)
        shutil.copytree(Path(__file__).parent/"consumer",app)
        subprocess.run([str(compiler),"pkg","publish"],cwd=lib,check=True)
        output.mkdir()
        archive=lib/"dist/pulse_math-1.0.0.nxpkg"
        shutil.copyfile(archive,output/archive.name)
        raw=(json.dumps(catalog(output),indent=2)+"\n").encode()
        index=output/"index.json"
        index.write_bytes(raw)
        digest=hashlib.sha256(raw).hexdigest()
        (output/"INDEX-SHA256.txt").write_text(digest+"  index.json\n",encoding="ascii")
        selected,checksum=select(index,"pulse_math","1.0.0")
        install(selected,checksum,str(compiler),app,"pulse_math","1.0.0")
        subprocess.run([str(compiler),"check"],cwd=app,check=True)
        subprocess.run([str(compiler),"run"],cwd=app,check=True)
        print("PASS: publish, catalog, install, import and execute")
        print("Index SHA-256:",digest)


if __name__=="__main__":
    main()
