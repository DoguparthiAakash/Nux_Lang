from pathlib import Path
from playwright.sync_api import sync_playwright
with sync_playwright() as p:
    browser=p.chromium.launch(channel='msedge',headless=True)
    page=browser.new_page(viewport=dict(width=1280,height=900),offline=True)
    errors=[]
    page.on('pageerror',lambda e:errors.append(str(e)))
    page.goto(Path('out/preview-26/docs/index.html').resolve().as_uri())
    page.keyboard.press('Control+k')
    page.locator('dialog input').fill('sample_variance')
    page.keyboard.press('Enter')
    page.wait_for_function("location.hash.startsWith('#lib-')")
    page.set_viewport_size(dict(width=360,height=780))
    ids=page.evaluate("['catalog',...NUX.pages.map(p=>p.id),...NUX.libs.map(l=>'lib-'+l.name)]")
    for key in ids:
        page.evaluate("(key)=>{location.hash=key;return new Promise(r=>requestAnimationFrame(()=>requestAnimationFrame(r)))}",key)
        assert page.locator('h1').inner_text()!='Page not found'
        assert page.evaluate('document.documentElement.scrollWidth<=innerWidth'),key
    assert not errors,errors
    browser.close()
    print(len(ids),'offline routes passed mobile layout and desktop search checks')

