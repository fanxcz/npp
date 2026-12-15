"""Browser tests and actual Virtual Lab screenshots. No real device required."""
import json
from pathlib import Path
import tempfile
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parent
output = root.parent / "ui-screenshots"
output.mkdir(exist_ok=True)
with sync_playwright() as p:
    browser = p.chromium.launch(headless=True)
    page = browser.new_page(viewport={"width":1360,"height":1000}, device_scale_factor=1)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.set_content((root/"virtual_lab.html").read_text(encoding="utf-8"))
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
    assert not errors,errors
    browser.close()
print("PASS: GPIO, ADC, PWM, trace import and invalid trace")
