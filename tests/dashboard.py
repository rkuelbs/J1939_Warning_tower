"""Optional Playwright test of the embedded page against simulated device responses."""
import json
import shutil
from pathlib import Path

from playwright.sync_api import sync_playwright

bench = json.loads(Path("docs/bench.json").read_text())
params = [dict(spn=row[0], name=f"Signal {row[0]}", unit="%", min=0, max=100,
               timeoutMs=row[11]) for row in bench["rules"]]
params[0].update(name="Coolant", unit="°C", min=-40, max=210)
params[1].update(name="Oil pressure", unit="kPa", max=1000)


def signal(name, unit, value):
    return dict(name=name, unit=unit, value=value, quality="valid", hz=10,
                validAgeMs=2, monitor=1, required=1, alarm="NORMAL", reason="within limits")


signals = [signal("Engine speed", "rpm", 1800)] + [
    signal(p["name"], p["unit"], 80) for p in params]
signals[2].update(value=120, reason="low warning", alarm="WARNING")
status = dict(ms=1300, health="WARNING", engine="RUNNING", maintenance=0, testing=0,
              green=0, red=1, kbps=250, fps=10, source=0, signals=signals)
errors, saved = [], []


def serve(route):
    req = route.request
    if "/api/" not in req.url:
        return route.fulfill(path="main/index.html", content_type="text/html; charset=utf-8")
    if req.method == "POST":
        saved.append(req.post_data_json)
        return route.fulfill(json={"ok": True})
    resource = req.url.split("/")[-1]
    route.fulfill(json={"config": bench, "parameters": params,
                        "status": status, "diagnostics": status}[resource])


with sync_playwright() as p:
    browser = p.chromium.launch(executable_path=shutil.which("chromium"), headless=True)
    page = browser.new_page(viewport={"width": 390, "height": 800})
    page.set_default_timeout(4000)
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("dialog", lambda d: d.accept())
    page.route("**/*", serve)
    page.goto("http://monitor.test/")
    page.wait_for_selector("text=1800.0")
    assert "Oil pressure · WARNING · low warning" in page.inner_text("#alerts")
    page.check("#us")
    page.wait_for_selector("text=176.0")
    signals[0].update(value=None, quality="stale")
    page.wait_for_selector("text=RPM stale")
    assert page.inner_text("#speed") == "—"
    page.click("text=Configuration")
    page.wait_for_selector("#rules summary")
    assert page.input_value("[name=ipLast]") == "200"
    assert page.locator("#rules summary").count() == 14
    page.check("[name=confirmed]")
    page.locator("#rules summary").first.click()
    page.fill("[name=spn110_6]", "89")
    page.click("#save")
    assert "ordered limits" in page.inner_text("#message") and not saved
    page.fill("[name=spn110_6]", "99.5")
    page.click("#save")
    page.wait_for_selector("text=Saved.")
    assert saved[0]["confirmed"] == 1 and saved[0]["rules"][0][7] == 99.5
    assert saved[0]["rules"][1:] == bench["rules"][1:]
    page.set_input_files("#file", "docs/factory.json")
    page.wait_for_selector("text=Review before saving")
    page.click("#save")
    page.wait_for_selector("text=Saved.")
    assert saved[-1] == json.loads(Path("docs/factory.json").read_text())
    page.click("text=Diagnostics")
    page.wait_for_selector("text=validAgeMs")
    assert not errors, errors
    browser.close()
print("PASS simulated dashboard, alarm reasons, units, stale suppression, configuration and diagnostics")
