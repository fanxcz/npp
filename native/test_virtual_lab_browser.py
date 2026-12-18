"""Browser tests and actual Virtual Lab screenshots. No real device required."""
import json
import os
from pathlib import Path
import tempfile
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parent
output = root.parent / "ui-screenshots"
output.mkdir(exist_ok=True)
with sync_playwright() as p:
    browser = p.chromium.launch(headless=True,channel=os.environ.get("NPP_BROWSER"))
    page = browser.new_page(viewport={"width":1360,"height":1000}, device_scale_factor=1)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto((root/"virtual_lab.html").as_uri())
    assert page.locator("#esp").evaluate("img=>img.naturalWidth")>0
    page.locator(".switch").click()
    assert page.locator("#part1.live").count()==1
    page.locator("#cooling").click()
    assert page.locator(".strip .lit").count()==6
    # Live control must leave the cooling circuit, undo stack and paused state intact.
    page.locator("#power").click()
    before = page.locator("#power").inner_text()
    page.locator("#controlS3").click()
    assert page.locator("#logic").input_value() == "s3live"
    page.get_by_role("button", name="14 · 0", exact=True).click()
    assert page.locator("#io19").inner_text().endswith("· 1")
    with page.expect_download() as exported:
        page.get_by_role("button", name="Сохранить", exact=True).click()
    assert json.loads(exported.value.path().read_text(encoding="utf-8"))["logic"] == "regulate"
    page.locator("#controlS3").click()
    assert page.locator("#logic").input_value() == "regulate"
    assert page.locator("#power").inner_text() == before
    assert page.locator(".strip .lit").count() == 6
    page.locator("#power").click()
    page.locator(".face input").press("End")
    assert page.locator(".strip .lit").count()==10
    page.locator("#undo").click()
    assert page.locator(".strip .lit").count()==6
    page.locator("#redo").click()
    assert page.locator(".strip .lit").count()==10
    page.reload()
    assert page.locator("#logic").input_value()=="regulate"
    page.locator("#demo").click()
    page.locator(".switch").click()
    assert page.locator("#part1 footer").inner_text().startswith("HIGH")
    assert page.locator("#m-1-GND").inner_text()=="GND"
    page.screenshot(path=str(output/"00_workbench.png"),full_page=True)
    page.locator("#weather").click()
    assert "°C" in page.locator(".readout").inner_text()
    page.locator("#links button").last.click()
    assert page.locator(".readout").inner_text()=="—"
    page.locator("#lang").select_option("en")
    page.wait_for_selector("html[lang=en] #board")
    assert page.locator("#benchTab").inner_text()=="Workbench"
    for key in page.locator("#board option").evaluate_all("opts=>opts.map(o=>o.value)"):
        page.locator("#board").select_option(key)
        page.locator("#demo").click()
        page.locator(".switch").click()
        assert page.locator("#part1.live").count()==1,key
        page.locator("#esp").evaluate("img=>img.decode()")
        page.locator("#weather").click()
        assert "lx" in page.locator(".readout").inner_text(),key
    page.locator("#lang").select_option("ru")
    page.wait_for_selector("html[lang=ru] #board")
    page.locator("#board").select_option("esp32s3")
    page.locator("#demo").click()
    page.locator(".switch").click()
    page.locator("#links button").last.click()
    assert page.locator("#part1.live").count()==0
    page.locator("#m-1-GND").drag_to(page.locator("#p17"))
    assert page.locator("#part1.live").count()==1
    page.locator("#clear").click()
    page.locator("[data-kind=sensor]").click()
    page.locator("[data-kind=relay]").click()
    for k,signal,pin in [(0,"OUT",2),(1,"IN",5)]:
        for name,i in [("GND",8),("VCC",0),(signal,pin)]:
            page.locator(f"#m-{k}-{name}").click()
            page.locator(f"#p{i}").click()
    page.locator(".face input").press("End")
    assert page.locator(".relay").inner_text()=="ON"
    page.reload()
    assert page.locator(".relay").inner_text()=="ON"
    page.locator("#logic").select_option("manual")
    assert page.locator(".relay").inner_text()=="OFF"
    page.locator("#io5").click()
    page.reload()
    assert page.locator("#logic").input_value()=="manual"
    assert page.locator(".relay").inner_text()=="ON"
    page.locator("#scopeTab").click()
    def position(ms):
        page.locator("#position").evaluate("(e,v)=>{e.value=v;e.dispatchEvent(new Event('input'))}",ms)
    position(50)
    assert page.locator("#metricOut").inner_text()=="HIGH"
    page.screenshot(path=str(output/"01_virtual_gpio.png"),full_page=True)
    page.locator("#pressed").uncheck()
    assert page.locator("#metricOut").inner_text()=="LOW"
    page.locator("[data-mode=analog]").click()
    position(500)
    assert page.locator("#metricIn").inner_text()=="3400"
    assert page.locator("#metricOut").inner_text()=="HIGH"
    page.screenshot(path=str(output/"02_virtual_adc.png"),full_page=True)
    page.locator("#threshold").evaluate("(e)=>{e.value=4000;e.dispatchEvent(new Event('input'))}")
    assert page.locator("#metricOut").inner_text()=="LOW"
    page.locator("[data-mode=pwm]").click()
    position(40)
    assert page.locator("#metricOut").inner_text()=="HIGH"
    page.screenshot(path=str(output/"03_virtual_pwm.png"),full_page=True)
    trace=[{"us":0,"event":"gpio_read","pin":13,"value":1},
           {"us":0,"event":"gpio_write","pin":14,"value":1},
           {"us":100000,"event":"gpio_write","pin":14,"value":0},
           {"us":200000,"event":"complete","pin":0,"value":4}]
    raw=("\n".join(map(json.dumps,trace))+"\n").encode()
    page.locator("#traceFile").set_input_files({"name":"example.ndjson","mimeType":"text/plain","buffer":raw})
    page.wait_for_function("document.querySelector('[data-mode=trace]').classList.contains('active')")
    position(50)
    assert page.locator("#metricOut").inner_text()=="HIGH"
    page.screenshot(path=str(output/"04_trace_example.png"),full_page=True)
    position(150)
    assert page.locator("#metricOut").inner_text()=="LOW"
    page.locator("#traceFile").set_input_files({"name":"bad.ndjson","mimeType":"text/plain","buffer":b'{"us":-1,"event":"gpio_write","pin":14,"value":1}'})
    page.wait_for_function("document.getElementById('msg').textContent.includes('Неверное')")
    page.goto((root.parent/"projects/coreforge/index.html").as_uri())
    page.locator("#step").click()
    assert "00000004" in page.locator("#metrics").inner_text()
    page.locator("#example").select_option(index=1)
    page.locator("#run").click()
    page.wait_for_function("document.getElementById('serial').textContent.includes('Hello from CoreForge')")
    page.locator("#rom").click()
    page.locator("#tx").fill("1i0q")
    page.locator("#send").click()
    page.wait_for_function("document.getElementById('serial').textContent.includes('HALT')")
    assert 'IO14 HIGH' in page.locator("#serial").inner_text()
    assert 'IO14 LOW' in page.locator("#serial").inner_text()
    assert not errors,errors
    browser.close()
print("PASS: GPIO, ADC, PWM, trace import and invalid trace")
