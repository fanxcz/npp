"""Loss-resistant UTF-8 saves for Studio."""
import codecs
import os
import stat
import tempfile
from pathlib import Path

LIMIT = 2_000_000


def snapshot(path):
    try:
        with path.open('rb') as stream:
            raw = stream.read(LIMIT + 1)
    except FileNotFoundError:
        return None
    if len(raw) > LIMIT:
        raise ValueError('File exceeds the 2 MB editor limit.')
    return raw


def decode(raw):
    if raw is None:
        raise FileNotFoundError('File no longer exists.')
    return raw.decode('utf-8-sig').replace('\r\n', '\n').replace('\r', '\n')


def commit(path, text, expected):
    original = expected or b''
    newline = '\r\n' if b'\r\n' in original else (
        '\r' if b'\r' in original and b'\n' not in original else '\n')
    encoding = 'utf-8-sig' if original.startswith(codecs.BOM_UTF8) else 'utf-8'
    raw = text.replace('\n', newline).encode(encoding)
    if len(raw) > LIMIT:
        raise ValueError('Document exceeds the 2 MB editor limit.')
    if expected is not None and not os.access(path, os.W_OK):
        raise PermissionError('File is read-only.')
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        temp = Path(stream.name)
        try:
            stream.write(raw)
            stream.flush()
            os.fsync(stream.fileno())
        except BaseException:
            stream.close()
            temp.unlink(missing_ok=True)
            raise
    try:
        if expected is not None:
            temp.chmod(stat.S_IMODE(path.stat().st_mode))
        if snapshot(path) != expected:
            raise OSError('File changed during save. Please retry.')
        os.replace(temp, path)
    finally:
        temp.unlink(missing_ok=True)
    return raw
