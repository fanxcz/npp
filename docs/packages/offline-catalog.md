# Verified offline package catalog

N++ already has native local source vendoring. This tool extends it to ZIP-formatted
.nxpkg archives without introducing a second lockfile format. Requires Python 3.11+
and an installed N++ compiler.

From a package project, run npp pkg publish. Obtain the archive SHA-256 from a
trusted independent channel. From the consuming project:

```sh
python /path/to/nplusplus/native/pkg_archive.py inspect library-1.0.0.nxpkg
python /path/to/nplusplus/native/pkg_archive.py install library-1.0.0.nxpkg --sha256 TRUSTED_SHA256
npp pkg verify
```

Create a local catalog by collecting archives in one directory and run:

```sh
python native/pkg_archive.py index ./packages > ./packages/index.json
python native/pkg_archive.py get ./packages/index.json library 1.0.0 --project ./app
```

The index is a local trust input, not a signature. Review or authenticate it
before installation. Exact versions only; no remote fetching, version-range solver,
publisher authentication or transitive dependency resolution. Installation verifies
the archive before extraction, bounds expanded size, rejects traversal and links,
then delegates manifest/lockfile updates to npp pkg add and runs npp pkg verify.
No package code is executed. A failing post-install verification is reported; it
does not automatically revert the native add operation. Keep projects under version control.
