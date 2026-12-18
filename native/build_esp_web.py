"""Generate the standalone panel from the same code used by the workbench."""
from pathlib import Path

root = Path(__file__).resolve().parent
script = (root / 'lab/ui/workbench.js').read_text(encoding='utf8')
panel = script[script.index('// ESP32-S3 DevKitC-1 behavioral controls.'):]
page = """<!doctype html>
<html lang="ru"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>N++ Virtual Lab · ESP32-S3</title>
<style>body{background:#071722;margin:0;padding:3vw}</style>
<div id="panel"></div><script>
""" + panel + """
virtualS3(document.getElementById('panel'),new URLSearchParams(location.search).get('lang')!=='en');
</script></html>
"""
(root / 'esp_lab.html').write_text(page, encoding='utf8')
